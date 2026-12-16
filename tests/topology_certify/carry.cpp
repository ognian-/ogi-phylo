#include "../../src/topology_certify_repack.hpp"

#include <stdio.h>

namespace {
using namespace matsen;

#define CHECK(x)                                                                                           \
  do {                                                                                                     \
    if (!(x)) {                                                                                            \
      fprintf(stderr, "carry %d: %s\n", __LINE__, #x);                                                      \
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

  bool run(size_t primitives, size_t limit = 100, topology_weight_slate_view warm = {},
           const buffer<hybrid_basis_index>* binding = nullptr) {
    return repack_hybrid(bank, memory, work, out, err, warm, limit, nullptr, false, binding,
                         &carry, primitives);
  }

  bool exact(uint64_t n) {
    CHECK(out.available && out.dual.size() == bank.columns);
    hybrid_packing proof{memory};
    CHECK(check_hybrid_packing(bank, {out.selected.data(), out.selected.size()}, memory, work, proof, err));
    CHECK(proof.numerator == n * proof.denominator);
    return true;
  }
};

bool split() {
  fixture f;
  auto& b = f.bank;
  b.sites = b.columns = 4;
  for (size_t s = 0; s < 4; ++s) CHECK(b.coefficients.push({s, 1}, f.err));
  CHECK(b.rows.push({0, 2, 1}, f.err) && b.rows.push({2, 2, 1}, f.err));
  CHECK(f.run(1) && f.exact(2));
  CHECK(f.carry.active.size() == 2 && f.out.converged);
  // Insert two primitives before an existing basic cut. Both pairs of
  // formerly identical constraints split. A warm hint is unnecessary.
  CHECK(b.rows.resize(4, f.err));
  b.rows[3] = b.rows[1];
  b.rows[1] = {4, 2, 3};
  b.rows[2] = {6, 2, 3};
  const size_t added[]{0, 2, 1, 3};
  for (auto s : added) CHECK(b.coefficients.push({s, 1}, f.err));
  CHECK(f.run(3) && f.out.converged && f.exact(6));
  CHECK(f.carry.restores == 1 && f.carry.basics == 2 && f.carry.fallbacks == 0);
  CHECK(f.run(3) && f.out.converged && f.out.pivots == 0 && f.exact(6));
  CHECK(f.carry.restores == 2 && !f.carry.fallbacks);
  // Invalid cached inverse and stale identity must each trigger a clean
  // recomputation. No cached objective contributes to the checked packing.
  f.carry.inverse[0][0] += 1;
  CHECK(f.run(3) && f.carry.fallbacks == 1 && f.exact(6));
  f.carry.active[0].column = 4;
  CHECK(f.run(3) && f.carry.fallbacks == 2 && f.exact(6));
  CHECK(f.carry.work > 0 && f.carry.work < f.work.used);
  return true;
}

bool degenerate() {
  fixture f;
  auto& b = f.bank;
  b.sites = b.columns = 2;
  CHECK(b.coefficients.push({0, 1}, f.err) && b.coefficients.push({1, 1}, f.err));
  CHECK(b.rows.push({0, 2, 1}, f.err) && b.rows.push({1, 1, 1}, f.err));
  buffer<hybrid_basis_index> binding{f.memory};
  CHECK(binding.push({0, 0}, f.err) && binding.push({1, 1}, f.err));
  const topology_weight_selection hint{0, {1, 1}};
  CHECK(f.run(2, 2, {&hint, 1}, &binding) && f.out.restarted && f.exact(1));
  CHECK(b.rows.push({0, 1, 1}, f.err));
  CHECK(f.run(3, 0, {&hint, 1}) && f.exact(1) && !f.out.converged);
  CHECK(f.carry.restores == 1 && f.carry.basics == 2 && f.carry.zero == 1);
  CHECK(f.run(3, 1) && f.out.converged && f.exact(2));
  CHECK(f.carry.restores == 2 && f.carry.zero == 2 && f.carry.fallbacks == 0);
  const topology_weight_selection invalid{0, {2, 1}};
  CHECK(!f.run(3, 100, {&invalid, 1}) && !f.out.available && f.err.code == errc::malformed);
  return true;
}

bool empty() {
  fixture f;
  auto& b = f.bank;
  b.sites = 1;
  b.columns = 2;
  CHECK(f.run(0) && !f.out.available && f.out.converged);
  CHECK(b.coefficients.push({1, 1}, f.err) && b.rows.push({0, 1, 1}, f.err));
  CHECK(f.run(1) && f.carry.fallbacks == 1 && !f.out.available && f.out.converged);
  // The occurrence cap made this a zero-mass basic variable. Supplying
  // the occurrence now makes it productive.
  CHECK(b.coefficients.push({0, 1}, f.err) && b.coefficients.push({1, -1}, f.err));
  CHECK(b.rows.push({1, 2, 0}, f.err));
  CHECK(f.run(2) && f.carry.restores == 1 && f.carry.zero == 1 && f.exact(1));
  return true;
}
} // namespace

int main() { return split() && degenerate() && empty() ? 0 : 1; }
