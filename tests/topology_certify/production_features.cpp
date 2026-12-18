#include "../../src/topology_certify_temporal_features.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "production features %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

struct fixture {
  memory_budget memory{1 << 24};
  topology_bound_meter work{1'000'000};
  error err{};
  hybrid_bank bank{memory};
  wide_recipe rows{memory};
  hybrid_repack opt{memory};
  temporal_features history{memory};

  fixture() {
    bank.sites = bank.columns = 65;
    bank.base = 100;
    CHECK(rows.primitives.resize(64, err) && rows.cuts.resize(1, err));
    for (size_t j = 0; j < 65; ++j) {
      CHECK(bank.coefficients.push({j, 1}, err));
      CHECK(bank.rows.push({j, 1, 1}, err));
    }
    CHECK(rows.selection.push({64, {1, 1}}, err));
    CHECK(rows.selection.push({0, {1, 1}}, err));
    pack();
  }

  void pack() {
    auto& p = rows.selection;
    CHECK(check_hybrid_packing(bank, {p.data(), p.size()}, memory, work, opt.packing, err));
    opt.available = true;
  }

  temporal_sample sample() {
    temporal_sample f{};
    CHECK(history.observe(rows, bank, opt, f, work, err));
    return f;
  }
};

void identities() {
  fixture t;
  const auto cold = t.sample();
  CHECK(!cold.prior_charge_d && cold.charge_n == 102 && cold.charge_d == 1);
  CHECK(cold.paid == 2 && cold.binding == 2 && cold.columns == 65);
  CHECK(!cold.paid_added && !cold.binding_added);

  // The cut moved across an ordinal boundary. Rescale another payment
  // without changing its total weight, and reorder the support.
  CHECK(t.rows.primitives.resize(65, t.err));
  auto& r = t.bank.rows;
  CHECK(r.resize(66, t.err));
  r[65] = r[64];
  r[64] = {1, 1, 3};
  auto& p = t.rows.selection;
  p[0] = {0, {2, 2}};
  p[1] = {65, {1, 1}};
  t.pack();
  const auto steady = t.sample();
  CHECK(steady.charge_n == 102 * steady.charge_d);
  CHECK(steady.paid == 2 && steady.prior_paid == 2 && !steady.paid_added && !steady.paid_removed);
  CHECK(steady.binding == 2 && !steady.binding_added && !steady.binding_removed);

  // Replace row 0 with the primitive now occupying the old cut's index.
  p[0] = {64, {1, 1}};
  t.pack();
  const auto moved = t.sample();
  CHECK(moved.charge_n == 104 && moved.prior_charge_n == steady.charge_n);
  CHECK(moved.paid_added == 1 && moved.paid_removed == 1);
  CHECK(moved.binding_added == 1 && moved.binding_removed == 1 && moved.prior_binding == 2);
  p[0].weight = {1, 2};
  t.pack();
  const auto partial = t.sample();
  CHECK(!partial.paid_added && !partial.paid_removed && partial.binding_removed == 1);
  CHECK(partial.charge_n == 205 && partial.charge_d == 2);
}

void causal() {
  fixture t;
  CHECK(t.history.seed(t.rows, t.bank, t.opt.packing, t.work, t.err));
  const auto first = t.sample();
  t.history.repair(990, 3);
  t.history.point(true, true);
  const auto second = t.sample();
  CHECK(first.prior_paid == 2 && !first.point_live && !first.prior_repairs);
  CHECK(second.point_live && !second.point_age && second.prior_repairs == 3 && second.prior_repair_work == 990);
  CHECK(t.sample().point_age == 1);
  t.history.point(true, true);
  const auto replacement = t.sample();
  CHECK(!replacement.point_age && replacement.prior_point_age == 2);
  const auto hints = t.history.memory();
  fixture resumed;
  resumed.history.resume(hints);
  resumed.history.point(false);
  resumed.history.repair(10, 1);
  const auto next = resumed.sample();
  CHECK(!next.point_live && !next.point_age && next.prior_point_age == 1);
  CHECK(next.prior_repair_work == 1000 && next.prior_repairs == 4);
  CHECK(!next.prior_charge_d); // telemetry alone cannot supply a packing
  resumed.history.repair(UINT64_MAX, UINT64_MAX);
  CHECK(resumed.sample().prior_repair_work == UINT64_MAX);
}

void interruption() {
  fixture t;
  auto saved = t.sample();
  t.rows.selection.pop();
  t.pack();
  topology_bound_meter tiny{5};
  CHECK(!t.history.observe(t.rows, t.bank, t.opt, saved, tiny, t.err));
  CHECK(tiny.stop == topology_bound_stop::work_limit && tiny.used <= tiny.limit && saved.paid == 2);
  const auto next = t.sample();
  CHECK(next.prior_paid == 2 && next.paid == 1 && next.paid_removed == 1);
  t.opt.available = false;
  const auto missing = t.sample();
  CHECK(!missing.charge_d && missing.prior_charge_d && !missing.paid_removed);
  t.opt.available = true;
  CHECK(!t.sample().prior_charge_d);
  t.rows.selection[0].row = 65;
  CHECK(!t.history.observe(t.rows, t.bank, t.opt, saved, t.work, t.err));
  CHECK(t.err.code == errc::invalid_graph && saved.paid == 2);
}
} // namespace

int main() {
  identities();
  causal();
  interruption();
  return 0;
}
