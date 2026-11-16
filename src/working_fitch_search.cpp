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
    bool& completed,error& err,ogi::stop_token stop,bool ancestor) const noexcept {
  completed=false;const auto& cohort=scratch_.cohort;
  if(!index_||tree_!=&tree||index_->tree_!=&tree||epoch_!=index_->epoch_||!index_->ready_||
      tree.trial_pending()||!cohort.ready||!cohort.numeric_ready||!cohort.direct_cut||
      cohort.index!=index_||cohort.tree!=&tree||cohort.epoch!=index_->epoch_||
      (max_total&&!cohort.numeric_priority_ready))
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
  if(max_total&&cohort.numeric_total>*max_total)return true;
  // Only source/destination OUTPUT deviations seed a graft. Parent hidden
  // support still participates in propagation, but cannot change an equal
  // child message at a coordinate absent from both output streams.
  const auto* source_cells=index_->sparse_.row_at(size_t(source_row));
  const auto* destination_cells=index_->sparse_.row_at(size_t(destination));
  if(!source_cells||!destination_cells)return fail(err,errc::invalid_graph,dst,"direct graft baseline row is absent");
  const auto* source_patch=index_->numeric_row_at(cohort,source_row);
  const auto* destination_patch=index_->numeric_row_at(cohort,destination);
  const bool lateral_search=max_total&&!ancestor;
  if(max_total&&(source_patch||(lateral_search&&destination_patch)))
    return fail(err,errc::invalid_graph,dst,"direct search endpoint is not lateral to its source");
  const sparse_cell* cells[4]{source_cells->cells.data(),destination_cells->cells.data(),
    source_patch&&source_patch->count?cohort.numeric_cells.data()+size_t(source_patch->begin):nullptr,
    destination_patch&&destination_patch->count?cohort.numeric_cells.data()+size_t(destination_patch->begin):nullptr};
  const size_t counts[4]{source_cells->cells.size(),destination_cells->cells.size(),
    source_patch?size_t(source_patch->count):0,destination_patch?size_t(destination_patch->count):0};
  size_t cursors[4]{},priority{};uint64_t total=cohort.numeric_total,ua=cohort.numeric_ua;
  // A source ancestor's residual subtree can have changed masks/degree after
  // removal. Include its numeric patch stream and read the exact forest D.
  const unsigned streams=lateral_search?2:4;
  const auto saving=[&](uint64_t site) noexcept {
    if(site>=cohort.numeric_site_map.size())return false;
    const auto& value=cohort.numeric_site_map[size_t(site)];
    return value.generation==cohort.numeric_generation&&value.removed_cost>value.added_cost;
  };
  for(;;){
    if(stopped())return false;
    uint64_t site=spr_no_id;uint8_t source_mask{},destination_mask{};bool cursor_masks{};
    if(max_total&&priority<cohort.numeric_savings.size()){
      site=cohort.numeric_savings[priority++];
      if(site>=index_->sites_.size()||!saving(site))
        return fail(err,errc::invalid_graph,site,"direct search priority is not a current cut saving");
    }else for(;;){
      site=spr_no_id;
      for(unsigned i=0;i<streams;++i){
        while(cursors[i]<counts[i]&&cells[i][cursors[i]].mask==index_->sparse_.reference(size_t(cells[i][cursors[i]].site)))++cursors[i];
        if(cursors[i]<counts[i]&&cells[i][cursors[i]].site<site)site=cells[i][cursors[i]].site;
      }
      if(site==spr_no_id)break;
      if(lateral_search){
        source_mask=destination_mask=index_->sparse_.reference(size_t(site));
        if(cursors[0]<counts[0]&&cells[0][cursors[0]].site==site)source_mask=cells[0][cursors[0]].mask;
        if(cursors[1]<counts[1]&&cells[1][cursors[1]].site==site)destination_mask=cells[1][cursors[1]].mask;
        cursor_masks=true; // Capture before advancing the actual matching records.
      }
      for(unsigned i=0;i<streams;++i)if(cursors[i]<counts[i]&&cells[i][cursors[i]].site==site)++cursors[i];
      // Gain-zero accumulator entries were NOT evaluated by the priority
      // pass. Only the fully validated emitted saving set is skipped here.
      if(!max_total||!saving(site))break;
    }
    if(site==spr_no_id)break;
    if(!add(observed.sparse_seed_sites,1,err))return false;
    if(!cursor_masks){
      sparse_cell a{},b{};
      if(lateral_search){a=index_->sparse_.value(size_t(source_row),site);b=index_->sparse_.value(size_t(destination),site);}
      else if(!index_->numeric_value(cohort,source_row,site,a,err)||!index_->numeric_value(cohort,destination,site,b,err))return false;
      if(!add(observed.sparse_support_lookups,2,err))return false;
      source_mask=a.mask;destination_mask=b.mask;
    }
    const auto intersection=uint8_t(source_mask&destination_mask);
    // D subset S makes the graft message exactly D with zero local cost;
    // there is no changed child message to propagate. The prescribed-current
    // nullptr path retains its original complete TOTAL/UA reduction order.
    if(max_total&&intersection==destination_mask)continue;
    auto message=intersection?intersection:uint8_t(source_mask|destination_mask);
    uint64_t old_sum{},new_sum=intersection?0:1;
    if(!add(observed.node_site_cells,1,err)||!add(observed.edge_site_cells,2,err)||!add(observed.sparse_row_sites,1,err))return false;
    auto old_message=destination_mask;auto row=destination_parent;uint64_t depth{};
    while(message!=old_message&&row!=spr_no_id){
      if(stopped())return false;
      if(++depth>index_->order_.size())return fail(err,errc::invalid_graph,dst,"direct graft ancestor cycle");
      sparse_cell old{};if(!index_->numeric_value(cohort,row,site,old,err))return false;
      // Removing D\S cannot change a maximum P outside that removed set.
      // In the disjoint case P subset S gains one support everywhere, whose
      // cost reduction cancels the new graft. Both preserve the exact P.
      const bool first_parent=max_total&&depth==1&&row&&old.mask&&old.mask<=15;
      const auto removed=uint8_t(destination_mask&uint8_t(~source_mask));
      if(first_parent&&((intersection&&!(old.mask&removed))||
          (!intersection&&(old.mask&source_mask)==old.mask))){
        if(!add(observed.sparse_support_lookups,1,err)||!add(observed.ancestor_visits,1,err))return false;
        old_sum=new_sum=0;break;
      }
      const auto* owner=index_->sparse_.row_at(size_t(row));const auto* patch=index_->numeric_row_at(cohort,row);
      if(!owner)return fail(err,errc::invalid_graph,row,"direct graft ancestor support is absent");
      const auto degree=patch?patch->degree:owner->degree;
      if(first_parent&&!intersection&&!(old.mask&source_mask)){
        if(old.cost>=degree)
          return fail(err,errc::invalid_graph,row,"direct graft parent has no positive maximum support");
        const auto maximum=degree-old.cost;bool unchanged=true;
        // count+1 < maximum, expressed without an overflowing addition.
        for(unsigned state=0;state<4;++state)if((source_mask&(1U<<state))&&old.counts[state]>=maximum-1){unchanged=false;break;}
        if(unchanged){
          if(!add(observed.sparse_support_lookups,1,err)||!add(observed.ancestor_visits,1,err))return false;
          old_sum=0;new_sum=1;break;
        }
      }
      auto current=old;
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
    error& err,ogi::stop_token stop,bool include_ancestors) const noexcept {
  err={};const auto started=now();
  struct elapsed {
    working_fitch_index_metrics& observed;uint64_t started;
    ~elapsed(){const auto ended=now();if(ended>=started){const auto duration=ended-started;
      observed.query_ns=duration>__UINT64_MAX__-observed.query_ns?__UINT64_MAX__:observed.query_ns+duration;}}
  } timing{observed,started};
  if(!begin_virtual_source(tree,src,algorithm,observed,err,stop))return false;
  if(dst>=index_->dense_.size()||!index_->dense_[size_t(dst)]||dst==tree.root()||
      dst==src||(scratch_.cohort.suppressed&&(dst==scratch_.cohort.bridge||dst==scratch_.cohort.parent)))
    return fail(err,errc::invalid_graph,dst,"selected virtual graft is not a proper destination");
  // Prove the actual CURRENT relation. A destination inside the source stays
  // invalid; only the opposite ancestor relation has explicit opt-in authority.
  bool ancestor{};
  for(unsigned side=0;side<2;++side){
    auto id=side?src:dst;const auto forbidden=side?dst:src;uint64_t visits{};
    while(id!=spr_no_id){
      if(++visits>index_->order_.size()||id>=index_->dense_.size()||!index_->dense_[size_t(id)])
        return fail(err,errc::invalid_graph,id,"selected virtual graft ancestor relation is invalid");
      if(id==forbidden){
        if(!side||!include_ancestors||dst==tree.tree_root())
          return fail(err,errc::invalid_graph,dst,"selected virtual graft endpoints are outside its declared domain");
        ancestor=true;
      }
      if(!add(observed.topology_edge_visits,1,err))return false;
      id=index_->parents_[size_t(index_->dense_[size_t(id)]-1)];
    }
  }
  bool completed{};
  return evaluate_virtual_destination(tree,dst,nullptr,observed,total,ua,completed,err,stop,ancestor);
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
    ~accounting(){const auto bytes=scratch.payload_bytes();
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
  if(index_->leaf_allele_counts_ready_){
    uint64_t extent{};
    if(!cohort.numeric_priority_ready||!checked_mul(index_->sites_.size(),4,extent)||
        extent!=index_->leaf_allele_counts_.size()||extent!=index_->allele_hulls_.size()||
        index_->leaf_cores_.size()!=index_->dense_.size())
      return fail(err,errc::invalid_graph,src,"private-clade source bound has no complete current metadata");
    const auto core=index_->leaf_cores_[size_t(src)];
    const bool has_core=core.first<core.last&&core.last<=index_->physical_leaves_;
    const bool leaf=tree.node_at(src).kind==node_kind::leaf;
    const auto row=index_->dense_[size_t(src)]-1;auto lower=cohort.numeric_total;
    if(leaf||has_core)for(const auto site:cohort.numeric_savings){
      if(stopped())return false;
      if(site>=index_->sites_.size())return fail(err,errc::invalid_graph,site,"private-leaf priority coordinate is absent");
      if(!add(observed.sparse_support_lookups,1,err))return false;
      const auto source_mask=index_->sparse_.value(size_t(row),site).mask;
      if(!source_mask||source_mask>15)continue;
      unsigned allele{};while(allele<4&&source_mask!=uint8_t(1U<<allele))++allele;
      bool confined{};
      if(leaf&&allele<4){
        const auto count=index_->leaf_allele_counts_[size_t(site)*4+allele];
        if(!count)return fail(err,errc::invalid_graph,site,"private-leaf counts omit the actual source allele");
        confined=count==1; // Keep the previous exact leaf/reference shortcut.
      }
      if(!confined&&!leaf&&has_core){
        confined=true;
        for(unsigned state=0;state<4;++state)if(source_mask&(1U<<state)){
          const auto at=size_t(site)*4+state;const auto hull=index_->allele_hulls_[at];
          if(!index_->leaf_allele_counts_[at]||hull.first>=hull.last||
              hull.first<core.first||hull.last>core.last){confined=false;break;}
        }
      }
      if(!confined)continue;
      if(!add(observed.sparse_support_lookups,1,err))return false;
      const auto fixed_ua=index_->sparse_.value(0,site).mask;
      if(!fixed_ua||fixed_ua>15)return fail(err,errc::invalid_graph,site,"private-leaf source bound has no actual UA mask");
      if(fixed_ua&source_mask)continue;
      // Every source-optimum state occurs only inside this guaranteed leaf
      // subset of src (or the exact single leaf), and is absent from fixed UA.
      // Every reattachment must restore one change at this distinct site.
      if(!add(lower,1,err))return false;
      if(lower>=limits.strict_upper){
        if(stopped())return false;
        out.source_pruned=out.completed=true;return true;
      }
    }
  }
  const auto cannot_win=[&](uint64_t total,uint64_t dst) noexcept {
    return total>=limits.strict_upper||(out.found&&(total>out.total||(total==out.total&&dst>=out.dst)));
  };
  const auto score_destination=[&](uint64_t dst,uint64_t lca,bool ancestor=false) noexcept {
    if(stopped())return false;
    if(out.pairs_considered==limits.max_pairs){out.limit_reached=true;return true;}
    if(!add(out.pairs_considered,1,err))return false;
    if(cohort.suppressed&&dst==cohort.bridge)return add(out.pairs_invalid,1,err);
    if(out.found&&!out.total&&dst>=out.dst)return add(out.pairs_pruned,1,err);
    auto cutoff=limits.strict_upper-1;
    if(out.found){const auto tied=out.total-uint64_t(dst>=out.dst);if(tied<cutoff)cutoff=tied;}
    uint64_t total{},ua{};bool completed{};
    if(!evaluate_virtual_destination(tree,dst,&cutoff,observed,total,ua,completed,err,stop,ancestor)){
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
    // MAT's named ancestor L placement splits the branch toward src, whose
    // canonical Larch child endpoint is B=lca here, not L=parent(B). The
    // current B is ascent edges above src; the real-root incoming edge is
    // outside this mapped-MAT domain, and a suppressed parent is absent.
    if(limits.include_ancestors&&lca!=tree.tree_root()&&!(cohort.suppressed&&lca==parent)){
      if(!score_destination(lca,lca,true))return false;
      if(out.limit_reached)return true;
    }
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
