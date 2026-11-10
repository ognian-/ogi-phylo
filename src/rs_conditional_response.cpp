#include "rs_conditional_response_internal.hpp"

namespace ogi_phylo::rs_conditional_chart_detail::compact {
namespace {
constexpr uint64_t infinity=rs_envelope_infinity;

bool cell(meter& work,uint64_t& counter) noexcept {
  if(!work.take())return false;
  return checked_add(counter,1,counter)||
    fail(work.err,errc::overflow,0,"conditional response cell counter overflows");
}
bool step(meter& work,uint64_t& counter) noexcept {
  const auto before=work.work;
  const bool taken=work.take();
  if(!checked_add(counter,work.work-before,counter))
    return fail(work.err,errc::overflow,0,"conditional response WORK counter overflows");
  return taken;
}
bool valid(const message& value,meter& work) noexcept {
  return (value.minimum!=infinity&&value.states&&value.states<=15)||
    fail(work.err,errc::invalid_graph,0,"conditional response message is unavailable");
}
bool finite_sum(uint64_t a,uint64_t b,uint64_t& out,meter& work) noexcept {
  if(a==infinity||b==infinity||!checked_add(a,b,out)||out==infinity)
    return fail(work.err,errc::overflow,0,"conditional response finite cost overflows");
  return true;
}
message normalize(const uint64_t (&costs)[4]) noexcept {
  auto minimum=costs[0];
  for(unsigned state=1;state<4;++state)if(costs[state]<minimum)minimum=costs[state];
  uint8_t states{};
  for(unsigned state=0;state<4;++state)if(costs[state]==minimum)states|=uint8_t(1u<<state);
  return {minimum,states};
}
} // namespace

bool leaf(const rs_fold& carrier,uint64_t logical_leaf,uint64_t one_based_site,
    message& out,meter& work,uint64_t& cell_counter) noexcept {
  if(!cell(work,cell_counter))return false;
  uint8_t allowed{};
  if(!carrier.mask(logical_leaf,one_based_site,allowed,work.err))return false;
  if(!allowed||allowed>15)
    return fail(work.err,errc::invalid_graph,logical_leaf,"conditional response leaf mask is invalid");
  if(!work.take(0))return false;
  out={0,allowed};return true;
}

bool binary(const message& left,const message& right,message& out,meter& work,
    uint64_t& cell_counter) noexcept {
  if(!cell(work,cell_counter))return false;
  uint64_t costs[4];
  for(unsigned state=0;state<4;++state){
    uint64_t cost{};
    for(unsigned side=0;side<2;++side){
      if(!work.take())return false;
      const auto& child=side?right:left;
      if(!valid(child,work))return false;
      uint64_t candidate{};
      if(!finite_sum(child.minimum,uint64_t(!(child.states&(1u<<state))),candidate,work)||
         !finite_sum(cost,candidate,cost,work))return false;
    }
    costs[state]=cost;
  }
  const auto staged=normalize(costs);
  if(!work.take(0))return false;
  out=staged;return true;
}

bool encode(const message* forced,transfer& out,meter& work,response_metrics& report) noexcept {
  if(!forced)return fail(work.err,errc::invalid_graph,0,"conditional response basis is unavailable");
  uint64_t entries[16];auto minimum=infinity;
  for(unsigned outer=0;outer<4;++outer)for(unsigned hole=0;hole<4;++hole){
    if(!step(work,report.encoding_work))return false;
    const auto& top=forced[hole];
    if(!valid(top,work))return false;
    auto& entry=entries[outer*4+hole];
    if(!finite_sum(top.minimum,uint64_t(!(top.states&(1u<<outer))),entry,work))return false;
    if(entry<minimum)minimum=entry;
  }
  // Visit each row and column literally: global range alone is insufficient
  // for eliminating the hole's nonminimizing raw states during application.
  for(unsigned axis=0;axis<2;++axis)for(unsigned fixed=0;fixed<4;++fixed){
    auto low=infinity;uint64_t high{};
    for(unsigned varying=0;varying<4;++varying){
      if(!step(work,report.encoding_work))return false;
      const auto value=entries[axis?varying*4+fixed:fixed*4+varying];
      if(value<low)low=value;
      if(value>high)high=value;
    }
    if(high-low>1)
      return fail(work.err,errc::invalid_graph,fixed,"conditional transfer boundary range exceeds one");
  }
  uint64_t offsets{};
  for(unsigned index=0;index<16;++index){
    if(!step(work,report.encoding_work))return false;
    if(entries[index]<minimum||entries[index]-minimum>2)
      return fail(work.err,errc::invalid_graph,index,"conditional transfer residual is invalid");
    offsets|=(entries[index]-minimum)<<(2*index);
  }
  uint64_t encodes{};
  if(!checked_add(report.encodes,1,encodes))
    return fail(work.err,errc::overflow,0,"conditional transfer encode count overflows");
  if(!step(work,report.encoding_work))return false;
  out={minimum,offsets};report.encodes=encodes;return true;
}

bool apply(const transfer& value,const message& raw_child,message& out,meter& work,
    response_metrics& report) noexcept {
  if(!step(work,report.application_work))return false;
  if(value.minimum==infinity||(value.offsets>>32)||
     ((value.offsets&(value.offsets>>1))&uint64_t(0x55555555u)))
    return fail(work.err,errc::invalid_graph,0,"conditional transfer record is invalid");
  if(!valid(raw_child,work))return false;
  uint64_t costs[4];
  for(unsigned outer=0;outer<4;++outer){
    auto best=infinity;
    for(unsigned hole=0;hole<4;++hole)if(raw_child.states&(1u<<hole)){
      if(!step(work,report.application_work))return false;
      const auto offset=(value.offsets>>(2*(outer*4+hole)))&3u;
      uint64_t candidate{};
      if(!finite_sum(value.minimum,offset,candidate,work))return false;
      if(candidate<best)best=candidate;
    }
    if(!step(work,report.application_work)||!finite_sum(raw_child.minimum,best,costs[outer],work))return false;
  }
  uint64_t applications{};
  if(!checked_add(report.applications,1,applications))
    return fail(work.err,errc::overflow,0,"conditional transfer application count overflows");
  if(!step(work,report.application_work))return false;
  const auto staged=normalize(costs);auto high=costs[0];
  for(unsigned state=1;state<4;++state)if(costs[state]>high)high=costs[state];
  if(high-staged.minimum>1)
    return fail(work.err,errc::invalid_graph,0,"conditional transfer output range exceeds one");
  out=staged;report.applications=applications;return true;
}
} // namespace ogi_phylo::rs_conditional_chart_detail::compact
