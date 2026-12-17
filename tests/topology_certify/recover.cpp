#include "../../src/topology_certify_active.hpp"
#include "../../src/topology_certify_recover.hpp"

#include <stdio.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

#define CHECK(x)                                                                                           \
  do {                                                                                                     \
    if (!(x)) {                                                                                            \
      fprintf(stderr, "recover %d: %s\n", __LINE__, #x);                                                   \
      return false;                                                                                        \
    }                                                                                                      \
  } while (false)

struct fixture {
  memory_budget memory;
  topology_bound_meter work{1000000};
  error err{};
  hybrid_bank bank{memory};
  wide_recipe rows{memory};
  counter_points points{memory};
  hybrid_repack fit{memory};
  buffer<uint8_t> keep{memory};
  recovery_report report{};

  bool scan(size_t limit = 0) {
    return recover_dormant(bank, rows, points, limit ? &fit : nullptr, keep, limit,
                           report, memory, work, err);
  }

  bool setup() {
    bank.sites = points.sites = 2;
    bank.columns = points.stride = 3;
    const hybrid_coefficient a[]{{0,1}, {1,1}, {2,-1}, {1,1}, {2,-2}, {1,2}, {2,2}, {0,1}};
    const hybrid_inequality r[]{{0,1,1}, {1,2,1}, {3,2,1}, {5,1,2}, {6,1,0}, {7,1,1}};
    for (auto v : a) CHECK(bank.coefficients.push(v, err));
    for (auto v : r) CHECK(bank.rows.push(v, err));
    CHECK(rows.primitives.resize(bank.rows.size(), err));
    CHECK(rows.inputs.push({1,1}, err) && rows.inputs.push({4,1}, err));
    CHECK(rows.cuts.push({0,2,2}, err));
    CHECK(append_hybrid_cut(bank, rows.inputs.data(), 2, 2, memory, work, err));
    CHECK(keep.resize(bank.rows.size(), err) && fit.dual.resize(bank.columns, err));
    keep[0] = 1;
    points.count = 4;
    points.viable = 15;
    points.full = true;
    const uint32_t values[]{0,0,0, 1,0,0, 1,1,1, 1,3,1};
    for (auto v : values) CHECK(points.coordinates.push(v, err));
    return true;
  }
};

bool full_points() {
  fixture f;
  CHECK(f.setup());
  const auto start = f.work.used;
  CHECK(f.scan());
  CHECK(f.work.used > start && f.report.work == f.work.used - start);
  CHECK(f.report.scanned == 7 && f.report.dormant == 6);
  // Point zero was already dead. Dormant row five must not be activated.
  // Rows one, two, three and six all exclude the same point. Keep all,
  // plus the nonviolated ingredient four of the recovered cut.
  CHECK(f.report.exact == 4 && f.report.dependencies == 1 && f.report.hits == 2);
  CHECK(f.points.viable == 15 && !f.report.priced && !f.report.restored);
  for (size_t j = 0; j < f.keep.size(); ++j) CHECK(f.keep[j] == (j != 5));
  CHECK(f.scan() && !f.report.exact && !f.report.hits && f.report.dormant == 1);
  CHECK(f.scan(1) && f.report.priced == 1 && f.report.restored == 1 && f.keep[5]);
  // Rounded site-only hints do not authorize any occurrence comparison.
  fixture g;
  CHECK(g.setup());
  g.points.full = false;
  CHECK(g.scan() && !g.report.exact && !g.report.hits && !g.keep[6]);
  CHECK(g.scan(1) && g.report.priced == 5 && g.report.restored == 1 && g.keep[1]);
  return true;
}

bool exact_prices() {
  fixture f;
  f.bank.sites = f.bank.columns = 4;
  const auto largest = __DBL_MAX__, tiny = __builtin_bit_cast(double, uint64_t{1});
  const double prices[]{largest, largest, tiny, -tiny};
  for (double d : prices) CHECK(f.fit.dual.push(d, f.err));
  // Exact normalized deficits are 1, 2, 0, -1, 0 and 1 times tiny.
  // The leading products individually overflow floating-point arithmetic.
  const hybrid_coefficient a[]{{0,INT64_MAX}, {1,-INT64_MAX}, {2,-INT64_MAX}, {3,INT64_MAX},
                               {0,INT64_MIN}, {1,INT64_MAX}, {1,1}, {2,1}, {2,INT64_MIN}};
  const hybrid_inequality r[]{{0,3,0}, {0,4,0}, {4,3,0}, {4,4,0}, {0,2,0}, {8,1,0}};
  for (auto v : a) CHECK(f.bank.coefficients.push(v, f.err));
  for (auto v : r) CHECK(f.bank.rows.push(v, f.err));
  CHECK(f.rows.primitives.resize(f.bank.rows.size(), f.err) && f.keep.resize(f.bank.rows.size(), f.err));
  CHECK(f.scan(2) && f.report.priced == 3 && f.report.restored == 2);
  CHECK(f.keep[0] && f.keep[1] && !f.keep[5]);
  CHECK(f.scan(2) && f.report.priced == 1 && f.report.restored == 1 && f.keep[5]);
  CHECK(f.scan(2) && !f.report.priced && !f.report.restored);
  return true;
}

bool refit() {
  fixture f;
  f.bank.sites = f.bank.columns = 1;
  CHECK(f.bank.coefficients.push({0,1}, f.err));
  for (size_t i = 1; i <= 20; ++i) CHECK(f.bank.rows.push({0,1,i}, f.err));
  CHECK(f.rows.primitives.resize(20, f.err) && f.keep.resize(20, f.err));
  f.keep[0] = 1;
  const auto solve = [&]() {
    return repack_active(f.bank, f.memory, f.work, f.fit, f.err, {}, 100, true, nullptr,
                         nullptr, f.keep.size(), false, f.keep);
  };
  CHECK(solve() && f.fit.available && f.fit.packing.lower == 1);
  CHECK(f.scan(4) && f.report.priced == 19 && f.report.restored == 4);
  for (size_t i = 1; i < 20; ++i) CHECK(f.keep[i] == (i >= 16));
  f.fit = hybrid_repack{f.memory};
  CHECK(solve() && f.fit.available && f.fit.packing.lower == 20);
  CHECK(f.scan(4) && !f.report.priced);
  hybrid_packing proof{f.memory};
  CHECK(check_hybrid_packing(f.bank, {f.fit.selected.data(), f.fit.selected.size()}, f.memory, f.work,
                             proof, f.err));
  CHECK(proof.lower == 20);
  return true;
}

bool rejects() {
  for (unsigned test = 0; test < 9; ++test) {
    fixture f;
    CHECK(f.setup());
    switch (test) {
      case 0: f.keep[3] = 2; break;
      case 1: f.bank.rows[0].first = SIZE_MAX; break;
      case 2: f.bank.coefficients[0].column = 3; break;
      case 3: f.rows.primitives.pop(); break;
      case 4: f.fit.dual[0] = __builtin_inf(); break;
      case 5: f.points.viable = 16; break;
      case 6: f.points.coordinates.pop(); break;
      case 7: f.rows.inputs[1].row = 6; break;
      case 8: f.fit.dual.pop(); break;
    }
    CHECK(!f.scan(1) && f.err.code == errc::malformed);
    CHECK(!f.report.exact && !f.report.restored && !f.keep[1] && !f.keep[6]);
  }
  fixture measured;
  CHECK(measured.setup() && measured.scan(1));
  fixture f;
  CHECK(f.setup());
  f.work.limit = f.work.used + measured.report.work - 1;
  CHECK(!f.scan(1) && f.work.stop == topology_bound_stop::work_limit && f.report.work);
  CHECK(!f.report.exact && !f.keep[1] && !f.keep[6]);
  memory_budget tiny{1};
  topology_bound_meter work{1000000};
  CHECK(!recover_dormant(f.bank, f.rows, f.points, &f.fit, f.keep, 1, f.report, tiny, work, f.err));
  CHECK(f.err.code == errc::resource_limit && !f.keep[1] && !tiny.current());
  return true;
}
} // namespace

int main() {
  return full_points() && exact_prices() && refit() && rejects() ? 0 : 1;
}
