#include "rs_fold_internal.hpp"
#include "rs_envelope_internal.hpp"
#include "rs_materialize_internal.hpp"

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
  if(!guard(source.storage_.get())||!guard(observations))return false;
  if(observations->observation_owner_!=observations||observations->union_root_)
    return fail(err,errc::invalid_graph,0,"RS winner observations must have a self-owning backing");
  if(observations->references_==__UINT64_MAX__)
    return fail(err,errc::overflow,0,"RS winner observation reference count overflows");
  const auto leaves=source.observations().leaf_count();uint64_t maximum_nodes{};
  if(!leaves||!checked_mul(leaves,2,maximum_nodes))return fail(err,errc::overflow,0,"RS winner tree size overflows");
  --maximum_nodes;
  if(leaves>output.max_nodes)return fail(err,errc::resource_limit,leaves,"RS winner node limit reached");
  rs_materialize_detail::tree selected{query};auto& nodes=selected.nodes;auto& children=selected.children;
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
    rs_materialize_detail::node current{ref,view.logical_leaf,children.size(),0};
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
  return emit_fixed_tree(source,selected,output,query,work,report,source.metrics().normalization,err);
}
} // namespace ogi_phylo
