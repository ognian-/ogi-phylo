#pragma once

#include "topology_certify_wide_recipe.hpp"
#include "topology_certify_repack.hpp"

namespace matsen::larch3::topology_receipt_detail {

struct wide_job;

// Advisory integer site-excess vectors. No occurrence variables, topology
// feasibility or proof claims are assumed. One instance per widening call.
struct counter_points {
  size_t count{}, sites{};
  uint64_t bytes{}, covered{}, hits[64]{};
  buffer<uint32_t> coordinates;
  explicit counter_points(memory_budget& m) noexcept : coordinates{m, true} {}

  bool load(const char* path, size_t columns, topology_bound_meter&, error&) noexcept;
  bool parse(ogi::string_view, size_t columns, topology_bound_meter&, error&) noexcept;
};

// Propose shared shapes, incompatible pairs and triangle cuts. Original
// shape ordinals in [0,built) agree with the checked bank. Caller shifts
// existing cut selections by the number of new primitives on success.
bool separate_counter(topology_bound_input, const hybrid_bank&, size_t built, const hybrid_repack&,
                      counter_points&, wide_recipe&, wide_job&, uint64_t pass,
                      memory_budget&, topology_bound_meter&, error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
