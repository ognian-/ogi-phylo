#include "rs_fold_internal.hpp"
#include "rs_envelope_internal.hpp"

namespace ogi_phylo {
bool rs_fold::materialize_root_choice(const rs_fold& source,uint64_t root_partition,
    const buffer<uint64_t>& alternatives,const load_options& output,memory_budget& query,
    rs_envelope_detail::meter& work,rs_joint_metrics& report,error& err) noexcept {
  if(storage_||!source.usable()||!output.memory||output.memory==&query)
    return fail(err,errc::invalid_graph,0,"RS winner materialization needs a fresh owner and private budgets");
  if(output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count)
    return fail(err,errc::unsupported,0,"RS winner retains the original fixed-reference UA");
  const auto guard=[&](const backing* owner) noexcept {
    if(!owner||!owner->ready_)return fail(err,errc::invalid_graph,0,"RS winner source backing is unavailable");
    if(output.memory==owner->memory_||&query==owner->memory_)
      return fail(err,errc::invalid_graph,0,"RS winner budgets alias a retained source owner");
    return true;
  };
  auto* observations=source.storage_->observation_owner_;
  if(!guard(source.storage_)||!guard(observations))return false;
  if(observations->observation_owner_!=observations||observations->union_root_)
    return fail(err,errc::invalid_graph,0,"RS winner observations must have a self-owning backing");
  if(observations->references_==__UINT64_MAX__)
    return fail(err,errc::overflow,0,"RS winner observation reference count overflows");
  const auto leaves=source.observations().leaf_count();uint64_t maximum_nodes{};
  if(!leaves||!checked_mul(leaves,2,maximum_nodes))return fail(err,errc::overflow,0,"RS winner tree size overflows");
  --maximum_nodes;
  if(leaves>output.max_nodes)return fail(err,errc::resource_limit,leaves,"RS winner node limit reached");
  struct input_node {rs_form_ref ref{};uint64_t logical_leaf{__UINT64_MAX__},children_begin{},child_count{};};
  buffer<input_node> nodes{query,true};buffer<uint64_t> children{query,true};
  // Snapshot only the chosen tree, guarding every accessed source budget
  // before allocating output storage. No source clade cursor or metric mutates.
  if(!work.take()||!nodes.push({source.root_form()},err))return false;
  query.note_copy(sizeof(rs_form_ref));
  for(size_t id=0;id<nodes.size();++id){
    if(!work.take())return false;
    const auto ref=nodes[id].ref;const auto* owner=static_cast<const backing*>(ref.owner_);
    if(!guard(owner))return false;
    if(id&&owner->union_root_)return fail(err,errc::unsupported,id,"RS root-product winner requires fixed descendants");
    rs_form_view view{};if(!source.form_view(ref,view,err))return false;
    input_node current{ref,view.logical_leaf,children.size(),0};
    if(view.logical_leaf!=__UINT64_MAX__){
      if(view.partition_count||view.logical_leaf>=leaves||(!id&&(root_partition!=__UINT64_MAX__||!alternatives.empty())))
        return fail(err,errc::invalid_graph,id,"RS winner terminal or root selector is invalid");
      nodes[id]=current;continue;
    }
    if(id&&view.partition_count!=1)return fail(err,errc::unsupported,id,"RS root-product winner requires one descendant partition");
    const auto partition=id?uint64_t{0}:root_partition;
    if(partition>=view.partition_count)return fail(err,errc::invalid_graph,partition,"RS winner root partition is invalid");
    if(!work.take())return false;
    rs_partition_ref pr{};rs_partition_view pv{};
    if(!source.partition_at(ref,partition,pr,err)||!guard(static_cast<const backing*>(pr.owner_))||!source.partition_view(pr,pv,err))return false;
    if(pv.slot_count<2)return fail(err,errc::unsupported,id,"RS winner requires normalized nonunary partitions");
    if(!id&&pv.slot_count!=alternatives.size())return fail(err,errc::invalid_graph,id,"RS winner choices do not match the root slots");
    for(uint64_t s=0;s<pv.slot_count;++s){
      if(!work.take())return false;
      rs_slot_ref sr{};rs_slot_view sv{};
      if(!source.slot_at(pr,s,sr,err)||!guard(static_cast<const backing*>(sr.owner_))||!source.slot_view(sr,sv,err))return false;
      if(id&&sv.alternative_count!=1)return fail(err,errc::unsupported,id,"RS root-product winner requires one descendant alternative");
      const auto choice=id?uint64_t{0}:alternatives[size_t(s)];
      if(choice>=sv.alternative_count)return fail(err,errc::invalid_graph,s,"RS winner slot alternative is invalid");
      if(!work.take())return false;
      rs_form_ref child{};if(!source.alternative_at(sr,choice,child,err))return false;
      if(!owner->union_root_&&(child.owner_!=ref.owner_||child.id_>=ref.id_))
        return fail(err,errc::invalid_graph,id,"RS winner fixed source is not child-before-parent");
      if(nodes.size()>=maximum_nodes||nodes.size()>=output.max_nodes||children.size()>=output.max_edges)
        return fail(err,nodes.size()>=maximum_nodes?errc::invalid_graph:errc::resource_limit,nodes.size(),"RS winner tree or output record limit reached");
      const auto next=nodes.size();
      if(!guard(static_cast<const backing*>(child.owner_))||!nodes.push({child},err)||!children.push(next,err))return false;
      query.note_copy(sizeof(rs_form_ref)+sizeof(uint64_t));
    }
    current.child_count=pv.slot_count;nodes[id]=current;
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
  storage_=::new(allocation) backing{};storage_->memory_=output.memory;storage_->policy_=source.storage_->policy_;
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
  auto& metrics=storage_->metrics_;metrics.observations=observations->metrics_.observations;
  metrics.nodes=storage_->nodes_.size();metrics.partitions=storage_->partitions_.size();
  metrics.slots=storage_->slots_.size();metrics.alternatives=storage_->alternatives_.size();
  metrics.logical_leaves=leaves;metrics.classes=source.observations().class_count();
  metrics.direct_parents=1;metrics.parent_depth=1;metrics.work=report.work;
  const auto& root=storage_->nodes_[size_t(storage_->root_)];metrics.root_partitions=root.partition_count;
  if(root.partition_count){const auto& p=storage_->partitions_[size_t(root.partitions_begin)];metrics.root_slots=p.slot_count;metrics.root_alternatives=p.slot_count;}
  metrics.prepared=true;metrics.status=rs_status::ready;
  // This final infallible pin publishes the observation delegate. The grammar
  // and its other topology owners are not retained parents of this result.
  ++observations->references_;storage_->parents_[0]=observations;storage_->observation_owner_=observations;
  storage_->depth_=1;storage_->ready_=true;return true;
}
} // namespace ogi_phylo
