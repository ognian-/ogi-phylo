#include "../../src/topology_certify_complete.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "complete refit %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

struct fixture {
  memory_budget memory{1 << 20};
  topology_bound_meter work{1'000'000};
  error err{};
  hybrid_bank bank{memory};
  buffer<hybrid_basis_index> keys{memory, true};
  hybrid_repack out{memory};
  hybrid_carry carry{memory};
  completion_stats stats{};

  fixture() {
    bank.sites = 4;
    bank.columns = 6;
    bank.base = 100;
    row(1, {0, 1}, {1, 1});
    row(1, {1, 1}, {2, 1});
    row(0, {0, 1}, {4, -1});
    row(3, {4, 1});
    row(0, {1, 1}, {5, -1});
    row(2, {5, 1});
    row(9, {2, 2}, {3, 2});
    bank.rows[6].divisor = 3;
    CHECK(keys.push({0, 0}, err));
    CHECK(keys.push({1, 1}, err)); // binding with zero mass
    CHECK(out.selected.push({0, {1, 1}}, err));
  }

  void row(uint64_t rhs, hybrid_coefficient a, hybrid_coefficient b = {}) {
    CHECK(bank.rows.push({bank.coefficients.size(), b.value ? 2u : 1u, rhs}, err));
    CHECK(bank.coefficients.push(a, err));
    if (b.value) CHECK(bank.coefficients.push(b, err));
  }

  bool run(bool binding = true, bool fast = false) {
    return complete_refit(bank, {out.selected.data(), out.selected.size()}, binding ? &keys : nullptr,
                          6, memory, work, out, stats, err, &carry, fast);
  }
};

void full_bank(bool fast) {
  for (int mode = 0; mode < 3; ++mode) {
    fixture f;
    if (!mode) f.out.selected.clear();
    CHECK(f.run(mode == 2, fast));
    const auto& s = f.stats;
    CHECK(s.rows == 7 && s.columns == 6 && s.warm_rows == size_t(mode != 0));
    CHECK(s.basis_used == (mode == 2) && s.zero_basics == size_t(mode == 2));
    CHECK(s.active == size_t(mode) && s.dormant == 7 - s.active && s.awakened == 5);
    CHECK(s.work == f.work.used && s.pivots && s.scans && !s.limited);
    CHECK(s.fast == fast && s.full_scans && s.priced_rows);
    CHECK(s.scans == s.full_scans + s.partial_scans);
    CHECK(s.converged && !s.violations && s.max_violation < 1e-7);
    CHECK(f.out.available && f.out.converged && f.out.dual.size() == 6);
    CHECK(f.carry.owner == &f.bank && f.carry.rows == 7 && f.carry.primitives == 6);
    CHECK(!f.carry.active.empty());
    // Occurrence 4 is worth 3, occurrence 5 only 2. Pooling them would
    // incorrectly buy two copies of the more valuable demand.
    hybrid_packing checked{f.memory};
    CHECK(check_hybrid_packing(f.bank, {f.out.selected.data(), f.out.selected.size()},
                               f.memory, f.work, checked, f.err));
    CHECK(checked.numerator == 219 && checked.denominator == 2 && checked.lower == 110);
    for (size_t j = 0; j < 6; ++j) CHECK(!checked.prices[j]);
    CHECK(f.out.selected[4].weight.numerator == 3 && f.out.selected[4].weight.denominator == 2);
  }
}

void rounded_restart() {
  // The checked payments leave slack on nominally binding columns.
  // Only an independent solve of the named basis can justify its use.
  fixture slow, fast;
  slow.out.selected[0].weight = fast.out.selected[0].weight = {99'999'999, 100'000'000};
  CHECK(slow.run() && !slow.stats.basis_used);
  CHECK(fast.run(true, true) && fast.stats.basis_used && fast.stats.zero_basics == 1);
  CHECK(fast.out.packing.lower == 110 && fast.stats.converged);
  fixture invalid;
  invalid.keys[1].column = 2; // at the proposed basis site 1 has load two
  CHECK(invalid.run(true, true) && !invalid.stats.basis_used && invalid.out.packing.lower == 110);
  fixture excess;
  excess.out.selected[0].weight = {100'000'001, 100'000'000};
  CHECK(!excess.run(true, true) && !excess.out.available && excess.err.code == errc::malformed);
}

void periodic_pricing() {
  fixture f;
  f.bank = hybrid_bank{f.memory};
  f.bank.sites = f.bank.columns = 96;
  f.out.selected.clear();
  for (size_t j = 0; j < f.bank.sites; ++j) f.row(96 - j, {j, 1});
  f.work.limit = 20'000'000;
  CHECK(f.run(false, true) && f.stats.converged && f.out.packing.lower == 96 * 97 / 2);
  CHECK(f.stats.full_scans >= 4 && f.stats.partial_scans > 64);
  CHECK(f.stats.priced_rows < 96 * 97 / 4 && f.stats.violations == 0);
  // Hard interruptions during a new call cannot publish the old slate.
  f.work.limit = f.work.used + 1;
  CHECK(!f.run(false, true) && f.stats.limited && !f.stats.converged && !f.out.available);
}

void safeguards() {
  fixture fallback;
  fallback.keys[1].column = 2; // loose capacity, fall back to warm support
  CHECK(fallback.run() && !fallback.stats.basis_used && fallback.out.packing.lower == 110);
  fixture bad;
  bad.out.selected[0].weight.numerator = 2;
  CHECK(!bad.run() && bad.err.code == errc::malformed && !bad.out.available);
  fixture dormant;
  dormant.bank.coefficients[dormant.bank.rows[6].first].column = 6;
  CHECK(!dormant.run() && dormant.err.code == errc::malformed);
  fixture over;
  over.bank.base = UINT64_MAX;
  CHECK(!over.run() && over.err.code == errc::overflow && !over.out.available);
  fixture soft;
  soft.work.limit = 640;
  CHECK(soft.run(false) && soft.out.available && soft.out.packing.lower == 101);
  CHECK(soft.stats.limited && !soft.stats.converged && soft.stats.violations);
  CHECK(soft.work.stop == topology_bound_stop::none && soft.work.used <= soft.work.limit);
  fixture hard;
  CHECK(hard.run());
  hard.work.limit = hard.work.used;
  CHECK(!hard.run(false) && hard.work.stop == topology_bound_stop::work_limit);
  CHECK(hard.stats.limited && !hard.out.available && hard.out.selected.empty() && !hard.carry.owner);
}
} // namespace

int main() {
  full_bank(false);
  full_bank(true);
  rounded_restart();
  periodic_pricing();
  safeguards();
}
