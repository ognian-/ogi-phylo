#pragma once

#include "topology_family_priced.hpp"

namespace matsen::larch3::family_commands {

inline bool absence_header(byte_sink ledger, byte_sink witness) noexcept {
  return ledger.write("box\tquestions\tprefix\tlast_site\tlast_states\tminimum\tmaximum\trejected"
                      "\twinner\tn0\td0\tn1\td1\tn2\td2\tn3\td3\twork\n") &&
         witness.write("record\ttarget\tperfect\tpositive\tbase\tdirect_n\tdirect_d\tpacked_n"
                       "\tpacked_d\trejected\twork\tpacking\n");
}

// Partition by the first present clade, including the final all-absent
// branch. Later clades stay free. A positive clade may imply an earlier
// one or conflict with it, so compute the exact size after every condition.
// The caller evaluates and reprices all nonempty children, including the
// all-absent child. No exclusion is granted on the prefix receipt alone.
inline bool absence_chain(priced_extension& search, size_t box, natural mass,
                          const question_set& menu, size_t offset, size_t length,
                          adaptive_inputs& children) noexcept {
  const auto original = search.forbidden.size(), required = search.required.size();
  natural sum{};
  const auto save = [&]() noexcept {
    natural amount{};
    if (!search.intersect(required, amount)) return false;
    return !amount.count ||
           (children.save(box, search.width, search.need(), search.avoid(), amount,
                          search.work, search.err) && search.totals.add(sum, amount, sum));
  };
  for (size_t j = 0; j < length; ++j) {
    const auto* key = menu.masks.data() + menu.rows[offset + j].begin;
    if (!search.child(key, true, save) || !search.append(search.forbidden, key)) return false;
  }
  int cmp{};
  if (!save() || !search.forbidden.resize(original, search.err) ||
      !search.totals.compare(sum, mass, cmp)) return false;
  return !cmp || search.invalid(box, "incomplete first-present partition");
}

// Even a very unbalanced question can be important for pricing. Test the
// branch which lacks *every* clade in a prefix, regardless of earlier
// single-question prices. Emit a separate packing witness for each test.
// In diagnostic mode the live ledger does not change. With children,
// partition on the first strict rejection and otherwise carry the parent.
inline bool absence_audit(priced_extension& search, size_t box, natural mass,
                          const question_set& menu, size_t offset, size_t count,
                          size_t limit, byte_sink ledger, byte_sink witness,
                          adaptive_inputs* children = nullptr) noexcept {
  if (offset > menu.rows.size() || count > menu.rows.size() - offset)
    return search.invalid(box, "missing joint absence menu");
  auto& math = search.totals;
  auto& bans = search.forbidden;
  const auto mark = math.checkpoint(), original = bans.size();
  const auto length = count < limit ? count : limit;
  size_t end = 1, split{};
  natural lo = mass, hi = mass;
  for (size_t j = 0; j < length; ++j) {
    const auto& q = menu.rows[offset + j];
    if (!search.append(bans, menu.masks.data() + q.begin)) return false;
    // Bound the intersection without expanding every combination.
    // M - sum |yes_i| <= |all no| <= min |no_i|.
    int cmp{};
    if (!math.compare(lo, q.yes_mass, cmp)) return false;
    if (cmp <= 0) lo = {};
    else if (!math.sub(lo, q.yes_mass, lo)) return false;
    if (!math.compare(hi, q.no_mass, cmp)) return false;
    if (cmp > 0) hi = q.no_mass;
    if (j + 1 != end) continue;

    best_stats stats{};
    bool rejected{};
    const auto start = search.work.used;
    if (!price_best(search.input, search.ceiling, search.plan, search.price, search.state,
                    search.need(), search.avoid(), search.memory, search.work, witness,
                    rejected, search.err, stats)) return false;
    const auto spent = search.work.used - start;
    const auto field = [&](uint64_t x) noexcept { return search.number(ledger, x); };
    if (!write_uint(ledger, box) || !field(count) || !field(end) || !field(q.site) ||
        !field(q.states) || !search.digits(ledger, lo) || !search.digits(ledger, hi) ||
        !field(rejected) || !field(stats.winner)) return false;
    for (size_t i = 0; i < 4; ++i)
      if (!field(stats.numerator[i]) || !field(stats.denominator[i])) return false;
    if (!field(spent) || !ledger.write("\n")) return false;
    if (children && rejected) {
      split = end;
      break;
    }
    end = end > length / 2 ? length : 2 * end;
  }
  if (!bans.resize(original, search.err) || !math.rewind(mark)) return false;
  // The saved counts must live past the end of the visit.
  return !split || absence_chain(search, box, mass, menu, offset, split, *children);
}

}  // namespace matsen::larch3::family_commands
