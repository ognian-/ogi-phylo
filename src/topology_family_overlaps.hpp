#pragma once

#include "topology_family_cross.hpp"
#include "topology_family_events.hpp"
#include "topology_family_regions.hpp"

namespace matsen::larch3::family_commands {

struct overlap_analysis {
  run& job;
  family_math& math;
  weighted_events& counter;
  regional_cache& local;
  cross_panel& panel;
  topology_bound_input input;
  const uint64_t* cut;
  byte_sink sink;
  weighted_events pairs{job, math, true};

  bool header() noexcept;
  bool apply(size_t box, size_t cls, symbolic_masks required, symbolic_masks banned,
             const weighted_child* children, const size_t* region_ids, size_t n,
             const uint16_t* domains, natural previous_cover, natural& bound) noexcept;
};

}  // namespace matsen::larch3::family_commands
