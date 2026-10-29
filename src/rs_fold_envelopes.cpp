#include "rs_fold_internal.hpp"

namespace ogi_phylo {
bool rs_fold::envelopes(memory_budget& query,rs_envelope_limits limits,buffer<rs_envelope_row>& rows,
    rs_envelope_metrics& report,error& err) const noexcept {
  report={};
  if(!usable()){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS envelopes need a ready fold");}
  if(&query==storage_->memory_||&query==storage_->observation_owner_->memory_){report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS envelopes need private query storage");}
  const auto& observed=observations();report.classes=observed.class_count();report.sites=observed.site_count();
  report.logical_leaves=observed.leaf_count();
  const auto take=[&](uint64_t count) noexcept {
    if(limits.cancellation.stop_requested()){report.cancelled=true;return fail(err,errc::resource_limit,report.work,"RS envelopes cancelled");}
    if(count>limits.work.max_work-report.work)return fail(err,errc::resource_limit,report.work,"RS envelope work limit reached");
    report.work+=count;return true;
  };
  buffer<rs_envelope_row> ready{query};
  const bool completed=[&]() noexcept {
    if(!take(1))return false;
    if(!limits.tile_classes)return fail(err,errc::invalid_graph,0,"RS envelope tile width must be positive");
    if(report.classes>limits.max_classes)return fail(err,errc::resource_limit,report.classes,"RS envelope class limit reached");
    struct query_node {rs_form_ref ref{};uint64_t logical_leaf{__UINT64_MAX__};
      uint64_t partitions_begin{},partition_count{},children_begin{},child_count{};};
    struct query_slot {uint64_t children_begin{},child_count{};};
    buffer<query_node> nodes{query,true};buffer<rs_fold_partition> partitions{query,true};
    buffer<query_slot> slots{query,true};buffer<uint64_t> children{query,true},index{query,true};
    const auto hash_ref=[&](rs_form_ref ref) noexcept -> uint64_t {
      if(storage_->force_collisions_)return 1;
      const uint64_t hash=uint64_t(reinterpret_cast<uintptr_t>(ref.owner_));
      return hash^(ref.id_+0x9e3779b97f4a7c15ULL+(hash<<6)+(hash>>2));
    };
    const auto grow=[&]() noexcept {
      if(index.size()>__SIZE_MAX__/2)return fail(err,errc::overflow,0,"RS envelope memo capacity overflows");
      const auto capacity=index.empty()?size_t{32}:index.size()*2;buffer<uint64_t> next{query,true};
      if(!next.resize(capacity,err))return false;
      for(size_t id=0;id<nodes.size();++id){auto slot=size_t(hash_ref(nodes[id].ref))&(capacity-1);
        for(;;){if(!take(1))return false;
        ++report.memo_probes;if(!next[slot])break;slot=(slot+1)&(capacity-1);}
        next[slot]=id+1;}
      index=static_cast<buffer<uint64_t>&&>(next);return true;
    };
    const auto identify=[&](rs_form_ref ref,uint64_t& out) noexcept {
      const auto* owner=static_cast<const backing*>(ref.owner_);
      if(!owner||!owner->ready_)return fail(err,errc::invalid_graph,0,"RS envelope form owner is invalid");
      if(&query==owner->memory_)return fail(err,errc::invalid_graph,0,"RS envelope query aliases a retained form owner");
      if(index.empty()||nodes.size()>=index.size()/2)if(!grow())return false;
      auto slot=size_t(hash_ref(ref))&(index.size()-1);
      while(index[slot]){if(!take(1))return false;
      ++report.memo_probes;const auto id=index[slot]-1;
        if(nodes[size_t(id)].ref==ref){out=id;++report.memo_hits;return true;}slot=(slot+1)&(index.size()-1);}
      if(!take(1))return false;
      ++report.memo_probes;
      out=nodes.size();if(!nodes.push({ref},err))return false;
      index[slot]=out+1;
      query.note_copy(sizeof(rs_form_ref));
      report.reachable_forms=nodes.size();return true;
    };
    uint64_t root{};if(!identify(root_form(),root))return false;
    // Snapshot only reachable records once. Stable integer IDs survive scratch
    // growth; no borrowed record pointer is kept across memo insertion.
    for(size_t id=0;id<nodes.size();++id){
      if(!take(1))return false;
      const auto ref=nodes[id].ref;rs_form_view view{};
      if(!form_view(ref,view,err))return false;
      query_node current{ref,view.logical_leaf,partitions.size(),view.partition_count,children.size(),0};
      if(view.logical_leaf!=__UINT64_MAX__&&view.partition_count)
        return fail(err,errc::invalid_graph,id,"RS envelope leaf has alternative partitions");
      if(view.logical_leaf==__UINT64_MAX__&&!view.partition_count)
        return fail(err,errc::invalid_graph,id,"RS envelope inner form has no partition");
      for(uint64_t p=0;p<view.partition_count;++p){
        if(!take(1))return false;
        rs_partition_ref pr{};rs_partition_view pv{};
        if(!partition_at(ref,p,pr,err)||!partition_view(pr,pv,err))return false;
        if(&query==static_cast<const backing*>(pr.owner_)->memory_)
          return fail(err,errc::invalid_graph,id,"RS envelope query aliases a retained partition owner");
        if(!pv.slot_count)return fail(err,errc::invalid_graph,id,"RS envelope partition has no slots");
        const auto begin=slots.size();
        for(uint64_t s=0;s<pv.slot_count;++s){
          if(!take(1))return false;
          rs_slot_ref sr{};rs_slot_view sv{};
          if(!slot_at(pr,s,sr,err)||!slot_view(sr,sv,err))return false;
          if(&query==static_cast<const backing*>(sr.owner_)->memory_)
            return fail(err,errc::invalid_graph,id,"RS envelope query aliases a retained slot owner");
          if(!sv.alternative_count)return fail(err,errc::invalid_graph,id,"RS envelope slot has no alternative");
          const auto first=children.size();
          for(uint64_t a=0;a<sv.alternative_count;++a){
            if(!take(1))return false;
            rs_form_ref child{};uint64_t child_id{};
            if(!alternative_at(sr,a,child,err)||!identify(child,child_id)||!children.push(child_id,err))return false;
            report.alternatives=children.size();
          }
          if(!slots.push({first,sv.alternative_count},err))return false;
          report.slots=slots.size();
        }
        if(!partitions.push({begin,pv.slot_count},err))return false;
        report.partitions=partitions.size();
      }
      current.child_count=children.size()-current.children_begin;nodes[id]=current;
    }
    struct frame {uint64_t node{},next{};};
    buffer<uint8_t> colors{query,true};buffer<frame> stack{query,true};buffer<uint64_t> order{query,true};
    if(!colors.resize(nodes.size(),err)||!stack.push({root,0},err)||!order.reserve(nodes.size(),err))return false;
    colors[size_t(root)]=1;
    while(!stack.empty()){
      if(!take(1))return false;
      auto& active=stack[stack.size()-1];const auto& node=nodes[size_t(active.node)];
      if(active.next<node.child_count){
        const auto child=children[size_t(node.children_begin+active.next++)];
        if(colors[size_t(child)]==1)return fail(err,errc::invalid_graph,child,"RS envelope grammar has a cycle");
        if(!colors[size_t(child)]){colors[size_t(child)]=1;if(!stack.push({child,0},err))return false;}
      }else{
        colors[size_t(active.node)]=2;if(!order.push(active.node,err))return false;
        stack.pop();
      }
    }
    if(order.size()!=nodes.size())return fail(err,errc::invalid_graph,0,"RS envelope reachable preparation is incomplete");
    const auto width=report.classes<limits.tile_classes?report.classes:limits.tile_classes;
    if(!width)return fail(err,errc::invalid_graph,0,"RS envelope observation domain has no classes");
    struct message {uint64_t minimum{};uint8_t states{};};
    uint64_t cells{};
    if(!checked_mul(nodes.size(),width,cells)||cells>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"RS envelope tile cell count overflows");
    buffer<message> messages{query,true};if(!messages.resize(size_t(cells),err))return false;
    report.max_tile_classes=width;
    if(limits.retain_rows){
      if(report.classes>__SIZE_MAX__)return fail(err,errc::overflow,0,"RS envelope root row span overflows");
      if(!ready.resize(size_t(report.classes),err))return false;
    }
    uint64_t relaxed_total{},inside_relaxation{},reference_adjustment{};
    const auto add_finite=[&](uint64_t a,uint64_t b,uint64_t& out) noexcept {
      if(a==rs_envelope_infinity||b==rs_envelope_infinity||!checked_add(a,b,out)||out==rs_envelope_infinity)
        return fail(err,errc::overflow,0,"RS envelope finite cost overflows");
      return true;
    };
    for(uint64_t first=0;first<report.classes;){
      if(!take(1))return false;
      ++report.tiles;
      const auto remaining=report.classes-first;const auto count=remaining<width?remaining:width;
      for(const auto id:order){const auto& node=nodes[size_t(id)];
        for(uint64_t column=0;column<count;++column){
          if(!take(1))return false;
          ++report.node_class_cells;
          const auto class_id=first+column;const auto* cls=observed.class_info(class_id);
          if(!cls)return fail(err,errc::invalid_graph,class_id,"RS envelope class mapping is invalid");
          uint64_t inside[4]{rs_envelope_infinity,rs_envelope_infinity,rs_envelope_infinity,rs_envelope_infinity};
          if(node.logical_leaf!=__UINT64_MAX__){
            uint8_t allowed{};if(!mask(node.logical_leaf,cls->representative_site,allowed,err))return false;
            if(!allowed||allowed>15)return fail(err,errc::invalid_graph,node.logical_leaf,"RS envelope observation mask is invalid");
            for(unsigned state=0;state<4;++state)if(allowed&(1u<<state))inside[state]=0;
          }else{
            for(uint64_t p=0;p<node.partition_count;++p){const auto& part=partitions[size_t(node.partitions_begin+p)];
              for(unsigned state=0;state<4;++state){uint64_t cost{};
                for(uint64_t s=0;s<part.slot_count;++s){const auto& slot=slots[size_t(part.slots_begin+s)];uint64_t best=rs_envelope_infinity;
                  for(uint64_t a=0;a<slot.child_count;++a){
                    if(!take(1))return false;
                    const auto child=children[size_t(slot.children_begin+a)];
                    const auto& value=messages[size_t(child*width+column)];uint64_t candidate{};
                    if(!value.states)return fail(err,errc::invalid_graph,child,"RS envelope child response is unavailable");
                    if(!add_finite(value.minimum,uint64_t(!(value.states&(1u<<state))),candidate))return false;
                    if(candidate<best)best=candidate;
                  }
                  if(!add_finite(cost,best,cost))return false;
                }
                if(cost<inside[state])inside[state]=cost;
              }
            }
          }
          auto minimum=inside[0];for(unsigned state=1;state<4;++state)if(inside[state]<minimum)minimum=inside[state];
          if(minimum==rs_envelope_infinity)return fail(err,errc::invalid_graph,id,"RS envelope form has no allowed state");
          uint8_t states{};for(unsigned state=0;state<4;++state)if(inside[state]==minimum)states|=uint8_t(1u<<state);
          messages[size_t(id*width+column)]={minimum,states};
          if(id==root){
            rs_envelope_row row{};row.class_id=class_id;row.representative_site=cls->representative_site;
            row.weight=cls->weight;row.reference=cls->reference;
            for(unsigned state=0;state<4;++state){row.inside[state]=inside[state];
              if(!add_finite(minimum,uint64_t(!(states&(1u<<state))),row.message[state]))return false;}
            uint64_t weighted{},weighted_inside{},weighted_adjustment{};
            if(!checked_mul(row.message[row.reference],row.weight,weighted)||!checked_mul(minimum,row.weight,weighted_inside)||
               !checked_mul(row.message[row.reference]-minimum,row.weight,weighted_adjustment)||
               !checked_add(relaxed_total,weighted,relaxed_total)||!checked_add(inside_relaxation,weighted_inside,inside_relaxation)||
               !checked_add(reference_adjustment,weighted_adjustment,reference_adjustment))
              return fail(err,errc::overflow,class_id,"RS envelope weighted relaxation overflows");
            if(limits.retain_rows){ready[size_t(class_id)]=row;query.note_copy(sizeof(rs_envelope_row));}
            ++report.classes_completed;
          }
        }
      }
      first+=count;
    }
    if(!take(0))return false;
    report.relaxed_total=relaxed_total;report.inside_relaxation=inside_relaxation;
    report.reference_closure_adjustment=reference_adjustment;
    return true;
  }();
  report.completed=completed;report.status=completed?rs_status::complete:
    err.code==errc::resource_limit?rs_status::incomplete:err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
  if(completed){if(limits.retain_rows)rows=static_cast<buffer<rs_envelope_row>&&>(ready);else rows.clear();report.rows_retained=limits.retain_rows;}
  return completed;
}
} // namespace ogi_phylo
