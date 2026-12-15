#include "../../src/topology_certify_repack.hpp"

#include <stdio.h>

namespace {

using namespace matsen;

#define CHECK(x)                                                                                             \
  do {                                                                                                       \
    if (!(x)) {                                                                                              \
      fprintf(stderr, "hybrid repack %d: %s\n", __LINE__, #x);                                               \
      return false;                                                                                          \
    }                                                                                                        \
  } while (false)

// Exercise prices as *numerical* separator advice. Compare only on these
// small, well-conditioned complete solves. The proof is the exact replay.
bool complete(const hybrid_bank& bank, const hybrid_repack& out, memory_budget& memory) {
  CHECK(out.available && out.converged && out.dual.size() == bank.columns);
  double dual = double(bank.base);
  for (size_t i = 0; i < bank.columns; ++i) {
    CHECK(out.dual[i] >= 0);
    if (i < bank.sites) dual += out.dual[i];
  }
  for (const auto& r : bank.rows) {
    double reduced = double(r.rhs);
    for (size_t i = 0; i < r.count; ++i) {
      const auto& c = bank.coefficients[r.first + i];
      reduced -= double(c.value) * out.dual[c.column];
    }
    CHECK(reduced < 1e-8);
  }
  error err{};
  topology_bound_meter work{1000000};
  hybrid_packing proof{memory};
  CHECK(check_hybrid_packing(bank, {out.selected.data(), out.selected.size()}, memory, work, proof, err));
  CHECK(proof.numerator == out.packing.numerator && proof.denominator == out.packing.denominator);
  CHECK(proof.lower == out.packing.lower);
  CHECK(__builtin_fabs(double(proof.numerator) / double(proof.denominator) - dual) < 1e-8);
  return true;
}

// Enumerate half-integral solutions independently on all nonempty graphs
// on four sites. Fractional matching on a triangle needs the halves.
bool graphs() {
  for (unsigned mask = 1; mask < 64; ++mask) {
    memory_budget memory;
    topology_bound_meter work{1000000};
    error err{};
    hybrid_bank bank{memory};
    bank.base = 5;
    bank.sites = bank.columns = 4;
    unsigned edge = 0, states = 1;
    for (size_t i = 0; i < 4; ++i)
      for (size_t j = i + 1; j < 4; ++j, ++edge) {
        if (!(mask & (1u << edge))) continue;
        CHECK(bank.rows.push({bank.coefficients.size(), 2, 1, 1 + edge}, err));
        CHECK(bank.coefficients.push({i, 1}, err));
        CHECK(bank.coefficients.push({j, 1}, err));
        states *= 3;
      }
    uint64_t best{};
    for (unsigned id = 0; id < states; ++id) {
      unsigned code = id, used[4]{}, sum{};
      for (const auto& r : bank.rows) {
        const auto mass = code % 3;
        code /= 3;
        sum += mass;
        used[bank.coefficients[r.first].column] += mass;
        used[bank.coefficients[r.first + 1].column] += mass;
      }
      if (used[0] <= 2 && used[1] <= 2 && used[2] <= 2 && used[3] <= 2 && sum > best) best = sum;
    }
    hybrid_repack out{memory};
    CHECK(repack_hybrid(bank, memory, work, out, err));
    CHECK(complete(bank, out, memory));
    CHECK(out.packing.numerator * 2 == (2 * bank.base + best) * out.packing.denominator);
  }
  return true;
}

bool signed_bridge() {
  memory_budget memory;
  topology_bound_meter work{100000};
  error err{};
  hybrid_bank bank{memory};
  bank.base = 7;
  bank.sites = 2;
  bank.columns = 5;
  // Incidence comes first. The bridge pays two identical occurrence
  // columns, charges two identical sites and includes a non-unit divisor.
  const hybrid_coefficient a[]{{2, 2}, {3, 2}, {1, 3}, {0, 3}, {3, -2}, {2, -2}, {4, -1}};
  for (const auto term : a) CHECK(bank.coefficients.push(term, err));
  CHECK(bank.rows.push({0, 2, 5, 7}, err));
  CHECK(bank.rows.push({2, 5, 1, 4}, err));
  hybrid_repack out{memory};
  CHECK(repack_hybrid(bank, memory, work, out, err));
  CHECK(complete(bank, out, memory));
  CHECK(out.packing.lower == 9 && out.selected.size() == 2);
  CHECK(out.dual[0] == out.dual[1] && out.dual[2] == out.dual[3] && out.dual[4] == 0);
  CHECK(out.selected[0].weight.numerator == 7 && out.selected[0].weight.denominator == 3);
  CHECK(out.selected[1].weight.numerator == 4 && out.selected[1].weight.denominator == 3);
  // A new alternative displaces a previously optimal feasible warm start.
  CHECK(bank.rows.push({2, 2, 9}, err));
  CHECK(repack_hybrid(bank, memory, work, out, err, {out.selected.data(), out.selected.size()}));
  CHECK(complete(bank, out, memory));
  CHECK(out.packing.lower == 10 && out.selected.size() == 1 && out.selected[0].row == 2);
  const topology_weight_selection bad{0, {7, 3}};
  CHECK(!repack_hybrid(bank, memory, work, out, err, {&bad, 1}));
  CHECK(err.code == errc::malformed && !out.available && out.dual.empty());
  return true;
}

bool rounded_capacity() {
  memory_budget memory;
  topology_bound_meter work{1000000};
  error err{};
  hybrid_bank bank{memory};
  // The LP uses 1/p for each pair of decisions. Their common denominator
  // exceeds the proposal grid. Rounding just 1/13 to the nearest grid point
  // overdraws a site and clipping its supplier alone overdraws an occurrence.
  constexpr int64_t primes[]{3, 5, 7, 11, 13, 17, 19, 23, 29};
  bank.sites = 9;
  bank.columns = 18;
  for (size_t i = 0; i < bank.sites; ++i) {
    const auto p = primes[i];
    CHECK(bank.rows.push({3 * i, 1, uint64_t(p)}, err));
    CHECK(bank.coefficients.push({bank.sites + i, p}, err));
    CHECK(bank.rows.push({3 * i + 1, 2, 0}, err));
    CHECK(bank.coefficients.push({i, p}, err));
    CHECK(bank.coefficients.push({bank.sites + i, -p}, err));
  }
  hybrid_repack out{memory};
  CHECK(repack_hybrid(bank, memory, work, out, err));
  CHECK(out.available && out.converged && out.selected.size() == 18);
  CHECK(out.packing.lower == 9 && out.packing.numerator < 9 * out.packing.denominator);
  for (size_t i = 0; i < bank.sites; ++i) {
    CHECK(out.packing.prices[i] < uint64_t(primes[i]));
    CHECK(out.packing.prices[bank.sites + i] == 0);
  }
  return true;
}

bool no_mass() {
  memory_budget memory;
  topology_bound_meter work{100000};
  error err{};
  hybrid_bank bank{memory};
  bank.sites = 1;
  bank.columns = 2;
  hybrid_repack out{memory};
  CHECK(repack_hybrid(bank, memory, work, out, err));
  CHECK(!out.available && out.converged && out.dual.size() == 2 && out.dual[0] == 0 && out.dual[1] == 0);
  // Identical incidence across a site and an occurrence cannot be merged.
  CHECK(bank.coefficients.push({0, 1}, err));
  CHECK(bank.coefficients.push({1, 1}, err));
  CHECK(bank.rows.push({0, 2, 1}, err));
  CHECK(repack_hybrid(bank, memory, work, out, err));
  CHECK(!out.available && out.converged && out.dual[0] == 0 && out.dual[1] == 1);
  bank.coefficients[1].column = 0;
  CHECK(!repack_hybrid(bank, memory, work, out, err));
  CHECK(err.code == errc::malformed);
  return true;
}

bool limits() {
  memory_budget memory;
  error err{};
  hybrid_bank bank{memory};
  bank.sites = bank.columns = 80;
  for (size_t i = 0; i < bank.sites; ++i) {
    CHECK(bank.coefficients.push({i, 1}, err));
    CHECK(bank.rows.push({i, 1, 1}, err));
  }
  hybrid_repack out{memory};
  topology_bound_meter too_small{1};
  CHECK(!repack_hybrid(bank, memory, too_small, out, err));
  CHECK(too_small.stop == topology_bound_stop::work_limit && !out.available);
  memory_budget tiny{128};
  topology_bound_meter work{1000000};
  CHECK(!repack_hybrid(bank, tiny, work, out, err));
  CHECK(err.code == errc::resource_limit && tiny.current() == 0);
  err = {};
  topology_bound_meter partial{15000};
  CHECK(repack_hybrid(bank, memory, partial, out, err));
  CHECK(out.available && !out.converged && out.pivots > 0 && out.pivots < bank.sites);
  CHECK(partial.used <= partial.limit && partial.stop == topology_bound_stop::none);
  CHECK(out.packing.lower == out.pivots);
  CHECK(repack_hybrid(bank, memory, work, out, err));
  CHECK(complete(bank, out, memory) && out.packing.lower == bank.sites);
  // Unrounded masses are advice for the quartet solver. Hitting a pivot
  // cap keeps the earlier checked warm slate and reports nonconvergence.
  buffer<double> raw{memory, true};
  CHECK(repack_hybrid(bank, memory, work, out, err, {out.selected.data(), out.selected.size()}, 2, &raw));
  CHECK(out.pivots == 2 && !out.converged && out.available && out.packing.lower == bank.sites);
  CHECK(raw.size() == bank.rows.size());
  double sum{};
  for (auto v : raw) sum += v;
  CHECK(sum == 2);
  // An early stop may not evict the previous exact packing.
  topology_bound_meter again{15000};
  CHECK(repack_hybrid(bank, memory, again, out, err, {out.selected.data(), out.selected.size()}));
  CHECK(out.available && !out.converged && out.packing.lower == bank.sites);
  bank.base = UINT64_MAX;
  hybrid_repack overflow{memory};
  CHECK(!repack_hybrid(bank, memory, work, overflow, err));
  CHECK(err.code == errc::overflow && !overflow.available);
  return true;
}

} // namespace

int main() {
  return graphs() && signed_bridge() && rounded_capacity() && no_mass() && limits() ? 0 : 1;
}
