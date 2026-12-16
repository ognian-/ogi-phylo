#include "../../src/topology_certify_shape_search.hpp"
#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool ok, const char* text, int line) {
  if (ok) return;
  fprintf(stderr, "shape search test %d: %s\n", line, text);
  exit(1);
}
#define CHECK(expression) check(bool(expression), #expression, __LINE__)

constexpr uint64_t full = 100'000'000;

// Rebuild every proposed row separately from its original sites. The proposed
// masses are omitted by the separator, so no extra bound has been awarded.
void valid(topology_bound_input input, const double* prices, const wide_recipe& batch,
           const shape_report& report, memory_budget& memory) {
  topology_bound_meter work{full};
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  hybrid_bank bank{memory};
  error err{};
  CHECK(report.emitted == batch.primitives.size());
  CHECK(report.emitted && report.widest >= 2 && report.widest <= 64);
  CHECK(batch.cuts.empty() && batch.selection.empty());
  CHECK(build_hybrid_rows(input, structure, weights, batch.primitives.data(), batch.primitives.size(),
                          batch.labels.data(), batch.labels.size(), memory, work, bank, err));
  CHECK(bank.rows.size() == report.emitted);
  size_t end{};
  for (size_t i = 0; i < bank.rows.size(); ++i) {
    const auto& p = batch.primitives[i];
    const auto& r = bank.rows[i];
    CHECK(p.kind == hybrid_kind::shape && p.index >= 4 && p.index <= 7 && p.first == end);
    CHECK(r.count + p.index == p.count && r.divisor == 1 && r.rhs);
    double cost{};
    for (size_t j = r.first; j < r.first + r.count; ++j) {
      const auto& c = bank.coefficients[j];
      CHECK(c.column < input.sites && c.value > 0);
      cost += prices[c.column] * double(c.value);
    }
    CHECK(cost < double(r.rhs) - 1e-6);
    end += p.count;
  }
  CHECK(end == batch.labels.size());
}

void conflict() {
  // 11, 10, 01 and the reference give a conflict on the two active sites.
  const topology_bound_deviation a[]{{0, 4}, {1, 4}}, b[]{{0, 2}, {2, 2}};
  const topology_bound_column cols[]{{a, 2, 1}, {nullptr, 0, 4}, {b, 2, 8}};
  const topology_bound_input input{cols, 3, 5};
  memory_budget memory{1 << 20}, tiny{1};
  double prices[]{0.2, 0, 0.7};
  wide_recipe batch{memory};
  shape_report report{};
  error err{};
  auto run = [&](topology_bound_meter& work, memory_budget& mem, size_t tips, uint64_t panels,
                 size_t columns = 3, const hybrid_packing* slate = nullptr) {
    err = {};
    return discover_shapes(input, prices, columns, tips, panels, 1, mem, work, batch, report, err, slate);
  };
  topology_bound_meter measured{full};
  CHECK(run(measured, memory, 4, 5));
  CHECK(report.panels == 1 && report.candidates == 1 && report.emitted == 1 && report.widest == 2);
  CHECK(batch.labels[4].block == 1 && batch.labels[5].block == 3);
  valid(input, prices, batch, report, memory);

  topology_bound_meter short_run{measured.used - 1};
  CHECK(!run(short_run, memory, 4, 5) && short_run.stop == topology_bound_stop::work_limit);
  CHECK(!report.panels && batch.primitives.empty() && batch.labels.empty());
  topology_bound_meter work{full};
  CHECK(!run(work, tiny, 4, 5) && err.code == errc::resource_limit && !tiny.current());
  CHECK(!run(work, memory, 4, 5, 2) && err.code == errc::malformed);
  CHECK(!run(work, memory, 3, 1) && err.code == errc::malformed);
  CHECK(!run(work, memory, 8, 1) && err.code == errc::malformed);
  CHECK(run(work, memory, 7, 5) && !report.panels);
  CHECK(run(work, memory, 4, 0) && !report.panels);
  CHECK(run(work, memory, 4, 1) && report.panels == 1 && report.emitted == 1);
  valid(input, prices, batch, report, memory);
  hybrid_packing slate{memory};
  CHECK(!run(work, memory, 4, 5, 3, &slate) && err.code == errc::malformed);
  slate.denominator = 2;
  CHECK(slate.prices.resize(3, err));
  slate.prices[2] = 1;
  CHECK(run(work, memory, 4, 5, 3, &slate) && report.emitted == 1);
  prices[2] = 0.8;
  CHECK(run(work, memory, 4, 5) && batch.primitives.empty() && !report.emitted);
  prices[1] = __builtin_nan("");
  CHECK(!run(work, memory, 4, 5) && err.code == errc::malformed);
}

void duplicate_profiles() {
  // Eight non-reference names but just three distinct profiles on a full
  // 64-site panel. The last 32 sites distinguish
  // two of the profiles. All other names duplicate the reference here.
  const topology_bound_deviation a[]{{9, 2}, {13, 2}, {14, 2}, {15, 2}, {16, 2}, {17, 2}};
  const topology_bound_deviation b[]{{9, 4}, {10, 4}, {11, 4}, {13, 4}};
  const topology_bound_deviation singleton[]{{0, 4}};
  topology_bound_column cols[66]{};
  for (size_t j = 0; j < 32; ++j)
    cols[j] = {a, 6, 8};
  cols[32] = {singleton, 1, 2};
  for (size_t j = 33; j < 65; ++j)
    cols[j] = {b, 4, 1};
  cols[65] = {nullptr, 0, 4};
  topology_bound_input input{cols, 66, 20};
  double prices[66]{};
  prices[1] = 8; // Saturated price concentrated on just one column.
  memory_budget memory{1 << 20};
  topology_bound_meter work{full};
  wide_recipe batch{memory};
  shape_report report{};
  error err{};
  CHECK(discover_shapes(input, prices, 66, 4, 100, 1, memory, work, batch, report, err));
  CHECK(report.panels == 1 && report.candidates == 1 && report.emitted == 1 && report.widest == 64);
  CHECK(batch.labels[0].tip == 0 && batch.labels[1].tip == 9 && batch.labels[2].tip == 10 &&
        batch.labels[3].tip == 14);
  valid(input, prices, batch, report, memory);
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  hybrid_bank bank{memory};
  CHECK(build_hybrid_rows(input, structure, weights, batch.primitives.data(), batch.primitives.size(),
                          batch.labels.data(), batch.labels.size(), memory, work, bank, err));
  CHECK(bank.base == 65 && bank.rows[0].rhs == 32);
}

void subsets() {
  // Six distinct non-reference profiles, so no complete 4-tip projection.
  // Removing the leaves absent from a panel can change the best support.
  topology_bound_deviation a[]{{0, 2}, {1, 2}, {2, 2}};
  topology_bound_deviation b[]{{0, 2}, {3, 2}, {4, 2}};
  topology_bound_deviation c[]{{1, 2}, {3, 2}, {5, 2}};
  topology_bound_column cols[]{{a, 3, 1}, {b, 3, 1}, {c, 3, 1}};
  topology_bound_input input{cols, 3, 6};
  double prices[3]{};
  memory_budget memory{1 << 20};
  topology_bound_meter work{full};
  wide_recipe batch{memory};
  shape_report report{};
  error err{};
  CHECK(discover_shapes(input, prices, 3, 4, 15, 1, memory, work, batch, report, err));
  CHECK(report.panels == 15);
  valid(input, prices, batch, report, memory);
}

void large_bank() {
  // More than 64 sites, including repeated projected patterns and multistate
  // columns. Most named ranks are absent from each sparse column.
  topology_bound_deviation cells[128][12]{};
  topology_bound_column cols[128]{};
  double prices[128]{};
  uint64_t seed = 41;
  for (size_t s = 0; s < 128; ++s) {
    cols[s] = {cells[s], 0, 1};
    prices[s] = double(s % 4) / 10;
    for (size_t t = 0; t < 12; ++t) {
      seed = seed * 6364136223846793005ull + 1;
      const auto m = seed >> 61;
      if (m < 4) cells[s][cols[s].size++] = {t * 5 + 2, uint8_t(m >= 2 ? 2 : 4)};
    }
  }
  topology_bound_input input{cols, 128, 62};
  memory_budget memory{1 << 22};
  error err{};
  for (size_t tips = 4; tips <= 7; ++tips) {
    topology_bound_meter work{full};
    shape_report report{};
    wide_recipe batch{memory};
    CHECK(discover_shapes(input, prices, 128, tips, 3, 37, memory, work, batch, report, err));
    CHECK(report.panels == 3);
    valid(input, prices, batch, report, memory);
  }
  CHECK(!memory.current());
}
} // namespace

int main() {
  conflict();
  duplicate_profiles();
  subsets();
  large_bank();
}
