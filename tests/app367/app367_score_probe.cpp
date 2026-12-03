#include "app367_score_probe.hpp"
namespace app367_probe {control score{};}
// Itanium ABI spelling derived from the CLOSED const score declaration, not
// from nm/disassembly of a producer. Root must review/link this wrapper before
// execution. Only application calls crossing this library symbol are counted.
extern "C" bool app367_real_score(const matsen::rs_fold*,matsen::rs_limits,matsen::rs_score_metrics&,matsen::error&,matsen::memory_budget*) noexcept
 asm("__real__ZNK6matsen7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE");
extern "C" bool app367_wrap_score(const matsen::rs_fold*,matsen::rs_limits,matsen::rs_score_metrics&,matsen::error&,matsen::memory_budget*) noexcept
 asm("__wrap__ZNK6matsen7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE");
extern "C" bool app367_wrap_score(const matsen::rs_fold* self,matsen::rs_limits limits,matsen::rs_score_metrics& r,matsen::error& e,matsen::memory_budget* memory)noexcept{
 auto& p=app367_probe::score;const bool armed=p.armed;uint64_t ordinal{};if(armed){ordinal=++p.attempts;if(p.stop&&p.cancel_at==ordinal)p.stop->request_stop();if(p.reject_at==ordinal){r={};e={matsen::errc::resource_limit,ordinal,"App367 original injected score refusal"};return false;}}
 const bool ok=app367_real_score(self,limits,r,e,memory);if(armed&&ok&&r.completed){++p.completed;p.actual_work+=r.work;if(p.mismatch_at==ordinal)++r.ua_score;}return ok;
}
