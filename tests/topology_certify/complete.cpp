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

  void reset(size_t sites) {
    bank = hybrid_bank{memory};
    bank.sites = bank.columns = sites;
    keys.clear();
    out.selected.clear();
  }

  void insert(size_t at, size_t site, uint64_t rhs) {
    const auto n = bank.rows.size();
    row(rhs, {site, 1});
    const auto added = bank.rows[n];
    for (size_t j = n; j > at; --j) bank.rows[j] = bank.rows[j - 1];
    bank.rows[at] = added;
    for (auto& k : keys) k.row += k.row >= at;
    for (auto& pick : out.selected) pick.row += pick.row >= at;
  }

  bool grow(size_t primitives, const completion_append* delta, bool fast = true) {
    const auto before = work.used;
    const bool ok = complete_refit(bank, {out.selected.data(), out.selected.size()},
                                   keys.empty() ? nullptr : &keys, primitives, memory, work,
                                   out, stats, err, &carry, fast, delta);
    CHECK(stats.work == work.used - before && stats.reuse_work <= stats.work);
    return ok;
  }

  void exact(uint64_t expected) {
    hybrid_packing checked{memory};
    CHECK(out.available && stats.converged && stats.full_scans && !stats.violations);
    CHECK(check_hybrid_packing(bank, {out.selected.data(), out.selected.size()},
                               memory, work, checked, err));
    CHECK(checked.numerator == expected * checked.denominator && checked.lower == expected);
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

void additions(bool joint, bool fast) {
  fixture f;
  f.reset(4);
  f.row(2, {1, 1});
  f.row(1, {0, 1});
  f.row(1, {2, 1}, {3, 1}); // identical capacities split on extension
  const size_t primitives = joint ? 3 : 1;
  CHECK(f.grow(primitives, nullptr, fast));
  f.exact(4);
  CHECK(!f.stats.reuse_attempted);
  // Fallback keys are present too. A successful reuse must skip their
  // installation pivots even when a cut moves past both insertions.
  for (size_t i = 0; i < 3; ++i) CHECK(f.keys.push({i, i}, f.err));
  f.insert(joint ? 2 : 1, 3, 4);
  f.insert(1, 2, 3);
  const auto delta = joint ? completion_append{1, 1, 2, 1} : completion_append{1, 2};
  CHECK(f.grow(primitives + 2, &delta, fast));
  CHECK(f.stats.reuse_attempted && f.stats.reused && !f.stats.reuse_fallback);
  CHECK(f.stats.reuse_work && f.stats.reuse_basics == 3 && !f.stats.reuse_zero);
  CHECK(f.stats.basis_used && f.stats.awakened == 2 && f.carry.rows == 5);
  f.exact(10);

  f.keys.clear();
  f.insert(primitives + 2, 0, 0); // a whole round with no improving row
  const completion_append last{primitives + 2, 1};
  CHECK(f.grow(primitives + 3, &last, fast));
  CHECK(f.stats.reused && f.stats.reuse_basics == 4 && !f.stats.pivots);
  CHECK(f.carry.restores == 1 && f.carry.primitives == primitives + 3);
  f.exact(10);
}

void reentered_slack() {
  fixture f;
  // The slack for the last capacity reentered in slot zero. Free that
  // slot across an inverse page boundary and immediately use it again.
  constexpr auto page = hybrid_carry::page_rows, p = page + 1;
  f.reset(p);
  f.work.limit = 20'000'000;
  auto& cache = f.carry;
  cache.owner = &f.bank;
  cache.sites = cache.columns = cache.stride = p;
  cache.rows = cache.primitives = page;
  CHECK(cache.active.push({page + page, 0}, f.err));
  for (size_t i = 0; i < p; ++i) {
    auto& block = cache.inverse[i / page];
    if (!(i % page)) block = buffer<double>{f.memory, true};
    CHECK(block.resize(block.size() + p, f.err));
    block[(i % page) * p + (i ? i - 1 : page)] = 1;
    if (!i) continue;
    CHECK(cache.active.push({i - 1, i}, f.err));
    f.row(1, {i - 1, 1});
  }
  f.row(1, {page, 1});
  const completion_append delta{page, 1};
  CHECK(f.grow(p, &delta));
  CHECK(f.stats.reused && f.stats.reuse_slots == p && f.stats.reuse_basics == page);
  CHECK(f.stats.pivots == 1 && f.carry.active.size() == p);
  f.exact(p);
}

void reuse_checks() {
  // The old first inverse page alone reserves 128 KiB. Admit translation
  // but leave too little for the index until the old pages are released.
  fixture tight;
  tight.reset(128);
  tight.row(1, {0, 1});
  CHECK(tight.grow(1, nullptr) && tight.carry.stride == 128);
  tight.row(1, {1, 1});
  const auto charge = tight.memory.limit() - tight.memory.current() - 4096;
  CHECK(tight.memory.charge(charge, tight.err));
  const completion_append extra{1, 1};
  CHECK(tight.grow(2, &extra));
  CHECK(tight.stats.reuse_fallback && !tight.stats.reused && tight.stats.reuse_work);
  CHECK(tight.carry.stride < 128 && tight.err.code == errc::none);
  tight.memory.uncharge(charge);
  tight.exact(2);

  fixture zero;
  zero.reset(2);
  zero.row(1, {0, 1}, {1, 1});
  zero.row(1, {1, 1});
  CHECK(zero.keys.push({0, 0}, zero.err) && zero.keys.push({1, 1}, zero.err));
  CHECK(zero.out.selected.push({0, {1, 1}}, zero.err));
  CHECK(zero.grow(2, nullptr) && zero.stats.basis_used);
  zero.row(1, {0, 1});
  const completion_append delta{2, 1};
  CHECK(zero.grow(3, &delta) && zero.stats.reused && zero.stats.reuse_zero == 1);
  zero.exact(2);

  for (int fault = 0; fault < 9; ++fault) {
    fixture f;
    f.reset(1);
    f.row(3, {0, 1});
    CHECK(f.grow(1, nullptr));
    CHECK(f.keys.push({0, 0}, f.err));
    f.row(2, {0, 1});
    completion_append change{1, 1};
    switch (fault) {
      case 0: f.carry.inverse[0][0] = 4; break;
      case 1: change.added = SIZE_MAX; break;
      case 2: f.carry.owner = &zero.bank; break;
      case 3: f.carry.inverse[0].clear(); break;
      case 4: f.carry.active[0].row = SIZE_MAX; break;
      // Consistency accepts this, but the full residual audit rejects
      // the prices. The retry must charge both scans.
      case 5: f.carry.inverse[0][0] -= 5e-7; break;
      case 6: f.carry.inverse[0][0] += 5e-7; break;
      case 7: f.out.selected[0].weight.numerator = 2; break;
      case 8: f.work.limit = f.work.used + 1; break;
    }
    if (fault >= 7) {
      CHECK(!f.grow(2, &change) && !f.out.available && !f.carry.owner);
      CHECK(fault == 7 ? f.err.code == errc::malformed : f.stats.limited);
      continue;
    }
    CHECK(f.grow(2, &change));
    CHECK(f.stats.reuse_attempted && !f.stats.reused && f.stats.reuse_fallback);
    CHECK(f.stats.basis_used && f.stats.pivots == 1 && f.carry.owner == &f.bank);
    CHECK(f.stats.full_scans == (fault >= 5 ? 2u : 1u));
    f.exact(3);
  }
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
  for (int mode = 0; mode < 4; ++mode) additions(mode & 1, mode & 2);
  reentered_slack();
  reuse_checks();
  safeguards();
}
