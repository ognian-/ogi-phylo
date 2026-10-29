#include "rs_attached_minimum.hpp"
#include "rs_envelope_internal.hpp"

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
} // namespace ogi_phylo::rs_joint_detail
