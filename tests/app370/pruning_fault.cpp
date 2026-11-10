#include "pruning_fault.hpp"
// Unchanged public score ABI spelling from completed App369 originals.
extern "C" bool app370_real_score(const ogi_phylo::rs_fold*,ogi_phylo::rs_limits,ogi_phylo::rs_score_metrics&,ogi_phylo::error&,ogi_phylo::memory_budget*) noexcept
  asm("__real__ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE");
extern "C" bool app370_wrap_score(const ogi_phylo::rs_fold*,ogi_phylo::rs_limits,ogi_phylo::rs_score_metrics&,ogi_phylo::error&,ogi_phylo::memory_budget*) noexcept
  asm("__wrap__ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE");
extern "C" bool app370_wrap_score(const ogi_phylo::rs_fold* self,ogi_phylo::rs_limits limits,ogi_phylo::rs_score_metrics& m,ogi_phylo::error& e,ogi_phylo::memory_budget* memory) noexcept{
  auto& p=app370_fault::current;const bool armed=p.armed;uint64_t ordinal{};
  if(armed){
    ordinal=++p.scores;
    if(p.cancellation&&ordinal==p.cancel_score)p.cancellation->request_stop();
    if(ordinal==p.refuse_score){m={};e={ogi_phylo::errc::resource_limit,ordinal,"App370 independent public whole-score refusal"};return false;}
  }
  const bool ok=app370_real_score(self,limits,m,e,memory);
  if(armed&&ok&&m.completed){++p.completed;if(ordinal==p.change_ua_score)++m.ua_score;}
  return ok;
}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t bytes){
  auto& p=app370_fault::current;
  if(p.armed){
    const auto ordinal=++p.allocations;
    if(ordinal<=app370_fault::event_limit)p.bytes[ordinal-1]=uint64_t(bytes);
    if(ordinal==p.fail_allocation){p.allocation_hit=true;return nullptr;}
  }
  return __real_malloc(bytes);
}
