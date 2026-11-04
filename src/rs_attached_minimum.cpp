#include "rs_attached_minimum.hpp"
#include "rs_envelope_internal.hpp"
#include "rs_context_internal.hpp"

namespace ogi_phylo::rs_joint_detail {
bool attached_minimum::add(const rs_envelope_detail::message& value,error& err,ogi::uint64_t class_id) noexcept {
  // The greatest response is m for mask15, otherwise m+1. Reserved infinity
  // must stay invalid even in a losing input or before a union becomes mask15.
  if(!value.states||value.states>15||value.minimum==rs_envelope_infinity||
     (value.states!=15&&value.minimum==rs_envelope_infinity-1))
    return fail(err,errc::overflow,class_id,"RS attached response is not finite");
  if(!states_||value.minimum<minimum_){minimum_=value.minimum;states_=value.states;}
  else if(value.minimum==minimum_)states_=ogi::uint8_t(states_|value.states);
  return true;
}

bool attached_minimum::finish(rs_envelope_detail::message& out,error& err,ogi::uint64_t class_id) const noexcept {
  if(!states_)return fail(err,errc::invalid_graph,class_id,"RS attached minimum has no input");
  out={minimum_,states_};return true;
}

namespace {
enum class state_zero_status : ogi::uint8_t { finite, invalid_response, overflow };
inline state_zero_status state_zero_response(rs_context_detail::message value) noexcept {
  // Losing-state overflows follow every operand's state0 checks.
  constexpr auto infinity=rs_envelope_infinity;
  if(!value.states||value.states>15||value.minimum==infinity)
    return state_zero_status::invalid_response;
  if(value.minimum==infinity-1&&!(value.states&1))
    return state_zero_status::overflow;
  return state_zero_status::finite;
}
} // namespace

attached_pair_result combine_two_attached(const rs_context_detail::message first,
    const rs_context_detail::message second) noexcept {
  constexpr auto infinity=rs_envelope_infinity;
  // Preserve state0's operand order: a response overflow precedes a later
  // malformed operand, while both responses precede the checked sum.
  const auto first_status=state_zero_response(first);
  if(first_status!=state_zero_status::finite)
    return {first_status==state_zero_status::invalid_response?
      attached_pair_status::invalid_response:attached_pair_status::overflow,0,0,0};
  const auto second_status=state_zero_response(second);
  if(second_status!=state_zero_status::finite)
    return {second_status==state_zero_status::invalid_response?
      attached_pair_status::invalid_response:attached_pair_status::overflow,0,0,0};
  ogi::uint64_t base{};
  if(!checked_add(first.minimum,second.minimum,base)||base==infinity)
    return {attached_pair_status::overflow,0,0,0};
  const auto intersection=ogi::uint8_t(first.states&second.states);
  const auto united=ogi::uint8_t(first.states|second.states);
  // A state misses at least1 or2 masks outside intersection or union.
  // Check every losing state's finite sum before deriving the attachment.
  const auto room=infinity-1-base;
  if(room<2){
    const auto bad=ogi::uint8_t((room?~united:~intersection)&15);
    if(bad){
      const auto state=ogi::uint8_t(bad&1?0:bad&2?1:bad&4?2:3);
      return {attached_pair_status::overflow,state,0,0};
    }
  }
  return {attached_pair_status::matched,4,base+ogi::uint64_t(!intersection),
    intersection?intersection:united};
}

attached_triple_result minimum_three_attached(const rs_context_detail::message first,
    const rs_context_detail::message second,const rs_context_detail::message third) noexcept {
  constexpr auto infinity=rs_envelope_infinity;
  // State0 checks each response before advancing to the next operand or sums.
  // In particular, its overflow must still precede a later malformed operand.
  const auto first_status=state_zero_response(first);
  if(first_status!=state_zero_status::finite)
    return {first_status==state_zero_status::invalid_response?
      attached_triple_status::invalid_response:attached_triple_status::overflow,0,0};
  const auto second_status=state_zero_response(second);
  if(second_status!=state_zero_status::finite)
    return {second_status==state_zero_status::invalid_response?
      attached_triple_status::invalid_response:attached_triple_status::overflow,0,0};
  const auto third_status=state_zero_response(third);
  if(third_status!=state_zero_status::finite)
    return {third_status==state_zero_status::invalid_response?
      attached_triple_status::invalid_response:attached_triple_status::overflow,0,0};
  ogi::uint64_t pair{},base{};
  if(!checked_add(first.minimum,second.minimum,pair)||!checked_add(pair,third.minimum,base)||base==infinity)
    return {attached_triple_status::overflow,0,0};
  const auto united=ogi::uint8_t(first.states|second.states|third.states);
  const auto paired=ogi::uint8_t((first.states&second.states)|(first.states&third.states)|(second.states&third.states));
  const auto triple=ogi::uint8_t(first.states&second.states&third.states);
  // A state misses at least1,2,3 masks outside triple, paired, united,
  // respectively. Preserve finite losing states as well as the minimum.
  const auto room=infinity-1-base;
  if(room<3){
    const auto bad=ogi::uint8_t((room==2?~united:room==1?~paired:~triple)&15);
    if(bad){
      const auto state=ogi::uint8_t(bad&1?0:bad&2?1:bad&4?2:3);
      return {attached_triple_status::overflow,state,0};
    }
  }
  // Every state sum is finite, hence so is the best state's0..2 penalty.
  const ogi::uint64_t penalty=triple?0:paired?1:2;
  return {attached_triple_status::matched,4,base+penalty};
}
} // namespace ogi_phylo::rs_joint_detail
