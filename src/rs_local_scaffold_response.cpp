#include "rs_local_scaffold_response_internal.hpp"

namespace ogi_phylo::rs_local_scaffold_detail {
using rs_context_detail::cost_row;
using rs_context_detail::meter;
using rs_context_detail::sum_cost;
bool attached(const cost_row& row,unsigned state,uint64_t& result,meter& work) noexcept {
  result=none;
  for(unsigned from=0;from<4;++from){uint64_t cost{};
    if(!work.take()||!sum_cost(row.cost[from],uint64_t(from!=state),cost,work.err))return false;
    if(cost<result)result=cost;
  }
  return true;
}
bool joined(const cost_row& a,const cost_row& b,cost_row& out,meter& work) noexcept {
  for(unsigned state=0;state<4;++state){uint64_t x{},y{};
    if(!attached(a,state,x,work)||!attached(b,state,y,work)||!sum_cost(x,y,out.cost[state],work.err))return false;
  }
  return true;
}
bool weighted(uint64_t fixed,uint64_t open,uint64_t baseline,uint64_t weight,score& out,meter& work) noexcept {
  if(fixed==none||open==none||open>fixed||fixed-open>1)
    return fail(work.err,errc::invalid_graph,0,"scaffold fixed/free closure differs");
  uint64_t total{},ua{},raw{};
  if(!work.take(2)||!checked_add(fixed,baseline,raw)||!checked_mul(raw,weight,total)||
     !checked_mul(fixed-open,weight,ua)||!checked_add(out.total,total,total)||!checked_add(out.ua,ua,ua))
    return work.err.code!=errc::none?false:fail(work.err,errc::overflow,0,"scaffold weighted objective overflows");
  out={total,ua};return true;
}
}
