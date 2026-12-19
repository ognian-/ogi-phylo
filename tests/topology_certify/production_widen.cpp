#include "../../src/topology_certify_wide.hpp"
#include "../../src/topology_certify_round.hpp"
#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "production widen %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t full = 100000000;
constexpr size_t n = 7;

// Two disjoint odd cycles, after a long prefix of slack rows. The larger
// dependency spans two words. A paid edge in its middle is pivoted first.
uint64_t parity_cycles(bool wide, uint64_t limit = full) {
  memory_budget memory{1 << 24};
  error err{};
  hybrid_bank bank{memory};
  wide_recipe rows{memory};
  hybrid_repack fit{memory};
  constexpr size_t prefix = 2048, first = 65, second = 3;
  bank.columns = bank.sites = first + second;
  for (size_t j = 0; j < bank.columns; ++j) CHECK(fit.dual.push(.5, err));
  for (size_t i = 0; i < prefix; ++i) {
    CHECK(bank.rows.push({i, 1, 0}, err));
    CHECK(bank.coefficients.push({0, 2}, err));
  }
  for (size_t j = 0; j < bank.columns; ++j) {
    const auto next = j + 1 == first ? 0 : j + 1 == bank.columns ? first : j + 1;
    CHECK(bank.rows.push({bank.coefficients.size(), 2, 1}, err));
    CHECK(bank.coefficients.push({j, 1}, err) && bank.coefficients.push({next, 1}, err));
  }
  CHECK(rows.primitives.resize(bank.rows.size(), err));
  CHECK(rows.selection.push({prefix + 31, {1, 2}}, err));
  topology_bound_meter prep{full};
  CHECK(check_hybrid_packing(bank, {rows.selection.data(), 1}, memory, prep, fit.packing, err));
  fit.available = true;
  buffer<uint8_t> saved{memory, true};
  branch_report branch{memory};
  automatic_widening run{saved, branch};
  run.options.wide_edits = wide;
  wide_job job{memory};
  job.automatic = &run;
  job.parity_passes = 1;
  job.parity_limit = 2;
  topology_bound_meter work{limit};
  const bool ok = separate_parity(bank, rows, fit, job, memory, work, err);
  if (limit != full) {
    CHECK(!ok && work.stop == topology_bound_stop::work_limit && err.code == errc::none);
    CHECK(rows.inputs.empty() && rows.cuts.empty() && bank.rows.size() == prefix + bank.columns);
    CHECK(bank.coefficients.size() == prefix + 2 * bank.columns);
    return work.used;
  }
  CHECK(ok && rows.cuts.size() == 2 && rows.inputs.size() == bank.columns);
  CHECK(rows.cuts[0].count == first && rows.cuts[1].first == first && rows.cuts[1].count == second);
  for (size_t j = 0; j < bank.columns; ++j) {
    CHECK(rows.inputs[j].row == prefix + j && rows.inputs[j].multiplier == 1);
    const auto cell = bank.coefficients[prefix + 2 * bank.columns + j];
    CHECK(cell.column == j && cell.value == 1);
  }
  CHECK(bank.rows[prefix + bank.columns].rhs == 33 && bank.rows[prefix + bank.columns + 1].rhs == 2);
  return work.used;
}

void nomination() {
  memory_budget memory{1 << 20};
  topology_bound_meter work{full};
  error err{};
  hybrid_bank old{memory}, candidates{memory};
  old.sites = candidates.sites = 1;
  old.columns = candidates.columns = 3;
  // The checked repair raises coordinate 1 to 1 before pricing the
  // proposals. The last row is then stronger than the 64 tied rows.
  CHECK(old.coefficients.push({1,1}, err) && old.rows.push({0,1,1}, err));
  for (size_t i = 0; i < 65; ++i) {
    CHECK(candidates.coefficients.push({i == 64 ? 2U : 1U,1}, err));
    CHECK(candidates.rows.push({i,1,2}, err));
  }
  buffer<double> dual{memory,true};
  buffer<uint8_t> keep{memory,true};
  CHECK(dual.resize(3, err));
  CHECK(direct_incidence(old, dual, candidates, keep, memory, work, err));
  CHECK(keep.size() == 65 && keep[64] && !keep[63]);
  for (size_t i = 0; i < 63; ++i) CHECK(keep[i]);
  topology_bound_meter short_run{work.used - 1};
  CHECK(!direct_incidence(old, dual, candidates, keep, memory, short_run, err));
  CHECK(short_run.stop == topology_bound_stop::work_limit && err.code == errc::none);
  CHECK(direct_incidence(old, dual, candidates, keep, memory, work, err, true));
  for (auto k : keep) CHECK(k); // More than 64 violations.
  dual[1] = 2;
  CHECK(direct_incidence(old, dual, candidates, keep, memory, work, err, true));
  for (size_t i = 0; i < 65; ++i) CHECK(keep[i] == (i == 64)); // Ties stay out.
  candidates.coefficients[0].column = 0;
  CHECK(!direct_incidence(old, dual, candidates, keep, memory, work, err));
  CHECK(err.code == errc::invalid_graph);
}

struct cube {
  memory_budget memory{1 << 24};
  topology_bound_deviation deviations[n][64]{};
  topology_bound_column cols[n]{};
  topology_bound_input input{cols, n, 127};
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  hybrid_bank bank{memory};
  wide_recipe recipe{memory};
  error err{};
  topology_bound_meter work{full};

  cube() {
    structure.available = true;
    for (size_t j = 0; j < n; ++j) {
      cols[j] = {deviations[j], 0, 1};
      for (unsigned x = 1; x < 128; ++x)
        if ((x >> j) & 1) deviations[j][cols[j].size++] = {x - 1, 2};
      topology_structure_block block{};
      block.block.count = 1;
      block.block.sites[0] = j + 1;
      block.lower = 1;
      block.distinct = 2;
      ++structure.intrinsic;
      CHECK(structure.blocks.push(block, err));
      CHECK(recipe.primitives.push({hybrid_kind::bridge, j}, err));
      for (size_t k = 0; k < j; ++k)
        CHECK(structure.ranks.push({k, j, 1}, err));
    }
    CHECK(build_hybrid_rows(input, structure, weights, recipe.primitives.data(), n, nullptr, 0,
                            memory, work, bank, err));
  }

  void check_batch() {
    widen_batch batch{memory};
    const auto generate = [&](widen_limits limits) {
      CHECK(discover_widen(input, structure, nullptr, 0, nullptr, 0, nullptr, 0, limits, memory, work, batch, err));
      CHECK(batch.rows.size() <= limits.emissions && batch.groups <= limits.groups);
    };
    generate({7, 12, 12});
    CHECK(batch.widest == 2 && batch.pairs == 12 && batch.truncated);
    generate({7, 12, 12, true, 0});
    CHECK(batch.pairs == 3 && batch.widest == 7 && batch.extensions && batch.truncated);
    const auto first = batch.labels[0].block;
    bool different{};
    for (uint64_t pass = 1; pass < 6; ++pass) {
      generate({7, 12, 12, true, pass});
      CHECK(batch.widest == 7 && batch.pairs && batch.extensions);
      different |= first != batch.labels[0].block;
      hybrid_bank replay{memory};
      CHECK(build_hybrid_rows(input, structure, weights, batch.rows.data(), batch.rows.size(),
                              batch.labels.data(), batch.labels.size(), memory, work, replay, err));
    }
    CHECK(different);
    generate({7, 100, 2, true, 1});
    CHECK(batch.pairs == 1 && batch.widest == 7 && batch.rows.size() == 2);
    generate({2, 1, 2, true, 1});
    CHECK(batch.pairs == 1 && batch.widest == 2 && batch.rows.size() == 1);
  }

  void compact() {
    // The four-block cube has nullity 11. Removing any one coordinate
    // leaves a three-block cube of nullity four. A private budget of one
    // examined support distinguishes the deletion from a later regrowth.
    hybrid_label labels[10]{};
    for (size_t j = 0; j < 5; ++j) {
      labels[2 * j] = {j, 0};
      labels[2 * j + 1] = {j, j ? (size_t{1} << j) - 1 : 1};
    }
    hybrid_primitive parent{hybrid_kind::incidence, 11, 0, 8};
    double prices[3 * n]{};
    for (auto& v : prices) v = .05;
    widen_batch batch{memory};
    const auto generate = [&](widen_limits limits, topology_bound_meter& lease,
                              widen_frontier* queue = nullptr) {
      return discover_widen(input, structure, prices, 3 * n, &parent, 1, labels, 10,
                            limits, memory, lease, batch, err, queue);
    };
    const auto replay = [&] {
      hybrid_bank rebuilt{memory};
      CHECK(build_hybrid_rows(input, structure, weights, batch.rows.data(), batch.rows.size(),
                              batch.labels.data(), batch.labels.size(), memory, work, rebuilt, err));
    };
    for (uint64_t drop = 0; drop < 4; ++drop) {
      const widen_limits limits{4, 1, 24, true, drop, true, true};
      topology_bound_meter lease{full};
      CHECK(generate(limits, lease));
      CHECK(batch.truncated && batch.compact_groups == 1 && batch.groups == 1);
      CHECK(batch.compact_added == batch.rows.size() && batch.rows.size() >= 2);
      CHECK(batch.rows[0].index == 4 && batch.rows[0].count == 6);
      bool trimmed{};
      for (const auto& r : batch.rows) trimmed |= r.count < 6;
      CHECK(trimmed);
      for (const auto& v : batch.labels) CHECK(v.block < 4 && v.block != drop);
      replay();
      topology_bound_meter partial{lease.used - 1};
      CHECK(!generate(limits, partial) && partial.stop == topology_bound_stop::work_limit);
      CHECK(batch.rows.empty() && batch.labels.empty());
      // The portfolio lease instead keeps just the complete offers.
      widen_frontier frontier{memory};
      topology_bound_meter limited{lease.used - 1};
      CHECK(generate(limits, limited, &frontier));
      CHECK(batch.truncated && !batch.rows.empty() && batch.rows.size() == batch.compact_added);
      const auto& last = batch.rows[batch.rows.size() - 1];
      CHECK(last.first + last.count == batch.labels.size());
      replay();
    }
    // A formerly dormant pair becomes useful if the next price vector
    // moves. Reserve room for its tight union even with no strict gain.
    parent = {hybrid_kind::incidence, 4, 0, 6};
    for (auto& v : prices) v = .25;
    CHECK(generate({4, 1, 24, true, 0, true, true}, work));
    CHECK(batch.compact_added == 1 && batch.rows[0].index == 1 && batch.rows[0].count == 4);
    replay();
    widen_frontier queue{memory};
    CHECK(generate({7, 180, 90, true, 2, true, true}, work, &queue));
    CHECK(batch.compact_groups > 2 && batch.compact_added > 1 && queue.parents.size() == 1);
    CHECK(batch.groups <= 180 && batch.rows.size() <= 90);
    replay();
    // Wider roots prioritize contractions even with ample room for
    // rank pairs. Projecting the five-block cube recovers nullity 11.
    parent = {hybrid_kind::incidence, 26, 0, 10};
    for (auto& v : prices) v = .05;
    CHECK(generate({7, 48, 24, true, 0, true, true}, work));
    CHECK(batch.compact_added && batch.rows[0].index == 11 && batch.rows[0].count == 8);
    replay();
  }

  uint64_t startup(uint64_t allowance = full) {
    CHECK(warm_structure(bank, recipe, memory, work, recipe.selection, err));
    CHECK(recipe.selection.size() == n);
    topology_bound_meter local{allowance};
    const auto ok = warm_occurrences(input, structure, weights, bank, recipe, {7, 12, 12, true, 0},
                                     2, memory, local, err);
    if (allowance != full) {
      CHECK(!ok && local.stop == topology_bound_stop::work_limit);
      CHECK(recipe.selection.size() == n && recipe.primitives.size() == n && recipe.labels.empty());
      CHECK(bank.rows.size() == n && bank.coefficients.size() == n * 3);
      return local.used;
    }
    CHECK(ok && recipe.selection.size() == n + 1 && recipe.primitives.size() == bank.rows.size());
    CHECK(warm_structure(bank, recipe, memory, work, recipe.selection, err));
    CHECK(recipe.selection.size() == n + 1);
    // The full binary cube has 128 distinct words including the reference.
    // Its Hamming graph has a spanning path of length 127. The incidence
    // rank is eight, so nullity 120 plus seven singleton floors is sharp.
    hybrid_bank replay{memory};
    CHECK(build_hybrid_rows(input, structure, weights, recipe.primitives.data(), recipe.primitives.size(),
                            recipe.labels.data(), recipe.labels.size(), memory, work, replay, err));
    hybrid_packing checked{memory};
    CHECK(check_hybrid_packing(replay, {recipe.selection.data(), recipe.selection.size()}, memory, work,
                               checked, err));
    CHECK(checked.lower == 127);
    return local.used;
  }
};
// Thirteen distinct nonzero linear forms on four bits. Every pair
// realizes a square. Joint projections have rank at most five, hence
// a 13-block group retains eleven independent circuits on 16 words.
void broad() {
  constexpr size_t width = 13;
  memory_budget memory{1 << 24};
  topology_bound_deviation deviations[width][8]{};
  topology_bound_column cols[width]{};
  topology_bound_input input{cols, width, 15};
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  topology_bound_meter work{full};
  error err{};
  structure.available = true;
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
    for (size_t k = 0; k < j; ++k)
      CHECK(structure.ranks.push({k, j, 1}, err));
  }
  constexpr widen_limits limits{width, 64, 64, true, 4, true};
  double prices[3 * width]{};
  widen_batch batch{memory};
  const auto discover = [&](topology_bound_meter& local) {
    return discover_widen(input, structure, prices, 3 * width, nullptr, 0, nullptr, 0,
                          limits, memory, local, batch, err);
  };
  CHECK(discover(work));
  CHECK(batch.groups <= limits.groups && batch.rows.size() <= limits.emissions);
  CHECK(batch.widest == width && batch.extensions && batch.pairs);
  bool found{};
  for (const auto& r : batch.rows) {
    unsigned used{};
    for (size_t k = 0; k < r.count; ++k) used |= 1U << batch.labels[r.first + k].block;
    if (__builtin_popcount(used) == width && r.index == 11) found = true;
  }
  CHECK(found);
  for (const auto policy : {depth_menu::all, depth_menu::first, depth_menu::direct}) {
    portfolio_search search{memory};
    portfolio_report report{};
    wide_recipe rows{memory};
    for (size_t i = 0; i < width; ++i) CHECK(rows.primitives.push({hybrid_kind::bridge, i}, err));
    hybrid_bank bank{memory};
    topology_bound_meter budget{1'000'000'000};
    CHECK(build_hybrid_rows(input, structure, weights, rows.primitives.data(), width, nullptr, 0,
                            memory, budget, bank, err));
    // A paid singleton cut must be moved past only the retained rows.
    CHECK(rows.inputs.push({0,1}, err) && rows.cuts.push({0,1,2}, err));
    CHECK(append_hybrid_cut(bank, rows.inputs.data(), 1, 2, memory, budget, err));
    CHECK(rows.selection.push({width, {1,1}}, err));
    buffer<double> dual{memory, true};
    CHECK(dual.resize(bank.columns, err));
    wide_recipe deferred{memory};
    CHECK(extend_depth(input, structure, weights, bank, rows, dual, 0, 4, policy, search,
                       report, budget, err, &deferred));
    CHECK(report.rounds == 4 && report.depth_batches == 1 && search.frontier.generation == 4);
    CHECK(report.depth_pool > 64 && report.incidence_added == (policy == depth_menu::all ? report.depth_pool : 64));
    CHECK(report.incidence_offered >= report.depth_pool && !report.shape_work);
    CHECK(rows.selection[0].row == rows.primitives.size());
    CHECK(extend_checked_primitives(input, structure, weights, rows, width, memory, budget,
                                    bank, err, nullptr, nullptr));
    hybrid_packing proof{memory};
    CHECK(check_hybrid_packing(bank, {rows.selection.data(), 1}, memory, budget, proof, err));
    const auto first = rows.primitives.size();
    CHECK(deferred.primitives.size() == report.depth_pool - report.incidence_added);
    if (policy == depth_menu::first)
      for (auto& v : dual) v = 100;
    if (!deferred.primitives.empty()) {
      topology_bound_meter tiny{1};
      CHECK(!rescan_depth(input, structure, weights, bank, rows, dual, deferred,
                          search, report, tiny, err));
      CHECK(tiny.stop == topology_bound_stop::work_limit && first == rows.primitives.size());
    }
    CHECK(rescan_depth(input, structure, weights, bank, rows, dual, deferred,
                       search, report, budget, err));
    CHECK(deferred.primitives.empty() && deferred.labels.empty());
    CHECK(report.incidence_added == rows.primitives.size() - width);
    CHECK(rows.selection[0].row == rows.primitives.size() && report.rounds == 4);
    if (policy == depth_menu::first) CHECK(first == rows.primitives.size());
    CHECK(extend_checked_primitives(input, structure, weights, rows, first, memory, budget,
                                    bank, err, nullptr, nullptr));
    CHECK(check_hybrid_packing(bank, {rows.selection.data(), 1}, memory, budget, proof, err));
  }
  hybrid_bank replay{memory};
  CHECK(build_hybrid_rows(input, structure, weights, batch.rows.data(), batch.rows.size(),
                          batch.labels.data(), batch.labels.size(), memory, work, replay, err));
  // Price out the pair circuits. Sharing still leaves broad unions cheap.
  for (size_t j = width; j < 3 * width; ++j) prices[j] = .3;
  CHECK(discover(work) && !batch.rows.empty());
  for (const auto& r : batch.rows) CHECK(double(r.index) > .3 * double(r.count));
  CHECK(build_hybrid_rows(input, structure, weights, batch.rows.data(), batch.rows.size(),
                          batch.labels.data(), batch.labels.size(), memory, work, replay, err));
  // One prohibitive occurrence eliminates the full union. On the
  // eight remaining words the cheap prefix has nullity four.
  for (auto& price : prices) price = 0;
  prices[width] = 15;
  CHECK(discover(work));
  found = false;
  for (const auto& r : batch.rows) {
    unsigned used{};
    for (size_t k = 0; k < r.count; ++k) used |= 1U << batch.labels[r.first + k].block;
    if (__builtin_popcount(used) == width && r.index == 4) found = true;
  }
  CHECK(found);
  CHECK(build_hybrid_rows(input, structure, weights, batch.rows.data(), batch.rows.size(),
                          batch.labels.data(), batch.labels.size(), memory, work, replay, err));
  topology_bound_meter short_run{work.used / 100};
  CHECK(!discover(short_run) && short_run.stop == topology_bound_stop::work_limit);
  CHECK(batch.rows.empty() && batch.labels.empty());
}
} // namespace

int main() {
  const auto compressed = parity_cycles(true);
  CHECK(compressed < parity_cycles(false));
  parity_cycles(true, compressed - 1);
  nomination();
  broad();
  cube first;
  first.check_batch();
  first.compact();
  const auto cost = first.startup();
  cube second;
  CHECK(second.startup(cost / 2) < cost);
  CHECK(second.startup() == cost);
}
