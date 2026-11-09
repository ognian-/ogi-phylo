#include "rs_fold_internal.hpp"
#include "rs_envelope_internal.hpp"
#include "rs_materialize_internal.hpp"

namespace ogi_phylo {
bool rs_fold::materialize_context_choice(const rs_fold& carrier,uint64_t cut,const rs_fold& candidate,
    uint64_t root_partition,uint64_t root_slot,uint64_t selected_candidate,const load_options& output,
    memory_budget& query,rs_envelope_detail::meter& work,rs_joint_metrics& report,error& err) noexcept {
  if(storage_||!carrier.fixed_storage()||!candidate.usable()||cut>=carrier.node_count()||
     !output.memory||output.memory==&query)
    return fail(err,errc::invalid_graph,0,"RS contextual materialization needs a fixed carrier and private fresh output");
  const auto guard=[&](const backing* owner) noexcept {
    if(!owner||!owner->ready_)return fail(err,errc::invalid_graph,0,"RS contextual source backing is unavailable");
    if(output.memory==owner->memory_||&query==owner->memory_)
      return fail(err,errc::invalid_graph,0,"RS contextual materialization aliases a source budget");
    return true;
  };
  if(!guard(carrier.storage_.get())||!guard(carrier.storage_->observation_owner_)||
     !guard(candidate.storage_.get())||!guard(candidate.storage_->observation_owner_))return false;
  // Resolve only the declared candidate ROOT partition/slot and listed ordinal.
  // Ordinal0 is identity; other ordinals are the listed index plus1.
  if(!work.take())return false;
  rs_partition_ref pr{};rs_slot_ref sr{};rs_slot_view sv{};
  if(!candidate.partition_at(candidate.root_form(),root_partition,pr,err)||
     !guard(static_cast<const backing*>(pr.owner_))||!candidate.slot_at(pr,root_slot,sr,err)||
     !guard(static_cast<const backing*>(sr.owner_))||!candidate.slot_view(sr,sv,err))return false;
  if(selected_candidate>sv.alternative_count)
    return fail(err,errc::invalid_graph,selected_candidate,"RS contextual winner ordinal is invalid");
  rs_form_ref replacement{};
  if(selected_candidate){
    if(!work.take()||!candidate.alternative_at(sr,selected_candidate-1,replacement,err)||
       !guard(static_cast<const backing*>(replacement.owner_)))return false;
  }
  const auto leaves=carrier.observations().leaf_count();uint64_t maximum_nodes{};
  if(!leaves||!checked_mul(leaves,2,maximum_nodes))return fail(err,errc::overflow,0,"RS contextual tree size overflows");
  --maximum_nodes;
  if(leaves>output.max_nodes)return fail(err,errc::resource_limit,leaves,"RS contextual winner node limit reached");
  rs_materialize_detail::tree selected{query};
  if(!work.take()||!selected.nodes.push({carrier.root_form()},err))return false;
  query.note_copy(sizeof(rs_form_ref));uint64_t replacements{};
  for(size_t id=0;id<selected.nodes.size();++id){
    if(!work.take())return false;
    auto current=selected.nodes[id];
    if(selected_candidate&&!current.candidate&&current.ref.owner_==carrier.storage_.get()&&current.ref.id_==cut){
      current.ref=replacement;current.candidate=true;++replacements;
      if(replacements!=1)return fail(err,errc::invalid_graph,cut,"RS contextual cut occurs more than once");
    }
    const auto& source=current.candidate?candidate:carrier;
    const auto* owner=static_cast<const backing*>(current.ref.owner_);
    if(!guard(owner))return false;
    if(owner->union_root_)return fail(err,errc::unsupported,id,"RS contextual materialization requires fixed chosen parts");
    rs_form_view view{};if(!source.form_view(current.ref,view,err))return false;
    current.logical_leaf=view.logical_leaf;current.children_begin=selected.children.size();current.child_count=0;
    if(view.logical_leaf!=__UINT64_MAX__){
      if(view.partition_count||view.logical_leaf>=leaves)return fail(err,errc::invalid_graph,id,"RS contextual terminal is invalid");
      selected.nodes[id]=current;continue;
    }
    if(view.partition_count!=1)return fail(err,errc::unsupported,id,"RS contextual chosen part has alternative partitions");
    if(!work.take())return false;
    rs_partition_ref p{};rs_partition_view pv{};
    if(!source.partition_at(current.ref,0,p,err)||!guard(static_cast<const backing*>(p.owner_))||!source.partition_view(p,pv,err))return false;
    if(pv.slot_count<2)return fail(err,errc::unsupported,id,"RS contextual chosen part is not normalized");
    for(uint64_t s=0;s<pv.slot_count;++s){
      if(!work.take())return false;
      rs_slot_ref slot{};rs_slot_view choice{};rs_form_ref child{};
      if(!source.slot_at(p,s,slot,err)||!guard(static_cast<const backing*>(slot.owner_))||!source.slot_view(slot,choice,err))return false;
      if(choice.alternative_count!=1)return fail(err,errc::unsupported,id,"RS contextual chosen part has slot alternatives");
      if(!work.take()||!source.alternative_at(slot,0,child,err)||!guard(static_cast<const backing*>(child.owner_)))return false;
      if(child.owner_!=current.ref.owner_||child.id_>=current.ref.id_)
        return fail(err,errc::invalid_graph,id,"RS contextual chosen part is not child-before-parent");
      if(selected.nodes.size()>=maximum_nodes||selected.nodes.size()>=output.max_nodes||selected.children.size()>=output.max_edges)
        return fail(err,selected.nodes.size()>=maximum_nodes?errc::invalid_graph:errc::resource_limit,
          selected.nodes.size(),"RS contextual winner tree or output record limit reached");
      const auto child_id=selected.nodes.size();
      if(!selected.nodes.push({child,__UINT64_MAX__,0,0,current.candidate},err)||!selected.children.push(child_id,err))return false;
      query.note_copy(sizeof(rs_form_ref)+sizeof(uint64_t));
    }
    current.child_count=pv.slot_count;selected.nodes[id]=current;
  }
  if(replacements!=uint64_t(selected_candidate!=0))
    return fail(err,errc::invalid_graph,cut,"RS contextual cut was not replaced exactly once");
  const auto normalization=!selected_candidate||carrier.metrics().normalization==candidate.metrics().normalization?
    carrier.metrics().normalization:rs_normalization::explicit_binary;
  return emit_fixed_tree(carrier,selected,output,query,work,report,normalization,err);
}
} // namespace ogi_phylo
