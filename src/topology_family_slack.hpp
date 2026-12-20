#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen {
struct hybrid_bank;
struct hybrid_packing;
struct topology_weight_slate_view;

namespace family {

struct slack_row {
  size_t first, count;
  uint64_t rhs, price;
};

struct slack_term {
  size_t site;  // zero-based original site
  uint64_t coefficient;
};

// The caller reserves bytes_limit separately from the replay allowance.
// The replay meter never pays for a copy. Use only after a successful
// verification and publication of the associated site prices.
struct slack_rows {
  buffer<slack_row> rows;
  buffer<slack_term> terms;
  uint64_t bytes_limit;
  size_t sites{};
  bool ready{};
  explicit slack_rows(memory_budget& m, uint64_t bytes) noexcept
      : rows{m, true}, terms{m, true}, bytes_limit{bytes} {}
  void reset() noexcept {
    rows.clear();
    terms.clear();
    sites = 0;
    ready = false;
  }
};

// Replay hook. Preserve the integer row and its corresponding price in
// the packing's own units. The verifier publishes ready only on success.
bool copy_slack(const hybrid_bank&, topology_weight_slate_view, const hybrid_packing&,
                topology_bound_meter&, slack_rows&) noexcept;

// Floors are lower bounds on excess above distinct states minus one.
// Credit is the additional numerator from row slacks alone. The caller
// separately adds the raw objective and the unspent original-site credit.
bool slack_bound(const slack_rows&, const uint64_t* floors, size_t sites, topology_bound_meter&,
                 uint64_t& credit, error&) noexcept;

}  // namespace family
}  // namespace matsen
