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
    bool dominated{};
    size_t node{};
  };
  struct entry {
    size_t box{}, key{}, required{}, banned{}, begin{}, count{}, variable{};
    uint64_t active{}, score{}, cells{}, profiles{}, joins{};
    natural trees{}, refinements{};
    natural possible{};
    size_t survivors{};
  };
  run& job;
  topology_bound_input basis{};
  family_math math;
  buffer<entry> entries;
  buffer<uint64_t> keys;
  buffer<profile> rows;
  buffer<uint8_t> states;
  bool responses{};
  byte_sink parents{}, grammar{}, junction{}, optimal{};
  struct context {
    size_t offset{}, length{}, result{};
    uint64_t contexts{};
    size_t first{}, size{};
  };
  // Only for cross-box substitution. Entries on a common cut share
  // column coordinates. Zero denotes a column constant on the small side.
  struct response { uint64_t price{}, ways{}; };
  buffer<response> alternatives{job.memory};
  buffer<uint8_t> preferences{job.memory};
  size_t context_id{SIZE_MAX};
  struct junction_result {
    uint64_t lower{UINT64_MAX}, hits{}, kept{};
  };
  buffer<context> junction_memo;
  buffer<uint64_t> junction_keys;
  buffer<junction_result> junction_results;
  struct bounds {
    family_math& owner;
    natural candidates, profile_upper{}, upper{};
    natural cut_count{};
    uint64_t all{}, kept{};
    size_t cut{SIZE_MAX};
  };
  explicit conditional_cache(run& j) noexcept
      : job{j}, math{j.memory, j.work, j.opts.max_limbs, 0, j.err}, entries{j.memory},
        keys{j.memory}, rows{j.memory}, states{j.memory}, junction_memo{j.memory},
        junction_keys{j.memory}, junction_results{j.memory} {}
  bool chart(topology_bound_input, symbolic_masks required, symbolic_masks banned, size_t box,
             byte_sink local, byte_sink conditional, byte_sink inside, bounds&) noexcept;
};

}  // namespace matsen::larch3::family_commands
