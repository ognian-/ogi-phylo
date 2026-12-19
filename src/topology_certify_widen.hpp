#pragma once

#include "topology_certify_wide_recipe.hpp"

namespace matsen {

struct widen_limits {
  uint64_t width{6}, groups{20000}, emissions{10000};
  // Production opt-in. Keep the historical enumeration and its ordering
  // untouched for explicit research requests.
  bool stratified{};
  uint64_t pass{};
  // Reserve broad, connected supports within the stratified search.
  bool broad{};
  // Price smaller neighbors of paid supports before extending them.
  bool compact{};
};

struct widen_batch {
  buffer<hybrid_primitive> rows;
  buffer<hybrid_label> labels;
  uint64_t groups{}, widest{}, seeds{}, pairs{}, extensions{}, glues{}, doubles{};
  uint64_t circuits{}, duplicates{};
  uint64_t wide_groups{}, productive_groups{};
  uint64_t compact_groups{}, compact_added{};
  bool truncated{};

  explicit widen_batch(memory_budget& m) noexcept : rows{m, true}, labels{m, true} {}
};

// Each search owns one frontier for one structural partition. Only block
// ordinals persist. Dependencies, labels and prices are rebuilt on every
// visit, including when a paid cut supplied the parent.
struct widen_parent {
  size_t count{}, blocks[16]{};
  size_t single{}, pair{}, partner{};
  uint64_t seen{};
};
struct widen_frontier {
  buffer<widen_parent> parents;
  buffer<size_t> index;
  size_t cursor{};
  uint64_t generation{}, initial_stage{};
  bool bootstrap{};
  explicit widen_frontier(memory_budget& m) noexcept : parents{m, true}, index{m, true} {}
};

// Inputs are from the replayed structural bank. Optional minimizer prices use
// hybrid_bank column order. Seeds are paid incidence rows (including selected
// cut ingredients), with label offsets into the supplied array. Other kinds
// are ignored. Width is in [2,16]. Group and emission caps stop the batch
// successfully. With a frontier, a private work limit also returns completed
// rows as truncated. Other failures clear the batch and return false.
// Rebuild selected rows with build_hybrid_rows before using them in a proof.
bool discover_widen(topology_bound_input input, const topology_structure_bank& structure,
                    const double* prices, size_t columns, const hybrid_primitive* seeds, size_t seed_count,
                    const hybrid_label* labels, size_t label_count, widen_limits limits, memory_budget&,
                    topology_bound_meter&, widen_batch&, error&, widen_frontier* = nullptr) noexcept;

namespace larch3::topology_receipt_detail {
// A disjoint block partition pays each bridge once, supplying unit
// occurrence budgets. Never replace a supplied incumbent.
bool warm_structure(const hybrid_bank&, const wide_recipe&, memory_budget&, topology_bound_meter&,
                    buffer<topology_weight_selection>&, error&) noexcept;

// Optional restricted refits after warm_structure. Append checked incidence
// rows and update the slate only after exact replay on the original bank.
// On failure all logical lengths and the input selection are restored.
bool warm_occurrences(topology_bound_input, const topology_structure_bank&, const topology_weighted_bank&,
                      hybrid_bank&, wide_recipe&, widen_limits, uint64_t passes, memory_budget&,
                      topology_bound_meter&, error&) noexcept;
}

} // namespace matsen
