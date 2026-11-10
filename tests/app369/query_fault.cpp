#include "query_fault.hpp"
// The public, unchanged const score ABI spelling is inherited from the
// completed App368 original, never read from an executable or producer body.
extern "C" bool app369_real_score(const ogi_phylo::rs_fold*,ogi_phylo::rs_limits,ogi_phylo::rs_score_metrics&,ogi_phylo::error&,ogi_phylo::memory_budget*) noexcept
 asm("__real__ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE");
extern "C" bool app369_wrap_score(const ogi_phylo::rs_fold*,ogi_phylo::rs_limits,ogi_phylo::rs_score_metrics&,ogi_phylo::error&,ogi_phylo::memory_budget*) noexcept
 asm("__wrap__ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE");
extern "C" bool app369_wrap_score(const ogi_phylo::rs_fold* self,ogi_phylo::rs_limits limits,ogi_phylo::rs_score_metrics& m,ogi_phylo::error& e,ogi_phylo::memory_budget* memory)noexcept{
 auto& p=app369::fault::current;const bool active=p.armed;uint64_t ordinal{};
 if(active){ordinal=++p.scores;if(p.cancellation&&ordinal==p.cancel_score)p.cancellation->request_stop();if(ordinal==p.refuse_score){m={};e={ogi_phylo::errc::resource_limit,ordinal,"App369 original whole-score refusal"};return false;}}
 const bool ok=app369_real_score(self,limits,m,e,memory);
 if(active){p.score_work=app369::add(p.score_work,m.work);if(ok&&m.completed){++p.completed;if(ordinal==p.change_ua_score)++m.ua_score;}}
 return ok;
}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t bytes){auto& p=app369::fault::current;if(p.armed){const auto ordinal=++p.allocations;if(ordinal==p.fail_allocation){p.allocation_hit=true;return nullptr;}}return __real_malloc(bytes);}
