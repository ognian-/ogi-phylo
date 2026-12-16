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

// An NNI replaces a parent with (stay,(swap,sibling)), where stay and
// swap were previously grouped together. IDs refer to the current tree,
// i.e. the original input for move 0 and the emitted first tree for move 1.
struct step {
  uint32_t parent{}, stay{}, swap{}, sibling{};
  uint64_t debit{}, gain{};
};

enum class mode { ordered, lookahead, wide, band, band_direct, band_uniform, band_only, propagate };

struct construction {
  buffer<node> first, final;
  step moves[2]{};
  uint64_t start{}, sixth{}, terminal{}, ties{}, offers{}, second_offers{}, hits{}, misses{};
  uint64_t low{}, high{}, sum{};
  uint64_t scans{}, reserved{}, local_checks{}, far_checks{}, stable{};
  size_t reserve_indices[2]{};
  size_t count{}, selected{};
  bool escalated{};
  explicit construction(memory_budget& m) noexcept : first{m}, final{m}, storage{&m} {}

 private:
  friend class bank;
  memory_budget* storage;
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

  // Emit the first and final ordered trees (tips-1 rows each). Ordered
  // takes the earliest best first move. Lookahead optimizes the terminal
  // price across first-move ties. Wide allows all strict NNIs at either
  // step. Band modes scan all positive first gains within three of the
  // maximum. Except band_only they reserve up to two additional scans
  // by adjacent continuation price (band), direct gain or fixed seeded
  // uniform sampling. In all band modes offers and selected refer to
  // the full strict menu. low/high/sum refer only to the scans performed.
  // reserve_indices gives the original indices of the reserved scans.
  // Propagate also prices the next edges beyond each changed directed
  // Fitch message. far_checks is a subset of local_checks. stable counts
  // unchanged messages that prevented pricing additional quartets.
  // With deeper enabled, an ordinary first-round stall can lead to just
  // one second-round move. The first tree is then the unchanged input.
  // Failure clears out. Outputs are proposals, never proof evidence.
  bool construct(const node* nodes, mode policy, bool deeper, construction& out,
                 topology_bound_meter&, error&) noexcept;
};

} // namespace matsen::larch3::temporal
