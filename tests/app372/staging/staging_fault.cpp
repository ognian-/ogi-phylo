#include "staging_fault.hpp"
// Public declaration ABI, identical technique to completed independent clients.
extern "C" bool staging372_real_score(const matsen::rs_fold*,matsen::rs_limits,matsen::rs_score_metrics&,matsen::error&,matsen::memory_budget*) noexcept
 asm("__real__ZNK6matsen7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE");
extern "C" bool staging372_wrap_score(const matsen::rs_fold*,matsen::rs_limits,matsen::rs_score_metrics&,matsen::error&,matsen::memory_budget*) noexcept
 asm("__wrap__ZNK6matsen7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE");
extern "C" bool staging372_wrap_score(const matsen::rs_fold* self,matsen::rs_limits limits,matsen::rs_score_metrics& m,matsen::error& e,matsen::memory_budget* memory) noexcept {
 auto& c=staging372_fault::current;if(c.armed)++c.scores;const bool ok=staging372_real_score(self,limits,m,e,memory);
 if(c.armed&&ok&&m.completed){++c.completed;if(c.cancel_after_score)c.cancel_after_score->request_stop();}return ok;
}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t bytes){auto& c=staging372_fault::current;if(c.armed){++c.allocations;if(c.fail_after_score&&c.completed&&!c.hit){c.hit=true;return nullptr;}}return __real_malloc(bytes);}
