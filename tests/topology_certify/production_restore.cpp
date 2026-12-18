#include "../../src/topology_certify_active.hpp"
#include "../../src/topology_certify_recover.hpp"
#include "../../src/topology_certify_restore.hpp"
#include "../../src/topology_certify_retention.hpp"
#include "../../src/topology_certify_wide.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "production restore %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

void fractions() {
  // Charge 20 to intake first. Only the 101 unspent units may be shared.
  struct sample { uint64_t percent, expected; };
  constexpr sample cases[]{{0, 33}, {1, 1}, {33, 33}, {50, 50}, {99, 99}, {100, 101}};
  for (const auto& test : cases) {
    topology_bound_meter parent{121, 20};
    campaign_report report{};
    error err{};
    restore_budget budget{};
    CHECK(budget.start(test.percent, parent, report, err));
    CHECK(report.restore_percent == test.percent && report.restore_remaining == 101 &&
          report.restore_limit == test.expected && budget.meter.limit == test.expected);
    CHECK(budget.meter.take(test.expected - 1));
    CHECK(!budget.meter.take(2));
    CHECK(budget.settle(parent, report));
    CHECK(report.restore_limited && report.restore_work == test.expected - 1);
    CHECK(parent.used == 20 + report.restore_work && parent.take(101 - report.restore_work));
    CHECK(!parent.take());
  }
  // The legacy fraction remains exact, including at the largest limits.
  for (uint64_t percent = 0; percent <= 100; ++percent) {
    topology_bound_meter parent{UINT64_MAX, 5};
    const uint64_t left = parent.limit - parent.used;
    campaign_report report{};
    error err{};
    restore_budget budget{};
    CHECK(budget.start(percent, parent, report, err));
    const auto expected = percent ? (left / 100) * percent + (left % 100) * percent / 100 : left / 3;
    CHECK(budget.meter.limit == expected && budget.meter.take(expected));
    CHECK(budget.settle(parent, report) && parent.used == expected + 5);
    CHECK(!report.restore_limited && report.restore_work == expected);
  }
  {
    topology_bound_meter parent{12, 12};
    campaign_report report{};
    error err{};
    restore_budget budget{};
    CHECK(!budget.start(101, parent, report, err) && err.code == errc::malformed);
    err = {};
    CHECK(budget.start(100, parent, report, err) && !budget.meter.take());
    CHECK(budget.settle(parent, report) && parent.used == 12 && !report.restore_work && report.restore_limited);
  }
}

struct fixture {
  memory_budget memory{1 << 24};
  discovery_state state{memory};
  campaign_report report{};
  topology_bound_meter work{1000};
  error err{};

  fixture() {
    // Paid cut 4 uses ingredients 0 and 2. Degenerate basic row 1
    // must stay live. The old active index also contained unrelated 3.
    CHECK(state.bank.rows.resize(5, err) && state.rows.primitives.resize(4, err));
    CHECK(state.rows.cuts.push({0, 2, 2}, err));
    CHECK(state.rows.inputs.push({0, 1}, err) && state.rows.inputs.push({2, 1}, err));
    CHECK(state.rows.selection.push({4, {1, 1}}, err));
    CHECK(state.binding.push({1, 0}, err) && state.binding.push({4, 1}, err));
    CHECK(state.keep.resize(5, err));
    for (auto& v : state.keep) v = 1;
    state.packing.numerator = 7;
    CHECK(state.packing.prices.push(9, err));
    CHECK(state.branch.push(17, err));
    state.history.count = state.points.viable = 1;
    state.progress = {8, 3, 5, 6, 9, 7, 1};
    state.retained = true;
  }

  void apply(restore_policy mode) {
    CHECK(select_restore(state, mode, report, memory, work, err));
    CHECK(report.restore_bank == 5 && state.bank.rows.size() == 5 && state.rows.cuts.size() == 1);
    CHECK(state.rows.inputs[1].row == 2 && state.rows.primitives.size() == 4);
    if (mode == restore_policy::full) return;
    CHECK(!state.progress.pass && !state.progress.stale && !state.progress.growth_scans &&
          !state.progress.exchange_scans && !state.progress.growth_kept && !state.progress.pack_n);
    CHECK(!state.retained && state.branch.empty() && !state.history.count && !state.points.viable);
  }
};

void policies() {
  {
    fixture f;
    f.apply(restore_policy::full);
    CHECK(!f.work.used && f.report.restore_keys == 2 && f.report.restore_selection == 1);
    CHECK(f.state.progress.pass == 8 && f.state.retained && f.state.branch[0] == 17);
    CHECK(f.state.history.count && f.state.points.viable && f.state.keep[3]);
  }
  {
    fixture f;
    f.apply(restore_policy::rows);
    CHECK(!f.report.restore_keys && !f.report.restore_selection && f.state.keep.empty());
    CHECK(f.state.binding.empty() && f.state.rows.selection.empty());
    CHECK(!f.state.packing.numerator && f.state.packing.prices.empty());
  }
  {
    fixture f;
    f.apply(restore_policy::basis);
    CHECK(f.report.restore_keys == 2 && f.report.restore_selection == 1);
    CHECK(f.state.packing.numerator == 7 && f.state.packing.prices[0] == 9);
    wide_job job{f.memory};
    CHECK(protect_restart(f.state.rows, f.state.binding, f.state.keep, job, f.work, f.err));
    CHECK(job.compact_dependencies == 2 && job.compact_forced == 2);
    for (size_t i = 0; i < 5; ++i) CHECK(f.state.keep[i] == (i != 3));
  }
  {
    fixture f;
    f.state.binding.clear();
    f.apply(restore_policy::basis);
    wide_job job{f.memory};
    CHECK(protect_restart(f.state.rows, f.state.binding, f.state.keep, job, f.work, f.err));
    CHECK(f.state.keep[4] && !f.state.keep[1] && !f.state.keep[3]);
  }
  {
    fixture f;
    f.state.binding.clear();
    f.state.rows.selection.clear();
    f.apply(restore_policy::basis);
    CHECK(f.state.keep.empty());
  }
  {
    fixture f;
    f.work.limit = 4;
    CHECK(!select_restore(f.state, restore_policy::basis, f.report, f.memory, f.work, f.err));
    CHECK(!f.report.restore_bank);
  }
}
// A restart must not discard the stronger dormant constraint x0 >= 4
// when the initial packing only used x0 >= 3 and x1 >= 1.
void dormant_improvement() {
  memory_budget memory{1 << 24};
  topology_bound_meter work{1'000'000};
  error err{};
  discovery_state s{memory};
  campaign_report report{};
  wide_job job{memory};
  auto& b = s.bank;
  b.sites = b.columns = 2;
  CHECK(b.coefficients.push({0, 1}, err) && b.coefficients.push({1, 1}, err));
  CHECK(b.rows.push({0, 1, 3}, err) && b.rows.push({0, 1, 4}, err) && b.rows.push({1, 1, 1}, err));
  CHECK(s.rows.primitives.resize(3, err));
  auto& picks = s.rows.selection;
  CHECK(picks.push({0, {1, 1}}, err) && picks.push({2, {1, 1}}, err));
  CHECK(s.binding.push({0, 0}, err) && s.binding.push({2, 1}, err));
  CHECK(check_hybrid_packing(b, {picks.data(), 2}, memory, work, s.packing, err));
  CHECK(select_restore(s, restore_policy::basis, report, memory, work, err));
  CHECK(protect_restart(s.rows, s.binding, s.keep, job, work, err));
  hybrid_carry carry{memory};
  hybrid_repack fit{memory};
  CHECK(repack_active(b, memory, work, fit, err, {picks.data(), 2}, 100, true, &s.binding,
                      &carry, 3, false, s.keep, nullptr, nullptr));
  CHECK(fit.restarted && !s.keep[1] && fit.packing.lower == 4);
  recovery_report recovery{};
  CHECK(recover_dormant(b, s.rows, s.points, &fit, s.keep, 1, recovery, memory, work, err));
  CHECK(s.keep[1] && recovery.restored == 1);
  CHECK(repack_active(b, memory, work, fit, err, {fit.selected.data(), fit.selected.size()}, 100,
                      true, nullptr, &carry, 3, false, s.keep, nullptr, nullptr));
  CHECK(fit.packing.lower == 5);
}
// The dormant third row is the only one with a positive coefficient
// in the auxiliary column. Its zero-capacity slot still binds row 1.
void reduced_basis() {
  memory_budget memory{1 << 24};
  topology_bound_meter work{1'000'000};
  error err{};
  hybrid_bank b{memory};
  b.sites = 1;
  b.columns = 2;
  CHECK(b.coefficients.push({0, 1}, err) && b.coefficients.push({1, -1}, err) &&
        b.coefficients.push({1, 1}, err));
  CHECK(b.rows.push({0, 1, 1}, err) && b.rows.push({0, 2, 1}, err) && b.rows.push({2, 1, 0}, err));
  buffer<hybrid_basis_index> keys{memory};
  CHECK(keys.push({0, 0}, err) && keys.push({1, 1}, err));
  buffer<uint8_t> keep{memory, true};
  CHECK(keep.resize(3, err));
  const topology_weight_selection pick{0, {1, 1}};
  for (int pin = 0; pin != 2; ++pin) {
    hybrid_repack fit{memory};
    CHECK(repack_active(b, memory, work, fit, err, {&pick, 1}, 100, true, &keys, nullptr, 3,
                        false, keep, nullptr, nullptr, pin));
    CHECK(fit.restarted == pin && !keep[2] && fit.packing.lower == 1);
  }
}
} // namespace

int main() {
  fractions();
  policies();
  dormant_improvement();
  reduced_basis();
  return 0;
}
