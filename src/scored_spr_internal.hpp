#pragma once
#include <larch3/scored_spr.hpp>

namespace matsen::scored_spr_detail {
// Frozen common source, fresh disjoint outputs/quotas, stable pair/log spans.
// Shared compiled admission for standalone and retained-pool execution.
bool check_jobs(scored_spr_job*, size_t, memory_budget* controller,
                uint64_t aggregate, uint64_t& admission, error&) noexcept;
}
