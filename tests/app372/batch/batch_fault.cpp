#include "batch_fault.hpp"
// ABI spelling derives only from the public declaration, not a binary probe.
extern "C" bool batch372_real_score(const ogi_phylo::rs_fold*,ogi_phylo::rs_limits,ogi_phylo::rs_score_metrics&,ogi_phylo::error&,ogi_phylo::memory_budget*) noexcept
 asm("__real__ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE");
extern "C" bool batch372_wrap_score(const ogi_phylo::rs_fold*,ogi_phylo::rs_limits,ogi_phylo::rs_score_metrics&,ogi_phylo::error&,ogi_phylo::memory_budget*) noexcept
 asm("__wrap__ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE");
extern "C" bool batch372_wrap_score(const ogi_phylo::rs_fold* self,ogi_phylo::rs_limits limits,ogi_phylo::rs_score_metrics& m,ogi_phylo::error& e,ogi_phylo::memory_budget* memory) noexcept{
 auto& c=batch372_fault::current;const bool armed=c.armed;const auto ordinal=armed?++c.scores:0;
 if(armed&&c.stop&&ordinal==c.cancel_before)c.stop->request_stop();
 if(armed&&ordinal==c.refuse_score){m={};e={ogi_phylo::errc::resource_limit,ordinal,"App372 original whole verifier refusal"};return false;}
 const bool ok=batch372_real_score(self,limits,m,e,memory);if(armed&&ok&&m.completed){++c.completed;if(c.stop&&ordinal==c.cancel_after)c.stop->request_stop();}return ok;
}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t bytes){auto& c=batch372_fault::current;if(c.armed&&(c.track_allocations||c.fail_allocation)&&++c.allocations==c.fail_allocation){c.allocation_hit=true;return nullptr;}return __real_malloc(bytes);}
