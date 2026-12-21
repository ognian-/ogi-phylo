#pragma once

#include "topology_family_consensus.hpp"
#include "topology_family_extension.hpp"
#include "topology_family_residual.hpp"

namespace matsen::larch3::family_commands {

// Both continuation policies price identical conditional hierarchies,
// compare all four packings and finish with the same common-clade test.
struct priced_extension : extension_base {
  symbolic_masks base_required, base_forbidden;
  natural base;
  adaptive_inputs live{memory};
  byte_sink best{}, variants{}, common{};
  size_t common_yes{}, common_no{};
  uint64_t common_work{};
  natural common_mass{};
  bool common_rejected{};

  bool bound(bool& exclude) noexcept {
    const auto start = work.used;
    best_stats stats{};
    if (!price_best(input, ceiling, plan, price, state, need(), avoid(), memory, work,
                    best, exclude, err, stats)) return false;
    return record_price(stats, work.used - start);
  }

  bool record_price(const best_stats& stats, uint64_t cost) noexcept {
    pricing_work += cost;
    if (!write_uint(variants, ++proofs) || !number(variants, stats.winner)) return false;
    for (size_t i = 0; i < 4; ++i)
      if (!number(variants, stats.numerator[i]) || !number(variants, stats.denominator[i])) return false;
    return number(variants, cost) && variants.write("\n");
  }

  // The added requirements are conditions, so a crossing proves an
  // empty intersection instead of indicating a malformed input tree.
  bool intersect(size_t original, natural& result) noexcept {
    const symbolic_masks parent{required.data(), original / width};
    const auto extra = required.size() - original;
    const symbolic_masks query{extra ? required.data() + original : nullptr, extra / width};
    family_math math{memory, work, job.opts.max_limbs, 0, err};
    symbolic_result tree{memory};
    if (!symbolic(input.leaves, &parent, 1, query, math, memory, work, tree, err)) return false;
    natural mass{};
    if (tree.total.count && !residual_count(tree, avoid(), math, memory, work, mass, err)) return false;
    return totals.import_count(math, mass, result);
  }

  bool consensus() noexcept {
    if (!open) return common.write("site\tstates\tbinary\tmask\trequired\tforbidden\n");
    const auto start = work.used;
    if (!common_clades(job, input, state, base_required, base_forbidden, base,
                       live, totals, required, forbidden, common)) return false;
    if (need().count < base_required.count || avoid().count < base_forbidden.count)
      return invalid(0, "missing base constraints");
    common_yes = need().count - base_required.count;
    common_no = avoid().count - base_forbidden.count;
    int lower{}, upper{};
    if (!intersect(required.size(), common_mass) || !totals.compare(common_mass, residual, lower) ||
        !totals.compare(common_mass, base, upper)) return false;
    if (lower < 0 || upper > 0) return invalid(0, "common clades have inconsistent mass");
    common_work = work.used - start;
    if (!bound(common_rejected)) return false;
    return !common_rejected || job.opts.if_better || invalid(0, "common proof excluded the witness");
  }
};

}  // namespace matsen::larch3::family_commands
