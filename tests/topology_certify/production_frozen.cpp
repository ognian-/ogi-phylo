#include "../../src/topology_certify_frozen.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "production frozen %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

struct fixture {
  memory_budget memory{1 << 20};
  topology_bound_meter work{1'000'000};
  error err{};
  hybrid_bank bank{memory};
  wide_recipe rows{memory};
  hybrid_repack opt{memory};

  fixture() {
    bank.sites = 5;
    bank.columns = 6;
    bank.base = 100;
    CHECK(opt.dual.resize(6, err));
    opt.dual[2] = .25;
    opt.iterations = opt.pivots = 9;
    opt.converged = opt.restarted = true;
  }

  void pair(hybrid_kind kind, size_t a, size_t b, uint64_t rhs) {
    CHECK(rows.primitives.push({kind}, err));
    CHECK(bank.rows.push({bank.coefficients.size(), 2, rhs}, err));
    CHECK(bank.coefficients.push({a, 1}, err));
    CHECK(bank.coefficients.push({b, 1}, err));
  }

  void shifted_cut() {
    pair(hybrid_kind::bridge, 0, 5, 1);
    bank.coefficients[1].value = -1;
    pair(hybrid_kind::diversity, 3, 4, 90); // unpaid before insertion
    pair(hybrid_kind::diversity, 0, 2, 2);
    pair(hybrid_kind::diversity, 0, 1, 3);  // blocked by the first guard
    pair(hybrid_kind::network, 1, 2, 2);
    pair(hybrid_kind::connector, 3, 4, 1);
    CHECK(rows.cuts.resize(1, err));
    CHECK(bank.rows.push({bank.coefficients.size(), 1, 1, 2}, err));
    CHECK(bank.coefficients.push({1, 1}, err));
    CHECK(rows.selection.push({0, {1, 2}}, err));
    CHECK(rows.selection.push({6, {1, 1}}, err)); // was cut 2 before insertion
    CHECK(check_hybrid_packing(bank, {rows.selection.data(), 2}, memory, work, opt.packing, err));
    CHECK(opt.packing.numerator == 202 && opt.packing.denominator == 2);
    opt.available = true;
    work.used = 0;
  }

  bool run(size_t built) {
    return frozen_refit(bank, rows, built, opt, memory, work, err);
  }
};

void fixed_weights() {
  fixture t;
  t.shifted_cut();
  const auto* advice = t.opt.dual.data();
  CHECK(t.run(2));
  CHECK(t.opt.dual.data() == advice && t.opt.dual[2] == .25);
  CHECK(!t.opt.iterations && !t.opt.pivots && !t.opt.converged && !t.opt.restarted);
  CHECK(t.opt.available && t.opt.selected.empty());
  const auto& slate = t.rows.selection;
  CHECK(slate.size() == 5);
  CHECK(slate[0].row == 0 && slate[0].weight.numerator == 1 && slate[0].weight.denominator == 2);
  CHECK(slate[1].row == 6 && slate[1].weight.numerator == 1 && slate[1].weight.denominator == 1);
  CHECK(slate[2].row == 2 && slate[3].row == 4 && slate[4].row == 5);
  const auto& p = t.opt.packing;
  CHECK(p.numerator == 208 && p.denominator == 2 && p.lower == 104);
  // All sites bind. The bridge still has an occurrence credit, and
  // the cut's unit payment still has a divisor of two.
  const uint64_t expected[]{0,0,0,0,0,1,1,1,1,1,2};
  CHECK(p.prices.size() == 11);
  for (size_t j = 0; j < p.prices.size(); ++j) CHECK(p.prices[j] == expected[j]);
  CHECK(t.run(6) && t.rows.selection.size() == 5 && t.opt.packing.numerator == 208);
}

void no_exchange() {
  fixture t;
  t.pair(hybrid_kind::diversity, 0, 1, 1);
  t.pair(hybrid_kind::diversity, 1, 2, 3);
  t.pair(hybrid_kind::weight, 3, 4, 7);
  CHECK(t.rows.selection.push({0, {1, 1}}, t.err));
  CHECK(t.run(1));
  CHECK(t.rows.selection.size() == 1 && t.rows.selection[0].row == 0);
  CHECK(t.opt.packing.lower == 101);
  CHECK(t.opt.packing.prices[2] == 1 && t.opt.packing.prices[3] == 1);
}

void boundaries() {
  fixture t;
  t.pair(hybrid_kind::diversity, 0, 1, 2);
  t.bank.base = UINT64_MAX - 1;
  CHECK(t.run(0) && !t.opt.available && t.rows.selection.empty());
  t.bank.base = UINT64_MAX - 2;
  CHECK(t.run(0) && t.opt.available && t.opt.packing.numerator == UINT64_MAX);
  CHECK(!t.run(0) && t.err.code == errc::malformed); // already paid in new range
  fixture bad;
  bad.shifted_cut();
  bad.rows.selection[0].weight = {3, 2};
  CHECK(!bad.run(2) && bad.err.code == errc::malformed);
  CHECK(!bad.run(7));
}

void interrupted() {
  fixture full;
  full.shifted_cut();
  CHECK(full.run(2));
  // Stop during the final exact replay. The caller still owns the
  // original slate, fit and advisory vector on every failure path.
  fixture t;
  t.shifted_cut();
  t.work.limit = full.work.used - 1;
  CHECK(!t.run(2) && t.work.stop == topology_bound_stop::work_limit);
  CHECK(t.rows.selection.size() == 2 && t.rows.selection[1].row == 6);
  CHECK(t.opt.available && t.opt.packing.numerator == 202 && t.opt.dual[2] == .25);
}
} // namespace

int main() {
  fixed_weights();
  no_exchange();
  boundaries();
  interrupted();
}
