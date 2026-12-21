#pragma once
#include "topology_family_cross.hpp"
#include "topology_family_regions.hpp"

namespace matsen::larch3::family_commands {

// A junction presents the raw Fitch masks of each of its fixed children.
// Bound the number of resolutions which can afford enough one-change sites.
struct marked_panel {
  cross_panel& panel;
  regional_cache& local;
  family_math& output;
  uint64_t ceiling;
  byte_sink sink{};
  bool header() noexcept;
  bool apply(size_t box, size_t cls, symbolic_masks need, symbolic_masks ban,
             const size_t* entries, size_t size, natural& bound) noexcept;
};

}  // namespace matsen::larch3::family_commands
