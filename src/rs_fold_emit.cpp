#include "rs_fold_internal.hpp"
#include "rs_envelope_internal.hpp"
#include "rs_materialize_internal.hpp"

namespace ogi_phylo {
bool rs_fold::emit_fixed_tree(const rs_fold& source,const rs_materialize_detail::tree& selected,
    const load_options& output,memory_budget& query,rs_envelope_detail::meter& work,
    rs_joint_metrics& report,rs_normalization normalization,error& err) noexcept {
  if(storage_||!source.usable()||!output.memory||output.memory==&query||
     output.memory==source.storage_->memory_||&query==source.storage_->memory_)
    return fail(err,errc::invalid_graph,0,"RS fixed emitter needs a fresh owner and private budgets");
  if(output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count)
    return fail(err,errc::unsupported,0,"RS fixed emitter retains the original fixed-reference UA");
  auto* observations=source.storage_->observation_owner_;
  if(!observations||!observations->ready_||observations->observation_owner_!=observations||observations->union_root_||
     output.memory==observations->memory_||&query==observations->memory_)
    return fail(err,errc::invalid_graph,0,"RS fixed emitter needs a private self-owning observation backing");
  if(observations->references_==__UINT64_MAX__)
    return fail(err,errc::overflow,0,"RS fixed emitter observation reference count overflows");
  const auto leaves=source.observations().leaf_count();
  const auto& nodes=selected.nodes;const auto& children=selected.children;
  if(!leaves||nodes.empty()||children.size()!=nodes.size()-1)
    return fail(err,errc::invalid_graph,0,"RS selected topology is not an ordinary tree");
  if(nodes.size()>output.max_nodes||children.size()>output.max_edges)
    return fail(err,errc::resource_limit,nodes.size(),"RS fixed emitter record limit reached");
  buffer<uint8_t> parents{query,true};if(!parents.resize(nodes.size(),err))return false;
  for(size_t id=0;id<nodes.size();++id){
    if(!work.take())return false;
    const auto& input=nodes[id];
    if(input.children_begin>children.size()||input.child_count>children.size()-input.children_begin||
       (input.logical_leaf!=__UINT64_MAX__&&(input.child_count||input.logical_leaf>=leaves))||
       (input.logical_leaf==__UINT64_MAX__&&input.child_count<2))
      return fail(err,errc::invalid_graph,id,"RS selected topology node is invalid");
    for(uint64_t at=0;at<input.child_count;++at){
      if(!work.take())return false;
      const auto child=children[size_t(input.children_begin+at)];
      if(child<=id||child>=nodes.size()||parents[size_t(child)])
        return fail(err,errc::invalid_graph,id,"RS selected topology child ownership is invalid");
      parents[size_t(child)]=1;
    }
  }
  for(size_t id=1;id<nodes.size();++id){
    if(!work.take())return false;
    if(!parents[id])return fail(err,errc::invalid_graph,id,"RS selected topology has an orphan form");
  }
  buffer<uint8_t> seen{query,true};buffer<uint64_t> mapped{query,true};
  if(!seen.resize(size_t(leaves),err)||!mapped.resize(nodes.size(),err))return false;
  uint64_t terminals{};
  for(size_t id=0;id<nodes.size();++id){
    if(!work.take())return false;
    const auto rank=nodes[id].logical_leaf;
    if(rank==__UINT64_MAX__)continue;
    if(seen[size_t(rank)])return fail(err,errc::invalid_graph,rank,"RS winner repeats a logical terminal");
    seen[size_t(rank)]=1;mapped[id]=rank;++terminals;
  }
  if(terminals!=leaves)return fail(err,errc::invalid_graph,terminals,"RS winner does not cover the original leaf universe");
  if(!work.take(0))return false;
  auto* allocation=output.memory->allocate(sizeof(backing),err);if(!allocation)return false;
  storage_.reset_adopt(::new(allocation) backing{});storage_->memory_=output.memory;storage_->policy_=source.storage_->policy_;
  storage_->force_collisions_=output.force_hash_collisions||source.storage_->force_collisions_;
  storage_->nodes_=buffer<rs_fold_node>{*output.memory};storage_->partitions_=buffer<rs_fold_partition>{*output.memory};
  storage_->slots_=buffer<rs_fold_slot>{*output.memory};storage_->alternatives_=buffer<uint64_t>{*output.memory};
  if(!storage_->pool_.initialize(*output.memory,output.storage,err)||
     !storage_->clades_.initialize(*output.memory,storage_->pool_,err,storage_->force_collisions_))return false;
  const auto copied=[&](uint64_t bytes) noexcept {
    uint64_t total{};
    if(!checked_add(report.topology_copy_bytes,bytes,total))return fail(err,errc::overflow,0,"RS winner topology copy count overflows");
    report.topology_copy_bytes=total;output.memory->note_copy(bytes);return true;
  };
  const auto members=[&](uint64_t count) noexcept {
    if(!work.take(count))return false;
    uint64_t total{};
    if(!checked_add(report.materialized_clade_members,count,total))return fail(err,errc::overflow,0,"RS winner clade member volume overflows");
    report.materialized_clade_members=total;return true;
  };
  // Canonical leaf IDs precede the left-to-right DFS postorder inner IDs.
  for(uint64_t rank=0;rank<leaves;++rank){
    if(!work.take()||!members(1))return false;
    leaf_set_handle key{};
    if(!storage_->clades_.singleton(rank,key,err)||!storage_->nodes_.push({key,0,0,rank},err)||!copied(sizeof(rs_fold_node)))return false;
    report.materialized_nodes=storage_->nodes_.size();
  }
  struct frame {uint64_t node{},next{};};buffer<frame> stack{query,true};
  if(!stack.push({0,0},err))return false;
  while(!stack.empty()){
    if(!work.take())return false;
    auto& active=stack[stack.size()-1];const auto& input=nodes[size_t(active.node)];
    if(active.next<input.child_count){
      const auto child=children[size_t(input.children_begin+active.next++)];
      if(!stack.push({child,0},err))return false;
      continue;
    }
    const auto id=active.node;stack.pop();
    if(input.logical_leaf!=__UINT64_MAX__)continue;
    const auto partition=storage_->partitions_.size(),slots_begin=storage_->slots_.size();leaf_set_handle key{};
    for(uint64_t s=0;s<input.child_count;++s){
      if(!work.take())return false;
      const auto child=mapped[size_t(children[size_t(input.children_begin+s)])];
      if(child>=storage_->nodes_.size())return fail(err,errc::invalid_graph,id,"RS winner child is unavailable");
      const auto child_key=storage_->nodes_[size_t(child)].clade;
      // Logical member volume is explicit: clade reconstruction is not free
      // O(nodes), even when persistent storage can reuse radix branches.
      if(!members(child_key.count))return false;
      leaf_set_handle joined{};bool overlap{};
      if(!storage_->clades_.unite(key,child_key,joined,overlap,err))return false;
      if(overlap)return fail(err,errc::invalid_graph,id,"RS winner child clades overlap");
      key=joined;const auto alternative=storage_->alternatives_.size();
      if(!storage_->alternatives_.push(child,err)||!storage_->slots_.push({child_key,alternative,1},err)||!copied(sizeof(uint64_t)+sizeof(rs_fold_slot)))return false;
      report.materialized_slots=storage_->slots_.size();report.materialized_alternatives=storage_->alternatives_.size();
    }
    if(!storage_->partitions_.push({slots_begin,input.child_count},err))return false;
    mapped[size_t(id)]=storage_->nodes_.size();
    if(!storage_->nodes_.push({key,partition,1,__UINT64_MAX__},err)||!copied(sizeof(rs_fold_partition)+sizeof(rs_fold_node)))return false;
    report.materialized_nodes=storage_->nodes_.size();report.materialized_partitions=storage_->partitions_.size();
  }
  storage_->root_=mapped[0];
  if(storage_->nodes_.size()!=nodes.size()||storage_->root_>=storage_->nodes_.size()||storage_->nodes_[size_t(storage_->root_)].clade.count!=leaves)
    return fail(err,errc::invalid_graph,0,"RS winner materialized topology changed leaf coverage");
  if(!work.take(0))return false;
  auto& metrics=storage_->metrics_;metrics.normalization=normalization;metrics.observations=observations->metrics_.observations;
  metrics.nodes=storage_->nodes_.size();metrics.partitions=storage_->partitions_.size();
  metrics.slots=storage_->slots_.size();metrics.alternatives=storage_->alternatives_.size();
  metrics.logical_leaves=leaves;metrics.classes=source.observations().class_count();
  metrics.direct_parents=1;metrics.parent_depth=1;metrics.work=work.work;
  const auto& root=storage_->nodes_[size_t(storage_->root_)];metrics.root_partitions=root.partition_count;
  if(root.partition_count){const auto& p=storage_->partitions_[size_t(root.partitions_begin)];metrics.root_slots=p.slot_count;metrics.root_alternatives=p.slot_count;}
  metrics.prepared=true;metrics.status=rs_status::ready;
  // This final infallible pin publishes the observation delegate. The grammar
  // and its other topology owners are not retained parents of this result.
  if(!backing_policy::try_retain(observations))
    return fail(err,errc::overflow,0,"RS fixed emitter observation reference count overflows");
  storage_->parents_[0].reset_adopt(observations);storage_->observation_owner_=observations;
  storage_->depth_=1;storage_->ready_=true;return true;
}
} // namespace ogi_phylo
