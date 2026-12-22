#pragma once

#include "topology_family_commands.hpp"

namespace matsen::larch3::family_commands {

// A required clade whose disjoint filtered interiors have already been counted.
// Entry zero remains unused in every alphabet.
template <size_t Slots>
struct event_child {
  const uint64_t* mask{};
  uint64_t ways[Slots]{};
};

struct event_storage {
  struct coefficient {
    uint64_t limb[6]{};
    uint8_t used{}, mask{};
  };
  struct range { size_t begin{}, count{}; };
  struct slot { __uint128_t key{}; range value{}; bool occupied{}; };
};

// Keep separate memo tables. Every free multiset depends on its alphabet
// and multiplicities, never on a clade, a column or a previous context.
template <size_t Slots>
struct event_cache {
  using coefficient = event_storage::coefficient;
  using range = event_storage::range;
  using slot = event_storage::slot;
  run& job;
  family_math& math;
  // 16 slots hold the 15 raw masks or the nine binary-pair states.
  // 22 slots hold one ternary and one binary mask on a shared split.
  // 50 slots hold two ternary masks on a shared split.
  // The paired index is M*(x-1)+y, with M the largest right mask.
  const bool paired{Slots != 16};

  buffer<coefficient> counts{job.memory, true};
  buffer<slot> memo{job.memory, true};
  size_t cached{};
  buffer<uint64_t> choose{job.memory, true};
  uint8_t combine[Slots][Slots]{};
  // For two ternary sites, name only masks encountered as free children.
  // Internal convolution outputs need no place in multiset keys.
  uint8_t active[Slots == 50 ? Slots : 1]{}, assigned{};

  // Both lists are projected to the cut in the original named tip coordinates,
  // with the cut itself required.  A nonzero site is one-based.  For constant
  // counting (site 0), put all replacement multiplicity in mask 1.  Bans
  // internal to replacements have already been applied by their provider.
  bool distribution(topology_bound_input input, symbolic_masks required,
                    symbolic_masks banned, const uint64_t* cut, size_t site,
                    const event_child<Slots>* replacements, size_t n,
                    natural (&out)[Slots]) noexcept;
};

using weighted_child = event_child<16>;
using weighted_events = event_cache<16>;
using mixed_child = event_child<22>;
using mixed_events = event_cache<22>;
using ternary_events = event_cache<50>;

}  // namespace matsen::larch3::family_commands
