#pragma once

#include "topology_family_commands.hpp"

namespace matsen::larch3::family_commands {

// A required clade whose disjoint filtered interiors have already been counted.
// The histogram is indexed by raw masks 1..15, with 0 unused.
struct weighted_child {
  const uint64_t* mask{};
  uint64_t ways[16]{};
};

struct weighted_events {
  run& job;
  family_math& math;
  // A separate memo can resolve a pair of binary columns on one split.
  // In paired mode the input, child histograms and output all use the
  // nine product states 1 + 3*(x-1) + y-1 for x,y in {1,2,3}.
  const bool paired{};

  // Only free, deterministic multisets are shared between queries. Their
  // counts depend on the 15 multiplicities, never on a clade or a column.
  struct coefficient {
    uint64_t limb[6]{};
    uint8_t used{}, mask{};
  };
  struct range { size_t begin{}, count{}; };
  struct slot { __uint128_t key{}; range value{}; bool occupied{}; };
  buffer<coefficient> counts{job.memory, true};
  buffer<slot> memo{job.memory, true};
  size_t cached{};
  buffer<uint64_t> choose{job.memory, true};
  uint8_t combine[16][16]{};

  // Both lists are projected to the cut in the original named tip coordinates,
  // with the cut itself required.  A nonzero site is one-based.  For constant
  // counting (site 0), put all replacement multiplicity in mask 1.  Bans
  // internal to replacements have already been applied by their provider.
  bool distribution(topology_bound_input input, symbolic_masks required,
                    symbolic_masks banned, const uint64_t* cut, size_t site,
                    const weighted_child* replacements, size_t n,
                    natural (&out)[16]) noexcept;
};

}  // namespace matsen::larch3::family_commands
