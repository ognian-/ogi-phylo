#include "../../src/topology_certify_activation.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "activation %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

struct fixture {
  memory_budget memory;
  topology_bound_meter work{10'000'000};
  error err{};
  hybrid_bank bank{memory};
  wide_recipe rows{memory};
  hybrid_repack fit{memory};
  counter_points points{memory};
  activation_tracker tracker{memory};
  activation_report report{};

  explicit fixture(size_t columns) {
    bank.sites = bank.columns = columns;
    points.full = true;
    points.count = points.viable = 1;
    points.sites = points.stride = columns;
    CHECK(points.coordinates.resize(columns, err) && fit.dual.resize(columns, err));
  }

  void append(size_t column, int64_t coefficient = 1, bool cut = false) {
    CHECK(bank.rows.push({bank.coefficients.size(), 1, 1, 1}, err));
    CHECK(bank.coefficients.push({column, coefficient}, err));
    if (cut)
      CHECK(rows.cuts.push({}, err));
    else
      CHECK(rows.primitives.push({}, err));
  }

  void observe() {
    CHECK(tracker.observe(rows, bank, points, fit, report, work));
    CHECK(report.work == work.used && !report.limited && !report.frozen && !report.evaluated);
  }

  void freeze() {
    CHECK(tracker.freeze(rows, bank, fit, report, work));
    CHECK(report.work == work.used && !report.limited && report.frozen && !report.evaluated);
  }
};

activation_report experiment(bool changed, bool altered) {
  fixture t{3};
  t.append(0);
  t.points.coordinates[0] = 1;
  t.fit.dual[0] = 1;
  t.fit.dual[1] = t.fit.dual[2] = 0.4;
  CHECK(t.rows.selection.push({0, {1, 1}}, t.err));
  CHECK(t.tracker.seed(t.rows, t.bank, t.points, t.report, t.work));
  t.observe();
  t.observe();
  // The checked [1,0,0] survives the first bank. Keep it when rows
  // arrive that reject it. Only one of the rounded hints is distinct.
  for (size_t i = 1; i < 99; ++i) t.append(0);
  t.append(2);
  t.append(1, 1, true);
  t.fit.dual[1] = t.fit.dual[2] = 1;
  if (altered) t.fit.dual[0] = 1.125;
  t.observe();
  t.freeze();
  const auto& r = t.report;
  CHECK(r.observed == 3 && r.dormant == 100 && r.checked == 1 && r.rounded == 2);
  CHECK(r.checked_violated == 2 && r.rounded_violated == 1 && r.violated == 2);
  CHECK(r.direct_mean == 10000 && r.residual_mean > 0 && r.spectral_share > 800000);
  CHECK(r.top_k == 64 && r.overlap <= r.top_k && !r.activated && !r.activated_mass);
  // Add a new primitive before the existing cut and pay both. The
  // old cut is the only activation. The new row and previous payment
  // cannot count, regardless of magnitude or selection order.
  if (changed) {
    CHECK(t.rows.primitives.push({}, t.err));
    CHECK(t.rows.selection.push({101, {3, 4}}, t.err));
    CHECK(t.rows.selection.push({100, {7, 1}}, t.err));
  }
  CHECK(t.tracker.finish(t.rows, t.report, t.work));
  CHECK(r.evaluated && r.work == t.work.used && r.activated == changed && !r.limited);
  CHECK(r.direct_hits == changed && r.residual_hits == changed);
  CHECK(r.activated_mass == (changed ? 750000u : 0u));
  CHECK(r.direct_mass == r.activated_mass && r.residual_mass == r.activated_mass);
  return t.report;
}

void stationary() {
  fixture t{1};
  for (size_t i = 0; i < 75; ++i) t.append(0, 2);
  // The first point carries a forged viability bit. Exact checking
  // must remove it from the historical integer family. The same vector
  // may legitimately occur again through balanced rounding.
  t.points.count = 2;
  t.points.viable = 3;
  CHECK(t.points.coordinates.push(1, t.err));
  t.fit.dual[0] = 0.5;
  t.observe();
  t.freeze();
  const auto& r = t.report;
  CHECK(r.checked == 1 && r.rounded == 1 && !r.checked_violated && r.rounded_violated == 75);
  CHECK(r.direct_mean == 500000 && !r.residual_mean && !r.spectral_share && r.overlap == 64);
}

void rotation() {
  fixture t{1};
  t.append(0);
  for (size_t j = 1; j <= 12; ++j) {
    t.points.coordinates[0] = j;
    t.fit.dual[0] = double(j + 100);
    t.observe();
  }
  // Only 9 through 12 should remain among the checked assignments.
  t.append(0);
  t.bank.rows[1].rhs = 9;
  t.observe();
  t.freeze();
  const auto& r = t.report;
  CHECK(r.observed == 13 && r.checked == 4 && r.rounded == 4 && !r.violated);
}

void limits() {
  fixture t{1};
  t.append(0);
  t.fit.dual[0] = 1;
  t.observe();
  t.work.limit = t.work.used + 1;
  CHECK(!t.tracker.freeze(t.rows, t.bank, t.fit, t.report, t.work));
  CHECK(t.report.limited && !t.report.frozen && !t.report.evaluated && t.report.work == t.work.used);

  fixture invalid{1};
  invalid.append(0);
  invalid.fit.dual[0] = -1;
  CHECK(!invalid.tracker.observe(invalid.rows, invalid.bank, invalid.points, invalid.fit, invalid.report,
                                 invalid.work));
  CHECK(invalid.report.limited && !invalid.report.observed && !invalid.report.frozen);

  fixture truncated{1};
  truncated.append(0);
  truncated.fit.dual[0] = 1;
  truncated.observe();
  truncated.freeze();
  CHECK(truncated.rows.selection.push({0, {1, 1}}, truncated.err));
  truncated.work.limit = truncated.work.used;
  CHECK(!truncated.tracker.finish(truncated.rows, truncated.report, truncated.work));
  CHECK(truncated.report.limited && truncated.report.frozen && !truncated.report.evaluated);
}
} // namespace

int main() {
  const auto no_change = experiment(false, false);
  const auto growth = experiment(true, false);
  CHECK(no_change.fingerprint == growth.fingerprint && no_change.spectral_share == growth.spectral_share);
  CHECK(no_change.fingerprint != experiment(false, true).fingerprint);
  stationary();
  rotation();
  limits();
}
