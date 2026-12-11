#pragma once

#include "topology_certify_arrangements.hpp"

namespace matsen {

struct topology_arrangement_cuts {
  buffer<uint64_t> required, forbidden;
  bool complete{}, excluded{};

  explicit topology_arrangement_cuts(memory_budget& m) noexcept : required{m, true}, forbidden{m, true} {}
};

// Every case of a complete cover is a set of necessary named cuts. Retain
// newly required cuts shared by all cases. A candidate is forbidden when
// it crosses a required cut in every case. The common base cuts are already
// known and are omitted from the output. The caller retains the scope and
// the original projected score premises of the cover.
bool derive_topology_arrangement_cuts(const topology_arrangement_cover&, size_t mask_words,
                                      const uint64_t* binary_candidates, size_t candidate_count,
                                      topology_bound_meter&, topology_arrangement_cuts&, error&) noexcept;

} // namespace matsen
