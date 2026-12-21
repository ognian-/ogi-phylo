#pragma once

#include "topology_family_commands.hpp"

namespace matsen::larch3::family_commands {

// Diagnostic for one verified nonempty box. The subtree stem is attached
// directly to the reference. Its score cannot be used to exclude the box.
bool local_chart(run&, topology_bound_input, symbolic_masks required, symbolic_masks banned,
                 size_t box, byte_sink) noexcept;

// One cache per run on one immutable observation basis. A row is the
// cheapest inside score (before the stem) and multiplicity for a complete
// joint Fitch response. The cache key includes the selected tip mask and
// both lists of constraints internal to it.
struct conditional_cache {
  struct profile {
    uint64_t score{};
    natural ways{};
  };
  struct entry {
    size_t box{}, key{}, required{}, banned{}, begin{}, count{}, variable{};
    uint64_t active{}, score{}, cells{}, profiles{}, joins{};
    natural trees{}, refinements{};
  };
  run& job;
  topology_bound_input basis{};
  family_math math;
  buffer<entry> entries;
  buffer<uint64_t> keys;
  buffer<profile> rows;
  buffer<uint8_t> states;
  explicit conditional_cache(run& j) noexcept
      : job{j}, math{j.memory, j.work, j.opts.max_limbs, 0, j.err}, entries{j.memory},
        keys{j.memory}, rows{j.memory}, states{j.memory} {}
  bool chart(topology_bound_input, symbolic_masks required, symbolic_masks banned, size_t box,
             byte_sink local, byte_sink conditional, byte_sink inside) noexcept;
};

}  // namespace matsen::larch3::family_commands
