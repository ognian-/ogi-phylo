#include "working_fitch_internal.hpp"
#include <time.h>

namespace ogi_phylo::working_fitch_detail {
namespace {
bool add(uint64_t& total,uint64_t amount,error& err) noexcept {
  return checked_add(total,amount,total)||fail(err,errc::overflow,amount,"direct graft accounting overflows");
}
uint64_t now() noexcept {
  timespec value{};return !::clock_gettime(CLOCK_MONOTONIC,&value)?
    uint64_t(value.tv_sec)*1000000000ULL+uint64_t(value.tv_nsec):0;
}
}

bool scan_index::rebind_promoted_lane(const working_tree& tree,query_lane& lane,error& err) const noexcept {
  lane.scratch_.outside.invalidate();
  if(!ready_||tree_!=&tree||!tree.usable()||tree.trial_pending()||tree.source()!=source_||
      lane.index_!=this||lane.tree_!=&tree||!lane.memory_||!lane.epoch_||
      epoch_<=lane.epoch_||epoch_-lane.epoch_!=1||
      tree.node_slots()!=dense_.size()||tree.live_node_count()!=order_.size())
    return fail(err,errc::invalid_graph,0,"direct query lane needs its exact next promoted MAIN epoch");
  lane.scratch_.cohort.retire();lane.epoch_=epoch_;err={};return true;
}

bool scan_index::publication_view(const working_tree& tree,sparse_publication_view& out,error& err) const noexcept {
  if(!ready_||!epoch_||tree_!=&tree||!tree.usable()||tree.trial_pending()||tree.source()!=source_||
      !sparse_.initialized()||sparse_.site_count()!=sites_.size()||
      tree.node_slots()!=dense_.size()||tree.live_node_count()!=order_.size()||
      order_.empty()||order_[0]!=tree.root())
    return fail(err,errc::invalid_graph,0,"sparse publication needs its current unmodified MAIN index");
  for(size_t row=0;row<order_.size();++row){
    const auto id=order_[row];const auto* support=sparse_.row_at(row);
    if(id>=dense_.size()||dense_[size_t(id)]!=row+1||!support)
      return fail(err,errc::invalid_graph,id,"sparse publication row identity differs");
    const auto& node=tree.node_at(id);const auto edge=node.parent_edge;
    if(!node.active||node.child_count!=support->degree||support->leaf!=(node.kind==node_kind::leaf)||
        (edge==spr_no_id?parents_[row]!=spr_no_id:
          edge>=tree.edge_slots()||!tree.edge_at(edge).active||tree.edge_at(edge).child!=id||
          tree.edge_at(edge).parent!=parents_[row]))
      return fail(err,errc::invalid_graph,id,"sparse publication topology or support degree differs");
  }
  sparse_publication_view staged{};staged.tree=&tree;staged.source=source_;staged.owner=this;
  staged.epoch=epoch_;staged.total=score_;staged.ua_score=ua_score_;
  staged.row_to_node={order_.data(),order_.size()};staged.node_to_row={dense_.data(),dense_.size()};
  staged.sites={sites_.data(),sites_.size()};staged.support=&sparse_;
  out=staged;err={};return true;
}

bool scan_index::query_lane::begin_virtual_source(const working_tree& tree,uint64_t src,
    const fitch_options& algorithm,working_fitch_index_metrics& observed,error& err,ogi::stop_token stop) const noexcept {
  if(!index_||!memory_||tree_!=&tree||index_->tree_!=&tree||epoch_!=index_->epoch_||!index_->ready_||
      !tree.usable()||tree.trial_pending()||tree.source()!=index_->source_||
      algorithm.trial_scoring!=fitch_trial_scoring::sparse||!algorithm.source_removal_reuse||
      !algorithm.numeric_source_removal||!index_->sparse_.initialized()||
      tree.node_slots()!=index_->dense_.size()||tree.live_node_count()!=index_->order_.size())
    return fail(err,errc::invalid_graph,src,"virtual source needs its current unmodified sparse MAIN");
  if(src>=index_->dense_.size()||!index_->dense_[size_t(src)]||src==tree.root()||src==tree.tree_root())
    return fail(err,errc::invalid_graph,src,"direct source search needs a proper nonroot source");
  const auto source_row=index_->dense_[size_t(src)]-1;
  const auto& source=tree.node_at(src);const auto cut=source.parent_edge;
  if(!source.active||cut>=tree.edge_slots()||!tree.edge_at(cut).active||tree.edge_at(cut).child!=src)
    return fail(err,errc::invalid_graph,src,"direct source search cut is not current");
  const auto parent=tree.edge_at(cut).parent;
  if(parent>=index_->dense_.size()||!index_->dense_[size_t(parent)]||
      index_->parents_[size_t(source_row)]!=parent||tree.node_at(parent).child_count<2)
    return fail(err,errc::invalid_graph,src,"direct source search parent differs from its baseline");
  spr_result removal{};removal.src=src;removal.old_parent=parent;
  removal.removed_edges[0]=cut;removal.removed_count=1;
  removal.suppressed=tree.node_at(parent).child_count==2;
  if(removal.suppressed){
    auto edge=tree.node_at(parent).first_child;uint64_t visits{};
    while(edge!=spr_no_id){
      if(edge>=tree.edge_slots()||++visits>2)return fail(err,errc::invalid_graph,parent,"direct binary parent links differ");
      const auto& child=tree.edge_at(edge);
      if(!child.active||child.parent!=parent)return fail(err,errc::invalid_graph,edge,"direct source sibling is not current");
      if(child.child!=src){if(removal.bridge_child!=spr_no_id)return fail(err,errc::invalid_graph,parent,"direct source bridge repeats");
        removal.bridge_child=child.child;}
      edge=child.next;
    }
    if(visits!=2||removal.bridge_child==spr_no_id)return fail(err,errc::invalid_graph,parent,"direct source bridge is absent");
  }
  return begin_source(tree,removal,algorithm,observed,err,stop,true);
}

bool scan_index::query_lane::evaluate_virtual_destination(const working_tree& tree,uint64_t dst,
    const uint64_t* max_total,working_fitch_index_metrics& observed,uint64_t& out_total,uint64_t& out_ua,
    bool& completed,error& err,ogi::stop_token stop) const noexcept {
  completed=false;const auto& cohort=scratch_.cohort;
  if(!index_||tree_!=&tree||index_->tree_!=&tree||epoch_!=index_->epoch_||!index_->ready_||
      tree.trial_pending()||!cohort.ready||!cohort.numeric_ready||!cohort.direct_cut||
      cohort.index!=index_||cohort.tree!=&tree||cohort.epoch!=index_->epoch_)
    return fail(err,errc::invalid_graph,dst,"virtual graft has no current exact removal forest");
  const auto stopped=[&]() noexcept {
    if(!stop.stop_requested())return false;
    observed.query_cancelled=true;
    fail(err,errc::unsupported,dst,"virtual graft cancelled at a coordinate boundary");return true;
  };
  if(stopped()||!add(observed.query_attempts,1,err))return false;
  const auto source_row=index_->dense_[size_t(cohort.src)]-1;
  const auto key=[&](uint64_t id,uint64_t& row) noexcept {
    if(id>=index_->dense_.size()||!index_->dense_[size_t(id)])
      return fail(err,errc::invalid_graph,id,"direct graft endpoint is absent");
    row=index_->dense_[size_t(id)]-1;
    return row!=cohort.numeric_absent||fail(err,errc::invalid_graph,id,"direct graft uses suppressed parent");
  };
  const auto residual_parent=[&](uint64_t row,uint64_t& next) noexcept {
    auto id=index_->parents_[size_t(row)];
    if(cohort.suppressed&&id==cohort.parent)id=index_->parents_[size_t(cohort.numeric_absent)];
    if(id==spr_no_id){next=spr_no_id;return true;}
    return key(id,next);
  };
  uint64_t destination{},destination_parent{};
  if(!key(dst,destination)||!residual_parent(destination,destination_parent)||destination_parent==spr_no_id)
    return fail(err,errc::invalid_graph,dst,"direct graft has no residual incoming edge");
  // Only source/destination OUTPUT deviations seed a graft. Parent hidden
  // support still participates in propagation, but cannot change an equal
  // child message at a coordinate absent from both output streams.
  const auto* source_cells=index_->sparse_.row_at(size_t(source_row));
  const auto* destination_cells=index_->sparse_.row_at(size_t(destination));
  if(!source_cells||!destination_cells)return fail(err,errc::invalid_graph,dst,"direct graft baseline row is absent");
  const auto* source_patch=index_->numeric_row_at(cohort,source_row);
  const auto* destination_patch=index_->numeric_row_at(cohort,destination);
  const sparse_cell* cells[4]{source_cells->cells.data(),destination_cells->cells.data(),
    source_patch&&source_patch->count?cohort.numeric_cells.data()+size_t(source_patch->begin):nullptr,
    destination_patch&&destination_patch->count?cohort.numeric_cells.data()+size_t(destination_patch->begin):nullptr};
  const size_t counts[4]{source_cells->cells.size(),destination_cells->cells.size(),
    source_patch?size_t(source_patch->count):0,destination_patch?size_t(destination_patch->count):0};
  size_t cursors[4]{};uint64_t total=cohort.numeric_total,ua=cohort.numeric_ua;
  for(;;){
    if(stopped())return false;
    uint64_t site=spr_no_id;
    for(unsigned i=0;i<4;++i){
      while(cursors[i]<counts[i]&&cells[i][cursors[i]].mask==index_->sparse_.reference(size_t(cells[i][cursors[i]].site)))++cursors[i];
      if(cursors[i]<counts[i]&&cells[i][cursors[i]].site<site)site=cells[i][cursors[i]].site;
    }
    if(site==spr_no_id)break;
    for(unsigned i=0;i<4;++i)if(cursors[i]<counts[i]&&cells[i][cursors[i]].site==site)++cursors[i];
    if(!add(observed.sparse_seed_sites,1,err))return false;
    sparse_cell a{},b{};
    if(!index_->numeric_value(cohort,source_row,site,a,err)||!index_->numeric_value(cohort,destination,site,b,err)||
        !add(observed.sparse_support_lookups,2,err))return false;
    const auto intersection=uint8_t(a.mask&b.mask);
    auto message=intersection?intersection:uint8_t(a.mask|b.mask);
    uint64_t old_sum{},new_sum=intersection?0:1;
    if(!add(observed.node_site_cells,1,err)||!add(observed.edge_site_cells,2,err)||!add(observed.sparse_row_sites,1,err))return false;
    auto old_message=b.mask;auto row=destination_parent;uint64_t depth{};
    while(message!=old_message&&row!=spr_no_id){
      if(stopped())return false;
      if(++depth>index_->order_.size())return fail(err,errc::invalid_graph,dst,"direct graft ancestor cycle");
      sparse_cell old{};if(!index_->numeric_value(cohort,row,site,old,err))return false;
      auto current=old;
      const auto* owner=index_->sparse_.row_at(size_t(row));const auto* patch=index_->numeric_row_at(cohort,row);
      if(!owner)return fail(err,errc::invalid_graph,row,"direct graft ancestor support is absent");
      const auto degree=patch?patch->degree:owner->degree;
      const auto fixed=row==0?index_->sparse_.value(0,site).mask:uint8_t{};
      if(!sparse_replace(current.counts,old_message,message,err)||
          !sparse_reduce(current.counts,degree,fixed,current.mask,current.cost,err)||
          !add(old_sum,old.cost,err)||!add(new_sum,current.cost,err)||
          !add(observed.sparse_support_lookups,1,err)||!add(observed.sparse_edge_deltas,1,err)||
          !add(observed.node_site_cells,1,err)||!add(observed.edge_site_cells,2,err)||
          !add(observed.sparse_row_sites,1,err)||!add(observed.ancestor_visits,1,err))return false;
      if(!row){
        if(old.cost>ua)return fail(err,errc::invalid_graph,site,"virtual graft UA local cost exceeds its sum");
        if(!checked_add(ua-old.cost,current.cost,ua))
          return fail(err,errc::overflow,site,"virtual graft UA sum overflows");
      }
      old_message=old.mask;message=current.mask;
      if(!residual_parent(row,row))return false;
    }
    if(new_sum<old_sum||new_sum-old_sum>1)
      return fail(err,errc::invalid_graph,site,"direct graft attachment is not a unit forest increment");
    if(!add(total,new_sum-old_sum,err))return false;
    if(max_total&&total>*max_total)return true;
  }
  if(!add(observed.sparse_trial_objectives,1,err)||stopped()||!add(observed.queries,1,err))return false;
  out_total=total;out_ua=ua;completed=true;err={};return true;
}

bool scan_index::query_lane::score_virtual_destination(const working_tree& tree,uint64_t src,uint64_t dst,
    const fitch_options& algorithm,working_fitch_index_metrics& observed,uint64_t& total,uint64_t& ua,
    error& err,ogi::stop_token stop) const noexcept {
  err={};const auto started=now();
  struct elapsed {
    working_fitch_index_metrics& observed;uint64_t started;
    ~elapsed(){const auto ended=now();if(ended>=started){const auto duration=ended-started;
      observed.query_ns=duration>__UINT64_MAX__-observed.query_ns?__UINT64_MAX__:observed.query_ns+duration;}}
  } timing{observed,started};
  if(!begin_virtual_source(tree,src,algorithm,observed,err,stop))return false;
  if(dst>=index_->dense_.size()||!index_->dense_[size_t(dst)]||dst==tree.root()||
      dst==src||(scratch_.cohort.suppressed&&dst==scratch_.cohort.bridge))
    return fail(err,errc::invalid_graph,dst,"selected virtual graft is not a proper lateral destination");
  // This prescribed-current entry point validates the same lateral relation
  // that the source-best cursor constructs, before granting an exact result.
  for(unsigned side=0;side<2;++side){
    auto id=side?src:dst;const auto forbidden=side?dst:src;uint64_t visits{};
    while(id!=spr_no_id){
      if(++visits>index_->order_.size()||id>=index_->dense_.size()||!index_->dense_[size_t(id)])
        return fail(err,errc::invalid_graph,id,"selected virtual graft ancestor relation is invalid");
      if(id==forbidden)return fail(err,errc::invalid_graph,dst,"selected virtual graft endpoints are nested");
      if(!add(observed.topology_edge_visits,1,err))return false;
      id=index_->parents_[size_t(index_->dense_[size_t(id)]-1)];
    }
  }
  bool completed{};
  return evaluate_virtual_destination(tree,dst,nullptr,observed,total,ua,completed,err,stop);
}

bool scan_index::query_lane::evaluate_edge_destination(const working_tree& tree,uint64_t dst,uint64_t lca,
    uint64_t max_total,working_fitch_index_metrics& observed,uint64_t& out_total,
    bool& completed,error& err,ogi::stop_token stop) const noexcept {
  completed=false;const auto& cohort=scratch_.cohort;
  if(!index_||tree_!=&tree||index_->tree_!=&tree||epoch_!=index_->epoch_||!index_->ready_||
      tree.trial_pending()||!cohort.ready||!cohort.numeric_ready||!cohort.direct_cut||
      cohort.index!=index_||cohort.tree!=&tree||cohort.epoch!=index_->epoch_)
    return fail(err,errc::invalid_graph,dst,"edge attachment needs its current exact removal forest");
  const auto stopped=[&]() noexcept {
    if(!stop.stop_requested())return false;
    observed.query_cancelled=true;
    fail(err,errc::unsupported,dst,"edge attachment cancelled at a coordinate boundary");return true;
  };
  if(stopped()||!add(observed.query_attempts,1,err))return false;
  if(cohort.numeric_total>max_total)return true;
  const auto key=[&](uint64_t id,uint64_t& row) noexcept {
    if(id>=index_->dense_.size()||!index_->dense_[size_t(id)])
      return fail(err,errc::invalid_graph,id,"edge attachment endpoint is absent");
    row=index_->dense_[size_t(id)]-1;return true;
  };
  const auto parent=[&](uint64_t row,uint64_t& next) noexcept {
    auto id=index_->parents_[size_t(row)];
    if(cohort.suppressed&&id==cohort.parent)id=index_->parents_[size_t(cohort.numeric_absent)];
    if(id==spr_no_id){next=spr_no_id;return true;}
    return key(id,next);
  };
  uint64_t source_row{},destination{},ancestor{};
  if(!key(cohort.src,source_row)||!key(dst,destination)||!key(lca,ancestor))return false;
  // The original source ancestor's outside component excludes the source
  // already. Suppressing that ancestor exposes its own parent instead.
  if(ancestor==cohort.numeric_absent&&!parent(ancestor,ancestor))return false;
  if(ancestor==spr_no_id||destination==cohort.numeric_absent)
    return fail(err,errc::invalid_graph,dst,"edge attachment residual ancestor is absent");
  auto& path=scratch_.cone_path;path.clear();
  for(auto row=destination;row!=ancestor;){
    if(stopped())return false;
    if(row==spr_no_id||row>=index_->order_.size()||path.size()>=index_->order_.size())
      return fail(err,errc::invalid_graph,dst,"edge attachment radius path misses its source ancestor");
    if(path.size()==path.capacity()){
      const auto previous=path.capacity(),allocations=memory_->allocation_count();
      const auto okay=path.push(row,err);
      if(!add(observed.scratch_allocations,memory_->allocation_count()-allocations,err))return false;
      auto overlap=scratch_.payload_bytes();uint64_t old_bytes{};
      if(path.capacity()>previous&&(!checked_mul(previous,sizeof(uint64_t),old_bytes)||!checked_add(overlap,old_bytes,overlap)))
        return fail(err,errc::overflow,dst,"edge attachment path overlap overflows");
      if(overlap>observed.query_workspace_bytes)observed.query_workspace_bytes=overlap;
      if(!okay)return false;
    }else if(!path.push(row,err))return false;
    if(!add(observed.topology_edge_visits,1,err))return false;
    memory_->note_copy(sizeof(row));
    if(!parent(row,row))return false;
  }
  if(path.empty())return fail(err,errc::invalid_graph,dst,"edge attachment has no residual incoming edge");
  const auto* source_cells=index_->sparse_.row_at(size_t(source_row));
  const auto* destination_cells=index_->sparse_.row_at(size_t(destination));
  if(!source_cells||!destination_cells)return fail(err,errc::invalid_graph,dst,"edge attachment support row is absent");
  const auto* source_patch=index_->numeric_row_at(cohort,source_row);
  const auto* destination_patch=index_->numeric_row_at(cohort,destination);
  const sparse_cell* cells[4]{source_cells->cells.data(),destination_cells->cells.data(),
    source_patch&&source_patch->count?cohort.numeric_cells.data()+size_t(source_patch->begin):nullptr,
    destination_patch&&destination_patch->count?cohort.numeric_cells.data()+size_t(destination_patch->begin):nullptr};
  const size_t counts[4]{source_cells->cells.size(),destination_cells->cells.size(),
    source_patch?size_t(source_patch->count):0,destination_patch?size_t(destination_patch->count):0};
  size_t cursors[4]{};auto total=cohort.numeric_total;
  for(;;){
    if(stopped())return false;
    if(total>max_total)return true;
    uint64_t site=spr_no_id;
    for(unsigned i=0;i<4;++i){
      while(cursors[i]<counts[i]&&cells[i][cursors[i]].mask==index_->sparse_.reference(size_t(cells[i][cursors[i]].site)))++cursors[i];
      if(cursors[i]<counts[i]&&cells[i][cursors[i]].site<site)site=cells[i][cursors[i]].site;
    }
    if(site==spr_no_id)break;
    for(unsigned i=0;i<4;++i)if(cursors[i]<counts[i]&&cells[i][cursors[i]].site==site)++cursors[i];
    if(!add(observed.sparse_seed_sites,1,err))return false;
    sparse_cell source{},destination_value{};
    if(!index_->numeric_value(cohort,source_row,site,source,err)||
       !index_->numeric_value(cohort,destination,site,destination_value,err)||
       !add(observed.sparse_support_lookups,2,err))return false;
    uint8_t outside{};
    if(!scratch_.outside.mask(index_->sparse_,{index_->parents_.data(),index_->parents_.size()},
          {index_->dense_.data(),index_->dense_.size()},ancestor,site,observed,outside,err,stop))return false;
    auto previous=ancestor;
    for(size_t at=path.size();at;--at){
      if(stopped())return false;
      const auto child=path[at-1];
      if(!previous){
        // UA is an actual fixed boundary, not the default reference template.
        outside=index_->sparse_.value(0,site).mask;
        if(!add(observed.sparse_support_lookups,1,err))return false;
      }else{
        sparse_cell row{},child_value{};
        if(!index_->numeric_value(cohort,previous,site,row,err)||
           !index_->numeric_value(cohort,child,site,child_value,err))return false;
        const auto* owner=index_->sparse_.row_at(size_t(previous));
        const auto* patch=index_->numeric_row_at(cohort,previous);
        if(!owner)return fail(err,errc::invalid_graph,previous,"edge attachment cone support is absent");
        const auto degree=patch?patch->degree:owner->degree;uint64_t ignored_cost{};
        if(!degree||!sparse_replace(row.counts,child_value.mask,outside,err)||
           !sparse_reduce(row.counts,degree,0,outside,ignored_cost,err)||
           !add(observed.sparse_support_lookups,2,err)||!add(observed.sparse_edge_deltas,1,err)||
           !add(observed.node_site_cells,1,err)||!add(observed.edge_site_cells,2,err)||
           !add(observed.sparse_row_sites,1,err))return false;
      }
      previous=child;
    }
    const auto common=uint8_t(destination_value.mask&outside);
    const auto optimum=common?common:uint8_t(destination_value.mask|outside);
    if(!add(total,(optimum&source.mask)?0:1,err)||!add(observed.node_site_cells,1,err)||
       !add(observed.edge_site_cells,2,err)||!add(observed.sparse_row_sites,1,err))return false;
  }
  if(!add(observed.sparse_trial_objectives,1,err)||stopped()||!add(observed.queries,1,err))return false;
  // Search exposes only TOTAL. Selected-current full propagation separately
  // recovers the exact root-local UA and promotion verifies both values.
  out_total=total;completed=true;err={};return true;
}

bool scan_index::query_lane::search_source(const working_tree& tree,uint64_t src,
    const fitch_options& algorithm,source_search_limits limits,working_fitch_index_metrics& observed,
    source_search_result& out,error& err,ogi::stop_token stop) const noexcept {
  out={};out.src=src;err={};
  if(!index_||!memory_||tree_!=&tree||index_->tree_!=&tree||epoch_!=index_->epoch_||!index_->ready_||
      !tree.usable()||tree.trial_pending()||tree.source()!=index_->source_||!limits.radius||
      algorithm.trial_scoring!=fitch_trial_scoring::sparse||!algorithm.source_removal_reuse||
      !algorithm.numeric_source_removal||!index_->sparse_.initialized()||
      tree.node_slots()!=index_->dense_.size()||tree.live_node_count()!=index_->order_.size())
    return fail(err,errc::invalid_graph,src,"direct source search needs its current unmodified sparse MAIN");
  const auto started=now();
  struct accounting {
    const query_scratch& scratch;working_fitch_index_metrics& observed;uint64_t started;
    ~accounting(){auto bytes=scratch.payload_bytes();
      const auto outside=scratch.outside.payload_bytes(),peak=scratch.outside.workspace_bytes();
      if(peak>outside){const auto extra=peak-outside;bytes=extra>__UINT64_MAX__-bytes?__UINT64_MAX__:bytes+extra;}
      if(bytes>observed.query_workspace_bytes)observed.query_workspace_bytes=bytes;
      const auto ended=now();if(ended>=started){const auto elapsed=ended-started;
        observed.query_ns=elapsed>__UINT64_MAX__-observed.query_ns?__UINT64_MAX__:observed.query_ns+elapsed;}}
  } account{scratch_,observed,started};
  const auto stopped=[&]() noexcept {
    if(!stop.stop_requested())return false;
    out.cancelled=observed.query_cancelled=true;
    fail(err,errc::unsupported,out.pairs_considered,"direct source search cancelled");return true;
  };
  if(stopped())return false;
  if(!limits.max_pairs){out.limit_reached=true;return true;}
  if(!begin_virtual_source(tree,src,algorithm,observed,err,stop)){
    out.cancelled=observed.query_cancelled;return false;
  }
  auto& cohort=scratch_.cohort;const auto parent=cohort.parent;
  out.forest_ready=true;out.forest_total=cohort.numeric_total;
  // Removing the attachment relaxes exactly one connection. The detached
  // source's intrinsic costs remain in numeric_total, including suppressed
  // parent retirement and the residual fixed-UA closure. Every graft adds0/1
  // per coordinate; an equal lower bound cannot strictly improve TOTAL.
  if(cohort.numeric_total>=limits.strict_upper){out.source_pruned=out.completed=true;return true;}
  const auto cannot_win=[&](uint64_t total,uint64_t dst) noexcept {
    return total>=limits.strict_upper||(out.found&&(total>out.total||(total==out.total&&dst>=out.dst)));
  };
  const auto score_destination=[&](uint64_t dst,uint64_t lca) noexcept {
    if(stopped())return false;
    if(out.pairs_considered==limits.max_pairs){out.limit_reached=true;return true;}
    if(!add(out.pairs_considered,1,err))return false;
    if(cohort.suppressed&&dst==cohort.bridge)return add(out.pairs_invalid,1,err);
    if(out.found&&!out.total&&dst>=out.dst)return add(out.pairs_pruned,1,err);
    auto cutoff=limits.strict_upper-1;
    if(out.found){const auto tied=out.total-uint64_t(dst>=out.dst);if(tied<cutoff)cutoff=tied;}
    uint64_t total{};bool completed{};
    if(!evaluate_edge_destination(tree,dst,lca,cutoff,observed,total,completed,err,stop)){
      out.cancelled=observed.query_cancelled;return false;
    }
    if(!completed)return add(out.pairs_pruned,1,err);
    if(!add(out.pairs_exact,1,err))return false;
    if(!cannot_win(total,dst)){out.found=true;out.dst=dst;out.lca=lca;out.total=total;}
    return true;
  };
  // Same lateral-radius geometry as the ordinary cursor, but no pending WORK
  // or per-destination structural buffers. The binary sibling edge is an
  // identity no-op; its proper descendants remain legitimate destinations.
  uint64_t previous=src,lca=parent,ascent=1;
  for(;;){
    if(stopped())return false;
    auto edge=tree.node_at(lca).first_child;uint64_t siblings{};
    while(edge!=spr_no_id){
      if(edge>=tree.edge_slots()||++siblings>tree.node_at(lca).child_count)
        return fail(err,errc::invalid_graph,lca,"direct destination sibling cycle");
      const auto& sibling=tree.edge_at(edge);const auto next=sibling.next;
      if(!sibling.active||sibling.parent!=lca)return fail(err,errc::invalid_graph,edge,"direct destination sibling is stale");
      if(sibling.child!=previous){
        const auto subtree=sibling.child;auto destination=subtree;uint64_t depth{},visits{};
        const auto remaining=limits.radius-ascent;
        for(;;){
          if(++visits>index_->order_.size())return fail(err,errc::invalid_graph,destination,"direct destination traversal cycle");
          if(!score_destination(destination,lca))return false;
          if(out.limit_reached)return true;
          if(depth<remaining&&tree.node_at(destination).first_child!=spr_no_id){
            destination=tree.edge_at(tree.node_at(destination).first_child).child;++depth;continue;
          }
          while(destination!=subtree){
            const auto& incoming=tree.edge_at(tree.node_at(destination).parent_edge);
            if(incoming.next!=spr_no_id){destination=tree.edge_at(incoming.next).child;break;}
            destination=incoming.parent;--depth;
          }
          if(destination==subtree)break;
        }
      }
      edge=next;
    }
    if(lca==tree.tree_root()||ascent==limits.radius)break;
    previous=lca;const auto incoming=tree.node_at(lca).parent_edge;
    if(incoming>=tree.edge_slots())return fail(err,errc::invalid_graph,lca,"direct source ascent is absent");
    lca=tree.edge_at(incoming).parent;++ascent;
  }
  out.completed=true;return true;
}

} // namespace ogi_phylo::working_fitch_detail
