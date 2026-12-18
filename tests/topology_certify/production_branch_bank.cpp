#include "../../src/topology_certify_branch_bank.hpp"
#include "../../src/topology_certify_branch_basis.hpp"
#include "../../src/topology_certify_verify_internal.hpp"
#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "production branch bank %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

// Two independent triangles, with one distracting duplicate before them.
// Each triangle has LP cost 1.5 and integer cost 2. Use real shape rows
// and decode the emitted v6 tree independently of the selected matrix.
void triangles() {
  const topology_bound_deviation a[]{{0, 2}, {1, 2}}, b[]{{0, 2}, {2, 2}}, c[]{{1, 2}, {2, 2}};
  const topology_bound_column cols[]{{a, 2, 1}, {b, 2, 1}, {c, 2, 1}, {a, 2, 1}, {b, 2, 1}, {c, 2, 1}};
  const topology_bound_input input{cols, 6, 4};
  memory_budget memory{1 << 26};
  topology_bound_meter work{100'000'000};
  error err{};
  structural_check structure{memory};
  weighted_check weights{memory};
  structure.complete = weights.complete = true;
  wide_recipe rows{memory};
  auto add = [&](size_t i, size_t j) {
    CHECK(rows.primitives.push({hybrid_kind::shape, 4, rows.labels.size(), 6}, err));
    for (size_t t = 0; t < 4; ++t) CHECK(rows.labels.push({0, t}, err));
    CHECK(rows.labels.push({i, 1}, err) && rows.labels.push({j, 1}, err));
  };
  add(1, 3);
  for (size_t i = 1; i <= 4; i += 3) {
    add(i, i + 1);
    add(i, i + 2);
    add(i + 1, i + 2);
  }
  hybrid_bank bank{memory};
  CHECK(build_hybrid_rows(input, structure.bank, weights.proof.bank, rows.primitives.data(),
                          rows.primitives.size(), rows.labels.data(), rows.labels.size(), memory, work,
                          bank, err));
  CHECK(bank.base == 6 && bank.rows.size() == 7);
  for (size_t i = 1; i <= 6; ++i) CHECK(rows.selection.push({i, {1, 2}}, err));
  frame start{memory};
  claim old{};
  old.version = 3;
  old.have_lower = true;
  old.lower = 9;
  old.base = 6;
  start.counts[size_t(row_kind::structure)][0] = 1;
  CHECK(start.header.parse("work=1 distinct_floor=6", 0, work, err));
  hybrid_repack fit{memory};
  hybrid_carry carry{memory};
  CHECK(repack_hybrid(bank, memory, work, fit, err, {}, 4096, nullptr, false, nullptr, &carry,
                      bank.rows.size(), true));
  CHECK(carry.owner == &bank && !carry.active.empty());
  const auto* original = carry.inverse[0].data();
  branch_report report{memory};
  branch_bank_report stats{};
  auto run = [&](uint64_t target = 9, size_t extra = 0) {
    const auto before = work.used;
    CHECK(compact_branch_hybrid(start, old, rows, bank, 0, fit, target, extra, memory, work, report,
                                stats, err));
    CHECK(work.stop == topology_bound_stop::none && err.code == errc::none);
    CHECK(report.work == work.used - before && stats.work == report.work && report.work <= report.work_limit);
    CHECK(!report.seed && !report.prior && !report.prior_size && report.compact);
    CHECK(carry.owner == &bank && carry.inverse[0].data() == original);
  };
  auto replay = [&] {
    CHECK(report.proved && report.lower == 10 && !report.survived);
    frame checked{memory};
    const string_view bytes{reinterpret_cast<const char*>(report.candidate.data()), report.candidate.size()};
    CHECK(checked.read(bytes, "S", memory, work, err));
    bool complete{};
    uint64_t lower{};
    CHECK(checked.header.find("proof_version") == "6" &&
          check_hybrid(checked, input, structure, weights, memory, work, lower, complete, err, nullptr));
    CHECK(complete && lower == 10);
  };
  report.seed = &carry;
  run();
  CHECK(report.seeded);
  replay();
  run();
  CHECK(stats.rows == 6);
  replay();
  report.save_checkpoint = true;
  report.nodes_limit = 2;
  run();
  CHECK(report.limited && report.checkpoint_advanced == 2 && !report.proved &&
        compact_branch_checkpoint(report.checkpoint));
  const auto* prior = report.checkpoint.data();
  report.prior = prior;
  report.prior_size = report.checkpoint.size();
  report.work_limit = 1;
  run();
  CHECK(report.limited && !report.nodes && !report.proved && report.checkpoint.data() == prior);
  report.prior = prior;
  report.prior_size = report.checkpoint.size();
  report.work_limit = 100'000'000;
  run();
  CHECK(report.reused_splits && report.reused_leaves && !report.ignored_history);
  replay();
  report.nodes_limit = 2;
  run();
  CHECK(report.checkpoint_advanced == 2);
  report.prior = report.checkpoint.data();
  report.prior_size = report.checkpoint.size();
  report.nodes_limit = 127;
  run(9, bank.rows.size());
  CHECK(stats.rows == 7 && report.ignored_history && !report.reused_leaves);
  replay();

  // An integer point for a single triangle is not a full-bank survivor.
  // Force re-admission, then independently check the final exclusion.
  while (rows.selection.size() > 3) rows.selection.pop();
  // Numerical repair is available independently of prefix storage,
  // row revalidation and the leaf cache.
  report.save_checkpoint = false;
  report.reuse_growth = true;
  branch_fixed_audit fixed{};
  stats.fixed = &fixed;
  run();
  CHECK(fixed.started && fixed.initial_rows == 3 && fixed.excluded == stats.repairs);
  CHECK(fixed.excluded && fixed.excluded == fixed.sampled && fixed.excluded == fixed.separated);
  CHECK(fixed.separation_work && fixed.pin_work && fixed.separation_work + fixed.pin_work < stats.work);
  for (size_t i = 0; i < fixed.sampled; ++i)
    for (size_t j = 0; j < i; ++j)
      CHECK(__builtin_memcmp(fixed.sample[i].bytes, fixed.sample[j].bytes, sizeof(fixed.sample[i].bytes)));
  stats.fixed = nullptr;
  CHECK(report.profile_basis && !report.basis && !report.revalidate && report.checkpoint.empty());
  CHECK(stats.repairs && report.growth_restores && report.growth_work && !report.growth_fallbacks);
  replay();
  report.reuse_growth = report.profile_basis = false;
  // Every admission rule sees the same first integer conflict. The
  // unused triangle has three violated rows and only three columns, so
  // the diverse batch stops after two rows cover every coordinate.
  for (auto mode : split_comparison::modes) {
    branch_fixed_audit audit{};
    stats.fixed = &audit;
    report.admission = mode;
    report.revalidate = true;
    run();
    replay();
    const auto& trace = audit.repairs;
    CHECK(report.admission == mode && trace.recorded && trace.recorded == stats.repairs);
    CHECK(trace.events[0].violations == 3 && trace.events[0].first_hit == 2);
    CHECK(trace.events[0].admitted ==
          (mode == admission_policy::all ? 3 : mode == admission_policy::diverse ? 2 : 1));
    CHECK((trace.selection_work > 0) ==
          (mode == admission_policy::light || mode == admission_policy::diverse));
    CHECK(trace.selection_work + audit.separation_work <= report.work);
    CHECK(trace.admitted == stats.rows - audit.initial_rows);
    uint64_t active = audit.initial_rows;
    for (size_t j = 0; j < trace.recorded; ++j) {
      const auto& e = trace.events[j];
      CHECK(e.active == active && e.admitted && e.admitted <= e.violations);
      active += e.admitted;
    }
    // At a larger budget a point is publishable only after checking
    // even the omitted hits left behind by a previous selective repair.
    stats.fixed = nullptr;
    run(10);
    CHECK(report.survived && !report.proved && stats.repairs);
    for (const auto& r : bank.rows) {
      __int128_t sum{};
      for (size_t j = 0; j < r.count; ++j) {
        const auto a = bank.coefficients[r.first + j];
        sum += __int128_t(a.value) * report.survivor[a.column];
      }
      CHECK(sum >= r.rhs);
    }
  }
  report.admission = admission_policy::all;
  report.revalidate = false;
  report.save_checkpoint = true;
  run();
  CHECK(stats.repairs && stats.violated && !report.survived);
  replay();
  // Stop before the last leaf of a repaired matrix. A single extra
  // node cannot recreate even the first repair, let alone the prefix.
  CHECK(report.nodes > 3);
  report.nodes_limit = report.nodes - 1;
  run();
  CHECK(report.limited && stats.repairs && !report.proved && report.checkpoint_leaves);
  CHECK(report.checkpoint.size() > 89 + 17 && report.checkpoint.size() == report.checkpoint_bytes);
  CHECK(compact_branch_checkpoint(report.checkpoint) && (report.checkpoint[88] & 4));
  const auto repaired = stats.rows;
  const auto size = report.checkpoint.size();
  CHECK(report.checkpoint[size - 16] == 7 && report.checkpoint[size - 8] == 7);
  buffer<uint8_t> saved{memory, true};
  CHECK(saved.resize(size, err));
  __builtin_memcpy(saved.data(), report.checkpoint.data(), size);
  report.prior = report.checkpoint.data();
  report.prior_size = size;
  report.nodes_limit = 1;
  run(9, 1);
  CHECK(stats.recalled && !stats.repairs && stats.rows == repaired && report.nodes == 1);
  CHECK(report.reused_leaves && !report.ignored_history);
  replay();

  // Reject malformed extents and nonzero padding. Recompute the proof
  // from the mandatory slate without accepting an unverified leaf.
  report.nodes_limit = 127;
  for (size_t j = 0; j < 3; ++j) {
    const auto at = size - (j == 0 ? 17 : j == 1 ? 16 : 8);
    saved[at] ^= 128;
    report.prior = saved.data();
    report.prior_size = size;
    run();
    CHECK(report.ignored_history && !report.reused_leaves && !stats.recalled && stats.repairs);
    replay();
    saved[at] ^= 128;
  }
  // Legacy compact prefixes without the trailer are still valid.
  saved[88] &= ~4u;
  report.prior = saved.data();
  report.prior_size = size - 17;
  run();
  CHECK(!stats.recalled && stats.repairs && report.reused_leaves && !report.ignored_history);
  replay();
  run();
  report.work_limit = report.work - 1;
  run();
  CHECK(report.limited && !report.proved && report.checkpoint_leaves && compact_branch_checkpoint(report.checkpoint));
  report.prior = report.checkpoint.data();
  report.prior_size = report.checkpoint.size();
  report.work_limit = 100'000'000;
  run();
  CHECK((stats.repairs || stats.recalled) && report.reused_leaves && !report.ignored_history);
  replay();
  run(9, bank.rows.size());
  CHECK(stats.rows == bank.rows.size() && !stats.repairs);
  replay();
  branch_fixed_audit open{};
  stats.fixed = &open;
  run(10);
  CHECK(open.separated == open.excluded + 1 && open.excluded == stats.repairs);
  CHECK(!__builtin_memcmp(open.initial.bytes, fixed.initial.bytes, sizeof(fixed.initial.bytes)));
  stats.fixed = nullptr;
  CHECK(stats.repairs && report.survived && !report.proved);
  for (const auto& r : bank.rows) {
    uint64_t sum{};
    for (size_t i = 0; i < r.count; ++i) {
      const auto a = bank.coefficients[r.first + i];
      sum += report.survivor[a.column] * a.value;
    }
    CHECK(sum >= r.rhs);
  }

  // The cut pays for the first triangle while its three ingredients are
  // unpaid. The leading duplicate disappears and all four ordinals move.
  for (size_t i = 1; i <= 3; ++i) CHECK(rows.inputs.push({i, 1}, err));
  CHECK(rows.cuts.push({0, 3, 2}, err));
  CHECK(append_hybrid_cut(bank, rows.inputs.data(), 3, 2, memory, work, err));
  rows.selection.clear();
  for (size_t i = 4; i <= 6; ++i) CHECK(rows.selection.push({i, {1, 2}}, err));
  // The cut and all its unpaid parents are violated together. Light
  // admits the three needed shape rows one at a time. Diverse later
  // selects the cut and must include its remaining unpaid parent.
  constexpr admission_policy ranked[]{admission_policy::light, admission_policy::diverse};
  for (auto mode : ranked) {
    branch_fixed_audit audit{};
    stats.fixed = &audit;
    report.admission = mode;
    report.save_checkpoint = false;
    run();
    replay();
    CHECK(audit.repairs.recorded && audit.repairs.events[0].violations == 5);
    CHECK(audit.repairs.events[0].admitted == (mode == admission_policy::light ? 1 : 2));
    CHECK(audit.repairs.selection_work > 0);
    CHECK(stats.dependencies == (mode == admission_policy::light ? 0 : 1));
    CHECK(stats.rows == 3 + audit.repairs.admitted + stats.dependencies);
  }
  stats.fixed = nullptr;
  report.admission = admission_policy::all;
  report.save_checkpoint = true;
  CHECK(rows.selection.push({7, {1, 1}}, err));
  report.seed = &carry; // A stale basis must not be used.
  run();
  CHECK(stats.dependencies == 3 && stats.rows == 7 && !report.seeded);
  replay();

  // Interrupt after proving the cut leaf and before emission. Insert
  // another primitive before the cut and recover the same leaf against
  // the grown full bank with no new LP, even across a mask byte boundary.
  report.revalidate = true;
  report.checkpoint_limit = 256;
  run();
  report.work_limit = report.work - 1;
  run();
  CHECK(report.limited && report.checkpoint_leaves && compact_branch_checkpoint(report.checkpoint));
  CHECK(report.checkpoint[88] & 4);
  add(4, 6);
  CHECK(build_hybrid_rows(input, structure.bank, weights.proof.bank, rows.primitives.data(),
                          rows.primitives.size(), rows.labels.data(), rows.labels.size(), memory, work,
                          bank, err));
  CHECK(append_hybrid_cut(bank, rows.inputs.data(), 3, 2, memory, work, err));
  rows.selection[3].row = 8;
  report.work_limit = 100'000'000;
  report.prior = report.checkpoint.data();
  report.prior_size = report.checkpoint.size();
  report.cache_leaves = true;
  run(9, bank.rows.size());
  CHECK(!report.nodes && report.revalidated_leaves && !report.ignored_history);
  CHECK(report.leaf_checks == report.reused_leaves && report.leaf_check_work);
  CHECK(stats.distinct_leaves == report.reused_leaves && !stats.duplicate_leaves && !stats.repair_leaves);
  CHECK(!report.cached_leaves && !report.skipped_work && !report.leaf_cache);
  replay();
}


// Columns 1..5 have the split types A,B,C,C,A. The first four paid
// pairs admit a two-site cover, reached only after excluding one box.
// Three omitted pairs force another unit of integral cost. Their rows
// precede the old rows so the leaf cannot reuse its original ordinals.
void repaired_prefix() {
  const topology_bound_deviation a[]{{0, 2}, {1, 2}}, b[]{{0, 2}, {2, 2}}, c[]{{1, 2}, {2, 2}};
  const topology_bound_column cols[]{{a, 2, 1}, {b, 2, 1}, {c, 2, 1}, {c, 2, 1}, {a, 2, 1}};
  const topology_bound_input input{cols, 5, 4};
  memory_budget memory{1 << 26};
  topology_bound_meter work{100'000'000};
  error err{};
  structural_check structure{memory};
  weighted_check weights{memory};
  structure.complete = weights.complete = true;
  wide_recipe rows{memory};
  const unsigned pairs[][2]{{2,3}, {2,5}, {3,5}, {1,2}, {1,3}, {1,4}, {2,4}};
  for (const auto& pair : pairs) {
    CHECK(rows.primitives.push({hybrid_kind::shape, 4, rows.labels.size(), 6}, err));
    for (size_t t = 0; t < 4; ++t) CHECK(rows.labels.push({0, t}, err));
    for (auto j : pair) CHECK(rows.labels.push({j, 1}, err));
  }
  for (size_t i = 3; i < 7; ++i) CHECK(rows.selection.push({i, {1, 3}}, err));
  hybrid_bank bank{memory};
  CHECK(build_hybrid_rows(input, structure.bank, weights.proof.bank, rows.primitives.data(),
                          rows.primitives.size(), rows.labels.data(), rows.labels.size(), memory, work,
                          bank, err));
  frame start{memory};
  claim old{};
  old.version = 3;
  old.have_lower = true;
  old.lower = 7;
  old.base = 5;
  start.counts[size_t(row_kind::structure)][0] = 1;
  CHECK(start.header.parse("work=1 distinct_floor=5", 0, work, err));
  hybrid_repack fit{memory};
  branch_bank_report stats{};
  branch_report report{memory};
  report.revalidate = true;
  auto run = [&] {
    const auto before = work.used;
    CHECK(compact_branch_hybrid(start, old, rows, bank, 0, fit, 7, 0, memory, work, report, stats, err));
    CHECK(report.work == work.used - before && report.work <= report.work_limit);
    CHECK(report.revalidate && !report.revalidation_rows && !report.revalidation_count);
    CHECK(!report.leaf_cache && report.cached_leaves <= stats.duplicate_leaves);
    CHECK(stats.distinct_leaves + stats.duplicate_leaves == report.leaves + report.reused_leaves);
    CHECK(stats.duplicate_leaves <= stats.repair_leaves);
    CHECK(stats.duplicate_work <= report.replayed_leaf_work && report.replayed_leaf_work <= report.work);
    CHECK(!report.survived);
    if (!report.proved) return;
    frame checked{memory};
    const string_view bytes{reinterpret_cast<const char*>(report.candidate.data()), report.candidate.size()};
    CHECK(checked.read(bytes, "S", memory, work, err));
    bool complete{};
    uint64_t lower{};
    CHECK(check_hybrid(checked, input, structure, weights, memory, work, lower, complete, err, nullptr));
    CHECK(complete && lower == 8);
  };
  // No work can move out of the parent trial lease after another row
  // is restored. Replaying a checked leaf still requires a fresh check
  // of its mapped terms, and each emitted tree must replay as a whole.
  report.strong = true;
  for (uint64_t cap = 0; cap <= 6000; cap += 53) {
    branch_fixed_audit audit{};
    stats.fixed = &audit;
    report.trial_limit = cap;
    run();
    CHECK(report.proved && report.proof_leaves && stats.repairs);
    CHECK(report.trial_limit == cap && report.experiments.trial_work <= cap);
    CHECK(audit.repairs.recorded == stats.repairs && audit.excluded == stats.repairs);
    uint64_t active{}, hits{}, trial{};
    for (size_t i = 0; i < audit.repairs.recorded; ++i) {
      const auto& event = audit.repairs.events[i];
      CHECK(event.active && event.first_hit && event.active + event.first_hit <= bank.rows.size());
      CHECK(event.violations && event.trial_work >= trial && event.trial_work <= cap);
      active += event.active;
      hits += event.first_hit;
      trial = event.trial_work;
    }
    CHECK(active == audit.repairs.active_sum && hits == audit.repairs.first_sum);
    CHECK(audit.repairs.mapping_work && audit.repairs.mapping_work <= report.work);
  }
  for (auto mode : split_comparison::modes) {
    report.admission = mode;
    report.trial_limit = 512;
    stats.fixed = nullptr;
    run();
    CHECK(report.proved && report.revalidated_leaves && stats.repairs);
    CHECK(report.experiments.trial_work <= report.trial_limit);
    const auto complete = report.work, limit = report.work_limit;
    for (uint64_t cap = 1; cap < complete; cap += 1 + complete / 80) {
      report.work_limit = cap;
      run();
      CHECK(report.limited || report.proved);
      CHECK(report.experiments.trial_work <= report.trial_limit);
    }
    report.work_limit = limit;
  }
  report.admission = admission_policy::all;
  stats.fixed = nullptr;
  report.strong = false;
  report.trial_limit = UINT64_MAX;
  run();
  CHECK(report.proved && stats.repairs && report.revalidated_leaves && report.checkpoint.empty());
  CHECK(stats.distinct_leaves && stats.duplicate_leaves && stats.duplicate_leaves == stats.repair_leaves);
  CHECK(stats.duplicate_work && !report.cached_leaves && !report.skipped_work);
  const auto baseline = stats;
  const auto checks = report.leaf_checks, checked_work = report.leaf_check_work;
  auto proof = static_cast<buffer<uint8_t>&&>(report.candidate);
  // Enabling reuse also enables the private codec, even without a
  // request to save a checkpoint. Only the repeated check can disappear.
  report.cache_leaves = true;
  report.revalidate = false;
  run();
  CHECK(report.cache_leaves && report.proved && report.checkpoint.empty());
  CHECK(stats.distinct_leaves == baseline.distinct_leaves &&
        stats.duplicate_leaves == baseline.duplicate_leaves);
  CHECK(report.cached_leaves == stats.duplicate_leaves &&
        report.leaf_checks + report.cached_leaves == checks);
  CHECK(report.cached_work && report.skipped_work && report.candidate.size() == proof.size());
  CHECK(report.leaf_check_work + report.skipped_work == checked_work);
  CHECK(report.work + report.skipped_work == baseline.work + report.cached_work);
  CHECK(!__builtin_memcmp(report.candidate.data(), proof.data(), proof.size()));
  // Interrupt at different stages, including while encoding and
  // reloading the prefix. Recheck any complete proof independently.
  const auto metered = report.work, original_limit = report.work_limit;
  for (uint64_t budget = 1; budget < metered; budget += 1 + metered / 32) {
    report.work_limit = budget;
    run();
    CHECK(report.proved || report.limited);
  }
  report.work_limit = original_limit;
  report.nodes_limit = 3;
  report.save_checkpoint = true;
  // The repair spends the last node. Leave space only for the split
  // and the two masks. The retained prefix must still report saturation.
  const auto cap = report.checkpoint_limit;
  report.checkpoint_limit = 89 + 2 + 18;
  run();
  CHECK(report.limited && stats.repairs && !report.proved);
  CHECK(report.checkpoint_nodes == 1 && !report.checkpoint_leaves && report.checkpoint_advanced == 1);
  CHECK(report.checkpoint_saturated && report.checkpoint_truncated &&
        saturated_branch_checkpoint(report.checkpoint));
  CHECK(report.checkpoint_bytes == report.checkpoint.size() &&
        report.checkpoint_bytes == report.checkpoint_limit);
  report.checkpoint_limit = cap;
  run();
  CHECK(report.limited && stats.repairs && !report.proved && report.checkpoint.size() > 107);
  CHECK(!stats.repair_leaves && !stats.duplicate_leaves && !report.cached_leaves);
  CHECK(report.checkpoint_nodes == 2 && report.checkpoint_leaves == 1 && report.checkpoint_advanced == 2);
  CHECK(!report.checkpoint_saturated && !report.checkpoint_truncated &&
        report.checkpoint_bytes == report.checkpoint.size());
  CHECK((report.checkpoint[88] & 14) == 14);
  const auto size = report.checkpoint.size();
  CHECK(report.checkpoint[size - 18] == 120 && report.checkpoint[size - 17] != 120);
  report.prior = report.checkpoint.data();
  report.prior_size = size;
  report.nodes_limit = 127;
  run();
  CHECK(report.proved && report.revalidated_leaves && stats.recalled);
  // Even the same report object cannot carry trusted state across calls.
  CHECK(report.reused_leaves > report.cached_leaves && report.leaf_checks && report.leaf_check_work);
  // Share the prefix's checked ordinary row map when new primitives
  // interleave with the previous LP. Recheck the resulting receipt.
  report.reuse_growth = report.reuse_basis = true;
  run();
  CHECK(report.proved && report.profile_basis && !report.basis && stats.repairs);
  CHECK(report.growth_restores && report.growth_work && !report.growth_fallbacks);
  CHECK(report.cached_leaves && report.growth_work <= report.work);
  uint64_t solves{}, pivots{}, restores{};
  for (const auto& bin : report.profile) {
    CHECK(bin.restored + bin.cold == bin.solves);
    solves += bin.solves;
    pivots += bin.pivots;
    restores += bin.restored;
  }
  CHECK(solves == report.nodes && pivots == report.pivots && restores == report.restored);

  // Keep the paid LP small while making its row map large enough that
  // translating it consumes more than the trailer allowance. The last
  // repair cannot afford another copy of a saturated payload.
  const auto duplicate = rows.primitives[3];
  for (size_t i = 0; i < 128; ++i) CHECK(rows.primitives.push(duplicate, err));
  CHECK(build_hybrid_rows(input, structure.bank, weights.proof.bank, rows.primitives.data(),
                          rows.primitives.size(), rows.labels.data(), rows.labels.size(), memory, work,
                          bank, err));
  report.reuse_growth = report.reuse_basis = report.cache_leaves = false;
  report.prefix_compact = true;
  report.nodes_limit = 3;
  run();
  CHECK(report.limited && report.checkpoint_leaves == 1 && report.checkpoint.size() > 89);
  CHECK((report.checkpoint[88] & 14) == 14);
  // Fit just one split and its left payment, with room for both masks.
  report.checkpoint_limit = report.checkpoint.size();
  report.nodes_limit = 127;
  run();
  CHECK(report.proved && stats.repairs);
  report.work_limit = report.work - 1;
  run();
  CHECK(report.limited && stats.repairs && report.checkpoint_saturated);
  CHECK(report.checkpoint_nodes == 2 && report.checkpoint_leaves == 1);
  CHECK(report.checkpoint.size() > 89 && report.checkpoint.size() <= report.checkpoint_limit);
  CHECK(!__builtin_memcmp(report.checkpoint.data(), "L3BOX003", 8));
  CHECK((report.checkpoint[88] & 7) == 7);
  report.prior = report.checkpoint.data();
  report.prior_size = report.checkpoint.size();
  report.work_limit = original_limit;
  report.checkpoint_limit = cap;
  run();
  CHECK(report.proved && stats.recalled && !report.ignored_history);
  CHECK(stats.initial_splits == 1 && stats.initial_leaves == 1 && report.repeated_leaves);
}

// Exercise the index translation independently of numerical validation.
// Physical rows grow from two to four. The order of the two lower/upper
// pairs reverses. A slack follows the shifted end of the augmented LP.
void projected_indices() {
  memory_budget memory{1 << 20};
  topology_bound_meter work{100'000};
  error err{};
  hybrid_bank lp{memory};
  branch_basis prior{memory};
  auto& basis = prior.carry;
  basis.sites = lp.sites = 3;
  basis.stride = basis.columns = lp.columns = 5;
  basis.rows = 7;
  basis.primitives = 2;
  CHECK(lp.rows.resize(9, err));
  buffer<size_t> shadow{memory, true};
  CHECK(prior.shadow.resize(4, err) && shadow.resize(4, err));
  prior.shadow[0] = 3;
  prior.shadow[2] = shadow[2] = 5;
  shadow[0] = 7;
  size_t mapping[]{1, 3};
  const size_t old[]{1, 2, 3, 6, 10}, expected[]{3, 4, 7, 6, 12};
  for (size_t j = 0; j < 5; ++j) CHECK(basis.active.push({old[j], j}, err));
  basis.inverse[0] = buffer<double>{memory, true};
  auto project = [&] { return remap_branch_basis(prior, mapping, 2, lp, shadow, 4, work); };
  CHECK(!project()); // Missing inverse page.
  CHECK(basis.inverse[0].resize(25, err));
  mapping[1] = 1;
  CHECK(!project());
  mapping[1] = 3;
  shadow[0] = 5;
  CHECK(!project() && prior.shadow.size() == 4 && !basis.owner);
  shadow[0] = 0;
  CHECK(!project());
  shadow[0] = 7;
  basis.active[4].row = 12;
  CHECK(!project());
  basis.active[4].row = 10;
  CHECK(project() && basis.owner == &lp && basis.primitives == 4 && basis.rows == lp.rows.size());
  for (size_t j = 0; j < 5; ++j)
    CHECK(basis.active[j].row == expected[j] && basis.active[j].column == j);
  CHECK(!project() && work.used && err.code == errc::none);
}

// A prepaid operand and two virtual projections meet in a triple.
// The leading unpaid primitive is removed and both virtual references
// move. A second reconstruction checks the projected recipe itself.
void virtual_operands() {
  topology_bound_deviation dev[4][8]{};
  topology_bound_column cols[4]{};
  for (size_t s = 0; s < 4; ++s) {
    size_t count{};
    for (size_t i = 0; i < 16; ++i)
      if ((i >> s) & 1) dev[s][count++] = {i, 2};
    cols[s] = {dev[s], count, 1};
  }
  const topology_bound_input input{cols, 4, 17};
  memory_budget memory{1 << 24};
  topology_bound_meter work{10'000'000};
  error err{};
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  CHECK(initialize_topology_weighted(input, weights, memory, work, err));
  const uint64_t sites[]{1, 4};
  CHECK(price_topology_weighted_projection(input, sites, 2, weights, memory, work, err));
  wide_recipe rows{memory};
  CHECK(rows.primitives.push({hybrid_kind::weight, 0}, err));
  for (size_t j = 2; j <= 3; ++j) {
    CHECK(rows.primitives.push({hybrid_kind::diversity, 1, rows.labels.size(), 2}, err));
    CHECK(rows.labels.push({j, 1}, err) && rows.labels.push({4, 1}, err));
  }
  CHECK(rows.primitives.push({hybrid_kind::triple, 8, 4, 2}, err));
  CHECK(rows.labels.push({0, 2}, err) && rows.labels.push({0, 3}, err));
  CHECK(rows.selection.push({3, {1, 3}}, err));
  auto rebuild = [&](const wide_recipe& r, hybrid_bank& bank) {
    CHECK(build_hybrid_rows(input, structure, weights, r.primitives.data(), r.primitives.size(),
                            r.labels.data(), r.labels.size(), memory, work, bank, err,
                            nullptr, nullptr, r.primitives.data(), r.primitives.size()));
  };
  hybrid_bank bank{memory};
  rebuild(rows, bank);
  hybrid_repack fit{memory};
  branch_bank out{memory};
  CHECK(compact_branch_bank(bank, rows, 1, fit, nullptr, 0, nullptr, memory, work, out, err));
  CHECK(out.dependencies == 2 && out.bank.rows.size() == 3 && out.rows.selection[0].row == 2);
  CHECK(out.rows.labels[4].block == 0 && out.rows.labels[4].tip == 1 && out.rows.labels[5].tip == 2);
  hybrid_bank replayed{memory};
  rebuild(out.rows, replayed);
  CHECK(replayed.rows[2].rhs == 11 && replayed.rows[2].rhs == out.bank.rows[2].rhs);
  CHECK(replayed.coefficients.size() == out.bank.coefficients.size());
  for (size_t i = 0; i < replayed.coefficients.size(); ++i) {
    CHECK(replayed.coefficients[i].column == out.bank.coefficients[i].column);
    CHECK(replayed.coefficients[i].value == out.bank.coefficients[i].value);
  }
  rows.labels[5].tip = 4;
  CHECK(!compact_branch_bank(bank, rows, 1, fit, nullptr, 0, nullptr, memory, work, out, err));
  CHECK(err.code == errc::malformed && !out.carry.owner);
}
} // namespace

int main() {
  triangles();
  virtual_operands();
  repaired_prefix();
  projected_indices();
  return 0;
}
