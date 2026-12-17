#include "../../src/topology_certify_growth.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool result, const char* text, int line) {
  if (result) return;
  fprintf(stderr, "production growth test %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)
constexpr uint64_t full = 1'000'000'000;

void replay(topology_bound_input input, const wide_recipe& rows, memory_budget& memory) {
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  topology_bound_meter work{full};
  hybrid_bank bank{memory};
  error err{};
  CHECK(build_hybrid_rows(input, structure, weights, rows.primitives.data(), rows.primitives.size(),
                          rows.labels.data(), rows.labels.size(), memory, work, bank, err));
  CHECK(bank.rows.size() == rows.primitives.size());
  for (size_t i = 0; i < bank.rows.size(); ++i) {
    const auto& row = bank.rows[i];
    CHECK(row.rhs == rows.primitives[i].index && row.rhs && row.divisor == 1);
    for (size_t j = 0; j < row.count; ++j)
      CHECK(bank.coefficients[row.first + j].value == 1);
  }
}

// Each pair of sites is present as a tip. Every strict subset of k sites
// sees the empty word, k singletons and all k(k-1)/2 pairs. The margin
// therefore rises strictly within every width range at zero prices.
void rolling() {
  constexpr unsigned sites = 18;
  topology_bound_column columns[sites]{};
  topology_bound_deviation observations[sites][sites - 1]{};
  double prices[sites]{};
  unsigned tips{};
  for (unsigned i = 0; i < sites; ++i) {
    columns[i].deviations = observations[i];
    columns[i].reference_mask = 1;
    for (unsigned j = i + 1; j < sites; ++j) {
      observations[i][columns[i].size++] = {tips, 2};
      observations[j][columns[j].size++] = {tips++, 2};
    }
  }
  const topology_bound_input input{columns, sites, tips};
  memory_budget memory{1 << 26};
  error err{};
  topology_bound_meter work{full};
  growth_report report{};
  wide_recipe original{memory};
  CHECK(discover_growth(input, prices, sites, 0, 16, 1, 0, memory, work, original, report, err));
  CHECK(report.offered == 1 && original.primitives[0].count == 16);
  const unsigned widths[]{4, 6, 9, 13, 16};
  for (size_t pass = 0; pass <= sites; ++pass) {
    wide_recipe rows{memory};
    CHECK(discover_growth(input, prices, sites, pass, 16, 1, pass, memory, work, rows, report, err, true));
    CHECK(report.patterns == sites && report.starts == 1 && report.offered == 5);
    for (size_t i = 0; i < 5; ++i) {
      const auto& row = rows.primitives[i];
      CHECK(row.count == widths[i] && row.index == row.count * (row.count - 1) / 2);
      bool found{};
      for (size_t j = 0; j < row.count; ++j)
        found |= rows.labels[row.first + j].block == pass % sites + 1;
      CHECK(found);
    }
    if (!pass) replay(input, rows, memory);
  }
  topology_bound_meter capped{1};
  CHECK(!discover_growth(input, prices, sites, 0, 16, 2, 0, memory, capped, original, report, err, true));
  CHECK(capped.stop == topology_bound_stop::work_limit && original.primitives.size() == 1);
}

// Changing representatives must keep all pattern classes reachable. Sites
// one and four differ only by a permutation of the reference and alternate.
void aliases() {
  const topology_bound_deviation data[][2]{
      {{0, 2}, {1, 2}}, {{0, 2}, {2, 2}}, {{1, 2}, {2, 2}}, {{0, 1}, {1, 1}}};
  const topology_bound_column cols[]{{data[0], 2, 1}, {data[1], 2, 1}, {data[2], 2, 1}, {data[3], 2, 2}};
  const topology_bound_input input{cols, 4, 3};
  memory_budget memory{1 << 24};
  topology_bound_meter work{full};
  error err{};
  for (size_t expensive = 0; expensive <= 3; expensive += 3) {
    wide_recipe rows{memory};
    growth_report report{};
    double dual[4]{};
    dual[expensive] = 0.75;
    CHECK(discover_growth(input, dual, 4, 0, 2, 1, 0, memory, work, rows, report, err, true));
    CHECK(report.patterns == 3 && report.offered == 1);
    bool found{};
    for (const auto label : rows.labels) {
      CHECK(label.block != expensive + 1);
      found |= label.block == 4 - expensive;
    }
    CHECK(found);
    replay(input, rows, memory);
  }
}

// The even words of the three-cube. The added third site leaves the
// occupied word count at four. Every Hamming-one edge disappears.
void components() {
  const topology_bound_deviation data[][2]{{{0, 2}, {1, 2}}, {{0, 2}, {2, 2}}, {{1, 2}, {2, 2}}};
  const topology_bound_column cols[]{{data[0], 2, 1}, {data[1], 2, 1}, {data[2], 2, 1}};
  const topology_bound_input input{cols, 3, 3};
  const double prices[]{0, 0, 0};
  memory_budget memory{1 << 24};
  error err{};
  topology_bound_meter work{full};
  topology_weighted_bank weights{memory};
  CHECK(initialize_topology_weighted(input, weights, memory, work, err));
  const uint64_t support[]{1, 2};
  CHECK(price_topology_weighted_projection(input, support, 2, weights, memory, work, err));
  const topology_weight_coordinate nonunit[]{{1, {2, 1}}, {2, {1, 1}}};
  CHECK(append_topology_weighted(weights, nonunit, 2, {1, 1}, topology_weight_kind::projection, 0, 0,
                                 0, work, err));
  uint64_t sites[topology_projected_block::capacity]{}, debit{};
  size_t n{};
  CHECK(projection_anchor(weights, 0, sites, n, debit, work, err));
  CHECK(n == 2 && sites[0] == 1 && sites[1] == 2 && debit == 1);
  CHECK(projection_anchor(weights, 1, sites, n, debit, work, err) && !n && !debit);

  wide_recipe paid{memory}, legacy{memory}, direct{memory}, grown{memory};
  CHECK(paid.primitives.push({hybrid_kind::weight, 0}, err));
  CHECK(paid.selection.push({0, {1, 1}}, err));
  growth_report report{};
  CHECK(exchange_growth(input, prices, 3, paid, 0, 8, memory, work, legacy, report, err));
  CHECK(legacy.primitives.empty() && !report.recovered);
  CHECK(exchange_growth(input, prices, 3, paid, 0, 8, memory, work, direct, report, err, 0,
                        {0, 0, 0, &weights, false}));
  CHECK(report.recovered == 1 && report.starts == 1 && direct.primitives.size() == 2);
  for (const auto& row : direct.primitives) CHECK(row.count == 2);
  replay(input, direct, memory);
  const regrowth_options options{16, 0, 4, &weights, true};
  CHECK(exchange_growth(input, prices, 3, paid, 0, 8, memory, work, grown, report, err, 0, options));
  CHECK(report.recovered == 1 && report.component_checks && report.component_offered);
  CHECK(report.component_checks + report.regrow_checks <= options.checks);
  CHECK(report.component_offered <= 8 - options.reserve && report.starts == 1);
  bool connector{};
  for (const auto& row : grown.primitives)
    if (row.count == 3 && row.kind == hybrid_kind::connector && row.index >= 2) connector = true;
  CHECK(connector && paid.labels.empty() && paid.primitives[0].kind == hybrid_kind::weight);
  replay(input, grown, memory);
  wide_recipe dropped{memory};
  paid.selection.clear();
  CHECK(exchange_growth(input, prices, 3, paid, 0, 8, memory, work, dropped, report, err, 0, options));
  CHECK(!report.recovered && dropped.primitives.empty());
  topology_bound_meter stopped{0};
  CHECK(!projection_anchor(weights, 0, sites, n, debit, stopped, err));
  CHECK(stopped.stop == topology_bound_stop::work_limit && !n && !debit);
  weights.coordinates[1].site = 1;
  CHECK(!projection_anchor(weights, 0, sites, n, debit, work, err));
  CHECK(err.code == errc::malformed && !n && !debit);
}
} // namespace

int main() {
  rolling();
  aliases();
  components();
}
