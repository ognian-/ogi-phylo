#pragma once

#include <larch3/fitch.hpp>

namespace matsen::larch3::plateau {

struct exchange_limits;
struct replacement_report {
  uint64_t alternatives{}, contracted_changes{}, leaves{}, cover_hash{};
  uint64_t original_arity{}, donor_arity{}, original_contracted{}, donor_contracted{};
  bool contracted_change{};
};

// Exact named clade incidence over a checked set of TREEs. A productive
// clade is absent from the anchor and occurs on at least one tree with
// a strictly lower checked score. This is coverage, not causal credit.
struct clade_report {
  uint64_t work{}, selected{}, novel{}, productive{}, retained{};
  uint64_t introduced[64]{}, survived[64]{}, marginal[64]{};
  uint64_t novel_partitions{}, productive_partitions{}, retained_partitions{};
  uint64_t introduced_partitions[64]{}, survived_partitions[64]{};
  uint64_t marginal_partitions[64]{}, alternatives[64]{};
  // Bit j in different[i] witnesses a different named partition in i and j.
  uint64_t different[64]{}, pruned{}, private_partitions[64]{};
};
// In partition mode prefer previously unseen rules for an already covered
// parent set. The root partition counts as a rule, the UA edge does not.
bool measure_clades(const char* const* paths, size_t count, const uint64_t* totals,
                    size_t anchor, size_t winner, unsigned keep, const exchange_limits&,
                    clade_report&, error&, bool partitions=false, bool prune=false,
                    bool families=false) noexcept;

} // namespace matsen::larch3::plateau
