#include "../../src/topology_certify_growth.hpp"
#include "../../src/topology_certify_paid.hpp"
#include "../../src/topology_certify_edit_count.hpp"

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

// The initial pair is tight. Any first insertion loses 13.5, yet a
// 32-site continuation over the same pair eventually becomes profitable.
void losing_edits() {
  constexpr unsigned sites = 34;
  topology_bound_column columns[sites]{};
  topology_bound_deviation observations[sites][sites - 1]{};
  double prices[sites]{};
  unsigned tips{};
  for (unsigned i = 0; i < sites; ++i) {
    columns[i].deviations = observations[i];
    columns[i].reference_mask = 1;
    prices[i] = i < 2 ? 0.5 : 15.5;
    for (unsigned j = i + 1; j < sites; ++j) {
      observations[i][columns[i].size++] = {tips, 2};
      observations[j][columns[j].size++] = {tips++, 2};
    }
  }
  const topology_bound_input input{columns, sites, tips};
  memory_budget memory{1 << 26};
  error err{};
  topology_bound_meter work{full};
  wide_recipe seed{memory}, candidates{memory};
  CHECK(seed.primitives.push({hybrid_kind::diversity, 1, 0, 2}, err));
  CHECK(seed.labels.push({1, 1}, err) && seed.labels.push({2, 1}, err));
  uint64_t mutations{};
  CHECK(mutate_operands(input, prices, nullptr, seed, 0, 1, memory, work, candidates, mutations, err));
  CHECK(mutations >= 30 * sites && candidates.primitives.size() == 1);
  CHECK(candidates.primitives[0].count == 32 && candidates.primitives[0].index == 496);
  replay(input, candidates, memory);

  // Both full-width parents must survive temporary losses while regrowing
  // through every late census. The independently rebuilt debit stays exact.
  wide_recipe pair{memory}, edited{memory};
  for (size_t j = 0; j < 2; ++j) {
    CHECK(pair.primitives.push({hybrid_kind::diversity, 496, pair.labels.size(), 32}, err));
    for (size_t i = 1; i <= 32; ++i) CHECK(pair.labels.push({i + j, 1}, err));
  }
  width_report widths{};
  widths.staggered = widths.edited_partners = true;
  CHECK(mutate_operands(input, prices, nullptr, pair, 0, 64, memory, work, edited, mutations, err, &widths, 1));
  CHECK(widths.partner_prefixes == 8 && widths.checked[5] >= 2 && edited.primitives.size() >= 2);
  for (size_t i = 0; i < 4; ++i) CHECK(widths.checked[i] == 2);
  replay(input, edited, memory);
  wide_recipe alternatives{memory};
  width_report wide{};
  wide.staggered = wide.edited_partners = wide.wide_edits = true;
  CHECK(mutate_operands(input, prices, nullptr, pair, 0, 64, memory, work, alternatives,
                        mutations, err, &wide, 1));
  CHECK(wide.wide_probes > widths.checked_all && wide.wide_offers > edited.primitives.size());
  CHECK(wide.wide_offers == alternatives.primitives.size() && wide.wide_offers <= 64);
  replay(input, alternatives, memory);
  CHECK(!mutate_operands(input, prices, nullptr, pair, 0, 64, memory, work, edited, mutations, err, &widths, 2));
  CHECK(err.code == errc::malformed);
}

// The first two sites cost their singleton floors. One has a private
// change and the other has the reference as the only exceptional tip.
// The remaining three are informative. A wide parent can lose even its
// entire core and still regrow a valid projection.
void informative_edits() {
  const topology_bound_deviation data[][3]{
      {{0, 2}}, {{0, 2}, {1, 2}, {2, 2}}, {{0, 2}, {1, 2}},
      {{0, 2}, {2, 2}}, {{1, 2}, {2, 2}}};
  const topology_bound_column cols[]{{data[0], 1, 1}, {data[1], 3, 1}, {data[2], 2, 1},
                                     {data[3], 2, 1}, {data[4], 2, 1}};
  const topology_bound_input input{cols, 5, 3};
  memory_budget memory{1 << 24};
  error err{};
  topology_bound_meter work{full};
  wide_recipe parents{memory}, edited{memory};
  for (size_t n = 2; n <= 4; n += 2) {
    CHECK(parents.primitives.push({hybrid_kind::diversity, 1, parents.labels.size(), n}, err));
    for (size_t k = 1; k <= n; ++k) CHECK(parents.labels.push({k, 1}, err));
  }
  width_report wide{};
  wide.wide_edits = wide.edited_partners = true;
  uint64_t mutations{};
  double prices[5]{};
  CHECK(mutate_operands(input, prices, nullptr, parents, 0, 64, memory, work, edited,
                        mutations, err, &wide, 1));
  CHECK(wide.wide_offers && edited.primitives.size() == wide.wide_offers);
  for (const auto& label : edited.labels) CHECK(label.block >= 3 && label.block <= 5);
  replay(input, edited, memory);
  CHECK(parents.labels.size() == 6 && parents.labels[0].block == 1);
}

// Two squares separated by two copies of the same coordinate.
// Inserting the cheaper third copy changes neither the observed
// partition nor the unit components. It breaks every length-two
// connection between the squares and the metric pays one more.
void distant_edits() {
  const topology_bound_deviation x[]{{0, 2}, {2, 2}, {4, 2}, {6, 2}};
  const topology_bound_deviation y[]{{1, 2}, {2, 2}, {5, 2}, {6, 2}};
  const topology_bound_deviation z[]{{3, 2}, {4, 2}, {5, 2}, {6, 2}};
  const topology_bound_column cols[]{{x, 4, 1}, {y, 4, 1}, {z, 4, 1}, {z, 4, 1}, {z, 4, 1}};
  const topology_bound_input input{cols, 5, 7};
  memory_budget memory{1 << 24};
  error err{};
  topology_bound_meter work{full};
  wide_recipe parent{memory};
  CHECK(parent.primitives.push({hybrid_kind::connector, 4, 0, 4}, err));
  for (size_t j = 1; j <= 4; ++j) CHECK(parent.labels.push({j, 1}, err));
  replay(input, parent, memory);
  width_report wide{};
  wide.wide_edits = true;
  uint64_t mutations{};
  double prices[]{0, 0, 0.125, 0.125, 0};
  constexpr edit_phase modes[]{edit_phase::unit, edit_phase::distance, edit_phase::metric};
  for (auto mode : modes) {
    wide_recipe edited{memory};
    wide.phase = mode;
    CHECK(mutate_operands(input, prices, nullptr, parent, 0, 32, memory, work, edited,
                          mutations, err, &wide));
    if (mode == edit_phase::unit) {
      for (auto p : edited.primitives) CHECK(p.count < 5);
      continue;
    }
    CHECK(edited.primitives.size() && edited.primitives[0].count == 5);
    CHECK(edited.primitives[0].index == 4 && edited.primitives[0].kind == hybrid_kind::connector);
    replay(input, edited, memory);
  }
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
  buffer<size_t> classes{memory};
  CHECK(canonical_projection_classes(input, memory, work, classes, err));
  CHECK(classes.size() == 4 && classes[0] == 1 && classes[1] == 2 && classes[2] == 3 && classes[3] == 1);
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

// Six even words on a four-dimensional cube, including the reference.
// The paid three-site anchor is tight at prices 1/2,3/4,3/4. An extension
// to site four costs 1.5 units without creating a new word. The full
// network exclusion can separate this price even after metric screening.
void networks() {
  const topology_bound_deviation data[][3]{
      {{0, 2}, {1, 2}, {4, 2}}, {{0, 2}, {2, 2}, {4, 2}},
      {{1, 2}, {3, 2}, {4, 2}}, {{2, 2}, {3, 2}, {4, 2}}};
  const topology_bound_column cols[]{{data[0], 3, 1}, {data[1], 3, 1}, {data[2], 3, 1}, {data[3], 3, 1}};
  const topology_bound_input input{cols, 4, 5};
  const double prices[]{0.5, 0.75, 0.75, 1.5};
  memory_budget memory{1 << 25};
  error err{};
  topology_bound_meter work{full};
  topology_weighted_bank weights{memory};
  CHECK(initialize_topology_weighted(input, weights, memory, work, err));
  const uint64_t support[]{1, 2, 3};
  CHECK(price_topology_weighted_projection(input, support, 3, weights, memory, work, err));
  CHECK(weights.rows.size() == 1 && weights.rows[0].excess.numerator == 2);
  wide_recipe paid{memory}, direct{memory}, targeted{memory};
  CHECK(paid.primitives.push({hybrid_kind::weight, 0}, err));
  CHECK(paid.selection.push({0, {1, 1}}, err));
  growth_report report{};
  regrowth_options options{0, 1, 4, &weights, false};
  CHECK(exchange_growth(input, prices, 4, paid, 0, 8, memory, work, direct, report, err, 0, options));
  CHECK(direct.primitives.empty());
  options.network_checks = 12;
  options.network_probes = 2;
  options.network_work = 4'000'000;
  CHECK(exchange_growth(input, prices, 4, paid, 0, 8, memory, work, targeted, report, err, 0, options));
  CHECK(report.network_checked == 1 && report.network_probed == 1 && report.network_offered == 1);
  CHECK(report.network_work && report.network_work <= options.network_work);
  CHECK(targeted.primitives.size() == 1 && targeted.primitives[0].kind == hybrid_kind::network);
  CHECK(targeted.primitives[0].count == 4 && targeted.primitives[0].index == 4);
  replay(input, targeted, memory);
  // An interrupted optional probe cannot create an inequality or consume
  // the direct exchange quota. The outer caller can still continue.
  wide_recipe interrupted{memory};
  options.network_work = 1;
  CHECK(exchange_growth(input, prices, 4, paid, 0, 8, memory, work, interrupted, report, err, 0, options));
  CHECK(report.network_work <= 1 && !report.network_offered && report.starts == 1);
  CHECK(interrupted.primitives.empty() && work.stop == topology_bound_stop::none);
  // A weaker diversity proof on the same four sites must not hide this
  // network. Once it is present, exchanging the same support is redundant.
  for (uint64_t j = 1; j <= 4; ++j) CHECK(paid.labels.push({j, 1}, err));
  CHECK(paid.primitives.push({hybrid_kind::diversity, 1, 0, 4}, err));
  options.network_work = 4'000'000;
  wide_recipe upgrade{memory}, duplicate{memory};
  CHECK(exchange_growth(input, prices, 4, paid, 0, 8, memory, work, upgrade, report, err, 0, options));
  CHECK(report.network_offered == 1 && upgrade.primitives.size() == 1 && upgrade.primitives[0].index == 4);
  replay(input, upgrade, memory);
  CHECK(paid.primitives.push({hybrid_kind::network, 4, 0, 4}, err));
  CHECK(exchange_growth(input, prices, 4, paid, 0, 8, memory, work, duplicate, report, err, 0, options));
  CHECK(!report.network_offered && duplicate.primitives.empty());

  // Along the chain {1,2}--{2,3}--{3,4}, only the middle seed sees the
  // full support in one hop. At pass zero the first two seeds can draw
  // two-hop samples, so two routes reach it. They still issue just once.
  wide_recipe chain{memory};
  for (uint64_t j = 1; j <= 4; ++j) CHECK(chain.labels.push({j, 1}, err));
  for (size_t j = 0; j < 3; ++j) {
    CHECK(chain.primitives.push({hybrid_kind::diversity, 1, j, 2}, err));
    CHECK(chain.selection.push({j, {1, 1}}, err));
  }
  replay(input, chain, memory);
  for (unsigned hops = 1; hops <= 2; ++hops) {
    wide_recipe found{memory};
    regrowth_options sample{.focus_checks = 8, .focus_probes = 1, .focus_work = 4'000'000,
                            .focus_only = true, .focus_two_hops = hops == 2};
    CHECK(exchange_growth(input, prices, 4, chain, 0, 8, memory, work, found, report, err, 0, sample));
    CHECK(report.focus_checked == hops && report.focus_probed == 1 && report.focus_offered == 1);
    CHECK(found.primitives[0].kind == hybrid_kind::network && found.primitives[0].index == 4);
    replay(input, found, memory);
  }
}

// Two paid projections meet on sites two and three. The union contains
// the four-site network above, optionally padded with singleton branches
// on the reference. Each new site contributes exactly one additional edge
// to both the tree floor and the singleton sum, preserving the debit.
void focused(unsigned width) {
  const topology_bound_deviation data[][3]{
      {{0, 2}, {1, 2}, {4, 2}}, {{0, 2}, {2, 2}, {4, 2}},
      {{1, 2}, {3, 2}, {4, 2}}, {{2, 2}, {3, 2}, {4, 2}},
      {{5, 2}}, {{6, 2}}, {{7, 2}}, {{8, 2}}, {{9, 2}}};
  topology_bound_column cols[9]{};
  for (size_t j = 0; j < width; ++j) cols[j] = {data[j], j < 4 ? 3u : 1u, 1};
  const topology_bound_input input{cols, width, width + 1};
  const double prices[9]{0.5, 0.75, 0.75, 1.5};
  memory_budget memory{1 << 25};
  error err{};
  topology_bound_meter work{full};
  topology_weighted_bank weights{memory};
  CHECK(initialize_topology_weighted(input, weights, memory, work, err));
  const uint64_t support[]{1, 2, 3, 4, 5, 6, 7, 8, 9};
  CHECK(price_topology_weighted_projection(input, support, 3, weights, memory, work, err));
  CHECK(price_topology_weighted_projection(input, support + 1, width - 1, weights, memory, work, err));
  CHECK(weights.rows.size() == 2);
  wide_recipe paid{memory}, absent{memory}, issued{memory};
  CHECK(paid.primitives.push({hybrid_kind::weight, 0}, err));
  CHECK(paid.primitives.push({hybrid_kind::weight, 1}, err));
  CHECK(paid.selection.push({0, {1, 1}}, err));
  growth_report report{};
  regrowth_options options{.weights = &weights, .focus_checks = 64, .focus_probes = 8,
                            .focus_work = 8'000'000, .focus_only = true};
  CHECK(exchange_growth(input, prices, width, paid, 0, 8, memory, work, absent, report, err, 0, options));
  CHECK(!report.focus_checked && absent.primitives.empty());
  CHECK(paid.selection.push({1, {1, 1}}, err));
  CHECK(exchange_growth(input, prices, width, paid, 0, 8, memory, work, issued, report, err, 0, options));
  CHECK(!report.starts && !report.network_checked && !report.regrow_checks);
  CHECK(report.focus_checked == 2u * ((width - 3) + (width > 5 ? width - 5 : 0) + (width > 8)));
  CHECK(report.focus_work && report.focus_work <= options.focus_work);
  CHECK(report.focus_probed && report.focus_probed <= options.focus_probes);
  CHECK(report.focus_offered && report.offered == report.focus_offered && report.offered == issued.primitives.size());
  bool matched{};
  for (const auto& p : issued.primitives)
    if (p.count == width && p.kind == hybrid_kind::network && p.index == 4) matched = true;
  CHECK(matched);
  replay(input, issued, memory);
  options.focus_work = 1;
  CHECK(exchange_growth(input, prices, width, paid, 0, 8, memory, work, absent, report, err, 0, options));
  CHECK(!report.focus_offered && absent.primitives.empty() && work.stop == topology_bound_stop::none);
}

// Physical supports {1,2,3} and {4,5} do not touch. Site five is the
// cheaper representative of the same full pattern as site two.
void focused_alias() {
  const topology_bound_deviation data[][3]{
      {{0, 2}, {1, 2}, {4, 2}}, {{0, 2}, {2, 2}, {4, 2}},
      {{1, 2}, {3, 2}, {4, 2}}, {{2, 2}, {3, 2}, {4, 2}}};
  const topology_bound_column cols[]{{data[0], 3, 1}, {data[1], 3, 1}, {data[2], 3, 1},
                                      {data[3], 3, 1}, {data[1], 3, 1}};
  const topology_bound_input input{cols, 5, 5};
  const double prices[]{0.5, 0.75, 0.75, 1.5, 0.625};
  memory_budget memory{1 << 25};
  error err{};
  topology_bound_meter work{full};
  wide_recipe paid{memory}, first{memory}, again{memory};
  for (uint64_t j = 1; j <= 5; ++j) CHECK(paid.labels.push({j, 1}, err));
  CHECK(paid.primitives.push({hybrid_kind::diversity, 2, 0, 3}, err));
  CHECK(paid.primitives.push({hybrid_kind::diversity, 1, 3, 2}, err));
  CHECK(paid.selection.push({0, {1, 1}}, err));
  CHECK(paid.selection.push({1, {1, 1}}, err));
  growth_report report{};
  regrowth_options options{.focus_checks = 1, .focus_probes = 1, .focus_work = 4'000'000,
                            .focus_only = true};
  CHECK(exchange_growth(input, prices, 5, paid, 0, 1, memory, work, first, report, err, 0, options));
  CHECK(report.focus_checked == 1 && report.focus_probed == 1 && report.focus_offered == 1);
  CHECK(first.labels.size() == 4 && first.primitives[0].index == 4);
  for (const auto label : first.labels) CHECK(label.block != 2);
  replay(input, first, memory);
  for (const auto label : first.labels) CHECK(paid.labels.push(label, err));
  CHECK(paid.primitives.push({hybrid_kind::network, 4, 5, 4}, err));
  CHECK(exchange_growth(input, prices, 5, paid, 0, 1, memory, work, again, report, err, 0, options));
  CHECK(report.focus_checked == 1 && !report.focus_offered && again.primitives.empty());
  options.focus_probes = 65'537;
  CHECK(!exchange_growth(input, prices, 5, paid, 0, 1, memory, work, again, report, err, 0, options));
  CHECK(err.code == errc::malformed && !report.focus_checked);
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
  // The parent already distinguishes every terminal. A split-only
  // insertion rule cannot nominate the third site. The shared contact
  // graph must still detect it without ever inserting a duplicate.
  wide_recipe parent{memory}, edited{memory};
  CHECK(parent.primitives.push({hybrid_kind::diversity, 1, 0, 2}, err));
  CHECK(parent.labels.push({1, 1}, err) && parent.labels.push({2, 1}, err));
  width_report wide{};
  wide.wide_edits = true;
  uint64_t mutations{};
  CHECK(mutate_operands(input, prices, nullptr, parent, 0, 8, memory, work, edited,
                        mutations, err, &wide));
  CHECK(edited.primitives.size() && edited.primitives[0].count == 3 && edited.primitives[0].index >= 2);
  replay(input, edited, memory);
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

// Compare the projected Hamming-two search against the independent
// verifier's full enumeration of unobserved one-step neighbors.
void edited_contacts() {
  memory_budget memory{1 << 26};
  error err{};
  uint64_t state = 27, saved{}, reference{};
  bool joined{}, shared{}, isolated{}, fallback{};
  for (size_t trial = 0; trial < 80; ++trial) {
    const size_t width = trial < 64 ? 3 + trial % 6 : 32;
    const size_t leaves = trial < 64 ? 4 + trial % 20 : 32;
    topology_bound_column columns[32]{};
    topology_bound_deviation deviations[32][32]{};
    uint64_t sites[32]{};
    for (size_t j = 0; j < width; ++j) {
      sites[j] = j + 1;
      columns[j] = {deviations[j], 0, 1};
      for (size_t i = 0; i < leaves; ++i) {
        state = state * 6364136223846793005ULL + 1;
        const auto allele = unsigned(state >> 32) % (2 + trial % 3);
        const auto value = trial < 64 ? allele : unsigned(i == j || (trial % 2 && i == (j + 1) % width));
        if (value) deviations[j][columns[j].size++] = {i, uint8_t(1u << value)};
      }
    }
    topology_bound_input input{columns, width, leaves};
    topology_bound_meter standard{full}, alternative{full};
    topology_counted_block a{memory}, b{memory};
    CHECK(count_topology_block(input, sites, width, memory, standard, a, err));
    CHECK(count_topology_edit(input, sites, width, memory, alternative, b, err));
    topology_counted_block colors{memory};
    topology_bound_meter incidence{full};
    CHECK(project_topology_edit(input, sites, width, memory, incidence, colors, err));
    CHECK(colors.rows.size() == a.rows.size() && colors.names_to_row.size() == a.names_to_row.size());
    CHECK(a.lower == b.lower && a.cover_exact == b.cover_exact && a.connectors == b.connectors);
    CHECK(a.components == b.components && a.boundary_incidences == b.boundary_incidences);
    CHECK(a.rows.size() == b.rows.size() && a.names_to_row.size() == b.names_to_row.size());
    for (size_t i = 0; i < a.rows.size(); ++i)
      CHECK(a.rows[i] == b.rows[i] && a.row_components[i] == b.row_components[i]);
    for (size_t i = 0; i < a.names_to_row.size(); ++i)
      CHECK(a.names_to_row[i] == b.names_to_row[i] && a.names_to_row[i] == colors.names_to_row[i]);
    joined |= a.components == 1;
    isolated |= a.components > 1 && a.connectors == a.components;
    shared |= a.components > 1 && a.connectors < a.components && a.cover_exact;
    fallback |= a.components > 16;
    saved += alternative.used;
    reference += standard.used;
  }
  CHECK(joined && shared && isolated && fallback && saved < reference);
}
} // namespace

int main() {
  informative_edits();
  distant_edits();
  edited_contacts();
  losing_edits();
  rolling();
  aliases();
  components();
  networks();
  focused(4);
  focused(6);
  focused(9);
  focused_alias();
}
