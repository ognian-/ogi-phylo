#include "working_fitch_internal.hpp"
#include <ogi/hash.hpp>
#include <time.h>

namespace ogi_phylo::working_fitch_detail {
namespace {
bool add(uint64_t& total,uint64_t amount,error& err) noexcept {
  return checked_add(total,amount,total)||fail(err,errc::overflow,amount,"direct graft accounting overflows");
}
bool upper_excludes(const source_search_limits& limits,uint64_t lower) noexcept {
  return limits.allow_equal?lower>limits.strict_upper:lower>=limits.strict_upper;
}
uint64_t now() noexcept {
  timespec value{};return !::clock_gettime(CLOCK_MONOTONIC,&value)?
    uint64_t(value.tv_sec)*1000000000ULL+uint64_t(value.tv_nsec):0;
}
}

bool scan_index::rebind_promoted_lane(const working_tree& tree,query_lane& lane,error& err) const noexcept {
  lane.scratch_.cohort.region_failed=true;
  lane.scratch_.cohort.response_failed=true;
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

bool scan_index::query_lane::region_outside(uint64_t destination,uint64_t site,
    uint8_t destination_mask,working_fitch_index_metrics& observed,
    uint8_t& out_mask,error& err,ogi::stop_token stop,bool wide_coordinate,uint64_t region_id,bool* point_ready) const noexcept {
  if(point_ready)*point_ready=false;
  auto& data=scratch_.cohort;auto& allowance=scratch_.numeric_budget;
  struct completion {
    source_cohort& data;bool okay{};
    ~completion(){if(!okay)data.region_failed=true;}
  } guarded{data};
  if(!index_||!tree_||!memory_||index_->tree_!=tree_||!index_->ready_||epoch_!=index_->epoch_||data.index!=index_||
      data.tree!=tree_||data.epoch!=epoch_||!data.ready||!data.numeric_ready||
      !data.direct_cut||!data.numeric_priority_ready||!data.numeric_generation||!allowance.bound||data.region_failed||
      data.src>=index_->dense_.size()||!index_->dense_[size_t(data.src)]||site>=index_->sites_.size()||
      site>=data.numeric_site_map.size()||!destination_mask||destination_mask>15)
    return fail(err,errc::invalid_graph,site,"region outside needs its current saving-coordinate forest");
  const auto root=tree_->root();
  if(index_->order_.empty()||index_->order_[0]!=root||root>=index_->dense_.size()||
      index_->dense_[size_t(root)]!=1||index_->parents_.empty()||index_->parents_[0]!=spr_no_id)
    return fail(err,errc::invalid_graph,root,"region outside row0 is not its prepared actual UA");
  const auto& saving=data.numeric_site_map[size_t(site)];
  if(!point_ready&&!wide_coordinate&&(saving.generation!=data.numeric_generation||saving.removed_cost<=saving.added_cost))
    return fail(err,errc::invalid_graph,site,"region outside coordinate is not a current cut saving");
  const auto take=[&](uint64_t count=1) noexcept {
    if(stop.stop_requested()){observed.query_cancelled=true;
      return fail(err,errc::unsupported,allowance.spent,"region outside cancelled");}
    if(allowance.spent>allowance.work||count>allowance.work-allowance.spent)
      return fail(err,errc::resource_limit,allowance.spent,"region outside cumulative numerical work exhausted");
    allowance.spent+=count;return add(observed.numeric_source_work,count,err);
  };
  if(point_ready){
    // Point coordinates come from the actual endpoint output streams, not a
    // saving/source/retained-region certificate. Check that separate authority.
    if(!index_->wide_regions_||wide_coordinate||region_id>=tree_->node_slots()||
        region_id>=index_->dense_.size()||!index_->dense_[size_t(region_id)]||
        index_->dense_[size_t(region_id)]-1!=destination||!tree_->node_at(region_id).active||
        region_id==data.src||region_id==tree_->root()||region_id==tree_->tree_root()||
        index_->numeric_row_at(data,destination))
      return fail(err,errc::invalid_graph,site,"point outside needs its actual current lateral endpoint");
    if(!take())return false;
    if(data.numeric_cells.size()>allowance.records||data.numeric_payload_bytes()>allowance.bytes)
      return fail(err,errc::resource_limit,site,"point outside current numerical payload exceeds its allowance");
    // Optional reuse NEVER allocates. Capacity/record-envelope inapplicability
    // retains the exact propagation path, without manufacturing readiness.
    if(data.region_support.empty()){guarded.okay=true;return true;}
    if(data.region_support.size()!=1024)
      return fail(err,errc::invalid_graph,site,"point outside cache extent differs");
    uint64_t records{};
    if(!checked_add(data.numeric_cells.size(),data.region_support.size(),records)||
        !checked_add(records,data.region_path.capacity(),records)||records>allowance.records){guarded.okay=true;return true;}
    sparse_cell actual{};
    if(!index_->numeric_value(data,destination,site,actual,err)||
        !add(observed.numeric_source_lookups,1,err))return false;
    if(actual.mask!=destination_mask)
      return fail(err,errc::invalid_graph,site,"point outside mask differs from its exact forest");
  }else if(wide_coordinate){
    if(!index_->wide_regions_||!data.wide_source_ready||data.wide_source_generation!=data.numeric_generation)
      return fail(err,errc::invalid_graph,site,"wide outside coordinate has no current source-site authority");
    size_t lo{},hi=data.wide_source_sites.size();
    while(lo<hi){
      if(!take())return false;
      const auto mid=lo+(hi-lo)/2;
      if(data.wide_source_sites[mid]<site)lo=mid+1;else hi=mid;
    }
    bool admitted=lo<data.wide_source_sites.size()&&data.wide_source_sites[lo]==site;
    if(!admitted){
      if(region_id>=tree_->node_slots()||region_id>=index_->dense_.size()||!index_->dense_[size_t(region_id)]||
          index_->dense_[size_t(region_id)]-1!=destination||!tree_->node_at(region_id).active||
          region_id>=index_->leaf_cores_.size()||region_id>=index_->subtree_shapes_.size()||
          region_id>=index_->region_site_offsets_.size()||region_id+1>=index_->region_site_offsets_.size()||
          index_->numeric_row_at(data,destination))
        return fail(err,errc::invalid_graph,site,"wide outside coordinate has no retained region identity");
      const auto core=index_->leaf_cores_[size_t(region_id)];const auto shape=index_->subtree_shapes_[size_t(region_id)];
      if(core.first>=core.last||core.last>index_->physical_leaves_||shape.nodes<core.last-core.first||shape.height>=shape.nodes)
        return fail(err,errc::invalid_graph,site,"wide outside region has no retained Core/shape authority");
      const auto first=index_->region_site_offsets_[size_t(region_id)],last=index_->region_site_offsets_[size_t(region_id)+1];
      if(first>last||last>index_->region_mask_sites_.size()||last-first>index_->sites_.size())
        return fail(err,errc::invalid_graph,site,"wide outside region site slice is invalid");
      auto begin=first,end=last;
      while(begin<end){
        if(!take())return false;
        const auto mid=begin+(end-begin)/2;
        if(index_->region_mask_sites_[size_t(mid)]<site)begin=mid+1;else end=mid;
      }
      admitted=begin<last&&index_->region_mask_sites_[size_t(begin)]==site;
    }
    if(!admitted||(saving.generation==data.numeric_generation&&saving.removed_cost>saving.added_cost))
      return fail(err,errc::invalid_graph,site,"wide outside coordinate is not an additional source/region site");
  }
  const auto peak=[&](uint64_t numeric) noexcept {
    if(numeric>observed.numeric_source_workspace_bytes)observed.numeric_source_workspace_bytes=numeric;
    const auto held=data.payload_bytes(),part=data.numeric_payload_bytes(),all=scratch_.payload_bytes();
    const auto structural=held==__UINT64_MAX__||held<part?__UINT64_MAX__:held-part;
    const auto other=all==__UINT64_MAX__||all<held?__UINT64_MAX__:all-held;
    const auto source=structural>__UINT64_MAX__-numeric?__UINT64_MAX__:structural+numeric;
    const auto query=other>__UINT64_MAX__-source?__UINT64_MAX__:other+source;
    if(source>observed.source_workspace_bytes)observed.source_workspace_bytes=source;
    if(query>observed.query_workspace_bytes)observed.query_workspace_bytes=query;
  };
  const auto reserve=[&](auto& values,size_t count) noexcept {
    if(count<=values.capacity())return true;
    uint64_t extra{},overlap{};const auto live=data.numeric_payload_bytes();
    if(!checked_mul(count,sizeof(values[0]),extra)||!checked_add(live,extra,overlap))
      return fail(err,errc::overflow,count,"region outside storage extent overflows");
    if(overlap>allowance.bytes)return fail(err,errc::resource_limit,overlap,"region outside payload/growth overlap exceeds limit");
    if(!take()||!values.reserve(count,err))return false;
    peak(overlap);return true;
  };
  if(!take())return false;
  if(!point_ready&&data.numeric_payload_bytes()>allowance.bytes)
    return fail(err,errc::resource_limit,site,"region outside retained payload exceeds limit");
  constexpr size_t cache_slots=1024;
  if(data.region_support.empty()){
    if(!reserve(data.region_support,cache_slots)||!take(cache_slots)||!data.region_support.resize(cache_slots,err)||
        !add(observed.numeric_source_map_initializations,cache_slots,err))return false;
    memory_->note_copy(cache_slots*sizeof(region_support_slot));
  }
  if(data.region_support.size()!=cache_slots)
    return fail(err,errc::invalid_graph,site,"region outside cache extent differs");
  const auto source_row=index_->dense_[size_t(data.src)]-1;
  const auto parent=[&](uint64_t row,uint64_t& next) noexcept {
    if(row>=index_->parents_.size()||row==data.numeric_absent||row==source_row)
      return fail(err,errc::invalid_graph,row,"region outside row is outside its residual component");
    auto id=index_->parents_[size_t(row)];
    if(data.suppressed&&id==data.parent){
      if(data.numeric_absent>=index_->parents_.size())
        return fail(err,errc::invalid_graph,data.parent,"region outside suppressed parent is absent");
      id=index_->parents_[size_t(data.numeric_absent)];
    }
    if(id==spr_no_id){next=spr_no_id;return true;}
    if(id>=index_->dense_.size()||!index_->dense_[size_t(id)])
      return fail(err,errc::invalid_graph,id,"region outside residual parent is absent");
    next=index_->dense_[size_t(id)]-1;
    if(!add(observed.parent_dependency_visits,1,err))return false;
    return true;
  };
  const auto slot=[&](uint64_t row) noexcept -> region_support_slot& {
    const auto hash=(row*0x9e3779b97f4a7c15ULL)^(site*0xbf58476d1ce4e5b9ULL);
    return data.region_support[size_t(hash&(cache_slots-1))];
  };
  const auto matches=[&](const region_support_slot& value,uint64_t row) noexcept {
    return value.generation==data.numeric_generation&&value.epoch==epoch_&&value.row==row&&value.site==site;
  };
  // Removing this child from the parent-side support leaves exactly the
  // residual component's optimum message at that parent. No scalar/UA output
  // is inferred from this mask; only the unit attachment TOTAL is used.
  const auto outside=[&](const region_support_slot& support,uint8_t child,uint8_t& result) noexcept {
    if(!take(4))return false;
    uint64_t maximum{};uint8_t mask{};
    for(unsigned state=0;state<4;++state){
      const auto remove=uint64_t((child&(1U<<state))!=0);
      if(support.counts[state]<remove)return fail(err,errc::invalid_graph,site,"region outside child support underflows");
      const auto count=support.counts[state]-remove;
      if(count>maximum){maximum=count;mask=uint8_t(1U<<state);}
      else if(count==maximum)mask=uint8_t(mask|(1U<<state));
    }
    if(!maximum||!mask)return fail(err,errc::invalid_graph,site,"region outside outside component is empty");
    result=mask;return true;
  };
  uint64_t target{};if(!parent(destination,target))return false;
  if(target==spr_no_id)return fail(err,errc::invalid_graph,destination,"region outside has no residual incoming edge");
  auto& path=data.region_path;path.clear();auto current=target;uint64_t visits{};
  region_support_slot anchor{};
  while(current){
    if(!take())return false;
    if(++visits>index_->order_.size())return fail(err,errc::invalid_graph,current,"region outside ancestor cycle");
    const auto cached=slot(current);
    if(matches(cached,current)){anchor=cached;break;}
    if(path.size()==path.capacity()){
      if(point_ready){guarded.okay=true;return true;} // No optional path growth.
      const auto bound=index_->order_.size(),old=path.capacity();
      if(path.size()>=bound)return fail(err,errc::invalid_graph,current,"region outside ancestor extent exceeds tree");
      const auto capacity=old?(old>bound-old?bound:old*2):(bound<16?bound:size_t{16});
      if(!reserve(path,capacity))return false;
    }
    if(!path.push(current,err))return false;
    memory_->note_copy(sizeof(uint64_t));
    if(!parent(current,current))return false;
    if(current==spr_no_id)return fail(err,errc::invalid_graph,target,"region outside path missed its UA");
  }
  uint8_t fixed{};
  if(!current){
    if(!take()||!add(observed.numeric_source_lookups,1,err))return false;
    fixed=index_->sparse_.value(0,site).mask;
    if(!fixed||fixed>15||(fixed&(fixed-1)))return fail(err,errc::invalid_graph,site,"region outside UA is not its actual fixed singleton");
  }
  while(!path.empty()){
    const auto row=path[path.size()-1];
    if(!take()||!path.resize(path.size()-1,err))return false;
    sparse_cell value{};if(!index_->numeric_value(data,row,site,value,err)||
        !add(observed.numeric_source_lookups,1,err))return false;
    const auto* owner=index_->sparse_.row_at(size_t(row));const auto* patch=index_->numeric_row_at(data,row);
    const auto degree=patch?patch->degree:(owner?owner->degree:0);
    if(!owner||owner->leaf||!degree||!value.mask||value.mask>15)
      return fail(err,errc::invalid_graph,row,"region outside parent has no residual child support");
    uint8_t incoming=fixed;
    if(current&&!outside(anchor,value.mask,incoming))return false;
    region_support_slot next{};next.generation=data.numeric_generation;next.epoch=epoch_;next.row=row;next.site=site;next.outside=incoming;
    for(unsigned state=0;state<4;++state){
      if(value.counts[state]>degree||!checked_add(value.counts[state],uint64_t((incoming&(1U<<state))!=0),next.counts[state]))
        return fail(err,errc::invalid_graph,row,"region outside parent support exceeds degree");
    }
    if(!take(4)||!add(observed.numeric_source_node_site_cells,1,err)||
        !add(observed.numeric_source_edge_site_cells,2,err))return false;
    slot(row)=next;memory_->note_copy(sizeof(region_support_slot));anchor=next;current=row;
  }
  uint8_t message=fixed;
  if(target&&!outside(anchor,destination_mask,message))return false;
  if(!take())return false;
  if(target&&(!add(observed.numeric_source_node_site_cells,1,err)||
      !add(observed.numeric_source_edge_site_cells,1,err)))return false;
  out_mask=message;guarded.okay=true;if(point_ready)*point_ready=true;return true;
}

bool scan_index::query_lane::whole_radius2_bound(const working_tree& tree,source_search_limits limits,
    working_fitch_index_metrics& observed,bool& pruned,error& err,ogi::stop_token stop) const noexcept {
  pruned=false;
  if(limits.radius!=2||limits.max_pairs<8)return true;
  auto& data=scratch_.cohort;auto& allowance=scratch_.numeric_budget;
  if(!index_||!memory_||tree_!=&tree||index_->tree_!=&tree||epoch_!=index_->epoch_||!index_->ready_||tree.trial_pending()||
      data.index!=index_||data.tree!=&tree||data.epoch!=epoch_||!data.ready||!data.numeric_ready||
      !data.direct_cut||!data.numeric_priority_ready||!allowance.bound)
    return fail(err,errc::invalid_graph,data.src,"whole radius2 bound needs its current removal forest");
  if(index_->order_.size()<64||data.numeric_savings.empty()||
      (limits.allow_equal&&limits.strict_upper>=index_->score_))return true;
  auto& siblings=data.radius2_siblings;siblings.clear();
  struct retired_list {buffer<uint64_t>& values;~retired_list(){values.clear();}} retire{siblings};
  const auto take=[&](uint64_t count=1) noexcept {
    if(stop.stop_requested()){observed.query_cancelled=true;
      return fail(err,errc::unsupported,allowance.spent,"whole radius2 bound cancelled");}
    if(allowance.spent>allowance.work||count>allowance.work-allowance.spent)
      return fail(err,errc::resource_limit,allowance.spent,"whole radius2 cumulative numerical work exhausted");
    allowance.spent+=count;return add(observed.numeric_source_work,count,err);
  };
  const auto append=[&](uint64_t id) noexcept {
    const auto bound=index_->order_.size();
    if(siblings.size()>=bound)return fail(err,errc::invalid_graph,id,"whole radius2 sibling extent exceeds its tree");
    if(siblings.size()==siblings.capacity()){
      const auto old=siblings.capacity(),capacity=old?(old>bound-old?bound:old*2):(bound<16?bound:size_t{16});
      uint64_t extra{},overlap{};
      if(!checked_mul(capacity,sizeof(uint64_t),extra)||!checked_add(data.numeric_payload_bytes(),extra,overlap))
        return fail(err,errc::overflow,id,"whole radius2 sibling storage overflows");
      if(overlap>allowance.bytes)return fail(err,errc::resource_limit,overlap,"whole radius2 sibling growth exceeds numerical bytes");
      if(!take()||!siblings.reserve(capacity,err))return false;
      if(overlap>observed.numeric_source_workspace_bytes)observed.numeric_source_workspace_bytes=overlap;
      const auto held=data.payload_bytes(),numeric=data.numeric_payload_bytes(),all=scratch_.payload_bytes();
      const auto structural=held==__UINT64_MAX__||held<numeric?__UINT64_MAX__:held-numeric;
      const auto other=all==__UINT64_MAX__||all<held?__UINT64_MAX__:all-held;
      const auto source=structural>__UINT64_MAX__-overlap?__UINT64_MAX__:structural+overlap;
      const auto query=other>__UINT64_MAX__-source?__UINT64_MAX__:other+source;
      if(source>observed.source_workspace_bytes)observed.source_workspace_bytes=source;
      if(query>observed.query_workspace_bytes)observed.query_workspace_bytes=query;
    }
    if(!take()||!siblings.push(id,err))return false;
    memory_->note_copy(sizeof(uint64_t));return true;
  };
  const auto row_for=[&](uint64_t id,uint64_t& row) noexcept {
    if(id>=index_->dense_.size()||!index_->dense_[size_t(id)]||!tree.node_at(id).active||id==tree.root())
      return fail(err,errc::invalid_graph,id,"whole radius2 component is absent or UA");
    row=index_->dense_[size_t(id)]-1;
    return row!=data.numeric_absent||fail(err,errc::invalid_graph,id,"whole radius2 used its suppressed parent");
  };
  if(data.parent>=tree.node_slots()||!tree.node_at(data.parent).active||tree.node_at(data.parent).child_count<2)
    return fail(err,errc::invalid_graph,data.parent,"whole radius2 source parent is absent");
  const auto degree=tree.node_at(data.parent).child_count;
  if(data.suppressed!=(degree==2))return fail(err,errc::invalid_graph,data.parent,"whole radius2 suppression differs");
  uint64_t seen{},child_degrees{};bool source_seen{};
  for(auto edge=tree.node_at(data.parent).first_child;edge!=spr_no_id;edge=tree.edge_at(edge).next){
    if(!take())return false;
    if(edge>=tree.edge_slots()||seen>=degree||seen>=index_->order_.size())
      return fail(err,errc::invalid_graph,data.parent,"whole radius2 source child list exceeds its degree");
    ++seen;const auto& child=tree.edge_at(edge);
    if(!add(observed.topology_edge_visits,1,err))return false;
    if(!child.active||child.parent!=data.parent||child.child>=tree.node_slots()||
        !tree.node_at(child.child).active||tree.node_at(child.child).parent_edge!=edge)
      return fail(err,errc::invalid_graph,edge,"whole radius2 source child association differs");
    if(!add(child_degrees,tree.node_at(child.child).child_count,err))return false;
    if(child.child==data.src){
      if(source_seen||edge!=data.cut_edge)return fail(err,errc::invalid_graph,edge,"whole radius2 source child repeats/differs");
      source_seen=true;
    }else{
      if(data.suppressed&&child.child!=data.bridge)return fail(err,errc::invalid_graph,edge,"whole radius2 bridge differs");
      if(!data.suppressed&&tree.node_at(child.child).kind!=node_kind::leaf&&!append(child.child))return false;
    }
  }
  if(seen!=degree||!source_seen||data.src>=tree.node_slots()||child_degrees<tree.node_at(data.src).child_count)
    return fail(err,errc::invalid_graph,data.parent,"whole radius2 raw source domain differs");
  uint64_t raw=degree-1;
  if(!add(raw,child_degrees-tree.node_at(data.src).child_count,err))return false;
  const auto near=data.suppressed?data.bridge:data.parent;auto boundary=near;
  if(data.parent!=tree.tree_root()){
    if(!take())return false;
    const auto edge=tree.node_at(data.parent).parent_edge;
    if(edge>=tree.edge_slots()||!tree.edge_at(edge).active||tree.edge_at(edge).child!=data.parent)
      return fail(err,errc::invalid_graph,data.parent,"whole radius2 grandparent edge is absent");
    boundary=tree.edge_at(edge).parent;
    if(!add(observed.topology_edge_visits,1,err))return false;
    if(boundary>=tree.node_slots()||!tree.node_at(boundary).active||boundary==tree.root()||!tree.node_at(boundary).child_count)
      return fail(err,errc::invalid_graph,boundary,"whole radius2 grandparent is absent");
    if(!add(raw,tree.node_at(boundary).child_count-1,err))return false;
    if(limits.include_ancestors){
      if(!data.suppressed&&!add(raw,1,err))return false;
      if(boundary!=tree.tree_root()&&!add(raw,1,err))return false;
    }
  }
  if(raw>index_->order_.size())return fail(err,errc::invalid_graph,data.src,"whole radius2 raw domain exceeds its tree");
  if(raw<8||raw>limits.max_pairs)return true; // Never reinterpret a partial pair prefix.
  uint64_t source_row{},boundary_row{};
  if(!row_for(data.src,source_row)||!row_for(boundary,boundary_row))return false;
  auto lower=data.numeric_total;
  for(const auto site:data.numeric_savings){
    if(!take())return false;
    if(site>=data.numeric_site_map.size())return fail(err,errc::invalid_graph,site,"whole radius2 saving is absent");
    const auto& saving=data.numeric_site_map[size_t(site)];
    if(saving.generation!=data.numeric_generation||saving.removed_cost<=saving.added_cost)
      return fail(err,errc::invalid_graph,site,"whole radius2 coordinate is not a current cut saving");
    sparse_cell source{};if(!index_->numeric_value(data,source_row,site,source,err)||
        !add(observed.numeric_source_lookups,1,err))return false;
    if(!source.mask||source.mask>15)return fail(err,errc::invalid_graph,site,"whole radius2 source mask is invalid");
    uint8_t reachable{},boundary_mask{};
    const auto extend=[&](uint64_t id,uint8_t& mask) noexcept {
      uint64_t row{};if(!row_for(id,row)||!take())return false;
      sparse_cell cell{};if(!index_->numeric_value(data,row,site,cell,err)||!add(observed.numeric_source_lookups,1,err))return false;
      if(!cell.mask||cell.mask>15)return fail(err,errc::invalid_graph,site,"whole radius2 inside mask is invalid");
      mask=cell.mask;reachable=uint8_t(reachable|cell.mask);
      if(reachable&source.mask)return true; // An intersecting prefix already disproves this coordinate.
      const auto* owner=index_->sparse_.row_at(size_t(row));const auto* patch=index_->numeric_row_at(data,row);
      if(!owner)return fail(err,errc::invalid_graph,row,"whole radius2 support row is absent");
      const auto current_degree=patch?patch->degree:owner->degree;
      if(cell.cost>current_degree)return fail(err,errc::invalid_graph,row,"whole radius2 scalar exceeds its degree");
      if(!take(4))return false;
      for(unsigned state=0;state<4;++state){
        if(cell.counts[state]>current_degree)return fail(err,errc::invalid_graph,row,"whole radius2 support exceeds its degree");
        if(cell.counts[state])reachable=uint8_t(reachable|(1U<<state));
      }
      return true;
    };
    uint8_t near_mask{};if(!extend(near,near_mask))return false;
    if(reachable&source.mask)continue;
    for(const auto sibling:siblings){
      uint8_t ignored{};if(!extend(sibling,ignored))return false;
      if(reachable&source.mask)break;
    }
    if(reachable&source.mask)continue;
    if(boundary==near)boundary_mask=near_mask;
    else if(!extend(boundary,boundary_mask))return false;
    if(reachable&source.mask)continue;
    uint8_t outside{};if(!region_outside(boundary_row,site,boundary_mask,observed,outside,err,stop))return false;
    if(!outside||outside>15)return fail(err,errc::invalid_graph,site,"whole radius2 outside mask is invalid");
    if(outside&source.mask)continue;
    if(!add(lower,1,err))return false;
    if(upper_excludes(limits,lower)){if(!take(0))return false;pruned=true;return true;}
  }
  return true;
}

bool scan_index::query_lane::evaluate_virtual_destination(const working_tree& tree,uint64_t dst,
    const uint64_t* max_total,working_fitch_index_metrics& observed,uint64_t& out_total,uint64_t& out_ua,
    bool& completed,error& err,ogi::stop_token stop,bool ancestor,source_search_result* responses,bool wide_point) const noexcept {
  completed=false;const auto& cohort=scratch_.cohort;
  struct response_guard {
    source_cohort& data;error& problem;bool active;
    ~response_guard(){if(active&&problem.code!=errc::none)data.response_failed=true;}
  } response_completion{scratch_.cohort,err,max_total!=nullptr};
  if(!index_||tree_!=&tree||index_->tree_!=&tree||epoch_!=index_->epoch_||!index_->ready_||
      tree.trial_pending()||!cohort.ready||!cohort.numeric_ready||!cohort.direct_cut||
      (wide_point&&(!max_total||ancestor||!index_->wide_regions_))||
      cohort.index!=index_||cohort.tree!=&tree||cohort.epoch!=index_->epoch_||
      (max_total&&(!memory_||!cohort.numeric_priority_ready||cohort.response_failed||
        !cohort.numeric_generation||!scratch_.numeric_budget.bound)))
    return fail(err,errc::invalid_graph,dst,"virtual graft has no current exact removal forest");
  const auto stopped=[&]() noexcept {
    if(!stop.stop_requested())return false;
    scratch_.cohort.region_failed=true;
    scratch_.cohort.response_failed=true;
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
  const auto response_take=[&](uint64_t count) noexcept {
    if(stopped())return false;
    auto& allowance=scratch_.numeric_budget;
    if(allowance.spent>allowance.work||count>allowance.work-allowance.spent)
      return fail(err,errc::resource_limit,allowance.spent,"site response cumulative numerical work exhausted");
    allowance.spent+=count;return add(observed.numeric_source_work,count,err);
  };
  const auto response_peak=[&](uint64_t numeric) noexcept {
    if(numeric>observed.numeric_source_workspace_bytes)observed.numeric_source_workspace_bytes=numeric;
    const auto held=cohort.payload_bytes(),part=cohort.numeric_payload_bytes(),all=scratch_.payload_bytes();
    const auto structural=held==__UINT64_MAX__||held<part?__UINT64_MAX__:held-part;
    const auto other=all==__UINT64_MAX__||all<held?__UINT64_MAX__:all-held;
    const auto source=structural>__UINT64_MAX__-numeric?__UINT64_MAX__:structural+numeric;
    const auto query=other>__UINT64_MAX__-source?__UINT64_MAX__:other+source;
    if(source>observed.source_workspace_bytes)observed.source_workspace_bytes=source;
    if(query>observed.query_workspace_bytes)observed.query_workspace_bytes=query;
  };
  const auto response_storage=[&]() noexcept {
    auto& entries=scratch_.cohort.site_responses;auto& allowance=scratch_.numeric_budget;
    constexpr size_t count=1024;
    // Preparation admits retained payload after every allowance narrowing;
    // only this first allocation can change this fixed bank's capacity.
    if(entries.size()==count)return true;
    if(!entries.empty())return fail(err,errc::invalid_graph,entries.size(),"site response cache extent differs");
    const auto live=cohort.numeric_payload_bytes();
    if(live>allowance.bytes)return fail(err,errc::resource_limit,live,"site response retained payload exceeds limit");
    if(entries.empty()){
      if(entries.capacity()<count){
        uint64_t extra{},overlap{};
        if(!checked_mul(count,sizeof(site_response_slot),extra)||!checked_add(live,extra,overlap))
          return fail(err,errc::overflow,count,"site response storage extent overflows");
        if(overlap>allowance.bytes)
          return fail(err,errc::resource_limit,overlap,"site response payload/growth overlap exceeds limit");
        if(!response_take(1)||!entries.reserve(count,err))return false;
        response_peak(overlap);
      }
      if(!response_take(count)||!entries.resize(count,err)||
          !add(observed.numeric_source_map_initializations,count,err))return false;
      memory_->note_copy(count*sizeof(site_response_slot));
    }
    return entries.size()==count||fail(err,errc::invalid_graph,entries.size(),"site response cache extent differs");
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
    site_response_slot* response_entry{};
    if(max_total){
      if(!response_storage()||!response_take(1))return false;
      const auto hash=(destination_parent*0x9e3779b97f4a7c15ULL)^
        (site*0xbf58476d1ce4e5b9ULL)^(uint64_t((source_mask<<4)|destination_mask)*0x94d049bb133111ebULL);
      auto& entry=scratch_.cohort.site_responses[size_t(hash&1023)];
      if(entry.generation==cohort.numeric_generation&&entry.epoch==epoch_&&
          entry.parent_row==destination_parent&&entry.site==site&&
          entry.source_mask==source_mask&&entry.destination_mask==destination_mask){
        if(entry.delta>1||entry.ua_old>1||entry.ua_new>1||
            (!entry.ua_touched&&(entry.ua_old||entry.ua_new)))
          return fail(err,errc::invalid_graph,site,"site response cache scalar is invalid");
        if(responses&&!add(responses->site_response_hits,1,err))return false;
        if(entry.ua_touched){
          if(entry.ua_old>ua)return fail(err,errc::invalid_graph,site,"cached UA local cost exceeds its sum");
          if(!checked_add(ua-entry.ua_old,entry.ua_new,ua))
            return fail(err,errc::overflow,site,"cached UA sum overflows");
        }
        if(!add(total,entry.delta,err))return false;
        if(total>*max_total)return true;
        continue;
      }
      if(responses&&!add(responses->site_response_misses,1,err))return false;
      response_entry=&entry;
    }
    bool response_ua_touched{};uint8_t response_ua_old{},response_ua_new{};
    auto message=intersection?intersection:uint8_t(source_mask|destination_mask);
    uint64_t old_sum{},new_sum=intersection?0:1;
    if(!add(observed.node_site_cells,1,err)||!add(observed.edge_site_cells,2,err)||!add(observed.sparse_row_sites,1,err))return false;
    bool used_outside{};
    if(wide_point&&lateral_search&&index_->wide_regions_){
      uint8_t outside{};bool ready{};
      if(!region_outside(destination,site,destination_mask,observed,outside,err,stop,false,dst,&ready))return false;
      if(ready){
        if(!outside||outside>15)return fail(err,errc::invalid_graph,site,"point outside returned an empty component");
        if(!response_take(1))return false;
        const auto common=uint8_t(destination_mask&outside);
        const auto edge_mask=common?common:uint8_t(destination_mask|outside);
        // SEARCH exposes TOTAL only. Selected nullptr scoring still performs
        // the full prescribed TOTAL/actual-UA reduction and promotion gate.
        new_sum=uint64_t(!(source_mask&edge_mask));used_outside=true;
      }
    }
    auto old_message=destination_mask;auto row=destination_parent;uint64_t depth{};
    while(!used_outside&&message!=old_message&&row!=spr_no_id){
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
        if(max_total){
          if(old.cost>1||current.cost>1)
            return fail(err,errc::invalid_graph,site,"site response UA is not a unit local cost");
          response_ua_touched=true;response_ua_old=uint8_t(old.cost);response_ua_new=uint8_t(current.cost);
        }
      }
      old_message=old.mask;message=current.mask;
      if(!residual_parent(row,row))return false;
    }
    if(new_sum<old_sum||new_sum-old_sum>1)
      return fail(err,errc::invalid_graph,site,"direct graft attachment is not a unit forest increment");
    if(!add(total,new_sum-old_sum,err))return false;
    if(max_total){
      if(!response_entry)return fail(err,errc::invalid_graph,site,"completed site response has no admitted slot");
      if(!response_take(1))return false;
      site_response_slot learned{};learned.generation=cohort.numeric_generation;learned.epoch=epoch_;
      learned.parent_row=destination_parent;learned.site=site;learned.source_mask=source_mask;learned.destination_mask=destination_mask;
      learned.delta=uint8_t(new_sum-old_sum);learned.ua_touched=response_ua_touched;
      learned.ua_old=response_ua_old;learned.ua_new=response_ua_new;
      *response_entry=learned;memory_->note_copy(sizeof(site_response_slot));
    }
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
    query_scratch& scratch;working_fitch_index_metrics& observed;error& problem;uint64_t started;
    ~accounting(){const auto bytes=scratch.payload_bytes();
      if(problem.code!=errc::none){scratch.cohort.region_failed=true;scratch.cohort.response_failed=true;scratch.cohort.wide_source_ready=false;}
      if(bytes>observed.query_workspace_bytes)observed.query_workspace_bytes=bytes;
      const auto ended=now();if(ended>=started){const auto elapsed=ended-started;
        observed.query_ns=elapsed>__UINT64_MAX__-observed.query_ns?__UINT64_MAX__:observed.query_ns+elapsed;}}
  } account{scratch_,observed,err,started};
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
  // per coordinate. Equality excludes strict search, but not a neutral pulse.
  if(upper_excludes(limits,cohort.numeric_total)){out.source_pruned=out.completed=true;return true;}
  const bool informative_source_bounds=!limits.allow_equal||limits.strict_upper<index_->score_;
  if(informative_source_bounds&&index_->leaf_allele_counts_ready_){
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
      if(upper_excludes(limits,lower)){
        if(stopped())return false;
        out.source_pruned=out.completed=true;return true;
      }
    }
  }
  struct region_account {
    const source_cohort& data;memory_budget& memory;working_fitch_index_metrics& observed;
    uint64_t copies,allocations;
    ~region_account(){const auto bytes=data.numeric_payload_bytes();
      if(bytes>observed.numeric_source_payload_bytes)observed.numeric_source_payload_bytes=bytes;
      const auto moved=memory.tracked_copy_bytes()-copies,allocated=memory.allocation_count()-allocations;
      observed.numeric_source_copy_bytes=moved>__UINT64_MAX__-observed.numeric_source_copy_bytes?
        __UINT64_MAX__:observed.numeric_source_copy_bytes+moved;
      observed.scratch_allocations=allocated>__UINT64_MAX__-observed.scratch_allocations?
        __UINT64_MAX__:observed.scratch_allocations+allocated;}
  } region_observation{cohort,*memory_,observed,memory_->tracked_copy_bytes(),memory_->allocation_count()};
  bool whole_pruned{};
  if(!whole_radius2_bound(tree,limits,observed,whole_pruned,err,stop)){out.cancelled=observed.query_cancelled;return false;}
  if(whole_pruned){out.source_pruned=out.completed=true;return true;}
  const auto salt=limits.allow_equal?ogi::hash<uint64_t>{}(limits.selection_seed^ogi::hash<uint64_t>{}(src)):uint64_t{};
  uint64_t incumbent_rank{};
  const auto rank=[&](uint64_t dst) noexcept {return ogi::hash<uint64_t>{}(salt^dst);};
  const auto tie_better=[&](uint64_t dst) noexcept {
    if(!limits.allow_equal||out.total!=limits.strict_upper)return dst<out.dst;
    const auto candidate_rank=rank(dst);
    return candidate_rank<incumbent_rank||(candidate_rank==incumbent_rank&&dst<out.dst);
  };
  const auto cannot_win=[&](uint64_t total,uint64_t dst) noexcept {
    return upper_excludes(limits,total)||(out.found&&
      (total>out.total||(total==out.total&&!tie_better(dst))));
  };
  const auto score_destination=[&](uint64_t dst,uint64_t lca,bool ancestor=false) noexcept {
    if(stopped())return false;
    if(out.pairs_considered==limits.max_pairs){out.limit_reached=true;return true;}
    if(!add(out.pairs_considered,1,err))return false;
    if(cohort.suppressed&&dst==cohort.bridge)return add(out.pairs_invalid,1,err);
    const bool wins_tie=out.found&&tie_better(dst);
    if(out.found&&!out.total&&!wins_tie)return add(out.pairs_pruned,1,err);
    auto cutoff=limits.allow_equal?limits.strict_upper:limits.strict_upper-1;
    if(out.found){const auto tied=out.total-uint64_t(!wins_tie);if(tied<cutoff)cutoff=tied;}
    uint64_t total{},ua{};bool completed{};
    if(!evaluate_virtual_destination(tree,dst,&cutoff,observed,total,ua,completed,err,stop,ancestor,&out,
          index_->wide_regions_&&limits.radius>2&&!ancestor)){
      out.cancelled=observed.query_cancelled;return false;
    }
    if(!completed)return add(out.pairs_pruned,1,err);
    if(!add(out.pairs_exact,1,err))return false;
    if(!cannot_win(total,dst)){
      out.found=true;out.dst=dst;out.lca=lca;out.total=total;
      if(limits.allow_equal&&total==limits.strict_upper)incumbent_rank=rank(dst);
    }
    return true;
  };
  const auto skip_region=[&](uint64_t region,uint64_t remaining,bool& skipped) noexcept {
    skipped=false;
    if(limits.radius!=2||remaining!=1||tree.node_at(region).child_count<15)return true;
    uint64_t raw_count{};
    if(!checked_add(tree.node_at(region).child_count,1,raw_count))
      return fail(err,errc::overflow,region,"direct destination region extent overflows");
    if(out.pairs_considered>limits.max_pairs)
      return fail(err,errc::invalid_graph,region,"direct destination pair prefix exceeds its allowance");
    if(raw_count>limits.max_pairs-out.pairs_considered)return true; // Exact legacy prefix instead.
    auto cutoff=limits.allow_equal?limits.strict_upper:limits.strict_upper-1;
    if(out.found&&out.total<cutoff)cutoff=out.total; // Keep EVERY potentially winning tie, including seeded ties.
    // Every K-only bound is at most the prepared objective. It cannot reject
    // this inclusive cutoff; do not build dead regional outside responses.
    if(limits.allow_equal&&cutoff>=index_->score_)return true;
    if(!cohort.numeric_priority_ready||cohort.region_failed||region>=index_->dense_.size()||
        !index_->dense_[size_t(region)]||region==tree.root()||region==src)
      return fail(err,errc::invalid_graph,region,"direct region needs its current lateral removal forest");
    const auto row=index_->dense_[size_t(region)]-1,source_row=index_->dense_[size_t(src)]-1;
    const auto* owner=index_->sparse_.row_at(size_t(row));
    if(!owner||owner->leaf||owner->degree!=tree.node_at(region).child_count||index_->numeric_row_at(cohort,row))
      return fail(err,errc::invalid_graph,region,"direct destination region is not an unchanged lateral subtree");
    auto& allowance=scratch_.numeric_budget;
    const auto take=[&](uint64_t count) noexcept {
      if(stopped())return false;
      if(!allowance.bound||allowance.spent>allowance.work||count>allowance.work-allowance.spent)
        return fail(err,errc::resource_limit,allowance.spent,"destination region cumulative numerical work exhausted");
      allowance.spent+=count;return add(observed.numeric_source_work,count,err);
    };
    auto lower=cohort.numeric_total;
    for(const auto site:cohort.numeric_savings){
      if(!take(2))return false;
      if(site>=cohort.numeric_site_map.size())return fail(err,errc::invalid_graph,site,"destination region saving is absent");
      const auto& saving=cohort.numeric_site_map[size_t(site)];
      if(saving.generation!=cohort.numeric_generation||saving.removed_cost<=saving.added_cost)
        return fail(err,errc::invalid_graph,site,"destination region coordinate is not a current cut saving");
      sparse_cell source{},inside{};
      if(!index_->numeric_value(cohort,source_row,site,source,err)||!add(observed.numeric_source_lookups,1,err))return false;
      if(!index_->numeric_value(cohort,row,site,inside,err)||!add(observed.numeric_source_lookups,1,err))return false;
      if(!source.mask||source.mask>15||!inside.mask||inside.mask>15)
        return fail(err,errc::invalid_graph,site,"destination region component mask is invalid");
      if(source.mask&inside.mask)continue;
      auto candidate_union=inside.mask;
      if(!take(4))return false;
      for(unsigned state=0;state<4;++state){
        if(inside.counts[state]>owner->degree)
          return fail(err,errc::invalid_graph,site,"destination region child support exceeds its degree");
        if(inside.counts[state])candidate_union=uint8_t(candidate_union|(1U<<state));
      }
      if(source.mask&candidate_union)continue;
      uint8_t outside{};
      // U is only a union bound. Subtract the ACTUAL R mask when obtaining O_R.
      if(!region_outside(row,site,inside.mask,observed,outside,err,stop))return false;
      if(!outside||outside>15)return fail(err,errc::invalid_graph,site,"destination region outside mask is invalid");
      if(source.mask&outside)continue;
      if(!add(lower,1,err))return false;
      if(lower>cutoff)break;
    }
    if(lower<=cutoff)return true;
    if(stopped())return false;
    const auto invalid=uint64_t(cohort.suppressed&&region==cohort.bridge),legal=raw_count-invalid;
    if(!add(out.pairs_considered,raw_count,err)||!add(out.pairs_invalid,invalid,err)||
        !add(out.pairs_pruned,legal,err)||!add(out.pairs_region_skipped,legal,err)||!add(out.regions_pruned,1,err))return false;
    skipped=true;return true;
  };
  const bool wide_regions=index_->wide_regions_&&limits.radius>2&&index_->leaf_allele_counts_ready_&&
    !index_->subtree_shapes_.empty();
  const auto skip_subtree=[&](uint64_t region,uint64_t remaining,bool& skipped) noexcept {
    skipped=false;
    if(region>=tree.node_slots()||!tree.node_at(region).active||region==src||region==tree.root()||region==tree.tree_root())
      return fail(err,errc::invalid_graph,region,"wide destination region is not a current proper lateral node");
    if(!tree.node_at(region).child_count||region>=index_->subtree_shapes_.size()||region>=index_->leaf_cores_.size()||
        region>=index_->region_site_offsets_.size()||region+1>=index_->region_site_offsets_.size())return true;
    const auto core=index_->leaf_cores_[size_t(region)];
    const auto shape=index_->subtree_shapes_[size_t(region)];
    // Empty/invalidated cores and new IDs have no shape authority. A retained
    // core certifies the whole induced topology, not only a leaf-set subset.
    if(core.first>=core.last||core.last>index_->physical_leaves_||shape.nodes<16||
        shape.nodes>index_->order_.size()||shape.nodes<core.last-core.first||shape.height>=shape.nodes||
        shape.height>remaining)return true;
    if(out.pairs_considered>limits.max_pairs)
      return fail(err,errc::invalid_graph,region,"wide destination prefix exceeds its pair allowance");
    if(shape.nodes>limits.max_pairs-out.pairs_considered)return true;
    auto cutoff=limits.allow_equal?limits.strict_upper:limits.strict_upper-1;
    if(out.found&&out.total<cutoff)cutoff=out.total; // Weak bound retains ALL endpoint-ID/seed ties.
    uint64_t extent{},posting_extent{};
    if(!cohort.numeric_priority_ready||!checked_mul(index_->sites_.size(),4,extent)||
        extent!=index_->leaf_allele_counts_.size()||extent!=index_->allele_hulls_.size()||
        !checked_add(extent,1,posting_extent)||posting_extent!=index_->leaf_posting_offsets_.size()||
        index_->leaf_posting_offsets_[0]!=0||index_->leaf_posting_offsets_[size_t(extent)]!=index_->leaf_posting_ranks_.size()||
        region>=index_->dense_.size()||!index_->dense_[size_t(region)])
      return fail(err,errc::invalid_graph,region,"wide region needs its complete current leaf/forest basis");
    const auto row=index_->dense_[size_t(region)]-1,source_row=index_->dense_[size_t(src)]-1;
    if(index_->numeric_row_at(cohort,row))
      return fail(err,errc::invalid_graph,region,"wide lateral region overlaps the source-removal path");
    auto& allowance=scratch_.numeric_budget;
    const auto take=[&](uint64_t count=1) noexcept {
      if(stopped())return false;
      if(!allowance.bound||allowance.spent>allowance.work||count>allowance.work-allowance.spent)
        return fail(err,errc::resource_limit,allowance.spent,"wide region cumulative numerical work exhausted");
      allowance.spent+=count;return add(observed.numeric_source_work,count,err);
    };
    if(cohort.numeric_payload_bytes()>allowance.bytes)
      return fail(err,errc::resource_limit,region,"wide retained numerical payload exceeds its allowance");
    if(cohort.wide_source_ready&&cohort.wide_source_sites.size()>allowance.records)
      return fail(err,errc::resource_limit,cohort.wide_source_sites.size(),"wide retained source coordinates exceed the narrowed record limit");
    if(!cohort.wide_source_ready||cohort.wide_source_generation!=cohort.numeric_generation){
      cohort.wide_source_ready=false;cohort.wide_source_sites.clear();
      const auto* source=index_->sparse_.row_at(size_t(source_row));
      if(!source||index_->numeric_row_at(cohort,source_row))
        return fail(err,errc::invalid_graph,src,"wide source output row is not its unchanged detached component");
      const auto peak=[&](uint64_t numeric) noexcept {
        if(numeric>observed.numeric_source_workspace_bytes)observed.numeric_source_workspace_bytes=numeric;
        const auto held=cohort.payload_bytes(),part=cohort.numeric_payload_bytes(),all=scratch_.payload_bytes();
        const auto structural=held==__UINT64_MAX__||held<part?__UINT64_MAX__:held-part;
        const auto other=all==__UINT64_MAX__||all<held?__UINT64_MAX__:all-held;
        const auto source_bytes=structural>__UINT64_MAX__-numeric?__UINT64_MAX__:structural+numeric;
        const auto query=other>__UINT64_MAX__-source_bytes?__UINT64_MAX__:other+source_bytes;
        if(source_bytes>observed.source_workspace_bytes)observed.source_workspace_bytes=source_bytes;
        if(query>observed.query_workspace_bytes)observed.query_workspace_bytes=query;
      };
      auto& sites=cohort.wide_source_sites;uint64_t previous=spr_no_id;
      const auto bound=allowance.records<index_->sites_.size()?size_t(allowance.records):index_->sites_.size();
      for(const auto& cell:source->cells){
        if(!take())return false;
        if(cell.site>=index_->sites_.size()||cell.site>=cohort.numeric_site_map.size()||
            (previous!=spr_no_id&&cell.site<=previous)||!cell.mask||cell.mask>15)
          return fail(err,errc::invalid_graph,cell.site,"wide source output coordinates or mask differ");
        previous=cell.site;
        if(cell.mask==index_->sparse_.reference(size_t(cell.site)))continue;
        const auto& saving=cohort.numeric_site_map[size_t(cell.site)];
        if(saving.generation==cohort.numeric_generation&&saving.removed_cost>saving.added_cost)continue;
        if(sites.size()>=bound)return fail(err,errc::resource_limit,sites.size(),"wide source coordinate limit exhausted");
        if(sites.size()==sites.capacity()){
          const auto old=sites.capacity(),capacity=old?(old>bound-old?bound:old*2):(bound<16?bound:size_t{16});
          uint64_t extra{},overlap{};
          if(!checked_mul(capacity,sizeof(uint64_t),extra)||!checked_add(cohort.numeric_payload_bytes(),extra,overlap))
            return fail(err,errc::overflow,capacity,"wide source coordinate extent overflows");
          if(overlap>allowance.bytes)
            return fail(err,errc::resource_limit,overlap,"wide source coordinate payload/growth overlap exceeds limit");
          if(!take()||!sites.reserve(capacity,err))return false;
          peak(overlap);
        }
        if(!take()||!sites.push(cell.site,err))return false;
        memory_->note_copy(sizeof(uint64_t));
      }
      if(stopped())return false;
      cohort.wide_source_generation=cohort.numeric_generation;cohort.wide_source_ready=true;
    }
    uint64_t coordinate_count{};
    if(!checked_add(cohort.numeric_savings.size(),cohort.wide_source_sites.size(),coordinate_count)||coordinate_count>index_->sites_.size())
      return fail(err,errc::invalid_graph,region,"wide distinct coordinate union exceeds its site domain");
    auto region_cursor=index_->region_site_offsets_[size_t(region)];
    const auto region_end=index_->region_site_offsets_[size_t(region)+1];
    if(region_cursor>region_end||region_end>index_->region_mask_sites_.size()||region_end-region_cursor>index_->sites_.size())
      return fail(err,errc::invalid_graph,region,"wide retained region site slice is invalid");
    auto lower=cohort.numeric_total;
    for(size_t ordinal=0;ordinal<size_t(coordinate_count)||region_cursor<region_end;){
      const bool region_coordinate=ordinal==size_t(coordinate_count);
      const bool saving_coordinate=!region_coordinate&&ordinal<cohort.numeric_savings.size();
      const auto site=region_coordinate?index_->region_mask_sites_[size_t(region_cursor++)]:
        (saving_coordinate?cohort.numeric_savings[ordinal]:cohort.wide_source_sites[ordinal-cohort.numeric_savings.size()]);
      if(!region_coordinate)++ordinal;
      if(!take())return false;
      if(site>=index_->sites_.size()||site>=cohort.numeric_site_map.size())
        return fail(err,errc::invalid_graph,site,"wide region coordinate is absent");
      const auto& saving=cohort.numeric_site_map[size_t(site)];
      const bool current_saving=saving.generation==cohort.numeric_generation&&saving.removed_cost>saving.added_cost;
      if(region_coordinate){
        if(current_saving)continue;
        size_t lo{},hi=cohort.wide_source_sites.size();
        while(lo<hi){
          if(!take())return false;
          const auto mid=lo+(hi-lo)/2;
          if(cohort.wide_source_sites[mid]<site)lo=mid+1;else hi=mid;
        }
        if(lo<cohort.wide_source_sites.size()&&cohort.wide_source_sites[lo]==site)continue;
      }
      if(current_saving!=saving_coordinate)
        return fail(err,errc::invalid_graph,site,"wide region coordinate membership differs from its current union");
      sparse_cell source{};
      if(!index_->numeric_value(cohort,source_row,site,source,err)||!add(observed.numeric_source_lookups,1,err))return false;
      if(!source.mask||source.mask>15)return fail(err,errc::invalid_graph,site,"wide region source mask is invalid");
      const auto reference=index_->sparse_.reference(size_t(site));
      if(!reference||reference>8||(reference&(reference-1)))
        return fail(err,errc::invalid_graph,site,"wide region posting reference is not concrete");
      const auto count_nonreference=[&](unsigned state,uint64_t& count) noexcept {
        count=0;if(!take())return false;
        const auto at=size_t(site)*4+state;
        if(!index_->leaf_allele_counts_[at])return true;
        const auto hull=index_->allele_hulls_[at];
        if(hull.first>=hull.last||hull.last>index_->physical_leaves_)
          return fail(err,errc::invalid_graph,site,"wide region positive posting hull is invalid");
        if(hull.first>=core.last||hull.last<=core.first)return true;
        const auto first=index_->leaf_posting_offsets_[at],last=index_->leaf_posting_offsets_[at+1];
        if(first>last||last>index_->leaf_posting_ranks_.size()||last-first!=index_->leaf_allele_counts_[at])
          return fail(err,errc::invalid_graph,site,"wide region posting slice differs from its leaf count");
        const auto lower_bound=[&](uint64_t target,uint64_t& result) noexcept {
          auto lo=first,hi=last;
          while(lo<hi){
            if(!take())return false;
            const auto mid=lo+(hi-lo)/2,rank=index_->leaf_posting_ranks_[size_t(mid)];
            if(rank>=index_->physical_leaves_)
              return fail(err,errc::invalid_graph,site,"wide region posting rank is outside its leaf universe");
            if(rank<target)lo=mid+1;else hi=mid;
          }
          result=lo;return true;
        };
        uint64_t lo{},hi{};
        if(!lower_bound(core.first,lo)||!lower_bound(core.last,hi))return false;
        if(hi<lo||hi-lo>core.last-core.first)
          return fail(err,errc::invalid_graph,site,"wide region posting range count is invalid");
        count=hi-lo;return true;
      };
      bool absent=true;
      for(unsigned state=0;state<4;++state)if(source.mask&(1U<<state)){
        if(!take())return false;
        const auto at=size_t(site)*4+state;
        if(!index_->leaf_allele_counts_[at])continue;
        const auto hull=index_->allele_hulls_[at];
        if(hull.first>=hull.last||hull.last>index_->physical_leaves_)
          return fail(err,errc::invalid_graph,site,"wide region positive allele hull is invalid");
        if(hull.first>=core.last||hull.last<=core.first)continue;
        uint64_t count{};
        if(reference==uint8_t(1U<<state)){
          uint64_t nonreference{};
          for(unsigned other=0;other<4;++other)if(other!=state){
            if(!count_nonreference(other,count))return false;
            if(!checked_add(nonreference,count,nonreference))
              return fail(err,errc::overflow,site,"wide region nonreference range sum overflows");
          }
          if(nonreference>core.last-core.first)
            return fail(err,errc::invalid_graph,site,"wide region reference complement underflows");
          count=(core.last-core.first)-nonreference;
        }else if(!count_nonreference(state,count))return false;
        if(count){absent=false;break;}
      }
      if(!absent)continue;
      sparse_cell inside{};
      if(!take()||!index_->numeric_value(cohort,row,site,inside,err)||!add(observed.numeric_source_lookups,1,err))return false;
      if(!inside.mask||inside.mask>15)return fail(err,errc::invalid_graph,site,"wide region actual inside mask is invalid");
      if(inside.mask&source.mask)continue;
      uint8_t outside{};
      if(!region_outside(row,site,inside.mask,observed,outside,err,stop,!saving_coordinate,region))return false;
      if(!outside||outside>15)return fail(err,errc::invalid_graph,site,"wide region outside mask is invalid");
      if(outside&source.mask)continue;
      if(!add(lower,1,err))return false;
      if(lower>cutoff)break;
    }
    if(lower<=cutoff)return true;
    if(stopped())return false;
    const auto invalid=uint64_t(cohort.suppressed&&region==cohort.bridge),legal=shape.nodes-invalid;
    if(!add(out.pairs_considered,shape.nodes,err)||!add(out.pairs_invalid,invalid,err)||
        !add(out.pairs_pruned,legal,err)||!add(out.pairs_region_skipped,legal,err)||!add(out.regions_pruned,1,err))return false;
    skipped=true;return true;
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
        bool region_skipped{};
        if(!skip_region(subtree,remaining,region_skipped)){out.cancelled=observed.query_cancelled;return false;}
        if(!region_skipped)for(;;){
          if(++visits>index_->order_.size())return fail(err,errc::invalid_graph,destination,"direct destination traversal cycle");
          bool subtree_skipped{};
          if(wide_regions){
            if(depth>remaining)return fail(err,errc::invalid_graph,destination,"wide destination depth exceeds its radius");
            if(!skip_subtree(destination,remaining-depth,subtree_skipped)){out.cancelled=observed.query_cancelled;return false;}
          }
          if(!subtree_skipped){
            if(!score_destination(destination,lca))return false;
            if(out.limit_reached)return true;
            if(depth<remaining&&tree.node_at(destination).first_child!=spr_no_id){
              destination=tree.edge_at(tree.node_at(destination).first_child).child;++depth;continue;
            }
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
