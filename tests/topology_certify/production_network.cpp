#include "../../src/topology_certify_tighten.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value)
    return;
  fprintf(stderr, "production network %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t full = 100'000'000;

// Together with AAAA, these five even words admit a two-contact
// cover. A connected network needs at least three unseen words.
// Site 5 is a relabelled copy of site 1.
struct fixture {
  topology_bound_deviation dev[5][3]{};
  topology_bound_column cols[5]{};
  topology_bound_input input{cols, 5, 5};
  memory_budget memory{1 << 24};
  topology_bound_meter work{full};
  topology_weighted_bank weights{memory};
  topology_structure_bank structure{memory};
  error err{};
  wide_recipe rows{memory}, offers{memory};
  counter_points points{memory};
  hybrid_repack fit{memory};
  network_report report{};
  network_limits limits{};

  fixture() {
    constexpr const char* names[]{"CCAA", "CACA", "ACAC", "AACC", "CCCC"};
    for (unsigned s = 0; s < 5; ++s) {
      size_t n{};
      for (unsigned t = 0; t < 5; ++t)
        if (names[t][s % 4] == 'C')
          dev[s][n++] = {t, uint8_t(s == 4 ? 8 : 2)};
      CHECK(n == 3);
      cols[s] = {dev[s], n, uint8_t(s == 4 ? 4 : 1)};
      CHECK(fit.dual.push(0.875, err));
    }
    CHECK(initialize_topology_weighted(input, weights, memory, work, err));
    work.used = 0;
  }
  void sites(wide_recipe& dst, uint64_t debit = 3) {
    CHECK(dst.primitives.push({hybrid_kind::connector, debit, dst.labels.size(), 4}, err));
    for (size_t j = 1; j <= 4; ++j)
      CHECK(dst.labels.push({j, 1}, err));
  }
  void original() {
    CHECK(weights.rows.push({0, 4, {3, 1}}, err));
    for (size_t j = 1; j <= 4; ++j)
      CHECK(weights.coordinates.push({j}, err));
    CHECK(rows.primitives.push({hybrid_kind::weight, 0}, err));
    CHECK(rows.selection.push({0, {1, 1}}, err));
  }
  bool run(bool proposed = false) {
    return reprice_networks(input, weights, fit, points, rows, 0, limits, report, memory, work, err,
                            proposed ? &offers : nullptr);
  }
  bool replay() {
    hybrid_bank bank{memory};
    err = {};
    if (!build_hybrid_rows(input, structure, weights, rows.primitives.data(), rows.primitives.size(),
                           rows.labels.data(), rows.labels.size(), memory, work, bank, err))
      return false;
    const auto index = bank.rows.size() - 1;
    const topology_weight_selection chosen{index, {1, 1}};
    hybrid_packing proof{memory};
    return check_hybrid_packing(bank, {&chosen, 1}, memory, work, proof, err) &&
           proof.lower == bank.base + bank.rows[index].rhs;
  }
};

void strengthen() {
  fixture f;
  f.sites(f.rows);
  CHECK(f.run() && f.report.added == 1 && f.report.probes == 1 && f.report.raised == 1);
  CHECK(f.rows.primitives.size() == 2 && f.rows.primitives[0].index == 3);
  auto& next = f.rows.primitives[1];
  CHECK(next.kind == hybrid_kind::network && next.index == 4 && f.replay());
  CHECK(f.run() && !f.report.added && f.rows.primitives.size() == 2);
  f.rows.primitives[1].index = 5;
  CHECK(!f.replay() && f.err.code == errc::malformed);
}

void hints() {
  fixture f;
  f.sites(f.offers, 10000000); // Untrusted price.
  f.sites(f.offers, 0);
  CHECK(f.run(true) && f.rows.primitives.size() == 1 && f.rows.primitives[0].index == 4 && f.replay());
  fixture below;
  below.sites(below.offers, 0);
  below.limits.probes = 0;
  CHECK(below.run(true) && !below.report.probes && !below.report.added);
  for (auto& x : below.fit.dual)
    x = 0.625;
  CHECK(below.run(true) && below.report.added == 1 && !below.report.raised);
  CHECK(below.rows.primitives[0].kind == hybrid_kind::connector && below.rows.primitives[0].index == 3 &&
        below.replay());
  fixture broken;
  broken.sites(broken.offers);
  broken.offers.labels[1].block = 1;
  CHECK(!broken.run(true) && broken.err.code == errc::malformed && !broken.rows.primitives.size());
}

void equivalent() {
  fixture f;
  f.original();
  f.fit.dual[0] = 4;
  f.fit.dual[4] = 0;
  f.limits.probes = 0;
  CHECK(f.run() && f.report.aliases == 1 && f.report.added == 1);
  CHECK(f.rows.primitives[0].kind == hybrid_kind::weight && f.rows.primitives[0].index == 0);
  CHECK(f.rows.selection.size() == 1 && f.rows.selection[0].row == 0 && f.rows.labels[0].block == 2 &&
        f.rows.labels[3].block == 5 && f.rows.primitives[1].index == 3 && f.replay());
  CHECK(f.run() && !f.report.added);

  fixture live;
  live.original();
  for (auto& x : live.fit.dual)
    x = 10;
  CHECK(live.points.parse("POINTS2 2 5 1 1 1 0 0 10 10 10 10 10", 5, live.work, live.err));
  live.points.viable = 2;
  CHECK(live.run() && !live.report.added);
  live.points.viable = 1;
  CHECK(live.run() && live.report.hits == 1 && live.report.aliases && live.replay());
}

void limits() {
  fixture f;
  f.original();
  CHECK(f.run() && f.report.added == 1);
  const uint64_t stops[]{0, f.work.used / 2, f.work.used - 1};
  for (const auto cap : stops) {
    fixture g;
    g.original();
    g.work.limit = cap;
    CHECK(!g.run() && g.work.stop == topology_bound_stop::work_limit && g.rows.primitives.size() == 1 &&
          g.rows.labels.empty());
  }
  fixture small;
  small.original();
  small.limits.probe_work = 2;
  CHECK(small.run() && small.report.capped == 1 && !small.report.added &&
        small.work.stop == topology_bound_stop::none);
  memory_budget tiny{1};
  CHECK(!reprice_networks(small.input, small.weights, small.fit, small.points, small.rows, 0, small.limits,
                          small.report, tiny, small.work, small.err));
  CHECK(!tiny.current() && small.err.code == errc::resource_limit && small.rows.primitives.size() == 1);
  small.work.deadline_ns = 1;
  CHECK(!small.run() && small.work.stop == topology_bound_stop::deadline);
  small.work = topology_bound_meter{full};
  small.fit.dual[0] = __builtin_nan("");
  CHECK(!small.run() && small.err.code == errc::malformed);
}
} // namespace

int main() {
  strengthen();
  hints();
  equivalent();
  limits();
}
