#include "working_fitch_internal.hpp"

namespace ogi_phylo::working_fitch_detail {
bool accumulate_sparse_metrics(working_fitch_index_metrics& out,const working_fitch_index_metrics& part,error& err) noexcept {
  out.sparse_prepared|=part.sparse_prepared;out.query_cancelled|=part.query_cancelled;
  out.serial_baseline_objective|=part.serial_baseline_objective;
  out.direct_sparse_build|=part.direct_sparse_build;
  if(part.source_workspace_bytes>out.source_workspace_bytes)out.source_workspace_bytes=part.source_workspace_bytes;
  if(part.source_epoch>out.source_epoch)out.source_epoch=part.source_epoch;
  if(part.numeric_source_peak_records>out.numeric_source_peak_records)out.numeric_source_peak_records=part.numeric_source_peak_records;
  if(part.numeric_source_payload_bytes>out.numeric_source_payload_bytes)out.numeric_source_payload_bytes=part.numeric_source_payload_bytes;
  if(part.numeric_source_workspace_bytes>out.numeric_source_workspace_bytes)out.numeric_source_workspace_bytes=part.numeric_source_workspace_bytes;
  if(!checked_add(out.sparse_trial_objectives,part.sparse_trial_objectives,out.sparse_trial_objectives))
    return fail(err,errc::overflow,0,"sparse Fitch completed objective sum overflows");
  if(part.baseline_mask_bytes>out.baseline_mask_bytes)out.baseline_mask_bytes=part.baseline_mask_bytes;
  if(part.sparse_records>out.sparse_records)out.sparse_records=part.sparse_records;
  if(part.sparse_bytes>out.sparse_bytes)out.sparse_bytes=part.sparse_bytes;
  uint64_t* targets[]{&out.sparse_seed_sites,&out.sparse_row_sites,
    &out.sparse_changed_masks,&out.sparse_unchanged_masks,&out.sparse_support_lookups,&out.sparse_default_lookups,
    &out.sparse_edge_deltas,&out.sparse_queue_pops,&out.ancestor_visits,&out.topology_edge_visits,
    &out.source_cohort_builds,&out.source_cohort_hits,&out.source_cohort_rebinds,&out.source_ancestor_visits,&out.source_edge_visits,
    &out.source_seed_rows,&out.source_seed_entries,&out.source_seed_sites,&out.source_copy_bytes,
    &out.source_prepare_ns,&out.parent_dependency_visits,
    &out.numeric_source_builds,&out.numeric_source_completed,&out.numeric_source_hits,&out.numeric_source_work,&out.numeric_source_node_site_cells,&out.numeric_source_edge_site_cells,&out.numeric_source_lookups,&out.numeric_source_rows,&out.numeric_source_record_writes,&out.numeric_source_map_initializations,&out.numeric_source_copy_bytes,&out.numeric_source_prepare_ns};
  const uint64_t values[]{part.sparse_seed_sites,part.sparse_row_sites,
    part.sparse_changed_masks,part.sparse_unchanged_masks,part.sparse_support_lookups,part.sparse_default_lookups,
    part.sparse_edge_deltas,part.sparse_queue_pops,part.ancestor_visits,part.topology_edge_visits,
    part.source_cohort_builds,part.source_cohort_hits,part.source_cohort_rebinds,part.source_ancestor_visits,part.source_edge_visits,
    part.source_seed_rows,part.source_seed_entries,part.source_seed_sites,part.source_copy_bytes,
    part.source_prepare_ns,part.parent_dependency_visits,
    part.numeric_source_builds,part.numeric_source_completed,part.numeric_source_hits,part.numeric_source_work,part.numeric_source_node_site_cells,part.numeric_source_edge_site_cells,part.numeric_source_lookups,part.numeric_source_rows,part.numeric_source_record_writes,part.numeric_source_map_initializations,part.numeric_source_copy_bytes,part.numeric_source_prepare_ns};
  for(unsigned i=0;i<sizeof(values)/sizeof(*values);++i)
    if(!checked_add(*targets[i],values[i],*targets[i]))return fail(err,errc::overflow,i,"sparse Fitch metric sum overflows");
  return true;
}
namespace {
bool add(uint64_t& value,uint64_t delta,error& err) noexcept {
  return checked_add(value,delta,value)||fail(err,errc::overflow,delta,"sparse Fitch accounting overflows");
}
bool replace_cost(uint64_t& total,uint64_t old_cost,uint64_t new_cost,error& err) noexcept {
  if(old_cost>total)return fail(err,errc::invalid_graph,old_cost,"sparse Fitch local cost exceeds its sum");
  return checked_add(total-old_cost,new_cost,total)||fail(err,errc::overflow,new_cost,"sparse Fitch cost sum overflows");
}
template<class T> bool put(buffer<T>& values,const T& value,memory_budget& memory,error& err) noexcept {
  if(!values.push(value,err))return false;
  memory.note_copy(sizeof(T));return true;
}
struct replacements {
  memory_budget& memory;error& problem;
  ogi::owned_object_array<buffer<sparse_cell>> rows;
  static void* acquire(void* p,size_t bytes) noexcept {
    auto& self=*static_cast<replacements*>(p);return self.memory.allocate(bytes,self.problem,true);
  }
  static void release(void* p,void* bytes) noexcept {static_cast<replacements*>(p)->memory.deallocate(bytes);}
  bool initialize(size_t count) noexcept {
    if(!rows.try_allocate(count,{this,acquire,release}))
      return problem.code!=errc::none?false:fail(problem,errc::overflow,count,"sparse Fitch replacement storage overflows");
    for(size_t i=0;i<count;++i)if(!rows.try_emplace_back(memory))
      return fail(problem,errc::invalid_graph,i,"sparse Fitch replacement prefix differs");
    return true;
  }
};
}
bool scan_index::evaluate_sparse(const working_tree& tree,const spr_result& move,memory_budget& scratch,
    working_fitch_index_metrics& observed,uint64_t& out_score,uint64_t& out_ua,error& err,
    scan_index* promotion,working_fitch_index_promotion_metrics* promoted,query_scratch& s,
    uint64_t expected_score,uint64_t expected_ua,ogi::stop_token cancellation,const source_cohort* cohort,bool use_numeric) const noexcept {
  const auto nodes=order_.size(),limit=nodes+1;
  if(!sparse_.initialized()||sparse_.site_count()!=sites_.size()||sparse_.row_capacity()<limit||
     move.removed_count>4||move.new_count>4)
    return fail(err,errc::invalid_graph,0,"sparse Fitch support owner or edit differs");
  if(use_numeric&&!promotion&&(!cohort||!cohort->numeric_ready))
    return fail(err,errc::invalid_graph,move.src,"numeric query has no ready exact forest");
  observed.sparse_prepared=true;observed.sparse_bytes=sparse_payload_;observed.sparse_records=sparse_records_;
  const auto grow=[&](auto& values) noexcept {
    const auto before=values.size();if(!values.resize(limit,err))return false;
    return values.size()<=before||add(observed.scratch_initialized_entries,values.size()-before,err);
  };
  if(!grow(s.sparse_state)||!grow(s.sparse_heads)||!grow(s.sparse_values)||(promotion&&!grow(s.row_costs)))return false;
  s.sparse_heap.clear();s.sparse_visited.clear();s.sparse_deltas.clear();s.sparse_updates.clear();
  const auto reset_site=[&]() noexcept {
    for(const auto row:s.sparse_visited)s.sparse_state[size_t(row)]=0;
    s.sparse_visited.clear();s.sparse_heap.clear();s.sparse_deltas.clear();
  };
  struct retire_site {
    query_scratch& data;
    ~retire_site(){for(const auto row:data.sparse_visited)data.sparse_state[size_t(row)]=0;
      data.sparse_visited.clear();data.sparse_heap.clear();data.sparse_deltas.clear();}
  } retirement{s};
  const auto stopped=[&]() noexcept {
    if(!cancellation.stop_requested())return false;
    observed.query_cancelled=true;
    fail(err,errc::unsupported,observed.sparse_seed_sites,"sparse Fitch query cancelled at a coordinate boundary");return true;
  };
  const auto key=[&](uint64_t id,uint64_t& row) noexcept {
    if(id==move.new_parent){row=nodes;return true;}
    if(id>=dense_.size()||!dense_[size_t(id)])
      return fail(err,errc::invalid_graph,id,"sparse Fitch edit endpoint is absent from baseline");
    row=dense_[size_t(id)]-1;return true;
  };
  const auto current_id=[&](uint64_t row) noexcept {return row==nodes?move.new_parent:order_[size_t(row)];};
  const bool numeric=use_numeric&&cohort&&cohort->numeric_ready&&!promotion;
  uint64_t seeds[16]{},direct[8]{},removed_parents[4]{},removed_children[4]{},added_parents[4]{},added_children[4]{};
  size_t seed_count{},direct_count{},removed_count{},added_count{};
  const auto base_value=[&](uint64_t row,uint64_t site,sparse_cell& cell) noexcept {
    if(numeric)return numeric_value(*cohort,row,site,cell,err);
    cell=sparse_.value(size_t(row),site);return true;
  };
  const auto seed=[&](uint64_t id) noexcept {
    uint64_t row{};if(!key(id,row))return false;
    if(row==nodes)return true;
    if(cohort&&!numeric)for(size_t i=0;i<cohort->seed_count;++i)if(cohort->seed_rows[i]==row)return true;
    for(size_t i=0;i<seed_count;++i)if(seeds[i]==row)return true;
    if(seed_count==16)return fail(err,errc::invalid_graph,id,"sparse Fitch edit has too many seed rows");
    seeds[seed_count++]=row;return true;
  };
  const auto structural=[&](uint64_t id) noexcept {
    if(!tree.node_at(id).active)return true;
    uint64_t row{};if(!key(id,row)||row>=s.pending.size()||!s.pending[size_t(row)])return false;
    for(size_t i=0;i<direct_count;++i)if(direct[i]==row)return true;
    if(direct_count==8)return fail(err,errc::invalid_graph,id,"sparse Fitch edit has too many changed parents");
    direct[direct_count++]=row;return true;
  };
  for(uint32_t i=0;i<move.removed_count;++i){
    const auto edge=move.removed_edges[i];
    if(edge>=tree.edge_slots()||tree.edge_at(edge).active)return fail(err,errc::invalid_graph,edge,"sparse Fitch removed edge is not inactive");
    for(uint32_t j=0;j<i;++j)if(move.removed_edges[j]==edge)return fail(err,errc::invalid_graph,edge,"sparse Fitch removed edge repeats");
    const auto& value=tree.edge_at(edge);
    if(!numeric){
      if(!seed(value.parent)||!seed(value.child)||!structural(value.parent)||
         !key(value.parent,removed_parents[removed_count])||!key(value.child,removed_children[removed_count]))return false;
      ++removed_count;
    }
  }
  for(uint32_t i=0;i<move.new_count;++i){
    const auto edge=move.new_edges[i];
    if(edge>=tree.edge_slots()||!tree.edge_at(edge).active)return fail(err,errc::invalid_graph,edge,"sparse Fitch new edge is not active");
    for(uint32_t j=0;j<i;++j)if(move.new_edges[j]==edge)return fail(err,errc::invalid_graph,edge,"sparse Fitch new edge repeats");
    const auto& value=tree.edge_at(edge);
    if(!numeric){
      if(!seed(value.parent)||!seed(value.child)||!structural(value.parent)||
         !key(value.parent,added_parents[added_count])||!key(value.child,added_children[added_count]))return false;
      ++added_count;
    }
  }
  uint64_t removed=spr_no_id;
  if(!numeric&&move.suppressed&&!key(move.old_parent,removed))return false;
  if(numeric){
    uint64_t dst{},source{};if(!key(move.dst,dst)||!key(move.src,source)||dst>=nodes||source>=nodes)return false;
    auto parent_id=parents_[size_t(dst)];
    if(cohort->suppressed&&parent_id==cohort->parent){
      const auto old=dense_[size_t(cohort->parent)]-1;parent_id=parents_[size_t(old)];
    }
    uint64_t parent{};
    if(parent_id==spr_no_id||!key(parent_id,parent)||parent>=nodes||parent==cohort->numeric_absent)
      return fail(err,errc::invalid_graph,move.dst,"numeric graft has no residual forest parent");
    if(!seed(parent_id)||!seed(move.dst)||!seed(move.src)||!structural(parent_id)||!structural(move.new_parent))return false;
    removed_parents[0]=parent;removed_children[0]=dst;removed_count=1;
    added_parents[0]=parent;added_children[0]=nodes;
    added_parents[1]=nodes;added_children[1]=dst;
    added_parents[2]=nodes;added_children[2]=source;added_count=3;
  }
  if(promotion){
    for(const auto row:s.queue)s.row_costs[size_t(row)]=row==nodes?0:costs_[size_t(row)];
    scratch.note_copy(s.queue.size()*sizeof(uint64_t));
  }
  // The heap order is the CURRENT trial's child-before-parent Kahn rank,
  // including the virtual graft. Old runtime IDs/postorder are not authority.
  const auto less=[&](uint64_t a,uint64_t b) noexcept {
    return s.pending[size_t(a)]<s.pending[size_t(b)];
  };
  const auto enqueue=[&](uint64_t row) noexcept {
    if(row>=limit||!s.pending[size_t(row)])return fail(err,errc::invalid_graph,row,"sparse Fitch row is outside current dependencies");
    if(s.sparse_state[size_t(row)]==2)return fail(err,errc::invalid_graph,row,"sparse Fitch dependency arrived after its parent");
    if(s.sparse_state[size_t(row)])return true;
    if(!put(s.sparse_visited,row,scratch,err)||!put(s.sparse_heap,row,scratch,err))return false;
    s.sparse_state[size_t(row)]=1;s.sparse_heads[size_t(row)]=spr_no_id;
    scratch.note_copy(sizeof(uint8_t)+sizeof(uint64_t));
    for(size_t at=s.sparse_heap.size()-1;at;){
      const auto parent=(at-1)/2;if(!less(s.sparse_heap[at],s.sparse_heap[parent]))break;
      const auto value=s.sparse_heap[at];s.sparse_heap[at]=s.sparse_heap[parent];s.sparse_heap[parent]=value;
      scratch.note_copy(2*sizeof(uint64_t));at=parent;
    }
    return true;
  };
  const auto pop=[&]() noexcept {
    const auto value=s.sparse_heap[0],last=s.sparse_heap[s.sparse_heap.size()-1];s.sparse_heap.pop();
    if(!s.sparse_heap.empty()){
      s.sparse_heap[0]=last;size_t at{};
      for(;;){const auto left=at*2+1;if(left>=s.sparse_heap.size())break;
        const auto right=left+1;const auto child=right<s.sparse_heap.size()&&less(s.sparse_heap[right],s.sparse_heap[left])?right:left;
        if(!less(s.sparse_heap[child],s.sparse_heap[at]))break;
        const auto entry=s.sparse_heap[at];s.sparse_heap[at]=s.sparse_heap[child];s.sparse_heap[child]=entry;
        scratch.note_copy(2*sizeof(uint64_t));at=child;
      }
    }
    return value;
  };
  size_t cursors[16]{},patch_cursors[16]{},source_cursor{};
  uint64_t score=numeric?cohort->numeric_total:score_,ua=numeric?cohort->numeric_ua:ua_score_;
  for(;;){
    if(stopped())return false;
    uint64_t site=cohort&&!numeric&&source_cursor<cohort->sites.size()?cohort->sites[source_cursor]:spr_no_id;
    // At most16 sorted sparse lists, without scanning the global coordinate
    // domain or building a per-query bitmap. Supports of changed parents are
    // included even when their own mask/cost is default.
    for(size_t i=0;i<seed_count;++i){const auto& cells=sparse_.row_at(size_t(seeds[i]))->cells;
      if(cursors[i]<cells.size()&&cells[cursors[i]].site<site)site=cells[cursors[i]].site;
      if(numeric)if(const auto* patch=numeric_row_at(*cohort,seeds[i]))
        if(patch_cursors[i]<patch->count){const auto candidate=cohort->numeric_cells[size_t(patch->begin)+patch_cursors[i]].site;
          if(candidate<site)site=candidate;}}
    if(site==spr_no_id)break;
    if(cohort&&!numeric&&source_cursor<cohort->sites.size()&&cohort->sites[source_cursor]==site)++source_cursor;
    for(size_t i=0;i<seed_count;++i){const auto& cells=sparse_.row_at(size_t(seeds[i]))->cells;
      if(cursors[i]<cells.size()&&cells[cursors[i]].site==site)++cursors[i];
      if(numeric)if(const auto* patch=numeric_row_at(*cohort,seeds[i]))
        if(patch_cursors[i]<patch->count&&cohort->numeric_cells[size_t(patch->begin)+patch_cursors[i]].site==site)++patch_cursors[i];}
    if(!add(observed.sparse_seed_sites,1,err))return false;
    uint64_t old_sum{},new_sum{};
    if(removed!=spr_no_id)old_sum=sparse_.value(size_t(removed),site).cost;
    for(size_t i=0;i<direct_count;++i)if(!enqueue(direct[i]))return false;
    while(!s.sparse_heap.empty()){
      if(stopped())return false;
      const auto row=pop(),id=current_id(row);const auto& node=tree.node_at(id);
      sparse_cell old{site,{},0,0};if(row!=nodes&&!base_value(row,site,old))return false;
      auto cell=old;cell.site=site;
      if(!add(observed.sparse_queue_pops,1,err)||!add(observed.sparse_row_sites,1,err)||
         !add(observed.node_site_cells,1,err)||!add(observed.sparse_support_lookups,1,err))return false;
      if(row==nodes){for(auto& count:cell.counts)count=0;cell.cost=0;cell.mask=0;}
      else{const auto* owner=sparse_.row_at(size_t(row));bool implicit=old.mask==sparse_.reference(size_t(site))&&!old.cost;
        for(unsigned base=0;base<4;++base)implicit&=old.counts[base]==((old.mask&(1U<<base))?
          (numeric&&numeric_row_at(*cohort,row)?numeric_row_at(*cohort,row)->degree:owner->degree):uint64_t{});
        if(implicit&&!add(observed.sparse_default_lookups,1,err))return false;}
      for(size_t i=0;i<removed_count;++i){
        if(removed_parents[i]!=row)continue;
        sparse_cell child{};if(!base_value(removed_children[i],site,child)||
           !sparse_replace(cell.counts,child.mask,0,err)||
           !add(observed.sparse_edge_deltas,1,err)||!add(observed.edge_site_cells,1,err))return false;
      }
      for(size_t i=0;i<added_count;++i){
        if(added_parents[i]!=row)continue;
        const auto child=added_children[i];uint8_t mask{};
        if(s.sparse_state[size_t(child)]==2)mask=s.sparse_values[size_t(child)].mask;
        else if(s.sparse_state[size_t(child)]==1)return fail(err,errc::invalid_graph,child,"sparse Fitch child dependency is pending");
        else if(child<nodes){sparse_cell value{};if(!base_value(child,site,value))return false;mask=value.mask;}
        else return fail(err,errc::invalid_graph,child,"sparse Fitch graft child is not ready");
        if(!sparse_replace(cell.counts,0,mask,err)||!add(observed.sparse_edge_deltas,1,err)||
           !add(observed.edge_site_cells,1,err))return false;
      }
      for(auto delta=s.sparse_heads[size_t(row)];delta!=spr_no_id;delta=s.sparse_deltas[size_t(delta)].next){
        const auto& value=s.sparse_deltas[size_t(delta)];
        if(!sparse_replace(cell.counts,value.old_mask,value.new_mask,err)||!add(observed.sparse_edge_deltas,1,err)||
           !add(observed.edge_site_cells,2,err))return false;
      }
      const auto fixed=id==tree.root()?sparse_.value(0,site).mask:uint8_t{};
      if(!sparse_reduce(cell.counts,node.child_count,fixed,cell.mask,cell.cost,err)||
         !add(old_sum,old.cost,err)||!add(new_sum,cell.cost,err))return false;
      if(promotion&&!replace_cost(s.row_costs[size_t(row)],old.cost,cell.cost,err))return false;
      if(id==tree.root()&&!replace_cost(ua,old.cost,cell.cost,err))return false;
      s.sparse_values[size_t(row)]=cell;s.sparse_state[size_t(row)]=2;
      scratch.note_copy(sizeof(cell)+sizeof(uint8_t));
      if(promotion&&!put(s.sparse_updates,sparse_entry{row,cell},scratch,err))return false;
      // Local increments sum to TOTAL. Even an unchanged outgoing mask keeps
      // its changed local scalar cost above; only normalized propagation stops.
      if(cell.mask==old.mask){if(!add(observed.sparse_unchanged_masks,1,err))return false;continue;}
      if(!add(observed.sparse_changed_masks,1,err))return false;
      const auto parent_edge=node.parent_edge;if(parent_edge==spr_no_id)continue;
      uint64_t parent{};if(!key(tree.edge_at(parent_edge).parent,parent))return false;
      bool added{};for(size_t i=0;i<added_count;++i)added|=added_parents[i]==parent&&added_children[i]==row;
      if(added)continue; // Final new-edge contribution is added exactly once.
      if(!enqueue(parent))return false;
      const auto next=s.sparse_heads[size_t(parent)];
      if(!put(s.sparse_deltas,sparse_delta{next,old.mask,cell.mask},scratch,err))return false;
      s.sparse_heads[size_t(parent)]=s.sparse_deltas.size()-1;scratch.note_copy(sizeof(uint64_t));
    }
    if(!replace_cost(score,old_sum,new_sum,err))return false;
    reset_site();
  }
  if(!promotion&&!add(observed.sparse_trial_objectives,1,err))return false;
  if(stopped())return false;
  if(promotion){
    if(!promoted||promotion!=this||&scratch!=&memory_||score!=expected_score||ua!=expected_ua)
      return fail(err,errc::invalid_graph,move.new_parent,"sparse Fitch promoted TOTAL/UA differs from MAIN");
    uint64_t old_rows{},new_rows{},row_total=score_;
    for(const auto row:s.queue){
      if((row<nodes&&!add(old_rows,costs_[size_t(row)],err))||!add(new_rows,s.row_costs[size_t(row)],err))return false;
    }
    if(removed!=spr_no_id&&!add(old_rows,costs_[size_t(removed)],err))return false;
    if(!replace_cost(row_total,old_rows,new_rows,err)||row_total!=score||s.row_costs[0]!=ua)
      return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"sparse Fitch staged TOTAL/UA local sums differ");
    replacements staged{memory_,err,{}};if(!staged.initialize(s.queue.size()))return false;
    buffer<sparse_cell> patches{memory_,true};
    for(size_t at=0;at<s.queue.size();++at){const auto row=s.queue[at],id=current_id(row);patches.clear();
      for(const auto& update:s.sparse_updates)if(update.row==row&&!put(patches,update.cell,memory_,err))return false;
      // A fresh graft starts empty, even when its final physical slot reuses
      // the suppressed parent. Never inherit that parent's unpatched events.
      const auto source_row=row==nodes?nodes:row;
      if(!sparse_.replacement(size_t(source_row),tree.node_at(id).child_count,
          {patches.data(),patches.size()},staged.rows[at],err))return false;
      uint64_t sum{};for(const auto& cell:staged.rows[at])if(!add(sum,cell.cost,err))return false;
      if(sum!=s.row_costs[size_t(row)])return fail(err,errc::invalid_graph,row,"sparse Fitch staged local sum differs");
    }
    // Every allocation/merge/check precedes stores into the current index.
    if(stopped())return false;
    if(!add(observed.queries,1,err))return false;
    for(size_t at=0;at<s.queue.size();++at){const auto row=s.queue[at],id=current_id(row);
      const auto target=row==nodes&&move.suppressed?dense_[size_t(move.old_parent)]-1:row;
      auto* destination=promotion->sparse_.row_at(size_t(target));
      destination->cells=ogi::move(staged.rows[at]);destination->degree=tree.node_at(id).child_count;destination->leaf=false;
      promotion->costs_[size_t(target)]=s.row_costs[size_t(row)];
      const auto edge=tree.node_at(id).parent_edge;
      const auto parent=edge==spr_no_id?spr_no_id:tree.edge_at(edge).parent;
      if(promotion->parents_[size_t(target)]!=parent){promotion->parents_[size_t(target)]=parent;++promoted->parent_writes;}
      ++promoted->sparse_rows_replaced;promoted->sparse_records_written+=destination->cells.size();
      memory_.note_copy(3*sizeof(uint64_t)+sizeof(bool));
    }
    promotion->refresh_sparse_metrics();
    observed.sparse_bytes=promotion->sparse_payload_;observed.sparse_records=promotion->sparse_records_;
  }else if(!add(observed.queries,1,err))return false;
  out_score=score;out_ua=ua;err={};return true;
}
} // namespace ogi_phylo::working_fitch_detail
