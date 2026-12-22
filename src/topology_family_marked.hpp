#pragma once
#include "topology_family_cross.hpp"
#include "topology_family_exact_marks.hpp"
#include "topology_family_winning.hpp"
#include "topology_family_regions.hpp"

namespace matsen::larch3::family_commands {

// A junction presents the raw Fitch masks of each of its fixed children.
// Bound the number of resolutions which can afford enough one-change sites.
struct marked_panel {
  cross_panel& panel;
  regional_cache& local;
  family_math& output;
  uint64_t ceiling;
  byte_sink sink{}, exact_sink{};

  // Identical marked junctions share the same full polynomial, including
  // across boxes. Store completed coefficients in the output arena.
  struct saved {
    size_t ports{}, start{}, length{}, scopes{}, cells{};
    marked_splits::polynomial moments{};
  };
  buffer<saved> cache{local.job.memory, true};
  buffer<marked_splits::split> keys{local.job.memory, true};
  marked_splits::mixed::engine engine{local.job};
  marked_splits::mixed::joint pairing{engine};
  bool header() noexcept;
  bool apply(size_t box, size_t cls, symbolic_masks need, symbolic_masks ban,
             const size_t* entries, size_t size, natural& bound, natural* exact = nullptr, unsigned gate = 0) noexcept;
};

}  // namespace matsen::larch3::family_commands
