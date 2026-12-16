#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen::larch3::temporal {

// Forecasts only. None of these prices grants a checked score or proof.
// Each of the tips-1 rows refers to distinct earlier children numbered
// tips 0..tips-1, then internal nodes in bottom-up order. Left/right and
// original site order participate in breaking ties.
struct node {
  uint32_t left{}, right{};
};

struct quote {
  uint64_t start{}, sixth{}, terminal{}; // pure endpoint and two paid rounds
  uint64_t low{}, high{}, sum{}, ties{}; // terminal range and sum over tied first moves
  uint64_t offers{}, second_offers{};    // eligible gains on the chosen path
  uint64_t deep_gain{}, edges{};        // fallback after a stall, first-round interior edges
  uint64_t hits{}, misses{};             // interned joins, including the exterior
  bool reused{};                         // whole ordered tree was in the cache
};

class bank {
  struct message { uint64_t plane[4]{}; };
  struct row {
    uint64_t cost{};
    node children{};
    uint32_t answer{}; // one-based
  };
  struct search;
  memory_budget& memory;
  buffer<row> entries{memory};
  buffer<message> bits{memory};
  buffer<uint32_t> index{memory};
  buffer<quote> answers{memory};
  uint32_t tips_{};
  size_t words{};
  uint64_t last{};
  bool ready{};

  bool initialize(size_t, size_t, const uint8_t*, topology_bound_meter&, error&) noexcept;

 public:
  explicit bank(memory_budget& m) noexcept : memory{m} {}

  // Copy reference then each named tip in row-major order. Each mask is
  // a nonempty subset of A=1,C=2,G=4,T=8. Preparing a new basis discards
  // all previous entries, including on failure.
  bool prepare(size_t tips, size_t sites, const uint8_t* masks, topology_bound_meter&,
               error&) noexcept;

  // Deeper policy changes only the second price on a first-round stall.
  // With no first move ties=0, low=high=sum=terminal. Cache keys never
  // depend on this switch. On failure clear the output. Completed joins
  // remain available on a retry with a fresh meter.
  bool forecast(const node* nodes, bool deeper, quote& out, topology_bound_meter&,
                error&) noexcept;
};

} // namespace matsen::larch3::temporal
