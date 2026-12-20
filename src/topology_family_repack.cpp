#include "topology_family_repack.hpp"

#include "topology_certify_repack.hpp"

namespace matsen::family {
namespace {

bool valid(const slack_rows& mirror, const uint64_t* floors, size_t sites, error& err) noexcept {
  if (!mirror.ready || mirror.sites != sites || (sites && !floors))
    return fail(err, errc::invalid_graph, sites, "unverified or incompatible repacking rows");
  return true;
}

bool extent(const slack_rows& mirror, const slack_row& row, error& err) noexcept {
  if (!row.count || row.first > mirror.terms.size() || row.count > mirror.terms.size() - row.first)
    return fail(err, errc::invalid_graph, row.first, "invalid repacking row extent");
  return true;
}

// For residual variables z = x - L >= 0, A*z >= b - A*L. Drop rows with
// nonpositive shifted right side. Keep the original integer coefficients
// and give each remaining original site its own unit capacity.
bool shift(const slack_rows& mirror, const uint64_t* floors, memory_budget& memory,
           topology_bound_meter& work, hybrid_bank& bank, buffer<size_t>& indices, error& err) noexcept {
  buffer<size_t> columns{memory, true};
  if (!work.take(mirror.sites) || !columns.resize(mirror.sites, err) ||
      !indices.reserve(mirror.rows.size(), err) || !bank.rows.reserve(mirror.rows.size(), err) ||
      !bank.coefficients.reserve(mirror.terms.size(), err))
    return false;
  for (size_t i = 0; i < mirror.rows.size(); ++i) {
    const auto& row = mirror.rows[i];
    if (!work.take() || !extent(mirror, row, err) || !work.take(row.count)) return false;
    uint64_t rhs = row.rhs;
    for (size_t j = 0; j < row.count; ++j) {
      const auto& term = mirror.terms[row.first + j];
      if (term.site >= mirror.sites || !term.coefficient || term.coefficient > INT64_MAX)
        return fail(err, errc::invalid_graph, i, "invalid repacking coefficient");
      const auto cost = __uint128_t(term.coefficient) * floors[term.site];
      rhs = cost < rhs ? rhs - uint64_t(cost) : 0;
    }
    if (!rhs) continue;
    if (!work.take(row.count) || !indices.push(i, err) ||
        !bank.rows.push({bank.coefficients.size(), row.count, rhs, 1}, err))
      return false;
    for (size_t j = 0; j < row.count; ++j) {
      const auto& term = mirror.terms[row.first + j];
      auto& id = columns[term.site];
      if (!id) id = ++bank.columns;
      if (!bank.coefficients.push({id - 1, int64_t(term.coefficient)}, err)) return false;
    }
  }
  bank.sites = bank.columns;
  return true;
}

}  // namespace

bool check_repack(const slack_rows& mirror, const uint64_t* floors, size_t sites, uint64_t shifted_base,
                  const repack_term* terms, size_t count, uint64_t numerator, uint64_t denominator,
                  memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  if (!work.take(0) || !valid(mirror, floors, sites, err)) return false;
  if (!denominator || count > mirror.rows.size() || (count && !terms))
    return fail(err, errc::malformed, count, "invalid repacking scale or size");
  uint64_t value{};
  if (!checked_mul(shifted_base, denominator, value))
    return fail(err, errc::overflow, shifted_base, "scaled repacking base overflows");
  buffer<uint64_t> spent{memory, true};
  if (!work.take(sites) || !spent.resize(sites, err)) return false;
  for (size_t i = 0; i < count; ++i) {
    if (!work.take()) return false;
    const auto [index, mass] = terms[i];
    if (!mass || mass > denominator || index >= mirror.rows.size() || (i && terms[i - 1].row >= index))
      return fail(err, errc::malformed, i, "invalid repacking row or mass");
    const auto& row = mirror.rows[index];
    if (!extent(mirror, row, err) || !work.take(row.count)) return false;
    uint64_t rhs = row.rhs;
    for (size_t j = 0; j < row.count; ++j) {
      const auto& term = mirror.terms[row.first + j];
      if (term.site >= sites || !term.coefficient)
        return fail(err, errc::invalid_graph, index, "invalid repacking site");
      const auto debit = __uint128_t(mass) * term.coefficient;
      if (debit > denominator - spent[term.site])
        return fail(err, errc::malformed, index, "repacking exceeds site capacity");
      spent[term.site] += uint64_t(debit);
      const auto cost = __uint128_t(floors[term.site]) * term.coefficient;
      if (cost >= rhs)
        return fail(err, errc::malformed, index, "nonpositive shifted repacking row");
      rhs -= uint64_t(cost);
    }
    uint64_t gain{};
    if (!checked_mul(mass, rhs, gain) || !checked_add(value, gain, value))
      return fail(err, errc::overflow, index, "repacking numerator overflows");
  }
  if (value != numerator) return fail(err, errc::malformed, count, "wrong repacking numerator");
  return work.take(0);
}

bool repack_rows(const slack_rows& mirror, const uint64_t* floors, size_t sites, uint64_t shifted_base,
                 memory_budget& memory, topology_bound_meter& work, repack_result& out, error& err) noexcept {
  if (!work.take(0) || !valid(mirror, floors, sites, err)) return false;
  hybrid_bank bank{memory};
  buffer<size_t> indices{memory, true};
  if (!shift(mirror, floors, memory, work, bank, indices, err)) return false;
  bank.base = shifted_base;
  hybrid_repack fit{memory};
  // Start with the slack basis and use steepest-edge pricing to keep the
  // per-candidate solves small. A pivot stop can still give a usable dual.
  constexpr size_t pivot_limit = 4096;
  constexpr bool complete_pricing = true, fast = true;
  if (!bank.rows.empty() &&
      !repack_hybrid(bank, memory, work, fit, err, {}, pivot_limit, nullptr, false, nullptr, nullptr, 0,
                     false, nullptr, complete_pricing, fast))
    return false;
  repack_result result{memory};
  result.pivots = fit.pivots;
  result.numerator = shifted_base;
  result.denominator = 1;
  if (fit.available) {
    if (fit.selected.empty() || bank.columns > fit.packing.prices.size() ||
        fit.selected.size() != fit.packing.prices.size() - bank.columns)
      return fail(err, errc::invalid_graph, bank.columns, "incomplete repacking selection");
    result.numerator = fit.packing.numerator;
    result.denominator = fit.packing.denominator;
    if (!work.take(fit.selected.size()) || !result.terms.reserve(fit.selected.size(), err)) return false;
    for (size_t i = 0; i < fit.selected.size(); ++i) {
      if (fit.selected[i].row >= indices.size())
        return fail(err, errc::invalid_graph, i, "unknown shifted repacking row");
      const auto row = indices[fit.selected[i].row];
      const auto mass = fit.packing.prices[bank.columns + i];
      if (!result.terms.push({row, mass}, err)) return false;
    }
  }
  // The optimizer only proposes a packing. Recheck it without compressed
  // coordinates, advisory prices or any arithmetic from the old packing.
  if (!check_repack(mirror, floors, sites, shifted_base, result.terms.data(), result.terms.size(),
                    result.numerator, result.denominator, memory, work, err))
    return false;
  out = static_cast<repack_result&&>(result);
  return true;
}

}  // namespace matsen::family
