#include "attempt_fault.hpp"
// The spelling comes from the public declaration, not a producer/binary probe.
extern "C" bool attempt372_real_score(const ogi_phylo::rs_fold*,ogi_phylo::rs_limits,ogi_phylo::rs_score_metrics&,ogi_phylo::error&,ogi_phylo::memory_budget*) noexcept
 asm("__real__ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE");
extern "C" bool attempt372_wrap_score(const ogi_phylo::rs_fold*,ogi_phylo::rs_limits,ogi_phylo::rs_score_metrics&,ogi_phylo::error&,ogi_phylo::memory_budget*) noexcept
 asm("__wrap__ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE");
extern "C" bool attempt372_wrap_score(const ogi_phylo::rs_fold* self,ogi_phylo::rs_limits limits,ogi_phylo::rs_score_metrics& m,ogi_phylo::error& e,ogi_phylo::memory_budget* memory) noexcept {
 auto& c=attempt372_fault::current;
 if(c.armed&&++c.scores==c.refuse){c.hit=true;m={};e={ogi_phylo::errc::resource_limit,c.scores,"App372 ORIGINAL public whole-score refusal"};return false;}
 return attempt372_real_score(self,limits,m,e,memory);
}
