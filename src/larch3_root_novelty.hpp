#pragma once

#include "larch3_plateau_exchange.hpp"
#include "larch3_plateau_pairs.hpp"

namespace matsen::larch3::root_detail {

// Exact exchange productions over a common, already verified observation
// basis. Cover IDs are local to this bank and never exported as rights.
struct novelty_bank {
  struct cover {
    plateau_detail::row_span names{};
    uint64_t hash{}, next{}, parents{}, choices{};
  };
  struct rule {
    plateau_detail::row_span parts{};
    uint64_t owner{}, hash{}, next{};
  };
  memory_budget& memory;
  buffer<cover> covers{memory};
  buffer<rule> rules{memory};
  buffer<uint64_t> names{memory}, parts{memory}, by_cover{memory}, by_rule{memory};
  uint64_t work{}, bytes{}, leaves{};
  bool valid{};

  explicit novelty_bank(memory_budget& m) noexcept : memory{m} {}
  void reset() noexcept;
  bool index(plateau_detail::meter&) noexcept;
};

struct novelty_result {
  bool complete{}, novel{}, new_root{};
  uint64_t work{}, peak_bytes{}, new_rules{}, new_roots{}, opportunities{};
  const char* stop{"unavailable"};
};

// Recheck the new committed Source against the exchange's exact dictionary.
// The controller has already pinned the terminal names and observations.
bool novelty(const char* source, const plateau::exchange_limits&, const novelty_bank&,
             novelty_result&, error&) noexcept;
} // namespace matsen::larch3::root_detail
