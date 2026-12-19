#include "../../src/topology_certify_portfolios.hpp"
#include "../../src/topology_certify_meter.hpp"
#include "../../src/topology_certify_bridge.hpp"
#include "../../src/topology_certify_counter.hpp"
#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "portfolio discovery %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t full = 1'000'000'000;

void repeated_and_weighted() {
  // First three sites support a shared binary triple with one doubled
  // coefficient. Additional copies in a wider block must not displace
  // that panel even when all live prices are high.
  topology_bound_deviation a[]{{1, 2}, {3, 2}}, b[]{{0, 2}, {1, 2}, {4, 2}}, c[]{{2, 2}, {3, 2}, {4, 2}};
  const topology_bound_column cols[]{{a, 2, 1}, {b, 3, 1}, {c, 3, 1}, {a, 2, 1},
                                     {b, 3, 1}, {c, 3, 1}, {a, 2, 1}, {b, 3, 1}};
  const topology_bound_input input{cols, 8, 5};
  memory_budget memory{1 << 25};
  topology_bound_meter work{full};
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  hybrid_bank bank{memory}, replay{memory};
  buffer<double> prices{memory, true}, point{memory, true};
  error err{};
  topology_structure_block first{}, last{};
  first.block = {{1, 2, 3}, 3};
  last.block = {{4, 5, 6, 7, 8}, 5};
  first.lower = 5;
  last.lower = 7;
  CHECK(structure.blocks.push(first, err) && structure.blocks.push(last, err));
  CHECK(prices.resize(8, err) && point.resize(8, err));
  for (auto& x : prices) x = 20;
  wide_recipe rows{memory}, menu{memory};
  portfolio_search search{memory};
  portfolio_report stats{};
  search.repeated = true;
  CHECK(search.generate(input, structure, bank, rows, prices, point, 0, {}, menu, stats, work, err));
  CHECK(stats.triples == 1 && stats.weighted == 1 && stats.near == 1 && stats.shape_offered == 1);
  // Replay the proposed projections without any structural premises.
  topology_structure_bank independent{memory};
  CHECK(build_hybrid_rows(input, independent, weights, menu.primitives.data(), menu.primitives.size(),
                          menu.labels.data(), menu.labels.size(), memory, work, replay, err));
  CHECK(replay.rows[0].rhs == 3 && replay.rows[0].count == 3);
  for (const auto& k : replay.coefficients) CHECK(k.column < 3);
  stats = {};
  search.repeated = false;
  search.weighted = true;
  CHECK(search.generate(input, structure, bank, rows, prices, point, 1, {}, menu, stats, work, err));
  CHECK(stats.weighted && stats.dual_scans == 3 && stats.shape_offered > stats.triples);
  CHECK(build_hybrid_rows(input, independent, weights, menu.primitives.data(), menu.primitives.size(),
                          menu.labels.data(), menu.labels.size(), memory, work, replay, err));

  // No pair violates the initial prices. Later numerical sweeps must
  // discover projections without modifying those prices or the prior.
  hybrid_bank scratch{memory};
  scratch.sites = scratch.columns = input.sites;
  bridge_report report{};
  CHECK(discover_bridge(input, prices.data(), prices.size(), 128, 0, memory, work,
                        menu, report, err, true, &bank, false, nullptr, bridge_menu::weighted, &scratch));
  CHECK(report.triples && report.near == menu.primitives.size() && bank.rows.empty());
  for (auto x : prices) CHECK(x == 20);
  CHECK(build_hybrid_rows(input, independent, weights, menu.primitives.data(), menu.primitives.size(),
                          menu.labels.data(), menu.labels.size(), memory, work, replay, err));
  CHECK(replay.rows.size() == report.near && scratch.rows.size() >= report.near);
  topology_bound_meter short_lease{120'000};
  hybrid_bank limited{memory};
  limited.sites = limited.columns = input.sites;
  CHECK(!discover_bridge(input, prices.data(), prices.size(), 128, 0, memory, short_lease,
                         menu, report, err, true, &bank, false, nullptr, bridge_menu::weighted, &limited));
  CHECK(short_lease.stop == topology_bound_stop::work_limit && menu.primitives.empty() &&
        menu.labels.empty() && !report.triples);
  CHECK(!discover_bridge(input, prices.data(), prices.size(), 128, 0, memory, work,
                         menu, report, err, true, &bank, false, nullptr, bridge_menu::weighted, &bank));
  CHECK(err.code == errc::malformed && bank.rows.empty());
  err = {};
  structure.blocks[0].block.sites[0] = 9;
  CHECK(!search.generate(input, structure, bank, rows, prices, point, 1, {}, menu, stats, work, err));
  CHECK(err.code == errc::malformed && !menu.primitives.size());
}

void contrasts() {
  // Nine ternary characters expose eighteen reference-polarized contrasts.
  // Site winners hide several valid triples, including doubled normals.
  constexpr size_t n = 9, tips = 31;
  topology_bound_deviation data[n][tips]{};
  topology_bound_column cols[n]{};
  double prices[n]{};
  uint32_t random{};
  for (size_t i = 0; i < n; ++i) {
    auto& c = cols[i];
    c = {data[i], 0, 1};
    for (unsigned j = 0; j < tips; ++j) {
      random = random * 1664525 + 1013904223;
      const auto y = (random >> 12) % 3;
      if (y) data[i][c.size++] = {j, uint8_t(1u << y)};
    }
  }
  memory_budget memory{1 << 25};
  topology_bound_meter work{full};
  topology_bound_input input{cols, n, tips};
  error err{};
  wide_recipe menu{memory}, other{memory};
  hybrid_bank bank{memory};
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  bridge_report a{}, b{};
  CHECK(discover_bridge(input, prices, n, 1000, 0, memory, work, menu, a, err, true));
  CHECK(discover_bridge(input, prices, n, 1000, 0, memory, work, other, b, err, true, &bank));
  CHECK(b.contrasts == 18 && b.triples > a.triples && b.weighted > a.weighted && b.four && !b.near);
  CHECK(build_hybrid_rows(input, structure, weights, other.primitives.data(), other.primitives.size(),
                          other.labels.data(), other.labels.size(), memory, work, bank, err));
  for (const auto& r : bank.rows) CHECK(r.rhs && r.divisor == 1);

  // The same scan can now nominate alternatives outside the previous
  // witness panel. None is dominated by a row already in the fitted bank.
  CHECK(discover_bridge(input, prices, n, 1000, 0, memory, work, menu, a, err, true, &bank));
  CHECK(a.triples);
  hybrid_bank replay{memory};
  CHECK(build_hybrid_rows(input, structure, weights, menu.primitives.data(), menu.primitives.size(),
                          menu.labels.data(), menu.labels.size(), memory, work, replay, err));
  for (const auto& row : replay.rows)
    for (const auto& old : bank.rows) {
      if (old.count != row.count || old.rhs < row.rhs) continue;
      bool same = true;
      for (size_t j = 0; j < old.count; ++j) {
        const auto x = replay.coefficients[row.first + j], y = bank.coefficients[old.first + j];
        same &= x.column == y.column && x.value == y.value;
      }
      CHECK(!same);
    }

  // The live dual is deliberately too expensive to admit any shape.
  // The inherited site coordinates stay cheap. Trailing occurrence
  // prices from the original partition must not enter the forecast.
  buffer<double> local{memory, true}, point{memory, true};
  CHECK(local.resize(n, err));
  for (auto& x : local) x = 9.;
  counter_points hints{memory};
  hints.count = 2;
  hints.sites = n;
  hints.stride = n + 4;
  hints.full = true;
  CHECK(hints.coordinates.resize(hints.stride * hints.count, err));
  for (size_t i = 0; i < hints.count; ++i)
    for (size_t j = n; j < hints.stride; ++j) hints.coordinates[i * hints.stride + j] = UINT32_MAX;
  portfolio_search search{memory};
  portfolio_report stats{};
  wide_recipe rows{memory};
  bank = hybrid_bank{memory};
  {
    portfolio_search contacts{memory};
    portfolio_report counts{};
    CHECK(!contacts.generate(input, structure, bank, rows, local, point, 0, {16, 0, 0},
                             menu, counts, work, err, true, nullptr, true));
    CHECK(err.code == errc::malformed);
    err = {};
    CHECK(contacts.generate(input, structure, bank, rows, local, point, 0, {16, 0, 0},
                            menu, counts, work, err, true, &hints, true));
    CHECK(counts.contact_edges && counts.contact_anchors && counts.contact_rare && counts.contact_alternate);
    CHECK(counts.contact_wedges >= counts.contact_facets && counts.contact_facets >= counts.contact_finalists);
    CHECK(counts.contact_finalists >= counts.contact_emitted && counts.contact_emitted && !counts.contact_consensus);
    CHECK(counts.contact_work && counts.contact_work < counts.hint_work && !counts.hint_pairs &&
          counts.contact_emitted == counts.hint_triples && counts.hint_triples == menu.primitives.size());
    CHECK(build_hybrid_rows(input, structure, weights, menu.primitives.data(), menu.primitives.size(),
                            menu.labels.data(), menu.labels.size(), memory, work, replay, err));
    for (const auto& row : replay.rows) CHECK(row.count == 3 && row.rhs >= 2 && row.rhs <= 4);
  }
  CHECK(search.generate(input, structure, bank, rows, local, point, 0, {16, 0, 0},
                        menu, stats, work, err, true, &hints));
  CHECK(stats.hint_vectors == 2 && stats.hint_scans == 1 && stats.hint_triples &&
        stats.hint_weighted && stats.hint_pairs && stats.hint_work &&
        stats.hint_offered == stats.hint_pairs + stats.hint_triples &&
        stats.hint_novel && stats.hint_novel <= stats.hint_offered && stats.hint_offered == menu.primitives.size());
  CHECK(extend_portfolio(rows, menu, memory, work, err) && search.admitted(rows, 0, stats, work, err));
  CHECK(build_hybrid_rows(input, structure, weights, rows.primitives.data(), rows.primitives.size(),
                          rows.labels.data(), rows.labels.size(), memory, work, bank, err));
  CHECK(rows.selection.push({0, {1, 2}}, err));
  hybrid_packing proof{memory};
  CHECK(check_hybrid_packing(bank, {rows.selection.data(), 1}, memory, work, proof, err));
  CHECK(search.observe(rows, stats, work, err) && search.observe(rows, stats, work, err));
  CHECK(stats.hint_paid == 1 && stats.shape_paid == 1);
  hints = counter_points{memory};
  const auto initial = stats.hint_offered;
  CHECK(search.generate(input, structure, bank, rows, local, point, 1, {16, 0, 0},
                        menu, stats, work, err, true, &hints));
  CHECK(stats.hint_vectors == 2 && stats.hint_scans == 2 && stats.hint_offered > initial);
  CHECK(build_hybrid_rows(input, structure, weights, menu.primitives.data(), menu.primitives.size(),
                          menu.labels.data(), menu.labels.size(), memory, work, replay, err));

  // A fresh run without inherited hints has only these high prices.
  portfolio_search fresh{memory};
  portfolio_report no_points{};
  CHECK(fresh.generate(input, structure, bank, rows, local, point, 0, {16, 0, 0},
                       menu, no_points, work, err, true, &hints));
  CHECK(!no_points.hint_vectors && !no_points.hint_offered && no_points.hint_scans == 1);
  // Dual pricing runs from a saved integer vector or constructs its own.
  // Use the short contrasts and four-site guards together, then replay
  // every admitted recipe independently of its estimated debit.
  for (bool inherited : {true, false}) {
    portfolio_search dual{memory};
    dual.dual_shapes = true;
    portfolio_report counts{};
    counter_points seed{memory};
    hybrid_bank empty{memory};
    empty.sites = empty.columns = n;
    if (inherited) {
      seed.sites = seed.stride = n;
      seed.count = 1;
      CHECK(seed.coordinates.resize(n, err));
    }
    for (auto& x : local) x = inherited ? 9. : .25;
    wide_recipe fresh_rows{memory};
    topology_bound_meter lease{full};
    CHECK(dual.generate(input, structure, empty, fresh_rows, local, point, 0, {16, 0, 0},
                        menu, counts, lease, err, true, &seed));
    CHECK(counts.dual_scans == 3 && counts.dual_guards && counts.dual_candidates >= counts.shape_offered);
    CHECK(counts.hint_vectors == 1 && counts.four && counts.triples && counts.weighted);
    CHECK(extend_portfolio(fresh_rows, menu, memory, lease, err));
    CHECK(dual.admitted(fresh_rows, 0, counts, lease, err) && counts.shape_added <= counts.shape_offered);
    CHECK(build_hybrid_rows(input, structure, weights, fresh_rows.primitives.data(), fresh_rows.primitives.size(),
                            fresh_rows.labels.data(), fresh_rows.labels.size(), memory, lease, replay, err));
    CHECK(replay.rows.size() == counts.shape_added);
  }
  hints.count = 1;
  CHECK(!fresh.generate(input, structure, bank, rows, local, point, 1, {16, 0, 0},
                        menu, no_points, work, err, true, &hints));
  CHECK(err.code == errc::invalid_graph);
}

void contact_residual() {
  // Occupied 000, 011, 101, 110. All pairs conflict. Fractional pair
  // packing explains 1.5 of the all-zero deficit 2. At (1.25, 0, 0)
  // the single unpaid pair already explains all of the deficit .75.
  topology_bound_deviation a[]{{0, 2}, {1, 2}}, b[]{{0, 2}, {2, 2}}, c[]{{1, 2}, {2, 2}};
  const topology_bound_column cols[]{{a, 2, 1}, {b, 2, 1}, {c, 2, 1}};
  const topology_bound_input input{cols, 3, 4};
  memory_budget memory{1 << 24};
  topology_bound_meter work{full};
  error err{};
  hybrid_bank bank{memory};
  wide_recipe menu{memory};
  bridge_report report{};
  buffer<double> live{memory, true};
  const double cheap[]{0, 0, 0}, covered[]{1.25, 0, 0};
  CHECK(!discover_bridge(input, cheap, 3, 16, 0, memory, work, menu, report, err, true, &bank, true, &live));
  CHECK(err.code == errc::malformed);
  err = {};
  CHECK(live.resize(3, err));
  for (auto& x : live) x = .5;
  CHECK(discover_bridge(input, cheap, 3, 16, 0, memory, work, menu, report, err, true, &bank, true, &live));
  CHECK(report.edges == 6 && report.rare == 6 && !report.alternate && report.anchors == 3 && report.wedges == 6 &&
        report.facets == 6 && report.consensus == 6 && report.finalists == 6 && report.triples == 1);
  CHECK(discover_bridge(input, covered, 3, 16, 0, memory, work, menu, report, err, true, &bank, true, &live));
  CHECK(!report.consensus && report.triples == 1);
  for (size_t i = 0; i < 3; ++i) live[i] = covered[i];
  CHECK(discover_bridge(input, covered, 3, 16, 0, memory, work, menu, report, err, true, &bank, true, &live));
  CHECK(report.facets == 6 && !report.finalists && menu.primitives.empty());
}

void mixed_sweep() {
  // Disjoint unit pairs give many exact charge-preserving transfers.
  // Repair one occurrence first, then its signed bridge. No sampled
  // transfer is allowed to lower either margin below zero.
  constexpr size_t n = 108, tips = 31;
  topology_bound_deviation data[n][tips]{};
  topology_bound_column cols[n]{};
  uint32_t random{};
  for (size_t i = 0; i < n; ++i) {
    auto& c = cols[i];
    c = {data[i], 0, 1};
    for (unsigned j = 0; j < tips; ++j) {
      random = random * 1664525 + 1013904223;
      if (random >> 31) data[i][c.size++] = {j, 2};
    }
  }
  topology_bound_input input{cols, n, tips};
  memory_budget memory{1 << 26};
  error err{};
  topology_structure_bank structure{memory};
  hybrid_bank bank{memory};
  bank.sites = n;
  bank.columns = n + 1;
  bank.base = 9;
  for (size_t i = 0; i < n; i += 2) {
    CHECK(bank.rows.push({bank.coefficients.size(), 2 + size_t(!i), 1, 1}, err));
    CHECK(bank.coefficients.push({i, 1}, err) && bank.coefficients.push({i + 1, 1}, err));
    if (!i) CHECK(bank.coefficients.push({n, -1}, err));
  }
  CHECK(bank.rows.push({bank.coefficients.size(), 1, 1, 1}, err) && bank.coefficients.push({n, 1}, err));
  counter_points hints{memory};
  hints.count = 1;
  hints.sites = hints.stride = n;
  CHECK(hints.coordinates.resize(n, err));
  buffer<double> local{memory, true}, point{memory, true};
  CHECK(local.resize(n + 1, err));
  for (size_t i = 0; i < n; ++i) local[i] = .5;
  wide_recipe rows{memory}, menu{memory};
  portfolio_report direct{}, mixed{}, complements{};
  const auto sweep = [&](bool blend, bool bundle, portfolio_report& stats) {
    portfolio_search search{memory};
    topology_bound_meter work{420'000'000};
    CHECK(search.generate(input, structure, bank, rows, local, point, 0, {16, 0, 0},
                          menu, stats, work, err, true, &hints, false, blend, bundle));
    CHECK(stats.hint_pairs && stats.hint_triples && stats.hint_offered <= 192);
    CHECK(stats.hint_work < work.used && stats.mixed_work <= stats.hint_work);
  };
  sweep(false, false, direct);
  sweep(true, false, mixed);
  sweep(true, true, complements);
  CHECK(direct.hint_pairs == mixed.hint_pairs && mixed.hint_pairs == complements.hint_pairs);
  CHECK(complements.mixed_pair_slots == direct.hint_pairs && complements.mixed_triple_slots <= 688);
  CHECK(complements.hint_triples == mixed.hint_triples && !mixed.mixed_vectors && !mixed.mixed_changed);
  CHECK(complements.mixed_repairs == 2 && complements.mixed_moves && complements.mixed_vectors > 1);
  CHECK(complements.mixed_cover_d && complements.mixed_cover_n == (n / 2 + 10) * complements.mixed_cover_d);
  CHECK(complements.mixed_pool > mixed.mixed_pool && complements.mixed_selected && complements.mixed_changed);
  topology_bound_meter work{full};
  topology_weighted_bank weights{memory};
  hybrid_bank replay{memory};
  CHECK(build_hybrid_rows(input, structure, weights, menu.primitives.data(), menu.primitives.size(),
                          menu.labels.data(), menu.labels.size(), memory, work, replay, err));
  // A separate lease preserves the entire existing contact menu. Each
  // complementary half is checked independently in original site order.
  {
    portfolio_search extra{memory};
    extra.portable = true;
    portfolio_report counts{};
    topology_bound_meter lease{420'000'000};
    wide_recipe larger{memory}, merged{memory};
    CHECK(extra.generate(input, structure, bank, rows, local, point, 0, {16, 0, 0},
                         larger, counts, lease, err, true, &hints, false, true, true));
    CHECK(counts.portable_work && counts.portable_work < lease.used && !counts.portable_limited);
    CHECK(counts.portable_tested <= 256 && counts.portable_tested >= counts.portable_offered);
    CHECK(counts.portable_offered && counts.portable_offered <= 64 && counts.portable_width >= 4);
    CHECK(counts.portable_violations <= counts.portable_offered);
    CHECK(larger.primitives.size() == menu.primitives.size() + counts.portable_offered);
    for (size_t i = 0; i < menu.labels.size(); ++i)
      CHECK(menu.labels[i].block == larger.labels[i].block && menu.labels[i].tip == larger.labels[i].tip);
    for (size_t i = menu.primitives.size(); i < larger.primitives.size(); ++i) {
      const auto& p = larger.primitives[i];
      CHECK(p.kind == hybrid_kind::connector && p.count >= 4 && p.count <= 32 && p.index);
      for (size_t j = 1; j < p.count; ++j)
        CHECK(larger.labels[p.first + j - 1].block < larger.labels[p.first + j].block);
    }
    CHECK(extend_portfolio(merged, larger, memory, work, err));
    const auto previous = merged.primitives.size();
    CHECK(extend_portfolio(merged, larger, memory, work, err) && merged.primitives.size() == previous);
    CHECK(extra.admitted(merged, 0, counts, work, err));
    hybrid_bank bank2{memory};
    CHECK(build_hybrid_rows(input, structure, weights, merged.primitives.data(), merged.primitives.size(),
                            merged.labels.data(), merged.labels.size(), memory, work, bank2, err));
    CHECK(merged.selection.push({previous - 1, {1, 1}}, err));
    hybrid_packing proof{memory};
    CHECK(check_hybrid_packing(bank2, {merged.selection.data(), 1}, memory, work, proof, err));
    CHECK(extra.observe(merged, counts, work, err) && counts.portable_paid == 1);
    CHECK(!extra.generate(input, structure, bank, rows, local, point, 0, {16, 0, 0},
                          larger, counts, lease, err, true, &hints, false, true, false));
    CHECK(err.code == errc::malformed);
    err = {};
  }
  // Use a lease large enough for a mixed-width projection menu but too
  // small for rebuilding the contact graph. Charge the partial scan and
  // retain all original panels, including their physical tip identities.
  {
    constexpr uint64_t cap = 1'000'000;
    topology_bound_meter small{cap};
    portfolio_search limited{memory};
    portfolio_report counts{};
    CHECK(limited.generate(input, structure, bank, rows, local, point, 0, {16, 0, 0},
                           menu, counts, small, err, true, &hints, false, true));
    CHECK(counts.hint_pairs && counts.hint_triples && counts.contact_work && !counts.contact_edges);
    CHECK(counts.mixed_pair_slots == counts.hint_pairs && counts.hint_limited && counts.hint_scans == 1);
    CHECK(counts.contact_work <= counts.mixed_work && counts.mixed_work <= counts.hint_work);
    topology_bound_meter same{cap};
    portfolio_search plain{memory};
    portfolio_report initial{};
    wide_recipe control{memory};
    CHECK(plain.generate(input, structure, bank, rows, local, point, 0, {16, 0, 0},
                         control, initial, same, err, true, &hints));
    CHECK(initial.hint_pairs == counts.hint_pairs && initial.hint_triples == counts.hint_triples);
    CHECK(small.used == same.used + counts.mixed_work && small.used <= cap);
    CHECK(control.primitives.size() == menu.primitives.size() && control.labels.size() == menu.labels.size());
    for (size_t j = 0; j < menu.labels.size(); ++j)
      CHECK(menu.labels[j].block == control.labels[j].block && menu.labels[j].tip == control.labels[j].tip);
  }
  // With no safe full cover the direct contact prefix is still usable.
  local[n] = -1.;
  portfolio_report fallback{};
  sweep(true, true, fallback);
  CHECK(!fallback.mixed_selected && !fallback.mixed_vectors && fallback.hint_offered == mixed.hint_offered);
  portfolio_search bad{memory};
  CHECK(!bad.generate(input, structure, bank, rows, local, point, 0, {}, menu, fallback, work, err,
                      true, &hints, false, false, true));
  CHECK(err.code == errc::malformed);
}

void delayed() {
  topology_bound_deviation a[]{{0, 2}, {2, 2}, {4, 2}, {6, 2}}, b[]{{1, 2}, {2, 2}},
      c[]{{3, 2}, {4, 2}}, d[]{{5, 2}, {6, 2}};
  const topology_bound_column cols[]{{a, 4, 1}, {b, 2, 1}, {c, 2, 1}, {d, 2, 1}};
  const topology_bound_input input{cols, 4, 7};
  memory_budget memory{1 << 24};
  topology_bound_meter work{full};
  wide_recipe rows{memory};
  hybrid_bank bank{memory};
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  bridge_report report{};
  portfolio_search search{memory};
  portfolio_report stats{};
  error err{};
  for (double p : {3., 3.25, 3.75}) {
    const double prices[]{p, 0, 0, 0};
    CHECK(discover_bridge(input, prices, 4, 8, 1, memory, work, rows, report, err, true, &bank));
    CHECK(report.four == (p <= 3.5) && report.near == report.four);
    if (!report.four) continue;
    CHECK(build_hybrid_rows(input, structure, weights, rows.primitives.data(), rows.primitives.size(),
                            rows.labels.data(), rows.labels.size(), memory, work, bank, err));
    CHECK(bank.rows[0].rhs == 3);
    bank = hybrid_bank{memory};
  }
  const double prices[]{3.25, 0, 0, 0};
  CHECK(discover_bridge(input, prices, 4, 8, 1, memory, work, rows, report, err, true, &bank));
  CHECK(search.admitted(rows, 0, stats, work, err));
  CHECK(search.observe(rows, stats, work, err));
  CHECK(stats.shape_added == 1 && !stats.shape_paid);
  // A later paid cut uses a zero-mass ingredient. Verify its exact packing
  // and count this support once, even if it stays paid on the next refit.
  CHECK(rows.inputs.push({0, 1}, err) && rows.cuts.push({0, 1, 2}, err));
  CHECK(rows.selection.push({1, {1, 1}}, err));
  CHECK(build_hybrid_rows(input, structure, weights, rows.primitives.data(), rows.primitives.size(),
                          rows.labels.data(), rows.labels.size(), memory, work, bank, err));
  CHECK(append_hybrid_cut(bank, rows.inputs.data(), 1, 2, memory, work, err));
  hybrid_packing proof{memory};
  CHECK(check_hybrid_packing(bank, {rows.selection.data(), 1}, memory, work, proof, err));
  CHECK(search.observe(rows, stats, work, err) && search.observe(rows, stats, work, err));
  CHECK(stats.shape_paid == 1 && stats.late_paid == 1 && stats.refits == 3);

  // A repeated recipe is ignored. A malformed second candidate must
  // roll back a preceding append and leave cut ordinals untouched.
  wide_recipe menu{memory};
  for (auto v : rows.labels) CHECK(menu.labels.push(v, err));
  CHECK(menu.primitives.push(rows.primitives[0], err));
  CHECK(extend_portfolio(rows, menu, memory, work, err));
  CHECK(rows.primitives.size() == 1 && rows.selection[0].row == 1);
  menu.labels[7].tip = 2;
  CHECK(menu.primitives.push({hybrid_kind::shape, 7, SIZE_MAX, 11}, err));
  CHECK(!extend_portfolio(rows, menu, memory, work, err));
  CHECK(err.code == errc::invalid_graph && rows.primitives.size() == 1 && rows.labels.size() == 11);
  CHECK(rows.selection[0].row == 1);
  err = {};
  CHECK(menu.primitives.resize(1, err) && extend_portfolio(rows, menu, memory, work, err));
  CHECK(rows.primitives.size() == 2 && rows.selection[0].row == 2 && rows.inputs[0].row == 0);
  CHECK(extend_portfolio(rows, menu, memory, work, err));
  CHECK(rows.primitives.size() == 2 && rows.selection[0].row == 2);
}

void interrupted_lease() {
  topology_bound_meter parent{100, 11}, lease{80, 57};
  parent.deadline_ns = 1;
  CHECK(!settle_lease(parent, lease));
  CHECK(parent.stop == topology_bound_stop::deadline && parent.used == 68);
  parent.stop = {};
  parent.deadline_ns = 0;
  CHECK(parent.take(32) && !parent.take());
  CHECK(parent.stop == topology_bound_stop::work_limit && parent.used == parent.limit);
}

void neutral_release() {
  // Every split here contains the same rank 0 and a distinct private
  // rank. A shared-shape row on two such splits has unit debit. On three
  // splits it costs two, since at most one split can be convex.
  constexpr size_t n = 13;
  topology_bound_deviation data[n][2]{};
  topology_bound_column cols[n]{};
  for (size_t j = 0; j < n; ++j) {
    data[j][0] = {0, 2};
    data[j][1] = {j + 1, 2};
    cols[j] = {data[j], 2, 1};
  }
  const topology_bound_input input{cols, n, 15};
  memory_budget memory{1 << 24};
  topology_bound_meter work{full};
  wide_recipe rows{memory};
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  buffer<double> prices{memory, true};
  error err{};
  CHECK(prices.resize(n, err));
  const auto add = [&](size_t a, size_t b, size_t c = 13) {
    const auto first = rows.labels.size();
    for (auto k : {size_t{0}, a + 1, b + 1, c + 1}) CHECK(rows.labels.push({0, k}, err));
    for (auto k : {a, b, c}) if (k < n) CHECK(rows.labels.push({k + 1, 1}, err));
    CHECK(rows.primitives.push({hybrid_kind::shape, 4, first, rows.labels.size() - first}, err));
  };
  add(0, 2);
  add(1, 4);
  add(5, 6);
  add(7, 8);
  add(9, 10);
  add(2, 3);      // neutral, releases 0
  add(6, 7);
  add(8, 9, 10);  // together replace three paid rows and release 5
  add(4, 5);      // relay the release at 5 to 1
  add(11, 12);    // untouched cut moves one slot on append
  for (size_t j = 0; j < 5; ++j) CHECK(rows.selection.push({j, {1, 1}}, err));
  CHECK(rows.inputs.push({9, 1}, err) && rows.cuts.push({0, 1, 2}, err));
  CHECK(rows.selection.push({10, {1, 1}}, err));
  const auto rebuild = [&](hybrid_bank& bank, hybrid_packing& p) {
    CHECK(build_hybrid_rows(input, structure, weights, rows.primitives.data(), rows.primitives.size(),
                            rows.labels.data(), rows.labels.size(), memory, work, bank, err));
    CHECK(append_hybrid_cut(bank, rows.inputs.data(), 1, 2, memory, work, err));
    CHECK(check_hybrid_packing(bank, {rows.selection.data(), rows.selection.size()}, memory, work, p, err));
  };
  hybrid_bank bank{memory}, replay{memory};
  hybrid_packing opening{memory}, closing{memory};
  rebuild(bank, opening);
  CHECK(opening.lower == n + 6 && bank.rows[7].rhs == 2);
  portfolio_search search{memory};
  portfolio_report stats{};
  CHECK(search.release_due(opening) && !search.release_due(opening) && search.release_due(opening));
  topology_bound_meter tiny{64};
  CHECK(search.release(input, bank, rows, prices, stats, tiny, err));
  CHECK(stats.release_limited == 1 && !stats.release_added && rows.primitives.size() == 10);
  CHECK(rows.selection[5].row == 10 && !rows.selection[0].row);
  CHECK(prices.resize(n - 1, err));
  CHECK(!search.release(input, bank, rows, prices, stats, work, err) && err.code == errc::invalid_graph);
  err = {};
  CHECK(prices.resize(n, err));
  CHECK(search.release(input, bank, rows, prices, stats, work, err));
  CHECK(stats.release_neutral >= 3 && stats.release_added == 1 && stats.release_zero == 1);
  CHECK(rows.primitives.size() == 11 && rows.selection.size() == 6);
  CHECK(rows.labels[rows.primitives[10].first + 4].block == 1 &&
        rows.labels[rows.primitives[10].first + 5].block == 2);
  CHECK(rows.selection[0].row == 11 && rows.inputs[0].row == 9);
  rebuild(replay, closing);
  CHECK(closing.lower == opening.lower + 1 && !search.release_due(closing));
  CHECK(search.observe(rows, stats, work, err) && stats.shape_paid == 1);
}

void dense_anchor() {
  // One split conflicts with all 193 copies of the other split. Only
  // that center reaches the stratified wedge cap. All pairs are exact
  // unit witnesses, and duplicating a split cannot add a triple facet.
  constexpr size_t n = 194;
  topology_bound_deviation a[]{{0, 2}, {2, 2}}, b[]{{1, 2}, {2, 2}};
  topology_bound_column cols[n]{};
  double prices[n]{};
  for (size_t j = 0; j < n; ++j) cols[j] = {j ? b : a, 2, 1};
  const topology_bound_input input{cols, n, 4};
  memory_budget memory{1 << 24};
  topology_bound_meter work{full};
  error err{};
  hybrid_bank bank{memory};
  wide_recipe menu{memory};
  bridge_report report{};
  CHECK(!discover_bridge(input, prices, n, 64, 1, memory, work, menu, report, err, true, nullptr, true));
  CHECK(err.code == errc::malformed);
  err = {};
  CHECK(discover_bridge(input, prices, n, 64, 1, memory, work, menu, report, err, true, &bank, true));
  CHECK(report.truncated && report.pairs == 64 && !report.triples && !report.four && report.contrasts == n);
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  CHECK(build_hybrid_rows(input, structure, weights, menu.primitives.data(), menu.primitives.size(),
                          menu.labels.data(), menu.labels.size(), memory, work, bank, err));
  for (auto r : bank.rows) CHECK(r.rhs == 1 && r.count == 2);
  buffer<double> live{memory, true};
  CHECK(live.resize(n, err));
  CHECK(discover_bridge(input, prices, n, 64, 1, memory, work, menu, report, err, true, &bank, true, &live));
  CHECK(report.truncated && report.anchors == 1 && report.rare == 4 && report.edges == 386 &&
        report.wedges == 10 * 192 && !report.facets && menu.primitives.empty());
}

void lineage() {
  // Linear forms on four bits. Overlapping paid parents first join into a
  // three-block support and later take wider extensions. A temporarily
  // unpaid group stays on the frontier under a changed price vector.
  constexpr size_t width = 12;
  memory_budget memory{1 << 25};
  topology_bound_deviation deviations[width][8]{};
  topology_bound_column cols[width]{};
  topology_bound_input input{cols, width, 15};
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  topology_bound_meter work{full};
  error err{};
  structure.available = true;
  wide_recipe rows{memory};
  for (size_t j = 0; j < width; ++j) {
    cols[j] = {deviations[j], 0, 1};
    for (unsigned x = 1; x < 16; ++x)
      if (__builtin_parity(x & unsigned(j + 1))) deviations[j][cols[j].size++] = {x - 1, 2};
    topology_structure_block block{};
    block.block.count = 1;
    block.block.sites[0] = j + 1;
    block.lower = 1;
    block.distinct = 2;
    ++structure.intrinsic;
    CHECK(structure.blocks.push(block, err));
    CHECK(rows.primitives.push({hybrid_kind::bridge, j}, err));
    CHECK(rows.selection.push({j, {1, 1}}, err));
    for (size_t k = 0; k < j; ++k)
      CHECK(structure.ranks.push({k, j, 1}, err));
  }
  for (size_t i : {size_t{0}, size_t{3}}) {
    const auto first = rows.labels.size();
    for (size_t j : {i, size_t{1}}) {
      unsigned rank{};
      for (unsigned v = 1; v < 16; ++v)
        if (__builtin_parity(v & unsigned(j + 1)) != int((j + 1) & 1)) {
          rank = v - 1;
          break;
        }
      CHECK(rows.labels.push({j, 0}, err) && rows.labels.push({j, rank}, err));
    }
    CHECK(rows.primitives.push({hybrid_kind::incidence, 1, first, 4}, err));
  }
  CHECK(rows.inputs.push({width, 1}, err) && rows.inputs.push({width + 1, 1}, err));
  CHECK(rows.cuts.push({0, 2, 2}, err) && rows.selection.push({width + 2, {1, 1}}, err));
  hybrid_bank bank{memory};
  CHECK(build_hybrid_rows(input, structure, weights, rows.primitives.data(), rows.primitives.size(),
                          rows.labels.data(), rows.labels.size(), memory, work, bank, err));
  CHECK(append_hybrid_cut(bank, rows.inputs.data(), 2, 2, memory, work, err));
  hybrid_packing proof{memory};
  CHECK(check_hybrid_packing(bank, {rows.selection.data(), rows.selection.size()}, memory, work, proof, err));
  portfolio_search search{memory};
  portfolio_report stats{};
  buffer<double> prices{memory, true}, point{memory, true};
  CHECK(prices.resize(bank.columns, err));
  for (size_t pass = 0; pass < 3; ++pass) {
    wide_recipe menu{memory};
    if (pass == 1) {
      CHECK(rows.selection.resize(width, err));
      prices[prices.size() - 1] = .2;
    }
    CHECK(search.generate(input, structure, bank, rows, prices, point, pass, {16, 128, 128},
                          menu, stats, work, err));
    CHECK(stats.parents == 2 && stats.ingredients == 2 && stats.extensions && stats.glues && stats.doubles);
    CHECK(stats.contrasts && stats.incidence_offered && stats.shape_offered && !stats.challenger_scans);
    CHECK((pass == 2) == bool(stats.wide_groups));
    hybrid_bank replay{memory};
    CHECK(build_hybrid_rows(input, structure, weights, menu.primitives.data(), menu.primitives.size(),
                            menu.labels.data(), menu.labels.size(), memory, work, replay, err));
  }
  CHECK(stats.rounds == 3 && stats.fractional_scans == 5 && stats.circuits && stats.productive_groups);
  CHECK(stats.incidence_work && stats.shape_work && stats.incidence_work + stats.shape_work < work.used);
  for (size_t paid : {6u, 7u, 10u}) {
    wide_recipe seed{memory};
    for (size_t j = 0; j < paid; ++j) {
      unsigned rank{};
      while (__builtin_parity((rank + 1) & unsigned(j + 1)) == int((j + 1) & 1)) ++rank;
      CHECK(seed.labels.push({j, 0}, err) && seed.labels.push({j, rank}, err));
    }
    CHECK(seed.primitives.push({hybrid_kind::incidence, 1, 0, seed.labels.size()}, err));
    hybrid_bank replay{memory};
    CHECK(build_hybrid_rows(input, structure, weights, seed.primitives.data(), 1, seed.labels.data(),
                            seed.labels.size(), memory, work, replay, err));
    // In a bootstrapped refit a width-seven paid support skips the narrow
    // stages. A width-ten support also unlocks the broadest stage.
    for (bool bootstrap : {false, true}) {
      widen_frontier frontier{memory};
      frontier.bootstrap = bootstrap;
      widen_batch batch{memory};
      CHECK(discover_widen(input, structure, prices.data(), prices.size(), seed.primitives.data(), 1,
                           seed.labels.data(), seed.labels.size(), {16, 48, 256, true, 5, true},
                           memory, work, batch, err, &frontier));
      const auto offset = !bootstrap || paid <= 6 ? 0u : paid >= 10 ? 4u : 2u;
      CHECK(frontier.initial_stage == offset && frontier.parents.size() == 1);
      if (!offset) CHECK(batch.widest <= 4 && !batch.wide_groups);
      else CHECK(batch.wide_groups && batch.widest >= 8 && batch.widest <= (offset == 4 ? 16u : 10u));
      CHECK(build_hybrid_rows(input, structure, weights, batch.rows.data(), batch.rows.size(),
                              batch.labels.data(), batch.labels.size(), memory, work, replay, err));
    }
  }
  topology_bound_meter exhausted{0};
  wide_recipe menu{memory};
  CHECK(!search.generate(input, structure, bank, rows, prices, point, 0, {16, 128, 128},
                         menu, stats, exhausted, err));
  CHECK(exhausted.stop == topology_bound_stop::work_limit && menu.primitives.empty());
}
} // namespace

int main() {
  repeated_and_weighted();
  contrasts();
  contact_residual();
  mixed_sweep();
  delayed();
  interrupted_lease();
  neutral_release();
  dense_anchor();
  lineage();
}
