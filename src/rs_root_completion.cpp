#include "rs_root_completion.hpp"

namespace ogi_phylo::rs_joint_detail {
bool root_completion::prepare(uint64_t classes,uint64_t width,rs_envelope_detail::meter& work,rs_joint_metrics& report) noexcept {
  const auto begin=work.work,bytes=memory_.scratch_current();
  const bool prepared=[&]() noexcept {
    if(!work.take())return false;
    if(classes_||!classes||!width||width>classes)
      return fail(work.err,errc::invalid_graph,0,"RS completion summary inputs are invalid");
    classes_=classes;width_=width;tiles_=classes/width+uint64_t(classes%width!=0);
    uint64_t count{};
    if(!checked_add(tiles_,1,count)||count>__SIZE_MAX__)
      return fail(work.err,errc::overflow,0,"RS completion summary span overflows");
    if(!work.take(count)||!prefix_.resize(size_t(count),work.err))return false;
    report.completion_capacity_tiles=tiles_;
    report.completion_capacity_bytes=memory_.scratch_current()-bytes;
    return work.take(0);
  }();
  report.completion_prepare_work+=work.work-begin;
  return prepared;
}

bool root_completion::collect_seed_tile(const rs_envelope_detail::query& grammar,const rs_tree& observed,
    uint64_t first,uint64_t count,uint64_t stride,const buffer<rs_envelope_detail::message>& plane,
    rs_envelope_detail::meter& work,rs_joint_metrics& report) noexcept {
  const auto begin=work.work;
  const bool collected=[&]() noexcept {
    if(!work.take())return false;
    uint64_t cells{};
    if(ready_||!classes_||observed.class_count()!=classes_||stride!=width_||first!=collected_||first>=classes_||first%width_||
       count!=(classes_-first<width_?classes_-first:width_)||grammar.nodes.empty()||
       !checked_mul(grammar.nodes.size(),stride,cells)||cells>plane.size())
      return fail(work.err,errc::invalid_graph,first,"RS completion seed tile geometry changed");
    const auto& root=grammar.nodes[0];
    if(root.logical_leaf!=__UINT64_MAX__||!root.output_root||!root.partition_count||
       root.partitions_begin>grammar.partitions.size()||root.partition_count>grammar.partitions.size()-root.partitions_begin)
      return fail(work.err,errc::invalid_graph,0,"RS completion needs the declared raw root");
    uint64_t weighted_tile{};
    for(uint64_t column=0;column<count;++column){
      if(!work.take())return false;
      const auto* cls=observed.class_info(first+column);
      if(!cls||cls->reference>3||!cls->weight)
        return fail(work.err,errc::invalid_graph,first+column,"RS completion class is invalid");
      uint64_t minimum=rs_envelope_infinity;
      for(uint64_t p=0;p<root.partition_count;++p){
        if(!work.take())return false;
        const auto& part=grammar.partitions[size_t(root.partitions_begin+p)];
        if(!part.slot_count||part.slots_begin>grammar.slots.size()||part.slot_count>grammar.slots.size()-part.slots_begin)
          return fail(work.err,errc::invalid_graph,p,"RS completion raw partition is invalid");
        for(unsigned state=0;state<4;++state){
          uint64_t sum=uint64_t(state!=cls->reference);
          for(uint64_t s=0;s<part.slot_count;++s){
            const auto& slot=grammar.slots[size_t(part.slots_begin+s)];
            if(!slot.child_count||slot.children_begin>grammar.children.size()||slot.child_count>grammar.children.size()-slot.children_begin)
              return fail(work.err,errc::invalid_graph,s,"RS completion raw slot is invalid");
            uint64_t best=rs_envelope_infinity;
            for(uint64_t a=0;a<slot.child_count;++a){
              if(!work.take())return false;
              const auto child=grammar.children[size_t(slot.children_begin+a)];
              if(!child||child>=grammar.nodes.size())return fail(work.err,errc::invalid_graph,child,"RS completion root child is invalid");
              const auto& message=plane[size_t(child*stride+column)];uint64_t response{};
              if(!message.states||message.states>15||message.minimum==rs_envelope_infinity||
                 !checked_add(message.minimum,uint64_t(!(message.states&(1u<<state))),response)||response==rs_envelope_infinity)
                return fail(work.err,errc::overflow,first+column,"RS completion raw response overflows");
              if(response<best)best=response;
            }
            if(best==rs_envelope_infinity||!checked_add(sum,best,sum)||sum==rs_envelope_infinity)
              return fail(work.err,errc::overflow,first+column,"RS completion raw finite cost overflows");
          }
          if(sum<minimum)minimum=sum;
        }
      }
      uint64_t weighted{};
      if(minimum==rs_envelope_infinity||!checked_mul(minimum,cls->weight,weighted)||!checked_add(weighted_tile,weighted,weighted_tile))
        return fail(work.err,errc::overflow,first+column,"RS completion weighted class overflows");
      ++report.completion_classes;
    }
    const auto tile=first/width_;uint64_t next{};
    if(!checked_add(prefix_[size_t(tile)],weighted_tile,next))
      return fail(work.err,errc::overflow,first,"RS completion prefix sum overflows");
    if(!work.take(0))return false;
    prefix_[size_t(tile+1)]=next;collected_+=count;++report.completion_tiles;
    return true;
  }();
  report.completion_prepare_work+=work.work-begin;
  return collected;
}

bool root_completion::finish(uint64_t verified_seed,rs_envelope_detail::meter& work,rs_joint_metrics& report) noexcept {
  const auto begin=work.work;
  const bool finished=[&]() noexcept {
    if(!work.take())return false;
    if(ready_||!classes_||collected_!=classes_||prefix_.size()!=tiles_+1||prefix_[size_t(tiles_)]>verified_seed)
      return fail(work.err,errc::invalid_graph,collected_,"RS completion seed summary is not complete or admissible");
    if(!work.take(0))return false;
    ready_=true;report.completion_ready=true;report.completion_lower_bound=prefix_[size_t(tiles_)];
    return true;
  }();
  report.completion_prepare_work+=work.work-begin;
  return finished;
}

bool root_completion::complete(uint64_t processed,uint64_t conditioned,uint64_t verified_ub,uint64_t& lower,bool& cut,
    rs_envelope_detail::meter& work,rs_joint_metrics& report) noexcept {
  cut=false;lower=conditioned;
  if(!work.take())return false;
  if(!ready_||!processed||processed>=classes_||processed%width_)
    return fail(work.err,errc::invalid_graph,processed,"RS completion check needs a proper processed tile prefix");
  const auto tile=processed/width_;
  if(prefix_[size_t(tile)]>prefix_[size_t(tiles_)])return fail(work.err,errc::invalid_graph,tile,"RS completion prefix is not monotone");
  const auto tail=prefix_[size_t(tiles_)]-prefix_[size_t(tile)];
  if(!checked_add(conditioned,tail,lower))return fail(work.err,errc::overflow,processed,"RS completion bound overflows");
  if(!work.take(0))return false;
  if(lower<verified_ub)return true;
  uint64_t classes{},tiles{};
  if(!checked_add(report.bound_skipped_classes,classes_-processed,classes)||
     !checked_add(report.bound_skipped_tiles,tiles_-tile,tiles))
    return fail(work.err,errc::overflow,processed,"RS completion skipped counters overflow");
  report.bound_skipped_classes=classes;report.bound_skipped_tiles=tiles;++report.bound_early_completions;cut=true;
  return true;
}
} // namespace ogi_phylo::rs_joint_detail
