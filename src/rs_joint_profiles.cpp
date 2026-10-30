#include "rs_joint_profiles.hpp"

namespace ogi_phylo::rs_joint_detail {
namespace {
bool finite_response(const rs_envelope_detail::message& value,error& err,uint64_t class_id) noexcept {
  if(!value.states||value.states>15||value.minimum==rs_envelope_infinity||
     (value.states!=15&&value.minimum==rs_envelope_infinity-1))
    return fail(err,errc::overflow,class_id,"RS profile attached response is not finite");
  return true;
}
}
bool response_dominates(const rs_envelope_detail::message& earlier,const rs_envelope_detail::message& later,
    bool& result,error& err,uint64_t class_id) noexcept {
  if(!finite_response(earlier,err,class_id)||!finite_response(later,err,class_id))return false;
  result=earlier.minimum<later.minimum||
    (earlier.minimum==later.minimum&&(later.states&earlier.states)==later.states);
  return true;
}

bool profiles::initialize(const rs_envelope_detail::query& grammar,const rs_envelope_detail::node& root,
    rs_envelope_detail::meter& work,rs_joint_metrics& report) noexcept {
  uint64_t slot_count{},alternative_count{};
  for(uint64_t p=0;p<root.partition_count;++p){
    if(!work.take())return false;
    const auto& part=grammar.partitions[size_t(root.partitions_begin+p)];
    if(!checked_add(slot_count,part.slot_count,slot_count))return fail(work.err,errc::overflow,p,"RS profile slot span overflows");
    for(uint64_t s=0;s<part.slot_count;++s){
      if(!work.take())return false;
      const auto count=grammar.slots[size_t(part.slots_begin+s)].child_count;
      if(!count||!checked_add(alternative_count,count,alternative_count))
        return fail(work.err,errc::overflow,s,"RS profile alternative span overflows");
    }
  }
  if(slot_count>__SIZE_MAX__||alternative_count>__SIZE_MAX__/2)
    return fail(work.err,errc::overflow,0,"RS profile scratch span overflows");
  size_t capacity=16;
  while(capacity<size_t(alternative_count)*2){
    if(capacity>__SIZE_MAX__/2)return fail(work.err,errc::overflow,0,"RS profile hash span overflows");
    capacity*=2;
  }
  if(!work.take(slot_count)||!slots.resize(size_t(slot_count),work.err)||
     !work.take(alternative_count)||!alternatives_.resize(size_t(alternative_count),work.err)||
     !work.take(capacity)||!index_.resize(capacity,work.err))return false;
  uint64_t next_slot{},next_alternative{};
  for(uint64_t p=0;p<root.partition_count;++p){
    if(!work.take())return false;
    const auto& part=grammar.partitions[size_t(root.partitions_begin+p)];
    for(uint64_t s=0;s<part.slot_count;++s,++next_slot){
      if(!work.take())return false;
      const auto& input=grammar.slots[size_t(part.slots_begin+s)];
      slots[size_t(next_slot)]={next_alternative,input.child_count,0,uint64_t(input.child_count==1)};
      if(input.child_count>1)report.profile_alternatives+=input.child_count;
      for(uint64_t a=0;a<input.child_count;++a,++next_alternative){
        if(!work.take())return false;
        auto& out=alternatives_[size_t(next_alternative)];
        out.child=grammar.children[size_t(input.children_begin+a)];out.slot=next_slot;out.ordinal=a;
        if(input.child_count==1){out.unresolved=false;out.keep=true;}
        memory_.note_copy(sizeof(uint64_t));
      }
    }
  }
  return work.take(0);
}

bool profiles::hash_tile(const rs_tree& observed,uint64_t first,uint64_t count,uint64_t stride,
    const buffer<rs_envelope_detail::message>& plane,rs_envelope_detail::meter& work,rs_joint_metrics& report) noexcept {
  for(auto& alternative:alternatives_){
    if(!work.take())return false;
    if(!alternative.unresolved)continue;
    for(uint64_t column=0;column<count;++column){
      if(!work.take())return false;
      const auto* cls=observed.class_info(first+column);
      const auto& value=plane[size_t(alternative.child*stride+column)];uint64_t weighted{};
      if(!cls||!cls->weight)
        return fail(work.err,errc::invalid_graph,first+column,"RS profile response is invalid");
      // Visit every originally multichoice input before equality/dominance can
      // discard it; a later counterexample must not hide an invalid response.
      if(!finite_response(value,work.err,first+column))return false;
      if(!checked_mul(value.minimum,cls->weight,weighted)||
         !checked_add(alternative.baseline,weighted,alternative.baseline))
        return fail(work.err,errc::overflow,first+column,"RS profile weighted baseline overflows");
      alternative.hash=(alternative.hash^value.states)*1099511628211ULL;
      ++report.profile_hash_cells;
    }
  }
  return true;
}

bool profiles::begin_equality(bool force_collisions,bool& compare,rs_envelope_detail::meter& work) noexcept {
  compare=false;
  for(auto& entry:index_){if(!work.take())return false;entry=0;}
  for(size_t id=0;id<alternatives_.size();++id){
    if(!work.take())return false;
    auto& candidate=alternatives_[id];if(!candidate.unresolved)continue;
    if(force_collisions)candidate.hash=1;
    const auto hash=candidate.hash^(candidate.slot+0x9e3779b97f4a7c15ULL+(candidate.hash<<6)+(candidate.hash>>2));
    auto at=size_t(hash)&(index_.size()-1);
    for(;;){
      if(!work.take())return false;
      if(!index_[at]){index_[at]=uint64_t(id)+1;candidate.leader=id;candidate.best=id;break;}
      const auto leader=index_[at]-1;const auto& previous=alternatives_[size_t(leader)];
      if(previous.slot==candidate.slot&&previous.hash==candidate.hash){candidate.leader=leader;compare=true;break;}
      at=(at+1)&(index_.size()-1);
    }
    candidate.same=true;
  }
  return true;
}

bool profiles::compare_tile(uint64_t count,uint64_t stride,const buffer<rs_envelope_detail::message>& plane,
    rs_envelope_detail::meter& work,rs_joint_metrics& report) noexcept {
  for(size_t id=0;id<alternatives_.size();++id){
    if(!work.take())return false;
    auto& candidate=alternatives_[id];
    if(!candidate.unresolved||!candidate.same||candidate.leader==id)continue;
    const auto& leader=alternatives_[size_t(candidate.leader)];
    for(uint64_t column=0;column<count;++column){
      if(!work.take())return false;
      ++report.profile_comparisons;
      if(plane[size_t(candidate.child*stride+column)].states!=plane[size_t(leader.child*stride+column)].states){
        candidate.same=false;break;
      }
    }
  }
  return true;
}

bool profiles::end_equality(bool& remaining,rs_envelope_detail::meter& work,rs_joint_metrics& report) noexcept {
  remaining=false;
  // A successful all-class equality pass forms one exact group per leader.
  // Opposing class baselines are allowed: only the weighted sum B matters.
  for(size_t id=0;id<alternatives_.size();++id){
    if(!work.take())return false;
    const auto& candidate=alternatives_[id];if(!candidate.unresolved||!candidate.same)continue;
    auto& leader=alternatives_[size_t(candidate.leader)];const auto& best=alternatives_[size_t(leader.best)];
    if(candidate.baseline<best.baseline)leader.best=id;
  }
  for(size_t id=0;id<alternatives_.size();++id){
    if(!work.take())return false;
    auto& candidate=alternatives_[id];if(!candidate.unresolved)continue;
    if(!candidate.same){remaining=true;continue;}
    if(candidate.leader==id){
      alternatives_[size_t(candidate.best)].keep=true;++report.profile_groups;
      auto& slot=slots[size_t(candidate.slot)];
      if(++slot.retained_count>1)dominance_possible_=true;
    }
    candidate.unresolved=false;
  }
  return true;
}

bool profiles::begin_dominance(uint64_t classes,bool& compare,rs_envelope_detail::meter& work,
    rs_joint_metrics& report) noexcept {
  compare=false;
  if(!work.take())return false;
  if(dominance_active_||!classes)return fail(work.err,errc::invalid_graph,classes,"RS dominance round inputs are invalid");
  for(auto& candidate:alternatives_){
    if(!work.take())return false;
    if(candidate.unresolved)return fail(work.err,errc::invalid_graph,candidate.ordinal,"RS dominance requires complete equality");
    candidate.same=false;
  }
  for(const auto& slot:slots){
    if(!work.take())return false;
    uint64_t leader=__UINT64_MAX__;
    for(uint64_t a=0;a<slot.count;++a){
      if(!work.take())return false;
      const auto id=slot.first+a;auto& candidate=alternatives_[size_t(id)];
      if(!candidate.keep||candidate.dominance_done)continue;
      if(leader==__UINT64_MAX__){leader=id;candidate.dominance_done=true;continue;}
      candidate.leader=leader;candidate.same=true;++report.dominance_pairs;compare=true;
    }
  }
  if(!work.take(0))return false;
  dominance_classes_=classes;dominance_collected_=0;dominance_active_=compare;
  if(compare)++report.dominance_passes;
  return true;
}

bool profiles::dominance_tile(uint64_t first,uint64_t count,uint64_t stride,
    const buffer<rs_envelope_detail::message>& plane,rs_envelope_detail::meter& work,rs_joint_metrics& report) noexcept {
  if(!work.take())return false;
  if(!dominance_active_||first!=dominance_collected_||first>=dominance_classes_||!count||count>dominance_classes_-first||count>stride)
    return fail(work.err,errc::invalid_graph,first,"RS dominance tile is not the next class span");
  for(size_t id=0;id<alternatives_.size();++id){
    if(!work.take())return false;
    auto& candidate=alternatives_[id];if(!candidate.same)continue;
    if(!candidate.keep||candidate.leader>=id)return fail(work.err,errc::invalid_graph,id,"RS dominance leader is not earlier");
    const auto& leader=alternatives_[size_t(candidate.leader)];
    if(!leader.keep||leader.slot!=candidate.slot||leader.ordinal>=candidate.ordinal||
       leader.child>=plane.size()/stride||candidate.child>=plane.size()/stride)
      return fail(work.err,errc::invalid_graph,id,"RS dominance pair leaves its slot or tile");
    for(uint64_t column=0;column<count;++column){
      if(!work.take())return false;
      ++report.dominance_class_cells;bool dominates{};
      if(!response_dominates(plane[size_t(leader.child*stride+column)],plane[size_t(candidate.child*stride+column)],
          dominates,work.err,first+column))return false;
      if(!dominates){candidate.same=false;break;}
    }
  }
  if(!work.take(0))return false;
  dominance_collected_+=count;return true;
}

bool profiles::end_dominance(rs_envelope_detail::meter& work,rs_joint_metrics& report) noexcept {
  if(!work.take())return false;
  if(!dominance_active_||dominance_collected_!=dominance_classes_)
    return fail(work.err,errc::invalid_graph,dominance_collected_,"RS dominance comparison has not covered every class");
  // Admit the complete commit scan and poll before any removal. Its fixed
  // earlier leaders are kept; no fallible operation remains in the commit.
  if(!work.take(alternatives_.size())||!work.take(0))return false;
  for(auto& candidate:alternatives_)if(candidate.same){
    candidate.keep=false;--slots[size_t(candidate.slot)].retained_count;++report.dominance_removed;
  }
  dominance_active_=false;return true;
}

bool profiles::finish(rs_envelope_detail::meter& work,rs_joint_metrics& report) noexcept {
  if(dominance_active_)return fail(work.err,errc::invalid_graph,dominance_collected_,"RS dominance round is unfinished");
  if(!work.take(alternatives_.size())||!survivors.reserve(alternatives_.size(),work.err))return false;
  for(auto& slot:slots){
    if(!work.take())return false;
    slot.retained_begin=survivors.size();uint64_t retained{};
    for(uint64_t a=0;a<slot.count;++a){
      if(!work.take())return false;
      const auto& alternative=alternatives_[size_t(slot.first+a)];
      if(alternative.unresolved)return fail(work.err,errc::invalid_graph,a,"RS profile equality is unfinished");
      if(!alternative.keep)continue;
      if(!survivors.push(alternative.ordinal,work.err))return false;
      memory_.note_copy(sizeof(uint64_t));++retained;
    }
    if(!retained||retained!=slot.retained_count)return fail(work.err,errc::invalid_graph,slot.first,"RS profile survivor count is invalid");
  }
  report.profile_removed=report.profile_alternatives-report.profile_groups;
  // Only the canonical survivor ordinal lists are needed by product scoring.
  alternatives_=buffer<profile_alternative>{memory_,true};index_=buffer<uint64_t>{memory_,true};
  return work.take(0);
}
} // namespace ogi_phylo::rs_joint_detail
