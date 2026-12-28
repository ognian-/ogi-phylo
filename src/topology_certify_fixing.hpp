#pragma once

#include "topology_certify_hybrid_math.hpp"

namespace matsen::larch3::topology_receipt_detail {

// Counts are summed over attempted targets and compact-bank repairs.
// Only closed counts actual proof leaves, after independent integer replay.
struct fixing_report {
  uint64_t roots{}, zero_sites{}, zero_binary{}, equalities{};
  uint64_t nodes{}, positive{}, negative{}, forward{}, reverse{};
  uint64_t conflicts{}, crossings{}, priced{}, payments{}, splits{}, closed{}, limited{}, work{};

  void add(const fixing_report& r) noexcept {
    roots += r.roots;
    zero_sites += r.zero_sites;
    zero_binary += r.zero_binary;
    equalities += r.equalities;
    nodes += r.nodes;
    positive += r.positive;
    negative += r.negative;
    forward += r.forward;
    reverse += r.reverse;
    conflicts += r.conflicts;
    crossings += r.crossings;
    priced += r.priced;
    payments += r.payments;
    splits += r.splits;
    closed += r.closed;
    limited += r.limited;
    work += r.work;
  }
};

// A short sequence of ordinary splits. Each step carries an exclusion for
// the discarded side. A final exclusion can also close the surviving side.
// No inferred domain, dependency, or floating point value enters a receipt.
struct fixing_path {
  static constexpr size_t capacity = 8;
  struct leaf { size_t first{}, count{}; };
  struct step {
    size_t column{};
    uint64_t cut{};
    bool upper{};
    leaf discarded{};
  };
  step steps[capacity]{};
  size_t count{}, next{};
  leaf terminal{};
  buffer<hybrid_multiplier> terms;
  explicit fixing_path(memory_budget& m) noexcept : terms{m, true} {}
};

// Work on a private copy. A root slate uses its own exact denominator.
// Otherwise payments are the current node's raw integer row multipliers.
// lp is optional split advice, with an artificial column after the sites.
// input, if present, only distinguishes informative binary root fixings.
bool fix_hybrid_box(const hybrid_bank&, topology_weight_slate_view root,
                    const buffer<hybrid_multiplier>& payments, uint64_t denominator,
                    const buffer<hybrid_range>& box, uint64_t budget, const double* lp,
                    const topology_bound_input* input, memory_budget&, topology_bound_meter&,
                    buffer<hybrid_range>& tightened, fixing_path&, fixing_report&, error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
