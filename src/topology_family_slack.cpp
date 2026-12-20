#include "topology_family_slack.hpp"

#include "topology_certify_hybrid_math.hpp"

namespace matsen::family {

bool copy_slack(const hybrid_bank& bank, topology_weight_slate_view slate, const hybrid_packing& packing,
                topology_bound_meter& work, slack_rows& out) noexcept {
  out.reset();
  if (!slate.data || bank.columns < bank.sites || bank.columns > packing.prices.size() ||
      slate.size != packing.prices.size() - bank.columns)
    return false;
  uint64_t count{};
  for (size_t i = 0; i < slate.size; ++i) {
    if (!work.take() || slate.data[i].row >= bank.rows.size()) return false;
    const auto& row = bank.rows[slate.data[i].row];
    if (row.first > bank.coefficients.size() || row.count > bank.coefficients.size() - row.first ||
        !checked_add(count, row.count, count))
      return false;
  }
  // Reserve once, allowing for both allocation headers. Keep this
  // independent of any budget or error in the original score proof.
  error ignored{};
  uint64_t rows_bytes{}, terms_bytes{}, bytes{};
  if (count > SIZE_MAX || !checked_mul(slate.size, sizeof(slack_row), rows_bytes) ||
      !checked_mul(count, sizeof(slack_term), terms_bytes) || !checked_add(rows_bytes, terms_bytes, bytes) ||
      !checked_add(bytes, 64, bytes) || bytes > out.bytes_limit ||
      !out.rows.reserve(slate.size, ignored) || !out.terms.reserve(size_t(count), ignored))
    return false;
  for (size_t i = 0; i < slate.size; ++i) {
    const auto& row = bank.rows[slate.data[i].row];
    if (!work.take() || !work.take(row.count)) return false;
    // A negative auxiliary coefficient could absorb apparent slack.
    // Restrict the mirror to inequalities entirely on original sites.
    bool usable = true;
    for (size_t j = 0; j < row.count; ++j) {
      const auto& term = bank.coefficients[row.first + j];
      if (term.column >= bank.sites || term.value < 0) {
        usable = false;
        break;
      }
    }
    if (!usable) continue;
    // The slack price already accounts for the row's integer divisor.
    const auto price = packing.prices[bank.columns + i];
    if (!work.take(row.count) || !out.rows.push({out.terms.size(), row.count, row.rhs, price}, ignored))
      return false;
    for (size_t j = 0; j < row.count; ++j) {
      const auto& term = bank.coefficients[row.first + j];
      if (!out.terms.push({term.column, uint64_t(term.value)}, ignored)) return false;
    }
  }
  out.sites = bank.sites;
  return work.take(0);
}

bool slack_bound(const slack_rows& mirror, const uint64_t* floors, size_t sites,
                 topology_bound_meter& work, uint64_t& credit, error& err) noexcept {
  credit = 0;
  if (!mirror.ready || mirror.sites != sites || (sites && !floors))
    return fail(err, errc::invalid_graph, sites, "unverified or incompatible family slack rows");
  uint64_t total{};
  for (const auto& row : mirror.rows) {
    if (!work.take()) return false;
    if (row.first > mirror.terms.size() || row.count > mirror.terms.size() - row.first)
      return fail(err, errc::invalid_graph, row.first, "invalid family slack extent");
    if (!work.take(row.count)) return false;
    uint64_t lhs{};
    for (size_t j = 0; j < row.count; ++j) {
      const auto& term = mirror.terms[row.first + j];
      if (term.site >= sites)
        return fail(err, errc::invalid_graph, term.site, "foreign family slack coordinate");
      uint64_t value{};
      if (!checked_mul(term.coefficient, floors[term.site], value) || !checked_add(lhs, value, lhs))
        return fail(err, errc::overflow, term.site, "family slack sum overflows");
    }
    // Both the row and its slack are measured before any rounding.
    // A*x >= b and x >= floors imply slack >= max(0, A*floors - b).
    uint64_t extra{};
    if (lhs > row.rhs && (!checked_mul(lhs - row.rhs, row.price, extra) ||
                         !checked_add(total, extra, total)))
      return fail(err, errc::overflow, row.first, "family slack price overflows");
  }
  if (!work.take(0)) return false;
  credit = total;
  return true;
}

}  // namespace matsen::family
