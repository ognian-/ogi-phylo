#include "../../src/topology_certify_bridge.hpp"
#include "../../src/topology_certify_diversity.hpp"
#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool ok, const char *text, int line) {
  if (ok) return;
  fprintf(stderr, "bridge test %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t full = 1'000'000'000;

// Exhaustive shape replay uses only the selected ranks, site ordinals,
// factors and original column data. No estimated debit is supplied.
void replay(topology_bound_input input, const double *prices, const wide_recipe &rows, hybrid_bank &bank,
            memory_budget &memory) {
  topology_bound_meter work{full};
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  error err{};
  CHECK(build_hybrid_rows(input, structure, weights, rows.primitives.data(), rows.primitives.size(),
                          rows.labels.data(), rows.labels.size(), memory, work, bank, err));
  CHECK(bank.rows.size() == rows.primitives.size());
  for (const auto &r : bank.rows) {
    CHECK(r.divisor == 1 && r.count >= 2 && r.count <= 4);
    double cost{};
    for (size_t j = 0; j < r.count; ++j) {
      auto c = bank.coefficients[r.first + j];
      CHECK(c.column < input.sites && (c.value == 1 || c.value == 2));
      cost += c.value * prices[c.column];
    }
    CHECK(r.rhs > cost);
  }
}

void cubes() {
  // All 128 occupancies containing the origin. Duplicate reference tips
  // pad small panels to the minimum number of named observations.
  unsigned facets{}, weighted{}, projections{};
  for (unsigned m = 1; m < 256; m += 2) {
    topology_bound_deviation data[3][7]{};
    topology_bound_column cols[]{{data[0], 0, 1}, {data[1], 0, 1}, {data[2], 0, 1}};
    uint64_t n{};
    for (unsigned e = 1; e < 8; ++e) {
      if (!(m & (1u << e))) continue;
      for (unsigned j = 0; j < 3; ++j)
        if (e & (1u << j)) data[j][cols[j].size++] = {n, 2};
      ++n;
    }
    const topology_bound_input input{cols, 3, n < 4 ? 4 : n};
    const double prices[]{0, 0, 0};
    memory_budget memory{1 << 24};
    error err{};
    topology_bound_meter work{full};
    wide_recipe rows{memory};
    bridge_report result{};
    CHECK(discover_bridge(input, prices, 3, 32, 0, memory, work, rows, result, err));
    CHECK(result.triples <= 1 && result.weighted <= result.triples && !result.four);
    CHECK(result.pairs + result.triples == rows.primitives.size());
    wide_recipe diverse{memory};
    CHECK(discover_diversity(input, prices, 3, 0, 3, 6, memory, work, diverse, err));
    if (!diverse.primitives.empty()) {
      ++projections;
      hybrid_bank direct{memory};
      replay(input, prices, diverse, direct, memory);
      topology_structure_bank structure{memory};
      topology_weighted_bank weights{memory};
      // These small panels use every tip. One more unit is always false.
      ++diverse.primitives[0].index;
      CHECK(!build_hybrid_rows(input, structure, weights, diverse.primitives.data(), diverse.primitives.size(),
                               diverse.labels.data(), diverse.labels.size(), memory, work, direct, err));
      CHECK(err.code == errc::malformed);
    }
    if (rows.primitives.empty()) continue;
    hybrid_bank bank{memory};
    replay(input, prices, rows, bank, memory);
    facets += result.triples;
    weighted += result.weighted;
    if (result.weighted) {
      unsigned found{};
      for (const auto &r : bank.rows)
        if (r.count == 3) {
          CHECK(r.rhs == 3);
          for (size_t j = 0; j < 3; ++j) {
            const auto c = bank.coefficients[r.first + j];
            if (c.value == 2) found += 1 + c.column;
          }
        }
      const unsigned expected = m == 125 || m == 215 || m == 235   ? 1
                                : m == 123 || m == 183 || m == 237 ? 2
                                                                   : 3;
      CHECK(found == expected);
    }
  }
  CHECK(facets == 35 && weighted == 9 && projections > 0);
}

void guards() {
  // Four guard words, each split in both target states. The three
  // guard sites are mutually compatible. Pairs and triples fail to
  // separate this assignment while the four-site row cuts it off.
  topology_bound_deviation a[]{{0, 2}, {2, 2}, {4, 2}, {6, 2}}, b[]{{1, 2}, {2, 2}}, c[]{{3, 2}, {4, 2}},
      d[]{{5, 2}, {6, 2}};
  const topology_bound_column cols[]{{a, 4, 1}, {b, 2, 1}, {c, 2, 1}, {d, 2, 1}};
  const topology_bound_input input{cols, 4, 7};
  double prices[]{2.1, 0, 0, 0};
  memory_budget memory{1 << 24};
  topology_bound_meter work{full};
  wide_recipe rows{memory};
  bridge_report report{};
  error err{};
  CHECK(discover_bridge(input, prices, 4, 8, 1, memory, work, rows, report, err));
  CHECK(report.four == 1 && !report.triples && !report.pairs);
  hybrid_bank bank{memory};
  replay(input, prices, rows, bank, memory);
  CHECK(bank.rows.size() == 1 && bank.rows[0].rhs == 3 && rows.primitives[0].index == 7);
  prices[0] = 3;
  CHECK(discover_bridge(input, prices, 4, 8, 1, memory, work, rows, report, err));
  CHECK(rows.primitives.empty() && rows.labels.empty() && !report.four);
}

void multistate() {
  // Complete 2 x 4 occupancy with UA supplying one corner. A fourth
  // state and named ranks in multiple 64-bit words are both essential.
  topology_bound_deviation a[]{{3, 8}, {4, 8}, {5, 8}, {130, 8}},
      b[]{{0, 1}, {1, 4}, {2, 8}, {4, 1}, {5, 4}, {130, 8}};
  const topology_bound_column cols[]{{a, 4, 2}, {nullptr, 0, 8}, {b, 6, 2}};
  const topology_bound_input input{cols, 3, 131};
  double prices[]{1, 0, 1.9};
  memory_budget memory{1 << 24}, tiny{1};
  topology_bound_meter work{full};
  wide_recipe rows{memory};
  bridge_report report{};
  error err{};
  CHECK(discover_bridge(input, prices, 3, 1, 0, memory, work, rows, report, err));
  const auto used = work.used;
  CHECK(report.pairs == 1 && rows.labels.size() == 9 && rows.labels[6].tip == 130);
  hybrid_bank bank{memory};
  replay(input, prices, rows, bank, memory);
  CHECK(bank.rows[0].rhs == 3 && bank.rows[0].count == 2 && bank.base == 4);
  const topology_weight_selection pick[]{{0, {1, 1}}};
  hybrid_packing proof{memory};
  CHECK(check_hybrid_packing(bank, {pick, 1}, memory, work, proof, err) && proof.lower == 7);
  for (const uint64_t cap : {uint64_t{0}, used / 2, used - 1}) {
    topology_bound_meter short_run{cap};
    wide_recipe fresh{memory};
    CHECK(!discover_bridge(input, prices, 3, 1, 0, memory, short_run, fresh, report, err));
    CHECK(short_run.stop == topology_bound_stop::work_limit && !report.pairs);
    CHECK(fresh.primitives.empty() && fresh.labels.empty());
  }
  CHECK(!discover_bridge(input, prices, 3, 1, 0, tiny, work, rows, report, err));
  CHECK(err.code == errc::resource_limit && !tiny.current() && rows.primitives.empty());
  err = {};
  a[1].leaf = a[0].leaf;
  CHECK(!discover_bridge(input, prices, 3, 1, 0, memory, work, rows, report, err));
  CHECK(err.code == errc::malformed && !report.pairs);
  a[1].leaf = 4;
  prices[1] = __builtin_nan("");
  CHECK(!discover_bridge(input, prices, 3, 1, 0, memory, work, rows, report, err));
}

} // namespace

int main() {
  cubes();
  guards();
  multistate();
}
