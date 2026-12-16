#include "../../src/topology_certify_counter.hpp"
#include "../../src/topology_certify_wide.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool ok, const char* text, int line) {
  if (ok) return;
  fprintf(stderr, "counterexample test %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t full = 100'000'000;
constexpr ogi::string_view two{"POINTS1 2 6\n0 0 0 2 2 2\n2 2 2 0 0 0\n"};

void parser() {
  memory_budget memory{1 << 20};
  counter_points hint{memory};
  topology_bound_meter work{full};
  error err{};
  CHECK(hint.parse(two, 6, work, err));
  CHECK(hint.count == 2 && hint.sites == 6 && hint.coordinates[2] == 0 && hint.coordinates[4] == 2);
  CHECK(hint.parse(" \nPOINTS1\t1 1\r\n4294967295", 1, work, err));
  CHECK(hint.coordinates.size() == 1 && hint.coordinates[0] == UINT32_MAX);
  const ogi::string_view refused[]{"", "POINTS1 65 1 4", "POINTS1 1 1 4294967296",
                                    "POINTS1 1 1 -1", "POINTS1 1 1 0 1", "POINTS1 1 1 1x",
                                    "POINTS1 1 1", "POINTS1 1 2 0 1", "POINTS1 0 1"};
  for (auto text : refused) {
    err = {};
    CHECK(!hint.parse(text, 1, work, err));
    CHECK(!hint.count && !hint.sites && hint.coordinates.empty() && err.code == errc::malformed);
  }
  counter_points other{memory};
  topology_bound_meter stopped{two.size()};
  err = {};
  CHECK(!other.parse(two, 6, stopped, err));
  CHECK(stopped.stop == topology_bound_stop::work_limit && other.coordinates.empty() && !other.count);
}

constexpr topology_bound_deviation a[]{{0, 2}, {1, 2}}, b[]{{0, 2}, {2, 2}}, c[]{{1, 2}, {2, 2}},
    d[]{{3, 2}, {4, 2}}, e[]{{3, 2}, {5, 2}}, f[]{{4, 2}, {5, 2}};
constexpr topology_bound_column cols[]{{a, 2, 1}, {b, 2, 1}, {c, 2, 1}, {d, 2, 1}, {e, 2, 1}, {f, 2, 1}};
constexpr topology_bound_input input{cols, 6, 6};

void rebuild(const wide_recipe& rows, hybrid_bank& bank, memory_budget& memory) {
  topology_bound_meter work{full};
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  error err{};
  CHECK(build_hybrid_rows(input, structure, weights, rows.primitives.data(), rows.primitives.size(),
                          rows.labels.data(), rows.labels.size(), memory, work, bank, err));
  for (const auto& cut : rows.cuts)
    CHECK(append_hybrid_cut(bank, rows.inputs.data() + cut.first, cut.count, cut.divisor, memory, work,
                            err));
}

// Independent diagnostics recompute every support from the exact inequality,
// including cuts and witnesses selected on a different price vector.
uint64_t mask(const hybrid_bank& bank, const counter_points& points) {
  uint64_t hit{};
  for (const auto& row : bank.rows) {
    for (size_t t = 0; t < points.count; ++t) {
      uint64_t sum{};
      for (size_t i = 0; i < row.count; ++i) {
        const auto z = bank.coefficients[row.first+i];
        CHECK(z.column < points.sites && z.value > 0);
        sum += uint64_t(z.value) * points.coordinates[t*points.sites+z.column];
      }
      if (sum < row.rhs) hit |= uint64_t{1} << t;
    }
  }
  return hit;
}

void bundles() {
  memory_budget memory{8 << 20};
  topology_bound_meter work{full};
  error err{};
  hybrid_repack opt{memory};
  CHECK(opt.dual.resize(6, err));
  for (auto& x : opt.dual) x = 1.;
  // The LP prices alone exclude all pairs. Neither triangle can hit
  // both counterexamples. The two disjoint triangles reach the ceiling.
  hybrid_bank old{memory};
  old.sites = old.columns = 6;
  wide_recipe rows{memory};
  wide_job job{memory};
  job.tips = 4;
  job.panels = 1;
  counter_points hints{memory};
  CHECK(hints.parse(two, 6, work, err));
  auto before = work.used;
  CHECK(separate_counter(input, old, 0, opt, hints, rows, job, 1, memory, work, err));
  auto charge = work.used - before;
  CHECK(job.point_covered == 2 && job.point_single == 1 && job.point_bundles == 1);
  CHECK(job.point_hits >= job.point_kept && job.point_kept >= 2 && hints.covered == 3);
  CHECK(rows.cuts.size() == 2);
  hybrid_bank bank{memory};
  rebuild(rows, bank, memory);
  CHECK(mask(bank, hints) == hints.covered);
  topology_weight_selection slate[2]{{rows.primitives.size(), {1, 1}}, {rows.primitives.size()+1, {1, 1}}};
  hybrid_packing proof{memory};
  CHECK(check_hybrid_packing(bank, {slate, 2}, memory, work, proof, err) && proof.lower == 10);
  const auto p = rows.primitives.size(), q = rows.cuts.size();
  CHECK(hints.parse(two, 6, work, err));
  // Reuse every admitted rank witness and rounded support.
  CHECK(separate_counter(input, bank, p, opt, hints, rows, job, 1, memory, work, err));
  CHECK(rows.primitives.size() == p && rows.cuts.size() == q && job.duplicates);
  CHECK(hints.parse("POINTS1 1 6 1 1 1 1 1 1", 6, work, err));
  wide_recipe high{memory};
  wide_job stats{memory};
  CHECK(separate_counter(input, old, 0, opt, hints, high, stats, 1, memory, work, err));
  CHECK(!stats.point_covered && !stats.point_kept && high.primitives.empty() && high.cuts.empty());
  for (unsigned i = 0; i < 4; ++i) {
    const uint64_t limit = i == 3 ? charge-1 : (charge*i)/3;
    topology_bound_meter clipped{limit};
    wide_recipe empty{memory};
    wide_job check_job{memory};
    check_job.tips = 4;
    check_job.panels = 1;
    CHECK(hints.parse(two, 6, work, err));
    CHECK(!separate_counter(input, old, 0, opt, hints, empty, check_job, 1, memory, clipped, err));
    CHECK(clipped.stop == topology_bound_stop::work_limit && empty.primitives.empty() &&
          empty.labels.empty() && empty.inputs.empty() && empty.cuts.empty() && !hints.covered &&
          !hints.hits[0] && !hints.hits[1]);
  }
}
} // namespace

int main() {
  parser();
  bundles();
}
