#include "../../src/topology_certify_conflicts.hpp"
#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool ok, const char* text, int line) {
  if (ok) return;
  fprintf(stderr, "conflict separation test %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t full = 100'000'000;

// Reconstruct the coefficients and debits independently using native
// enumeration of the 15 rooted shapes on each quartet.
void materialize(topology_bound_input input, const wide_recipe& recipe, hybrid_bank& bank,
                 memory_budget& memory) {
  topology_bound_meter work{full};
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  error err{};
  CHECK(build_hybrid_rows(input, structure, weights, recipe.primitives.data(), recipe.primitives.size(),
                          recipe.labels.data(), recipe.labels.size(), memory, work, bank, err));
  for (const auto& r : bank.rows) CHECK(r.rhs == 1 && r.count == 2 && r.divisor == 1);
  for (const auto& cut : recipe.cuts) {
    CHECK(cut.count == 3 && cut.divisor == 2);
    CHECK(
        append_hybrid_cut(bank, recipe.inputs.data() + cut.first, cut.count, cut.divisor, memory, work, err));
    const auto& r = bank.rows[bank.rows.size() - 1];
    CHECK(r.rhs == 2 && r.count == 3 && r.divisor == 1);
  }
  for (const auto& term : bank.coefficients) CHECK(term.value == 1 && term.column < input.sites);
}

void triangles() {
  // Two independent triangles. A fractional cover of price 1/2 per
  // site prevents an edge-only proof above 9. Both integer cuts give 10.
  const topology_bound_deviation a[]{{0, 2}, {1, 2}}, b[]{{0, 2}, {2, 2}}, c[]{{1, 2}, {2, 2}},
      d[]{{3, 2}, {4, 2}}, e[]{{3, 2}, {5, 2}}, f[]{{4, 2}, {5, 2}};
  const topology_bound_column cols[]{{a, 2, 1}, {b, 2, 1}, {c, 2, 1}, {d, 2, 1}, {e, 2, 1}, {f, 2, 1}};
  const topology_bound_input input{cols, 6, 6};
  double prices[]{0.5, 0.5, 0.5, 0.5, 0.5, 0.5};
  memory_budget memory{1 << 20};
  topology_bound_meter work{full};
  wide_recipe rows{memory};
  conflict_report report{};
  error err{};
  CHECK(discover_conflicts(input, prices, 6, 8, 1, memory, work, rows, report, err));
  CHECK(report.pairs == 6 && report.triangles == 2 && report.probes && report.duplicates);
  CHECK(rows.primitives.size() == 6 && rows.labels.size() == 36 && rows.cuts.size() == 2);
  CHECK(rows.inputs.size() == 6 && rows.selection.empty());
  const auto used = work.used;
  hybrid_bank bank{memory};
  materialize(input, rows, bank, memory);
  CHECK(bank.base == 6 && bank.rows.size() == 8);
  topology_weight_selection slate[8]{};
  for (size_t i = 0; i < 6; ++i) slate[i] = {i, {1, 2}};
  slate[6] = {6, {1, 1}};
  slate[7] = {7, {1, 1}};
  hybrid_packing proof{memory};
  CHECK(check_hybrid_packing(bank, {slate, 6}, memory, work, proof, err) && proof.lower == 9);
  CHECK(check_hybrid_packing(bank, {slate + 6, 2}, memory, work, proof, err) && proof.lower == 10);
  CHECK(!check_hybrid_packing(bank, {slate, 8}, memory, work, proof, err) && err.code == errc::malformed);
  err = {};
  // Reordered cut ingredients still denote the same triangle.
  const auto old = rows.inputs[0];
  rows.inputs[0] = rows.inputs[2];
  rows.inputs[2] = old;
  CHECK(discover_conflicts(input, prices, 6, 8, 2, memory, work, rows, report, err));
  CHECK(report.duplicates && !report.pairs && !report.triangles && rows.primitives.size() == 6 &&
        rows.cuts.size() == 2 && rows.inputs[0].row != old.row);

  // Expose resource stops before, during and after tentative insertions.
  for (const uint64_t limit : {uint64_t{0}, used / 2, used - 1}) {
    topology_bound_meter short_run{limit};
    wide_recipe empty{memory};
    CHECK(!discover_conflicts(input, prices, 6, 8, 1, memory, short_run, empty, report, err));
    CHECK(short_run.stop == topology_bound_stop::work_limit && empty.primitives.empty() &&
          empty.labels.empty() && empty.inputs.empty() && empty.cuts.empty());
    CHECK(!report.probes && !report.pairs && !report.triangles && !report.duplicates);
  }
  for (auto& p : prices) p = 0.75;
  wide_recipe empty{memory};
  CHECK(discover_conflicts(input, prices, 6, 8, 3, memory, work, empty, report, err));
  CHECK(!report.pairs && !report.triangles);
}

void reference() {
  // AA occurs only at UA. The fourth named rank GG introduces two
  // singleton states that must be accounted for in the projected debit.
  topology_bound_deviation a[]{{1, 2}, {2, 2}, {3, 4}}, b[]{{0, 2}, {2, 2}, {3, 4}};
  const topology_bound_column cols[]{{a, 3, 1}, {nullptr, 0, 8}, {b, 3, 1}};
  const topology_bound_input input{cols, 3, 4};
  double prices[]{0.2, 0, 0.7};
  memory_budget memory{1 << 20}, tiny{1};
  topology_bound_meter work{full};
  wide_recipe rows{memory};
  conflict_report report{};
  error err{};
  auto run = [&](uint64_t cap, memory_budget& mem, const hybrid_packing* hints = nullptr) {
    err = {};
    return discover_conflicts(input, prices, 3, cap, 1, mem, work, rows, report, err, hints);
  };
  CHECK(run(0, memory) && !report.probes);
  CHECK(!run(1, tiny) && err.code == errc::resource_limit && !tiny.current());
  CHECK(run(1, memory) && report.pairs == 1 && !report.triangles);
  CHECK(rows.labels.size() == 6 && rows.labels[4].block == 1 && rows.labels[5].block == 3);
  for (size_t i = 0; i < 4; ++i) CHECK(rows.labels[i].tip == i);
  hybrid_bank bank{memory};
  materialize(input, rows, bank, memory);
  CHECK(bank.base == 4);
  hybrid_packing hints{memory};
  CHECK(!run(1, memory, &hints) && err.code == errc::malformed);
  hints.denominator = 2;
  CHECK(hints.prices.resize(3, err));
  hints.prices[0] = 1;
  CHECK(run(1, memory, &hints) && report.duplicates && !report.pairs);
  CHECK(!run(UINT64_MAX, memory) && err.code == errc::overflow);
  a[1].leaf = a[0].leaf;
  CHECK(!run(1, memory) && err.code == errc::malformed);
  a[1].leaf = 2;
  prices[1] = __builtin_nan("");
  CHECK(!run(1, memory) && err.code == errc::malformed);
  CHECK(rows.primitives.size() == 1 && rows.labels.size() == 6 && rows.cuts.empty());
}

void warm() {
  const topology_bound_deviation a[]{{0, 2}, {1, 2}}, b[]{{0, 2}, {2, 2}}, c[]{{1, 2}, {2, 2}};
  const topology_bound_column cols[]{{a, 2, 1}, {b, 2, 1}, {c, 2, 1}};
  const topology_bound_input input{cols, 3, 7};
  memory_budget memory{1 << 20};
  double start[]{0, 0, 1};
  double next[]{0.5, 0.5, 0.5};
  error err{};
  uint64_t measured{};
  for (unsigned trial = 0; trial < 2; ++trial) {
    topology_bound_meter initial{full};
    wide_recipe rows{memory};
    conflict_report report{};
    CHECK(discover_conflicts(input, start, 3, 1, 1, memory, initial, rows, report, err));
    CHECK(rows.primitives.size() == 1 && rows.labels.size() == 6 && rows.labels[3].tip == 3);
    // Keep an alternate valid witness for the same pair in the bank.
    rows.labels[3].tip = 6;
    CHECK(rows.selection.push({0, {1, 1}}, err));
    topology_bound_meter run{trial ? measured - 1 : full};
    const auto ok = discover_conflicts(input, next, 3, 1, 2, memory, run, rows, report, err);
    CHECK(rows.labels[3].tip == 6 && rows.selection.size() == 1 && rows.selection[0].row == 0);
    if (!trial) {
      CHECK(ok && report.pairs == 2 && report.triangles == 1);
      CHECK(rows.primitives.size() == 3 && rows.inputs.size() == 3 && rows.inputs[0].row == 0);
      measured = run.used;
      hybrid_bank bank{memory};
      materialize(input, rows, bank, memory);
      // A damaged witness remains subject to ordinary shape replay, even
      // when the cut uses a zero-mass ingredient from a previous round.
      topology_structure_bank structure{memory};
      topology_weighted_bank weights{memory};
      rows.labels[3].tip = rows.labels[2].tip;
      CHECK(!build_hybrid_rows(input, structure, weights, rows.primitives.data(), rows.primitives.size(),
                               rows.labels.data(), rows.labels.size(), memory, initial, bank, err));
      CHECK(bank.rows.empty() && bank.coefficients.empty() && err.code == errc::malformed);
      err = {};
    } else {
      CHECK(!ok && run.stop == topology_bound_stop::work_limit && !report.pairs && !report.triangles);
      CHECK(rows.primitives.size() == 1 && rows.labels.size() == 6 && rows.inputs.empty() &&
            rows.cuts.empty());
    }
  }
  CHECK(!memory.current());
}

void sparse() {
  // Disjoint deviations collide in the 64-bit rejection filter. A hit
  // is never enough to infer a conflict. The ranks need not fit in 32 bits.
  constexpr uint64_t high = uint64_t{1} << 36;
  const topology_bound_deviation a[]{{0, 4}, {high + 1, 4}}, b[]{{64, 4}, {high + 65, 4}},
      c[]{{0, 8}, {high + 2, 8}};
  const topology_bound_column cols[]{{a, 2, 1}, {b, 2, 2}, {c, 2, 4}};
  const topology_bound_input input{cols, 3, high + 66};
  double prices[3]{};
  memory_budget memory{1 << 20};
  topology_bound_meter work{full};
  wide_recipe rows{memory};
  conflict_report report{};
  error err{};
  CHECK(discover_conflicts(input, prices, 3, 100, 1, memory, work, rows, report, err));
  CHECK(report.pairs == 1 && !report.triangles && rows.labels[3].tip == high + 2 &&
        rows.labels[4].block == 1 && rows.labels[5].block == 3);
}

void differential() {
  // Dense columns exercise the neighborhood cap. Independent pricing of
  // each witness must still find a unit debit on mixed four-state sites.
  constexpr size_t sites = 80, leaves = 21;
  topology_bound_deviation data[sites][leaves]{};
  topology_bound_column cols[sites]{};
  double prices[sites]{};
  uint64_t seed = 91;
  for (size_t s = 0; s < sites; ++s) {
    const auto ref = uint8_t(1u << (s % 4));
    cols[s] = {data[s], 0, ref};
    prices[s] = double(s % 9) / 10;
    for (size_t i = 0; i < leaves; ++i) {
      seed = seed * 6364136223846793005ull + 1;
      const auto mask = uint8_t(1u << (seed >> 62));
      if (mask != ref) data[s][cols[s].size++] = {i, mask};
    }
  }
  const topology_bound_input input{cols, sites, leaves};
  memory_budget memory{1 << 24};
  topology_bound_meter work{full};
  wide_recipe first{memory}, second{memory};
  error err{};
  for (uint64_t pass = 1; pass <= 4; ++pass) {
    conflict_report a{}, b{};
    CHECK(discover_conflicts(input, prices, sites, 16, pass, memory, work, first, a, err));
    CHECK(discover_conflicts(input, prices, sites, 16, pass, memory, work, second, b, err));
    CHECK(a.pairs && a.pairs <= 64 && a.triangles && a.triangles <= 16 && a.probes);
    CHECK(a.pairs == b.pairs && a.triangles == b.triangles && a.probes == b.probes &&
          a.duplicates == b.duplicates);
    CHECK(first.inputs.size() == second.inputs.size() && first.labels.size() == second.labels.size());
    for (size_t i = 0; i < first.inputs.size(); ++i)
      CHECK(first.inputs[i].row == second.inputs[i].row && first.inputs[i].multiplier == 1);
    for (size_t i = 0; i < first.labels.size(); ++i)
      CHECK(first.labels[i].block == second.labels[i].block && first.labels[i].tip == second.labels[i].tip);
  }
  hybrid_bank bank{memory};
  materialize(input, first, bank, memory);
  for (size_t i = 0; i < bank.rows.size(); ++i) {
    const auto& row = bank.rows[i];
    for (size_t j = 0; j < i; ++j) {
      const auto& old = bank.rows[j];
      if (row.count != old.count) continue;
      bool same = true;
      for (size_t k = 0; k < row.count; ++k)
        if (bank.coefficients[row.first + k].column != bank.coefficients[old.first + k].column) same = false;
      CHECK(!same);
    }
  }
}

} // namespace

int main() {
  triangles();
  reference();
  warm();
  sparse();
  differential();
}
