#include "attempt_fault.hpp"
// The spelling comes from the public declaration, not a producer/binary probe.
extern "C" bool attempt372_real_score(const matsen::rs_fold*,matsen::rs_limits,matsen::rs_score_metrics&,matsen::error&,matsen::memory_budget*) noexcept
 asm("__real__ZNK6matsen7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE");
extern "C" bool attempt372_wrap_score(const matsen::rs_fold*,matsen::rs_limits,matsen::rs_score_metrics&,matsen::error&,matsen::memory_budget*) noexcept
 asm("__wrap__ZNK6matsen7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE");
extern "C" bool attempt372_wrap_score(const matsen::rs_fold* self,matsen::rs_limits limits,matsen::rs_score_metrics& m,matsen::error& e,matsen::memory_budget* memory) noexcept {
 auto& c=attempt372_fault::current;
 if(c.armed&&++c.scores==c.refuse){c.hit=true;m={};e={matsen::errc::resource_limit,c.scores,"App372 ORIGINAL public whole-score refusal"};return false;}
 return attempt372_real_score(self,limits,m,e,memory);
}
