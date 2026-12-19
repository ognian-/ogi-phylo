#pragma once

#include <larch3/fitch.hpp>

#ifdef LARCH3_RESEARCH_CONTROLS
#include "larch3_research_exchange.hpp"
#endif

namespace matsen::larch3::root_detail { struct novelty_bank; }

namespace matsen::larch3::plateau {

// Whole-run allocation budget and metered work, including publication. The
// deadline is an absolute clock_ns() value. Zero disables the time check.
struct exchange_limits {
  uint64_t memory_bytes{uint64_t{2} << 30}, work_limit{60'000'000'000}, deadline_ns{};
  uint64_t max_products{1'000'000}, max_rows{1'000'000}, max_width{4096};
  ogi::stop_token cancellation{};
  root_detail::novelty_bank* novelty{};
#ifdef LARCH3_RESEARCH_CONTROLS
  uint64_t replace_rule{};
#endif
};

struct exchange_result {
  const char* stop{"unresolved"};
  bool verified{};
  uint64_t total{}, ua{}, work{}, products{}, rows{}, width{}, peak_bytes{};
#ifdef LARCH3_RESEARCH_CONTROLS
  replacement_report replacement{};
#endif
};

// First input is a literal TREE providing the observed leaf identities.
// Other inputs may also be DAGs. A successful call publishes one independently
// checked TREE. Acceptance into an owner and strictness remain separate.
bool exchange(const char* const* paths, size_t count, const char* output,
    const exchange_limits&, exchange_result&, error&) noexcept;

} // namespace matsen::larch3::plateau
