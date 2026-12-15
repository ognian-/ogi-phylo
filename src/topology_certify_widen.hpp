#pragma once

#include "topology_certify_hybrid_rows.hpp"

namespace matsen {

struct widen_limits {
  uint64_t width{6}, groups{20000}, emissions{10000};
};

struct widen_batch {
  buffer<hybrid_primitive> rows;
  buffer<hybrid_label> labels;
  uint64_t groups{}, widest{}, seeds{}, pairs{}, extensions{}, glues{}, doubles{};
  uint64_t circuits{}, duplicates{};
  bool truncated{};

  explicit widen_batch(memory_budget& m) noexcept : rows{m, true}, labels{m, true} {}
};

// Inputs are from the replayed structural bank. Optional minimizer prices use
// hybrid_bank column order. Seeds are paid incidence rows (including selected
// cut ingredients), with label offsets into the supplied array. Other kinds
// are ignored. Width is in [2,16]. Group and emission caps stop the batch
// successfully. Work or memory failure clears the batch and returns false.
// Rebuild selected rows with build_hybrid_rows before using them in a proof.
bool discover_widen(topology_bound_input input, const topology_structure_bank& structure,
                    const double* prices, size_t columns, const hybrid_primitive* seeds, size_t seed_count,
                    const hybrid_label* labels, size_t label_count, widen_limits limits, memory_budget&,
                    topology_bound_meter&, widen_batch&, error&) noexcept;

} // namespace matsen
