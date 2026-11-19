#include "rs_envelope_internal.hpp"
#include "rs_fold_internal.hpp"
#include <ogi/external_id_index.hpp>
#include <ogi/fallible_sort_u64.hpp>

namespace ogi_phylo::rs_envelope_detail {
bool meter::take(uint64_t count) noexcept {
  if(limits.cancellation.stop_requested()){
    cancelled=true;return fail(err,errc::resource_limit,work,"RS envelopes cancelled");
  }
  if(work>limits.work.max_work||count>limits.work.max_work-work)
    return fail(err,errc::resource_limit,work,"RS envelope work limit reached");
  work+=count;return true;
}
bool collect_members(query& data,meter& work) noexcept {
  data.members.clear();
  for(const auto& form:data.nodes){
    if(!work.take())return false;
    if(form.logical_leaf!=__UINT64_MAX__&&!data.members.push(form.logical_leaf,work.err))return false;
  }
  const auto compare=[](void* context,uint64_t a,uint64_t b,int& order) noexcept {
    if(!static_cast<meter*>(context)->take())return false;
    order=a<b?-1:a>b?1:0;return true;
  };
  if(!ogi::controlled_fallible_sort_u64(data.members.data(),data.members.size(),compare,&work,
      {&work,[](void* context,ogi::u64_sort_swap_kind) noexcept {
        return static_cast<meter*>(context)->take();
      },nullptr}))return false;
  size_t unique{};
  for(size_t i=0;i<data.members.size();++i){
    if(!work.take())return false;
    const auto value=data.members[i];
    if(!unique||data.members[unique-1]!=value)data.members[unique++]=value;
  }
  if(!data.members.resize(unique,work.err))return false;
  return work.take(0);
}
} // namespace ogi_phylo::rs_envelope_detail

namespace ogi_phylo {
namespace {
bool envelope_index_failure(ogi::external_id_index_errc reason,rs_envelope_detail::meter& work) noexcept {
  if(reason==ogi::external_id_index_errc::visitor_rejected)return false;
  const bool overflow=reason==ogi::external_id_index_errc::extent_overflow;
  return fail(work.err,overflow?errc::overflow:errc::invalid_graph,0,
    overflow?"RS envelope memo capacity overflows":"RS envelope memo index is invalid");
}
bool choice_inside(const rs_envelope_detail::query& data,uint64_t id,uint64_t column,uint64_t stride,
    const rs_envelope_detail::cost_row* raw,rs_envelope_detail::cost_row& out,
    rs_envelope_detail::meter& work) noexcept {
  const auto& form=data.nodes[size_t(id)];
  if(!form.pure_choice||form.logical_leaf!=__UINT64_MAX__||form.partition_count||!form.child_count||
     form.children_begin>data.children.size()||form.child_count>data.children.size()-form.children_begin||!raw)
    return fail(work.err,errc::invalid_graph,id,"RS zero-edge choice geometry is invalid");
  rs_envelope_detail::cost_row staged{};
  for(unsigned state=0;state<4;++state)staged.cost[state]=rs_envelope_infinity;
  for(uint64_t a=0;a<form.child_count;++a){
    const auto child=data.children[size_t(form.children_begin+a)];
    if(child>=id)return fail(work.err,errc::invalid_graph,id,"RS zero-edge choice order is invalid");
    for(unsigned state=0;state<4;++state){
      if(!work.take())return false;
      const auto value=raw[size_t(child*stride+column)].cost[state];
      if(value<staged.cost[state])staged.cost[state]=value;
    }
  }
  out=staged;return true;
}
}
bool rs_fold::envelope_slot_roots(uint64_t p,uint64_t s,rs_envelope_detail::query& data,
    buffer<rs_form_ref>& roots,uint64_t& slot_leaves,rs_envelope_detail::meter& work) const noexcept {
  roots.clear();slot_leaves=0;
  if(!work.take())return false;
  if(!usable())return fail(work.err,errc::invalid_graph,0,"RS envelope selector needs a ready fold");
  const auto root=root_form();const auto* root_owner=static_cast<const backing*>(root.owner_);
  if(&data.memory==root_owner->memory_||&data.memory==storage_->observation_owner_->memory_)
    return fail(work.err,errc::invalid_graph,0,"RS envelope selector needs private query storage");
  rs_partition_ref partition{};if(!partition_at(root,p,partition,work.err))return false;
  const auto* partition_owner=static_cast<const backing*>(partition.owner_);
  if(&data.memory==partition_owner->memory_)
    return fail(work.err,errc::invalid_graph,p,"RS envelope query aliases its selected partition owner");
  rs_slot_ref selected{};rs_slot_view view{};
  if(!slot_at(partition,s,selected,work.err)||!slot_view(selected,view,work.err))return false;
  const auto* slot_owner=static_cast<const backing*>(selected.owner_);
  if(&data.memory==slot_owner->memory_)
    return fail(work.err,errc::invalid_graph,s,"RS envelope query aliases its selected slot owner");
  if(!view.alternative_count||!view.clade.key_.count)
    return fail(work.err,errc::invalid_graph,s,"RS envelope selected slot is empty");
  slot_leaves=view.clade.key_.count;
  for(uint64_t a=0;a<view.alternative_count;++a){
    if(!work.take())return false;
    rs_form_ref form{};if(!alternative_at(selected,a,form,work.err)||!roots.push(form,work.err))return false;
    data.memory.note_copy(sizeof(rs_form_ref));
  }
  return work.take(0);
}
bool rs_fold::prepare_envelope_query(const rs_form_ref* roots,size_t root_count,
    rs_envelope_detail::query& data,rs_envelope_detail::meter& work) const noexcept {
  data.nodes.clear();data.partitions.clear();data.slots.clear();data.children.clear();
  data.index.clear();data.order.clear();data.members.clear();data.seeds.clear();data.metrics={};data.has_pure_choices=false;
  if(!work.take(0))return false;
  if(!usable()||!roots||!root_count)
    return fail(work.err,errc::invalid_graph,0,"RS envelope preparation needs roots in a ready fold");
  if(&data.memory==storage_->memory_||&data.memory==storage_->observation_owner_->memory_)
    return fail(work.err,errc::invalid_graph,0,"RS envelope preparation needs private query storage");
  const auto hash_ref=[&](rs_form_ref ref) noexcept -> uint64_t {
    if(storage_->force_collisions_)return 1;
    const uint64_t hash=uint64_t(reinterpret_cast<uintptr_t>(ref.owner_));
    return hash^(ref.id_+0x9e3779b97f4a7c15ULL+(hash<<6)+(hash>>2));
  };
  const auto grow=[&]() noexcept {
    if(data.index.size()>__SIZE_MAX__/2)return fail(work.err,errc::overflow,0,"RS envelope memo capacity overflows");
    const auto capacity=data.index.empty()?size_t{32}:data.index.size()*2;
    buffer<uint64_t> next{data.memory,true};if(!next.resize(capacity,work.err))return false;
    struct rebuild_request {rs_envelope_detail::query& data;rs_envelope_detail::meter& work;} request{data,work};
    for(size_t id=0;id<data.nodes.size();++id){
      const auto position=ogi::probe_external_ids({next.data(),next.size()},hash_ref(data.nodes[id].ref),
        {&request,[](void* context,uint64_t) noexcept {
          using action=ogi::external_id_index_action;
          auto& value=*static_cast<rebuild_request*>(context);
          if(!value.work.take())return action::reject;
          ++value.data.metrics.memo_probes;return action::next;
        }});
      if(!position)return envelope_index_failure(position.error(),work);
      next[position->slot]=id+1;
    }
    data.index=static_cast<buffer<uint64_t>&&>(next);return true;
  };
  const auto identify=[&](rs_form_ref ref,uint64_t& out) noexcept {
    const auto* owner=static_cast<const backing*>(ref.owner_);
    if(!owner||!owner->ready_||ref.id_>=owner->nodes_.size())
      return fail(work.err,errc::invalid_graph,0,"RS envelope form owner or index is invalid");
    if(&data.memory==owner->memory_)
      return fail(work.err,errc::invalid_graph,0,"RS envelope query aliases a retained form owner");
    if(data.index.empty()||data.nodes.size()>=data.index.size()/2)if(!grow())return false;
    struct form_request {rs_envelope_detail::query& data;rs_envelope_detail::meter& work;rs_form_ref ref;} request{data,work,ref};
    const auto position=ogi::probe_external_ids({data.index.data(),data.index.size()},hash_ref(ref),
      {&request,[](void* context,uint64_t id) noexcept {
        using action=ogi::external_id_index_action;
        auto& value=*static_cast<form_request*>(context);
        if(!value.work.take())return action::reject;
        ++value.data.metrics.memo_probes;
        return id&&value.data.nodes[size_t(id-1)].ref==value.ref?action::match:action::next;
      }});
    if(!position)return envelope_index_failure(position.error(),work);
    if(position->id){out=position->id-1;++data.metrics.memo_hits;return true;}
    out=data.nodes.size();if(!data.nodes.push({ref},work.err))return false;
    data.index[position->slot]=out+1;data.memory.note_copy(sizeof(rs_form_ref));
    data.metrics.reachable_forms=data.nodes.size();return true;
  };
  for(size_t i=0;i<root_count;++i){uint64_t id{};
    if(!identify(roots[i],id))return false;
    if(!work.take()||!data.seeds.push(id,work.err))return false;
    data.nodes[size_t(id)].output_root=true;}
  const auto seed_count=data.nodes.size();
  // All seed roots are inserted first. Only IDs and copied views survive memo
  // growth; no query-buffer reference spans child insertion.
  for(size_t id=0;id<data.nodes.size();++id){
    if(!work.take())return false;
    const auto ref=data.nodes[id].ref;const auto output_root=data.nodes[id].output_root;rs_form_view view{};
    if(!form_view(ref,view,work.err))return false;
    rs_envelope_detail::node current{ref,view.logical_leaf,data.partitions.size(),view.partition_count,
      data.children.size(),0,output_root};
    if(view.logical_leaf!=__UINT64_MAX__&&(view.partition_count||view.logical_leaf>=observations().leaf_count()))
      return fail(work.err,errc::invalid_graph,id,"RS envelope terminal metadata is invalid");
    if(view.logical_leaf==__UINT64_MAX__&&!view.partition_count)
      return fail(work.err,errc::invalid_graph,id,"RS envelope inner form has no partition");
    for(uint64_t p=0;p<view.partition_count;++p){
      if(!work.take())return false;
      rs_partition_ref pr{};rs_partition_view pv{};
      if(!partition_at(ref,p,pr,work.err)||!partition_view(pr,pv,work.err))return false;
      if(&data.memory==static_cast<const backing*>(pr.owner_)->memory_)
        return fail(work.err,errc::invalid_graph,id,"RS envelope query aliases a retained partition owner");
      if(!pv.slot_count)return fail(work.err,errc::invalid_graph,id,"RS envelope partition has no slots");
      const auto begin=data.slots.size();
      for(uint64_t s=0;s<pv.slot_count;++s){
        if(!work.take())return false;
        rs_slot_ref sr{};rs_slot_view sv{};
        if(!slot_at(pr,s,sr,work.err)||!slot_view(sr,sv,work.err))return false;
        if(&data.memory==static_cast<const backing*>(sr.owner_)->memory_)
          return fail(work.err,errc::invalid_graph,id,"RS envelope query aliases a retained slot owner");
        if(!sv.alternative_count)return fail(work.err,errc::invalid_graph,id,"RS envelope slot has no alternative");
        const auto first=data.children.size();
        for(uint64_t a=0;a<sv.alternative_count;++a){
          if(!work.take())return false;
          rs_form_ref child{};uint64_t child_id{};
          if(!alternative_at(sr,a,child,work.err)||!identify(child,child_id)||!data.children.push(child_id,work.err))return false;
          data.metrics.alternatives=data.children.size();
        }
        if(!data.slots.push({first,sv.alternative_count},work.err))return false;
        data.metrics.slots=data.slots.size();
      }
      if(!data.partitions.push({begin,pv.slot_count},work.err))return false;
      data.metrics.partitions=data.partitions.size();
    }
    current.child_count=data.children.size()-current.children_begin;data.nodes[id]=current;
  }
  struct frame {uint64_t node{},next{};};
  buffer<uint8_t> colors{data.memory,true};buffer<frame> stack{data.memory,true};
  if(!colors.resize(data.nodes.size(),work.err)||!data.order.reserve(data.nodes.size(),work.err))return false;
  for(size_t root=0;root<seed_count;++root){
    if(!work.take(0))return false;
    if(colors[root])continue;
    if(!stack.push({root,0},work.err))return false;
    colors[root]=1;
    while(!stack.empty()){
      if(!work.take())return false;
      auto& active=stack[stack.size()-1];const auto& current=data.nodes[size_t(active.node)];
      if(active.next<current.child_count){
        const auto child=data.children[size_t(current.children_begin+active.next++)];
        if(colors[size_t(child)]==1)return fail(work.err,errc::invalid_graph,child,"RS envelope grammar has a cycle");
        if(!colors[size_t(child)]){colors[size_t(child)]=1;if(!stack.push({child,0},work.err))return false;}
      }else{
        colors[size_t(active.node)]=2;if(!data.order.push(active.node,work.err))return false;stack.pop();
      }
    }
  }
  if(data.order.size()!=data.nodes.size())
    return fail(work.err,errc::invalid_graph,0,"RS envelope reachable preparation is incomplete");
  return work.take(0);
}
bool rs_fold::validate_fixed_envelope(const rs_envelope_detail::query& data,memory_budget& output,
    rs_envelope_detail::meter& work) const noexcept {
  for(size_t id=0;id<data.nodes.size();++id){
    if(!work.take())return false;
    const auto& form=data.nodes[id];
    if(&output==static_cast<const backing*>(form.ref.owner_)->memory_)
      return fail(work.err,errc::invalid_graph,id,"RS fixed candidate output aliases a retained form owner");
    if(form.logical_leaf==__UINT64_MAX__&&form.partition_count!=1)
      return fail(work.err,errc::unsupported,id,"RS contextual joint alternatives must be fixed displays");
    for(uint64_t p=0;p<form.partition_count;++p){
      if(!work.take())return false;
      rs_partition_ref pr{};rs_partition_view pv{};
      if(!partition_at(form.ref,p,pr,work.err)||!partition_view(pr,pv,work.err))return false;
      if(&output==static_cast<const backing*>(pr.owner_)->memory_)
        return fail(work.err,errc::invalid_graph,id,"RS fixed candidate output aliases a retained partition owner");
      for(uint64_t s=0;s<pv.slot_count;++s){
        if(!work.take())return false;
        rs_slot_ref sr{};rs_slot_view sv{};
        if(!slot_at(pr,s,sr,work.err)||!slot_view(sr,sv,work.err))return false;
        if(&output==static_cast<const backing*>(sr.owner_)->memory_)
          return fail(work.err,errc::invalid_graph,id,"RS fixed candidate output aliases a retained slot owner");
        if(sv.alternative_count!=1)
          return fail(work.err,errc::unsupported,id,"RS contextual joint alternatives cannot contain descendant choices");
      }
    }
  }
  return work.take(0);
}
bool rs_fold::envelope_inside_row(const rs_tree& global_classes,const rs_envelope_detail::query& data,
    uint64_t id,uint64_t class_id,uint64_t column,uint64_t stride,
    const buffer<rs_envelope_detail::message>& plane,rs_envelope_detail::cost_row& inside,
    rs_envelope_detail::meter& work) const noexcept {
  constexpr uint64_t infinity=rs_envelope_infinity;
  if(!work.take(0))return false;
  uint64_t cells{};
  if(!usable()||!global_classes.usable()||id>=data.nodes.size()||column>=stride||
     class_id>=global_classes.class_count()||!checked_mul(data.nodes.size(),stride,cells)||cells>plane.size())
    return fail(work.err,errc::invalid_graph,id,"RS envelope raw inside inputs are invalid");
  const auto& form=data.nodes[size_t(id)];
  if(form.pure_choice){
    // Direct raw-row callers do not own the tile's temporary raw plane. A
    // bounded postorder pass obtains the same exact row without recursion or
    // treating an OR as a physical attachment edge.
    buffer<rs_envelope_detail::cost_row> raw{data.memory,true};
    if(!work.take()||id==__UINT64_MAX__||id+1>__SIZE_MAX__||!raw.resize(size_t(id+1),work.err))return false;
    for(uint64_t n=0;n<=id;++n){
      if(!work.take())return false;
      if(data.nodes[size_t(n)].pure_choice){
        if(!choice_inside(data,n,0,1,raw.data(),raw[size_t(n)],work))return false;
      }else if(!envelope_inside_row(global_classes,data,n,class_id,column,stride,plane,raw[size_t(n)],work))return false;
    }
    inside=raw[size_t(id)];return true;
  }
  const auto finite_sum=[&](uint64_t a,uint64_t b,uint64_t& out) noexcept {
    if(a==infinity||b==infinity||!checked_add(a,b,out)||out==infinity)
      return fail(work.err,errc::overflow,0,"RS envelope finite cost overflows");
    return true;
  };
  const auto* cls=global_classes.class_info(class_id);
  if(!cls)return fail(work.err,errc::invalid_graph,class_id,"RS envelope global class mapping is invalid");
  for(unsigned state=0;state<4;++state)inside.cost[state]=infinity;
  if(form.logical_leaf!=__UINT64_MAX__){
    uint8_t allowed{};if(!mask(form.logical_leaf,cls->representative_site,allowed,work.err))return false;
    if(!allowed||allowed>15)return fail(work.err,errc::invalid_graph,form.logical_leaf,"RS envelope observation mask is invalid");
    for(unsigned state=0;state<4;++state)if(allowed&(1u<<state))inside.cost[state]=0;
  }else{
    for(uint64_t p=0;p<form.partition_count;++p){
      const auto& part=data.partitions[size_t(form.partitions_begin+p)];
      for(unsigned state=0;state<4;++state){
        uint64_t cost{};
        for(uint64_t s=0;s<part.slot_count;++s){
          const auto& choices=data.slots[size_t(part.slots_begin+s)];uint64_t best=infinity;
          for(uint64_t a=0;a<choices.child_count;++a){
            if(!work.take())return false;
            const auto child=data.children[size_t(choices.children_begin+a)];
            if(child>=data.nodes.size())return fail(work.err,errc::invalid_graph,id,"RS envelope child index is invalid");
            const auto& value=plane[size_t(child*stride+column)];uint64_t candidate{};
            if(!value.states||value.states>15||value.minimum==infinity)
              return fail(work.err,errc::invalid_graph,child,"RS envelope child message is unavailable");
            if(!finite_sum(value.minimum,uint64_t(!(value.states&(1u<<state))),candidate))return false;
            if(candidate<best)best=candidate;
          }
          if(!finite_sum(cost,best,cost))return false;
        }
        if(cost<inside.cost[state])inside.cost[state]=cost;
      }
    }
  }
  return true;
}
bool rs_fold::envelope_tile(const rs_tree& global_classes,const rs_envelope_detail::query& data,
    uint64_t first_class,uint64_t count,uint64_t stride,buffer<rs_envelope_detail::message>& plane,
    buffer<rs_envelope_detail::cost_row>& selected_inside,rs_envelope_detail::meter& work,
    uint64_t& node_class_cells) const noexcept {
  constexpr uint64_t infinity=rs_envelope_infinity;
  if(!work.take(0))return false;
  if(!usable()||!global_classes.usable()||data.nodes.empty()||data.order.size()!=data.nodes.size())
    return fail(work.err,errc::invalid_graph,0,"RS envelope tile inputs are unavailable");
  if(first_class>global_classes.class_count()||count>global_classes.class_count()-first_class||count>stride)
    return fail(work.err,errc::invalid_graph,first_class,"RS envelope class span is invalid");
  if(!count)return true;
  uint64_t cells{};
  if(!checked_mul(data.nodes.size(),stride,cells)||cells>__SIZE_MAX__)
    return fail(work.err,errc::overflow,0,"RS envelope tile cell span overflows");
  if(plane.size()<cells||selected_inside.size()<stride)
    return fail(work.err,errc::invalid_graph,0,"RS envelope tile buffers are too small");
  if(data.has_pure_choices){
    uint64_t raw_extent{};
    if(!checked_add(cells,stride,raw_extent)||raw_extent>__SIZE_MAX__)
      return fail(work.err,errc::overflow,0,"RS zero-edge choice raw plane overflows");
    if(!work.take()||!selected_inside.resize(size_t(raw_extent),work.err))return false;
  }
  for(uint64_t column=0;column<count;++column){
    if(!work.take())return false;
    for(unsigned state=0;state<4;++state)selected_inside[size_t(column)].cost[state]=infinity;
  }
  bool has_root{};
  for(const auto id:data.order){
    if(id>=data.nodes.size())return fail(work.err,errc::invalid_graph,id,"RS envelope postorder index is invalid");
    const auto& form=data.nodes[size_t(id)];has_root|=form.output_root;
    for(uint64_t column=0;column<count;++column){
      if(!work.take())return false;
      if(!checked_add(node_class_cells,1,node_class_cells))
        return fail(work.err,errc::overflow,id,"RS envelope cell counter overflows");
      rs_envelope_detail::cost_row inside{};
      if(form.pure_choice){
        if(!data.has_pure_choices)return fail(work.err,errc::invalid_graph,id,"RS zero-edge choice plane is unavailable");
        if(!choice_inside(data,id,column,stride,selected_inside.data()+size_t(stride),inside,work))return false;
      }else if(!envelope_inside_row(global_classes,data,id,first_class+column,column,stride,plane,inside,work))return false;
      if(data.has_pure_choices)selected_inside[size_t(stride+id*stride+column)]=inside;
      auto minimum=inside.cost[0];for(unsigned state=1;state<4;++state)if(inside.cost[state]<minimum)minimum=inside.cost[state];
      if(minimum==infinity)return fail(work.err,errc::invalid_graph,id,"RS envelope form has no allowed state");
      uint8_t states{};for(unsigned state=0;state<4;++state)if(inside.cost[state]==minimum)states|=uint8_t(1u<<state);
      plane[size_t(id*stride+column)]={minimum,states};
      if(form.output_root)for(unsigned state=0;state<4;++state)
        if(inside.cost[state]<selected_inside[size_t(column)].cost[state])selected_inside[size_t(column)].cost[state]=inside.cost[state];
    }
  }
  if(!has_root)return fail(work.err,errc::invalid_graph,0,"RS envelope tile has no selected root");
  return work.take(0);
}
} // namespace ogi_phylo
