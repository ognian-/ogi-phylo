#include "../../src/topology_certify_active.hpp"

#include <stdio.h>

namespace {
using namespace matsen;

#define CHECK(x)                                                                                           \
  do {                                                                                                     \
    if (!(x)) {                                                                                            \
      fprintf(stderr, "active %d: %s\n", __LINE__, #x);                                                     \
      return false;                                                                                        \
    }                                                                                                      \
  } while (false)

struct fixture {
  memory_budget memory;
  topology_bound_meter work{1000000};
  error err{};
  hybrid_bank bank{memory};
  hybrid_carry carry{memory};
  hybrid_repack out{memory};
  buffer<uint8_t> keep{memory};
  buffer<hybrid_basis_index> keys{memory};
  uint64_t forced{}, projection_work{};

  bool setup() {
    bank.sites = 3;
    bank.columns = 5;
    const hybrid_coefficient a[]{{0, 1}, {1, 1}, {2, 1}, {0, 1}, {2, 1}};
    const hybrid_inequality rows[]{{0, 1, 4}, {0, 2, 1}, {2, 1, 2},
                                   {1, 1, 1}, {2, 1, 3}, {3, 2, 5}};
    for (auto v : a) CHECK(bank.coefficients.push(v, err));
    for (auto r : rows) CHECK(bank.rows.push(r, err));
    CHECK(keys.push({1, 0}, err) && keys.push({3, 1}, err) && keys.push({4, 2}, err));
    CHECK(keep.resize(bank.rows.size(), err));
    return true;
  }

  bool fit(size_t primitives, size_t limit = 100, topology_weight_slate_view warm = {},
           bool binding = false, bool devex = false) {
    return repack_active(bank, memory, work, out, err, warm, limit, true,
                         binding ? &keys : nullptr, &carry, primitives, devex, keep, &forced, &projection_work);
  }

  bool exact(uint64_t n) {
    CHECK(out.available && out.dual.size() == bank.columns);
    CHECK(carry.owner == &bank && carry.rows == bank.rows.size());
    for (auto k : carry.active)
      CHECK(k.row >= bank.rows.size() ? k.row - bank.rows.size() < bank.columns : keep[k.row] == 1);
    hybrid_packing proof{memory};
    CHECK(check_hybrid_packing(bank, {out.selected.data(), out.selected.size()}, memory, work, proof, err));
    CHECK(proof.numerator == n * proof.denominator && proof.numerator == out.packing.numerator);
    CHECK(proof.denominator == out.packing.denominator && proof.prices.size() == out.packing.prices.size());
    for (size_t i = 0; i < proof.prices.size(); ++i) CHECK(proof.prices[i] == out.packing.prices[i]);
    return true;
  }
};

bool insertion(bool devex) {
  fixture f;
  CHECK(f.setup());
  const topology_weight_selection hint[]{{1, {1, 1}}, {4, {1, 1}}};
  CHECK(f.fit(4, 3, {hint, 2}, true, devex) && f.out.restarted && f.out.converged && f.exact(4));
  CHECK(f.forced == 3 && f.keep[1] && f.keep[3] && f.keep[4]);
  // The dormant optimum is larger. Its positive reduced cost must be
  // visible in the original coordinates, including unused occurrences.
  CHECK(f.out.dual[0] < 4 && f.out.dual[3] == 0 && f.out.dual[4] == 0);
  auto& rows = f.bank.rows;
  CHECK(rows.resize(7, f.err));
  rows[6] = rows[5];
  rows[5] = rows[4];
  rows[4] = {0, 1, 2};
  f.keep.clear();
  CHECK(f.keep.resize(7, f.err));
  f.keep[4] = 1;
  // Only the selection is pre-shifted. The old zero-mass basic row
  // and shifted cut must survive even with zero pivots remaining.
  for (auto& pick : f.out.selected)
    if (pick.row >= 4) ++pick.row;
  CHECK(f.fit(5, 0, {f.out.selected.data(), f.out.selected.size()}, false, devex));
  CHECK(f.exact(4) && !f.out.converged && f.forced == 6);
  CHECK(f.carry.restores == 1 && f.carry.basics == 3 && f.carry.zero == 1 && f.carry.primitives == 5);
  CHECK(f.keep[1] && f.keep[3] && f.keep[4] && f.keep[5] && !f.keep[6]);
  CHECK(f.fit(5, 1, {}, false, devex) && f.out.converged && f.exact(6));
  CHECK(f.out.selected.size() == 3 && f.out.selected[0].row == 3 && f.out.selected[2].row == 5);
  // Moving the window backwards in full row order can change *all*
  // compact positions. The previous basis still defines the next fit.
  for (auto& bit : f.keep) bit = 0;
  f.keep[0] = 1;
  CHECK(f.fit(5, 1, {}, false, devex) && f.exact(8) && f.out.selected[0].row == 0);
  CHECK(f.carry.restores == 3 && !f.carry.fallbacks && !f.keep[1]);
  CHECK(f.projection_work && f.projection_work + f.carry.work < f.work.used);
  f.carry.active[0].row = SIZE_MAX;
  CHECK(f.fit(5) && f.carry.fallbacks == 1 && f.exact(8));
  return true;
}

bool signed_loads() {
  fixture f;
  f.bank.sites = 1;
  f.bank.columns = 3;
  const hybrid_coefficient terms[]{{1, 1}, {0, 1}, {1, -1}, {2, -1}};
  for (auto t : terms) CHECK(f.bank.coefficients.push(t, f.err));
  CHECK(f.bank.rows.push({0, 1, 2, 3}, f.err) && f.bank.rows.push({1, 1, 1}, f.err) &&
        f.bank.rows.push({1, 3, 0, 5}, f.err) && f.keep.resize(3, f.err));
  CHECK(f.fit(3) && f.out.converged && !f.out.available && f.out.dual.size() == 3);
  f.keep[0] = 1;
  CHECK(f.fit(3) && f.out.converged && !f.out.available && f.out.dual[1] == 2);
  f.keep[2] = 1;
  CHECK(f.fit(3) && f.exact(2));
  CHECK(f.out.selected.size() == 2 && f.out.selected[1].row == 2 && f.carry.zero == 1);
  CHECK(f.out.selected[0].weight.numerator == 3 && f.out.selected[1].weight.numerator == 5);
  return true;
}

bool slack_groups() {
  fixture f;
  f.bank.sites = f.bank.columns = 2;
  for (size_t i = 0; i < 2; ++i) {
    CHECK(f.bank.coefficients.push({i, 1}, f.err));
    CHECK(f.bank.rows.push({i, 1, 1}, f.err));
    CHECK(f.keep.push(1, f.err));
  }
  CHECK(f.bank.rows.push({0, 2, 0}, f.err) && f.keep.push(0, f.err));
  CHECK(f.fit(3) && f.exact(2) && f.carry.active.size() == 2);
  // Reenter the original slacks on both unit rows. Their two columns
  // are the identity, so the exact inverse remains unchanged. Dropping
  // the unpaid unit rows first merges their signatures, then removes all
  // remaining positive terms. Both bases still transport without a pivot.
  for (auto& k : f.carry.active) k.row = f.carry.rows + k.column;
  f.keep[0] = f.keep[1] = 0;
  f.keep[2] = 1;
  CHECK(f.fit(3) && f.carry.restores == 1 && !f.out.pivots && !f.out.available);
  f.keep[2] = 0;
  CHECK(f.fit(3) && f.carry.restores == 2 && !f.out.pivots && !f.carry.fallbacks);
  return true;
}

bool rejects() {
  for (unsigned i = 0; i < 6; ++i) {
    fixture f;
    CHECK(f.setup());
    topology_weight_selection pick{1, {1, 1}};
    switch (i) {
      case 0: f.keep.pop(); break;
      case 1: f.keep[0] = 2; break;
      case 2: f.keys[0].row = 6; break;
      case 3: f.keys[1].column = 5; break;
      case 4: pick.row = 6; break;
      case 5: f.bank.rows[1].first = SIZE_MAX; break;
    }
    CHECK(!f.fit(4, 3, {&pick, 1}, true));
    CHECK(f.err.code == errc::malformed && !f.out.available && f.out.dual.empty());
  }
  return true;
}

bool limits() {
  fixture f;
  CHECK(f.setup());
  f.keep[0] = 1;
  CHECK(f.fit(4) && f.out.available);
  const auto start = f.work.used;
  CHECK(f.fit(4) && f.out.pivots == 0 && f.out.converged);
  // Measure the exact cost again with the soft reserve for readback
  // engaged. Under this cap the solver can omit its last pricing scan.
  const auto before = f.work.used;
  f.work.limit = before + (before - start);
  CHECK(f.fit(4) && f.out.available);
  const auto cost = f.work.used - before;
  // Exhaust during the final full replay. Discard local ordinals,
  // including the temporary owner, before returning to the caller.
  f.work.limit = f.work.used + cost - 1;
  CHECK(!f.fit(4) && f.work.stop == topology_bound_stop::work_limit);
  CHECK(!f.out.available && f.out.dual.empty() && !f.carry.owner);
  memory_budget tiny{1};
  topology_bound_meter work{1000000};
  CHECK(!repack_active(f.bank, tiny, work, f.out, f.err, {}, 100, false, nullptr, nullptr, 4,
                       false, f.keep));
  CHECK(f.err.code == errc::resource_limit && !f.out.available && !tiny.current());
  return true;
}
} // namespace

int main() {
  return insertion(false) && insertion(true) && signed_loads() && slack_groups() && rejects() && limits() ? 0 : 1;
}
