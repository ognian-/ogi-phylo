#pragma once

#include <larch3/fitch.hpp>

namespace matsen::larch3::root_detail { struct novelty_bank; }

namespace matsen::larch3::plateau {

// Whole-run allocation budget and metered work, including publication. The
// deadline is an absolute clock_ns() value. Zero disables the time check.
struct exchange_limits {
  uint64_t memory_bytes{uint64_t{2} << 30}, work_limit{60'000'000'000}, deadline_ns{};
  uint64_t max_products{1'000'000}, max_rows{1'000'000}, max_width{4096};
  ogi::stop_token cancellation{};
  root_detail::novelty_bank* novelty{};
  // Two TREEs only. Force this one-based shared partition alternative on
  // the first tree, retaining its choices at every other shared cover.
  uint64_t replace_rule{};
};

struct replacement_report {
  uint64_t alternatives{}, contracted_changes{}, leaves{}, cover_hash{};
  uint64_t original_arity{}, donor_arity{}, original_contracted{}, donor_contracted{};
  bool contracted_change{};
};

struct exchange_result {
  const char* stop{"unresolved"};
  bool verified{};
  uint64_t total{}, ua{}, work{}, products{}, rows{}, width{}, peak_bytes{};
  replacement_report replacement{};
};

// First input is a literal TREE providing the observed leaf identities.
// Other inputs may also be DAGs. A successful call publishes one independently
// checked TREE. Acceptance into an owner and strictness remain separate.
bool exchange(const char* const* paths, size_t count, const char* output,
    const exchange_limits&, exchange_result&, error&) noexcept;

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
