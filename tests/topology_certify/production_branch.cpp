#include "../../src/topology_certify_branch.hpp"
#include "../../src/topology_certify_counter.hpp"
#include "../../src/topology_certify_repack.hpp"
#include "../../src/topology_certify_verify_internal.hpp"
#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "production branch %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t full = 100000000;

void edge(hybrid_bank& bank, size_t i, size_t j, uint64_t divisor = 1) {
  error err{};
  CHECK(bank.rows.push({bank.coefficients.size(), 2, 1, divisor}, err));
  CHECK(bank.coefficients.push({i, 1}, err));
  CHECK(bank.coefficients.push({j, 1}, err));
}

void triangles(hybrid_bank& bank, size_t n) {
  bank.base = 5;
  bank.columns = bank.sites = n * 3;
  for (size_t i = 0; i < bank.columns; i += 3) {
    edge(bank, i, i + 1, 3);
    edge(bank, i, i + 2, 5);
    edge(bank, i + 1, i + 2, 7);
  }
}

// Reconstruct boxes in preorder using a separate recursive traversal.
void audit(const hybrid_bank& bank, const split_plan& plan, buffer<hybrid_range>& box, uint64_t budget,
           size_t& next, memory_budget& memory) {
  CHECK(next < plan.nodes.size());
  const auto node = plan.nodes[next++];
  if (!node.count) {
    CHECK(node.column < box.size());
    const auto saved = box[node.column];
    CHECK(saved.low <= node.cut && node.cut < saved.high);
    box[node.column].high = node.cut;
    audit(bank, plan, box, budget, next, memory);
    box[node.column] = {node.cut + 1, saved.high};
    audit(bank, plan, box, budget, next, memory);
    box[node.column] = saved;
    return;
  }
  CHECK(node.first <= plan.terms.size() && node.count <= plan.terms.size() - node.first);
  topology_bound_meter work{full};
  error err{};
  CHECK(exclude_hybrid_box(bank, plan.terms.data() + node.first, node.count, node.denominator, box, budget,
                           memory, work, err));
}

void exact(const hybrid_bank& bank, uint64_t budget, memory_budget& memory) {
  topology_bound_meter work{full};
  branch_report report{memory};
  error err{};
  split_plan plan{memory};
  CHECK(branch_boxes(bank, {}, bank.base + budget, memory, work, plan, report, err));
  CHECK(report.proved && !report.limited && !report.survived && report.survivor.empty());
  CHECK(report.nodes == plan.nodes.size() && report.leaves * 2 == report.nodes + 1);
  CHECK(report.lower == bank.base + budget + 1 && report.work == work.used);
  if (report.nodes > 1) CHECK(report.restored && report.depth);
  buffer<hybrid_range> box{memory, true};
  CHECK(box.resize(bank.columns, err));
  for (auto& r : box) r.high = budget;
  size_t next{};
  audit(bank, plan, box, budget, next, memory);
  CHECK(next == plan.nodes.size());
}

void mixed() {
  // Fractional value 1 for two independent half-integral occurrences.
  // The sites each pay for the corresponding nonnegative occurrence.
  memory_budget memory;
  hybrid_bank bank{memory};
  bank.sites = 2;
  bank.columns = 4;
  error err{};
  for (size_t i = 0; i < 2; ++i) {
    CHECK(bank.rows.push({bank.coefficients.size(), 1, 1, 7}, err));
    CHECK(bank.coefficients.push({i + 2, 2}, err));
    CHECK(bank.rows.push({bank.coefficients.size(), 2, 0, 3}, err));
    CHECK(bank.coefficients.push({i, 1}, err));
    CHECK(bank.coefficients.push({i + 2, -1}, err));
  }
  exact(bank, 1, memory);
  topology_bound_meter work{full};
  branch_report report{memory};
  split_plan plan{memory};
  hybrid_repack fit{memory};
  hybrid_carry carry{memory};
  CHECK(repack_hybrid(bank, memory, work, fit, err, {}, 4096, nullptr, false, nullptr, &carry,
                      bank.rows.size(), true));
  report.seed = &carry;
  CHECK(branch_boxes(bank, {}, 1, memory, work, plan, report, err));
  CHECK(report.seeded && report.proved && report.lower == 2);
  CHECK(branch_boxes(bank, {}, 2, memory, work, plan, report, err));
  CHECK(report.survived && report.survivor.size() == 4 && !report.proved && plan.nodes.empty());
  for (auto v : report.survivor) CHECK(v == 1);
}

void limits() {
  memory_budget memory;
  hybrid_bank bank{memory};
  triangles(bank, 3);
  exact(bank, 5, memory);
  topology_bound_meter work{full};
  branch_report report{memory};
  split_plan plan{memory};
  error err{};
  auto run = [&](topology_bound_meter& w, memory_budget& m) {
    err = {};
    return branch_boxes(bank, {}, 10, m, w, plan, report, err);
  };
  CHECK(run(work, memory) && report.proved && report.nodes >= 7);
  const auto measured = report.work;
  report.nodes_limit = 3;
  CHECK(run(work, memory) && report.limited && report.nodes <= 3 && !report.proved);
  CHECK(plan.nodes.empty() && plan.terms.empty() && report.lower == 0);
  report.nodes_limit = 127;
  report.pivot_limit = 1;
  CHECK(run(work, memory) && report.limited && report.pivots <= 1 && !report.proved);
  report.pivot_limit = 4096;
  report.work_limit = 1;
  CHECK(run(work, memory) && report.limited && report.work <= 1 && !report.proved);
  CHECK(work.stop == topology_bound_stop::none && err.code == errc::none);
  report.work_limit = full;
  topology_bound_meter hard{1};
  CHECK(!run(hard, memory) && hard.stop == topology_bound_stop::work_limit);
  topology_bound_meter deadline{full};
  deadline.deadline_ns = 1;
  CHECK(!run(deadline, memory) && deadline.stop == topology_bound_stop::deadline);
  memory_budget tiny{1};
  CHECK(run(work, tiny) && report.limited && !report.proved && !tiny.current());
  CHECK(!plan.nodes.size() && !plan.terms.size());
  topology_bound_meter again{full};
  CHECK(run(again, memory) && report.proved && report.work == measured);
}

// Reconstruct each previous frontier with its own fresh boxes and a
// one-LP allowance. No intermediate prefix can authorize an endpoint.
void continuation() {
  memory_budget memory;
  hybrid_bank bank{memory};
  triangles(bank, 3);
  split_plan plan{memory};
  branch_report report{memory};
  report.nodes_limit = 1;
  report.save_checkpoint = true;
  error err{};
  size_t count{};
  for (;;) {
    topology_bound_meter work{full};
    report.prior = report.checkpoint.data();
    report.prior_size = report.checkpoint.size();
    CHECK(branch_boxes(bank, {}, 10, memory, work, plan, report, err));
    CHECK(report.work == work.used && !report.ignored_history && !report.survived);
    CHECK(report.nodes == 1 && report.reused_leaves + report.reused_splits == count);
    CHECK(report.checkpoint_nodes == count + 1 && report.checkpoint_advanced == 1);
    CHECK(report.checkpoint_bytes == report.checkpoint.size() && !report.checkpoint_truncated);
    CHECK(++count < 128 && !report.prior && !report.prior_size);
    if (report.proved) break;
    CHECK(report.limited && !report.lower && !report.checkpoint.empty());
    CHECK(plan.nodes.empty() && plan.terms.empty() && report.candidate.empty());
  }
  CHECK(!report.checkpoint.empty() && !report.limited && report.lower == 11);
  CHECK(report.reused_splits && report.reused_leaves && count == plan.nodes.size());
  buffer<hybrid_range> box{memory, true};
  CHECK(box.resize(bank.columns, err));
  for (auto& r : box) r.high = 5;
  size_t next{};
  audit(bank, plan, box, 5, next, memory);
  CHECK(next == count);
}

void reserved_time() {
  memory_budget memory;
  hybrid_bank bank{memory};
  triangles(bank, 6);
  split_plan plan{memory};
  branch_report r{memory};
  topology_bound_meter work{full};
  error err{};
  r.nodes_limit = 45;
  r.save_checkpoint = true;
  CHECK(branch_boxes(bank, {}, 16, memory, work, plan, r, err));
  CHECK(r.limited && !r.proved && !r.checkpoint.empty());
  const auto* original = r.checkpoint.data();
  const auto bytes = r.checkpoint.size();
  // An already expired private deadline must not consume the parent
  // timer or replace the previous frontier with an empty prefix.
  work.deadline_ns = UINT64_MAX;
  r.deadline_ns = 1;
  r.prior = original;
  r.prior_size = bytes;
  CHECK(branch_boxes(bank, {}, 16, memory, work, plan, r, err));
  CHECK(r.timed_out && r.limited && !r.proved && !r.lower && !r.survived && !r.nodes);
  CHECK(plan.nodes.empty() && r.candidate.empty() && !r.work && work.take(0));
  CHECK(r.checkpoint.data() == original && r.checkpoint.size() == bytes);
  // Interrupt a partial replay rather than a new LP solve. Saving
  // the smaller result would roll the traversal back on every retry.
  r.prior = original;
  r.prior_size = bytes;
  r.deadline_ns = 0;
  r.work_limit = 5000;
  CHECK(branch_boxes(bank, {}, 16, memory, work, plan, r, err));
  CHECK(r.limited && !r.timed_out && !r.proved && !r.lower && !r.nodes);
  CHECK(r.reused_splits && r.reused_splits + r.reused_leaves < 45 && r.work <= r.work_limit && work.take(0));
  CHECK(r.checkpoint.data() == original && r.checkpoint.size() == bytes);
  branch_report borrowed{memory};
  borrowed.save_checkpoint = true;
  borrowed.prior = original;
  borrowed.prior_size = bytes;
  borrowed.work_limit = r.work_limit;
  CHECK(branch_boxes(bank, {}, 16, memory, work, plan, borrowed, err));
  CHECK(borrowed.limited && borrowed.checkpoint.empty() && borrowed.reused_splits);
  r.prior = original;
  r.prior_size = bytes;
  r.work_limit = full;
  r.deadline_ns = UINT64_MAX - 1;
  r.nodes_limit = 127;
  CHECK(branch_boxes(bank, {}, 16, memory, work, plan, r, err));
  CHECK(r.proved && !r.limited && !r.timed_out && r.reused_splits + r.reused_leaves == 45);
  // The enclosing deadline always wins when both have elapsed.
  work.deadline_ns = 1;
  r.deadline_ns = 2;
  CHECK(!branch_boxes(bank, {}, 16, memory, work, plan, r, err));
  CHECK(work.stop == topology_bound_stop::deadline && !r.timed_out && !r.proved);
}

void basis_transfer() {
  memory_budget memory;
  hybrid_bank bank{memory};
  triangles(bank, 3);
  topology_bound_meter work{full};
  error err{};
  hybrid_repack fit{memory};
  hybrid_carry source{memory};
  CHECK(repack_hybrid(bank, memory, work, fit, err, {}, 4096, nullptr, false, nullptr, &source,
                      bank.rows.size(), true));
  CHECK(!source.inverse[0].empty() && source.owner == &bank);
  const auto* inverse = source.inverse[0].data();
  const auto entry = inverse[0];
  const topology_weight_slate_view warm{fit.selected.data(), fit.selected.size()};
  split_plan plan{memory};
  branch_report r{memory};
  CHECK(branch_boxes(bank, warm, 10, memory, work, plan, r, err));
  CHECK(r.proved && !r.seeded);
  const auto cold_pivots = r.pivots;
  r.seed = &source;
  CHECK(branch_boxes(bank, warm, 10, memory, work, plan, r, err));
  CHECK(r.proved && r.seeded && !r.seed && r.restored && r.pivots < cold_pivots);
  CHECK(source.owner == &bank && source.inverse[0].data() == inverse && inverse[0] == entry);
  // Numerical state is advisory. A damaged inverse must fail B*Z=I,
  // then fall back to a normal solve without leaking a lower claim.
  source.inverse[0][0] += 10;
  r.seed = &source;
  CHECK(branch_boxes(bank, warm, 11, memory, work, plan, r, err));
  CHECK(!r.proved && !r.seeded && r.survived && !r.lower && plan.nodes.empty());

  // More than one inverse page, with the artificial site introducing
  // a new stride and one more active representative.
  hybrid_bank wide{memory};
  triangles(wide, 43);
  hybrid_carry pages{memory};
  CHECK(repack_hybrid(wide, memory, work, fit, err, {}, 4096, nullptr, false, nullptr, &pages,
                      wide.rows.size(), true));
  CHECK(!pages.inverse[1].empty());
  r.seed = &pages;
  CHECK(branch_boxes(wide, {}, 69, memory, work, plan, r, err));
  CHECK(r.seeded && r.proved && r.lower == 70 && !pages.inverse[1].empty());
}

void sibling_basis() {
  memory_budget memory;
  hybrid_bank bank{memory};
  triangles(bank, 4);
  split_plan plan{memory};
  topology_bound_meter work{full};
  branch_report r{memory};
  error err{};
  auto run = [&](uint64_t target) {
    const auto start = work.used;
    CHECK(branch_boxes(bank, {}, target, memory, work, plan, r, err));
    CHECK(work.used - start == r.work && !r.basis && r.work <= r.work_limit);
    uint64_t solves{}, pivots{}, restored{}, replayed{}, cold{}, changes{}, truncated{};
    for (const auto& d : r.profile) {
      CHECK(d.cold + d.restored == d.solves && d.changes <= d.pivots && d.changes <= d.solves);
      solves += d.solves;
      pivots += d.pivots;
      restored += d.restored;
      cold += d.cold;
      changes += d.changes;
      replayed += d.replayed;
      truncated += d.truncated;
    }
    CHECK(solves == r.nodes && pivots == r.pivots && restored == r.restored && cold == solves - restored);
    CHECK(replayed == r.reused_splits + r.reused_leaves && truncated == r.checkpoint_truncated);
    CHECK(changes || !pivots);
    CHECK(r.sibling_restores + r.sibling_fallbacks <= r.sibling_snapshots);
    CHECK(r.sibling_work + r.growth_work <= r.work);
    if (!r.proved) {
      CHECK(!r.lower && plan.nodes.empty());
      return;
    }
    buffer<hybrid_range> box{memory, true};
    CHECK(box.resize(bank.columns, err));
    const auto budget = target - bank.base;
    for (auto& range : box) range.high = budget;
    size_t next{};
    audit(bank, plan, box, budget, next, memory);
    CHECK(next == plan.nodes.size() && r.lower == target + 1);
  };
  r.profile_basis = true;
  run(12);
  CHECK(r.proved && r.profile[0].cold == 1 && r.profile[1].solves == 2 && !r.sibling_work);
  r.reuse_basis = true;
  run(12);
  CHECK(r.proved && r.sibling_snapshots && r.sibling_restores && r.sibling_work);
  CHECK(r.profile[0].cold == 1 && r.profile[1].restored == 2);
  r.save_checkpoint = true;
  r.checkpoint_limit = 100;
  run(12);
  CHECK(r.proved && r.checkpoint_saturated && r.checkpoint_truncated);
  r.prior = r.checkpoint.data();
  r.prior_size = r.checkpoint.size();
  r.checkpoint_limit = 8U << 20;
  run(12);
  CHECK(r.proved && r.reused_splits && r.profile[0].replayed);
  r.save_checkpoint = false;
  r.pivot_limit = 1;
  run(12);
  CHECK(r.limited && r.pivots == 1 && !r.sibling_snapshots);
  r.pivot_limit = 4096;
  for (uint64_t cap = 300; cap < 80000; cap += 2677) {
    r.work_limit = cap;
    run(12);
    CHECK(r.limited || r.proved);
  }
  r.work_limit = full;
  // A surviving LP may warm a larger matrix. Damage an inverse in
  // transit to force an ordinary cold fit on the second repair.
  branch_basis survivor{memory};
  r.reuse_growth = true;
  r.basis = &survivor;
  run(13);
  CHECK(r.survived && !survivor.carry.active.empty() && !survivor.carry.owner);
  size_t map[13]{};
  for (size_t j = 0; j < 13; ++j) map[j] = j;
  auto repair = [&] {
    r.revalidation_rows = map;
    r.revalidation_count = bank.rows.size();
    edge(bank, 0, 1, 13);
    r.basis = &survivor;
    run(13);
    CHECK(r.survived && r.growth_work && !survivor.carry.inverse[0].empty());
  };
  repair();
  CHECK(r.growth_restores == 1 && !r.growth_fallbacks && r.profile[0].restored);
  survivor.carry.inverse[0][0] += 10;
  repair();
  CHECK(!r.growth_restores && r.growth_fallbacks == 1 && r.profile[0].cold);
}

void strong_branching() {
  memory_budget memory{64 << 20};
  hybrid_bank bank{memory};
  triangles(bank, 4);
  split_plan plan{memory};
  branch_report r{memory};
  error err{};
  r.strong = r.profile_basis = r.save_checkpoint = true;
  auto run = [&](uint64_t target) {
    topology_bound_meter work{full};
    CHECK(branch_boxes(bank, {}, target, memory, work, plan, r, err));
    const auto& x = r.experiments;
    CHECK(r.strong && r.work == work.used && r.work <= r.work_limit);
    CHECK(x.trials <= r.nodes && r.nodes <= r.nodes_limit && r.pivots <= r.pivot_limit);
    CHECK(x.trial_work <= r.work && x.trial_pivots <= r.pivots && x.trial_closed <= x.trials);
    CHECK(x.retained_closed <= x.trial_closed && x.retained_closed <= r.leaves);
    uint64_t count{}, pivots{};
    for (const auto& bin : r.profile) {
      count += bin.solves;
      pivots += bin.pivots;
    }
    CHECK(count == r.nodes && pivots == r.pivots);
    if (!r.proved) {
      CHECK(!r.lower && plan.nodes.empty());
      return;
    }
    buffer<hybrid_range> box{memory, true};
    CHECK(box.resize(bank.columns, err));
    for (auto& range : box) range.high = target - bank.base;
    size_t next{};
    audit(bank, plan, box, target - bank.base, next, memory);
    CHECK(next == plan.nodes.size() && r.lower == target + 1);
  };
  run(12);
  CHECK(r.proved && r.experiments.candidates > 1 && r.experiments.retained_closed);
  const auto leaves = r.leaves;
  const auto solved = r.nodes;
  const auto closed = r.experiments.retained_closed;
  const auto first = r.experiments.root_column;
  CHECK(r.experiments.root_trials && r.experiments.root_trials < r.experiments.trials);
  // Stop anywhere in column scans, trial solves or exact payments.
  // No incomplete trial may change the live box or lend a payment.
  const auto nominal = r.experiments.trial_work;
  for (uint64_t cap = 0; cap <= nominal; cap += 1 + nominal / 64) {
    r.trial_limit = cap;
    run(12);
    CHECK(r.trial_limit == cap && r.experiments.trial_work <= cap);
    CHECK(r.proved || r.limited);
    if (!cap) CHECK(!r.experiments.candidates && !r.experiments.trials);
  }
  r.trial_limit = UINT64_MAX;
  r.resolve_children = true;
  run(12);
  CHECK(r.proved && r.resolve_children && !r.experiments.retained_closed);
  CHECK(r.experiments.root_column == first && r.leaves == leaves && r.nodes == solved + closed);
  r.root_only = true;
  run(12);
  CHECK(r.proved && r.root_only && r.resolve_children && !r.experiments.retained_closed);
  CHECK(r.experiments.root_column == first && r.experiments.root_trials == r.experiments.trials);
  CHECK(r.experiments.trials && r.experiments.root_overrides == r.experiments.changed_splits);
  r.resolve_children = false;
  run(12);
  CHECK(r.proved && r.root_only && r.experiments.root_trials == r.experiments.trials);
  CHECK(r.experiments.root_column == first);
  r.root_only = false;
  run(12);
  CHECK(r.proved && r.leaves == leaves && r.nodes == solved && r.experiments.retained_closed == closed);
  r.prior = r.checkpoint.data();
  r.prior_size = r.checkpoint.size();
  run(12);
  CHECK(r.proved && !r.nodes && !r.experiments.trials && r.reused_leaves == leaves);
  r.reuse_basis = true;
  r.nodes_limit = 10;
  run(12);
  CHECK(r.limited && r.checkpoint_nodes && !r.proved);
  r.nodes_limit = 127;
  r.prior = r.checkpoint.data();
  r.prior_size = r.checkpoint.size();
  run(12);
  CHECK(r.proved && r.reused_splits);
  branch_basis survivor{memory};
  r.reuse_growth = true;
  r.basis = &survivor;
  run(13);
  CHECK(r.survived && !r.proved);
  // A nonselected trial must not leave a dormant bound in the LP.
  // Every shadow column on the survivor's basis must be accounted for
  // by a real split. The last nontrial LP produced the survivor itself.
  size_t committed_columns{};
  for (const auto row : survivor.shadow) committed_columns += row != 0;
  CHECK(!survivor.shadow.empty() && r.experiments.trials && !r.reused_splits);
  CHECK(committed_columns + r.experiments.trials + r.leaves + 1 <=
        r.nodes + r.experiments.retained_closed);
  r.reuse_growth = false;
  r.basis = nullptr;
  for (uint64_t cap = 300; cap < 200000; cap += 2677) {
    r.work_limit = cap;
    run(12);
    CHECK(r.limited || r.proved);
  }
}

void challengers() {
  memory_budget memory;
  topology_bound_meter work{full};
  error err{};
  hybrid_bank bank{memory};
  triangles(bank, 2);
  counter_points points{memory};
  buffer<uint32_t> seed{memory, true};
  CHECK(seed.resize(bank.columns, err));
  seed[0] = seed[1] = seed[3] = seed[4] = 1;
  branch_experiment stats{};
  auto run = [&] {
    CHECK(expand_challengers(bank, 9, points, seed, memory, work, stats, err));
    CHECK(seed.empty() && points.full && points.count && points.coordinates.size() == points.count * 6);
    CHECK(stats.neighborhood_work <= work.used && points.count <= 16);
    uint64_t live{};
    CHECK(points.survivors(bank, live, work, err));
    CHECK(live == points.viable && live == (uint64_t{1} << points.count) - 1);
    for (size_t i = 0; i < points.count; ++i) {
      const auto* x = points.coordinates.data() + 6 * i;
      uint64_t charge{};
      for (size_t j = 0; j < 6; ++j) charge += x[j];
      CHECK(charge == 4);
      for (size_t k = 0; k < i; ++k)
        CHECK(__builtin_memcmp(points.coordinates.data() + k * 6, x, 6 * sizeof(uint32_t)));
    }
  };
  run();
  CHECK(points.count > 1 && stats.neighbors && stats.neighbor_attempts);
  // Keep the defeated center only. A unit transfer must restore the
  // missing third site without exceeding the objective budget.
  points.count = 1;
  points.viable = 0;
  CHECK(points.coordinates.resize(6, err));
  CHECK(bank.rows.push({bank.coefficients.size(), 1, 1, 1}, err));
  CHECK(bank.coefficients.push({2, 1}, err));
  run();
  CHECK(stats.repaired && points.coordinates[2] == 1);

  // Signed occurrence rows must be updated for both ends of a
  // transfer. Neither increasing nor decreasing the occurrence alone
  // is feasible, and a site swap preserves the two tight rows.
  hybrid_bank signed_bank{memory};
  signed_bank.sites = 2;
  signed_bank.columns = 3;
  CHECK(signed_bank.rows.push({0, 3, 0, 1}, err));
  CHECK(signed_bank.rows.push({3, 1, 1, 1}, err));
  CHECK(signed_bank.coefficients.push({0, 1}, err));
  CHECK(signed_bank.coefficients.push({1, 1}, err));
  CHECK(signed_bank.coefficients.push({2, -1}, err));
  CHECK(signed_bank.coefficients.push({2, 1}, err));
  CHECK(seed.resize(3, err));
  seed[0] = seed[2] = 1;
  CHECK(expand_challengers(signed_bank, 1, points, seed, memory, work, stats, err));
  uint64_t live{};
  CHECK(points.count == 2 && points.survivors(signed_bank, live, work, err) && live == 3);
  CHECK(points.coordinates[0] != points.coordinates[3] && points.coordinates[5] == 1);
  // A tiny optional lease cannot discard the already certified primary.
  CHECK(seed.resize(3, err));
  seed[1] = seed[2] = 1;
  topology_bound_meter tiny{8};
  CHECK(expand_challengers(signed_bank, 1, points, seed, memory, tiny, stats, err));
  CHECK(points.count == 1 && points.coordinates[1] == 1 && points.viable == 1);
  CHECK(seed.resize(3, err));
  CHECK(!expand_challengers(signed_bank, 1, points, seed, memory, work, stats, err));
  CHECK(err.code == errc::malformed && points.count == 1);
}

void paired_basis() {
  memory_budget memory{64 << 20};
  hybrid_bank bank{memory};
  triangles(bank, 4);
  split_plan plan{memory};
  branch_report r{memory};
  error err{};
  r.paired_basis = true;
  auto run = [&](uint64_t target) {
    topology_bound_meter work{full};
    CHECK(branch_boxes(bank, {}, target, memory, work, plan, r, err));
    CHECK(r.paired_basis && r.profile_basis && r.reuse_basis);
    CHECK(r.work == work.used && r.work <= r.work_limit && r.pivots <= r.pivot_limit);
    uint64_t count{}, pivots{};
    for (const auto& bin : r.profile) {
      count += bin.solves;
      pivots += bin.pivots;
    }
    CHECK(count == r.nodes && pivots + r.paired_shadow_pivots == r.pivots);
    CHECK(r.paired_attempts <= r.sibling_snapshots && r.paired_completed <= r.paired_attempts);
    CHECK(r.paired_equal <= r.paired_restored && r.paired_restored <= r.paired_completed);
    CHECK(r.paired_exclusions <= r.paired_restored && r.paired_exclusions <= r.paired_both_closed);
    CHECK(r.closed_parent_cheaper + r.closed_work_ties <= r.paired_exclusions);
    CHECK(r.closed_parent_pivots <= pivots && r.closed_previous_pivots <= r.paired_shadow_pivots);
    CHECK(r.closed_previous_work <= r.paired_shadow_work && r.closed_parent_work + r.paired_shadow_work <= r.work);
    CHECK(r.paired_both_closed + r.paired_parent_only + r.paired_previous_only <= r.paired_completed);
    CHECK(r.paired_parent_pivots <= pivots && r.paired_previous_pivots <= r.paired_shadow_pivots);
    CHECK(r.paired_previous_work <= r.paired_shadow_work && r.paired_parent_work + r.paired_shadow_work <= r.work);
    if (!r.proved) {
      CHECK(!r.lower && plan.nodes.empty() && plan.terms.empty());
      return;
    }
    CHECK(r.lower == target + 1);
    buffer<hybrid_range> box{memory, true};
    CHECK(box.resize(bank.columns, err));
    for (auto& range : box) range.high = target - bank.base;
    size_t next{};
    audit(bank, plan, box, target - bank.base, next, memory);
    CHECK(next == plan.nodes.size() && next == r.nodes + r.reused_splits + r.reused_leaves);
  };
  // Several right children, including internal and terminal boxes.
  // Only live witnesses enter the split plan.
  run(12);
  CHECK(r.proved && r.paired_attempts > 1 && r.paired_equal == r.paired_attempts);
  CHECK(r.paired_both_closed && r.paired_both_closed < r.paired_completed);
  CHECK(r.paired_exclusions == r.paired_both_closed && r.closed_parent_work && r.closed_previous_work);
  CHECK(r.paired_parent_work && r.paired_previous_work && r.paired_shadow_pivots);
  CHECK(r.nodes + 1 == 2 * r.leaves && r.leaf_checks == r.nodes);
  const auto charged = r.work;
  const auto total = r.pivots;
  // Neither a shadow nor its payments may cross a checkpoint boundary.
  r.save_checkpoint = true;
  run(12);
  CHECK(r.proved && r.checkpoint_nodes == r.nodes && r.checkpoint_leaves == r.leaves);
  r.prior = r.checkpoint.data();
  r.prior_size = r.checkpoint.size();
  run(12);
  CHECK(r.proved && !r.nodes && !r.paired_attempts && !r.paired_shadow_work && !r.pivots);
  r.save_checkpoint = false;
  // Recheck every completed proof under hard pivot and work cutoffs.
  for (uint64_t cap = 1; cap <= total; ++cap) {
    r.pivot_limit = cap;
    run(12);
    CHECK(r.proved || r.limited);
  }
  r.pivot_limit = 4096;
  for (uint64_t cap = 100; cap <= charged; cap += charged / 80 + 1) {
    r.work_limit = cap;
    run(12);
    CHECK(r.proved || r.limited);
  }
  r.work_limit = full;
  run(13);
  CHECK(r.survived && r.survivor.size() == bank.columns && !r.proved);
}

void shifted_cuts() {
  memory_budget memory;
  hybrid_bank old{memory};
  triangles(old, 2);
  split_plan plan{memory};
  topology_bound_meter work{full};
  branch_report r{memory};
  r.nodes_limit = 2;
  r.save_checkpoint = true;
  error err{};
  // At this layer any integer inequalities can serve as cut rows.
  // Use the last triangle as three old cuts.
  CHECK(branch_boxes(old, {}, 8, memory, work, plan, r, err, 3));
  CHECK(r.leaves == 1 && !r.checkpoint.empty());
  hybrid_bank grown{memory};
  grown.base = old.base;
  grown.columns = grown.sites = old.sites;
  edge(grown, 0, 1, 3);
  edge(grown, 0, 2, 5);
  edge(grown, 1, 2, 7);
  edge(grown, 0, 1, 13); // New primitive shifts cut IDs and coefficient spans.
  edge(grown, 3, 4, 3);
  edge(grown, 3, 5, 5);
  edge(grown, 4, 5, 7);
  r.prior = r.checkpoint.data();
  r.prior_size = r.checkpoint.size();
  r.nodes_limit = 1;
  CHECK(branch_boxes(grown, {}, 8, memory, work, plan, r, err, 4));
  CHECK(!r.ignored_history && r.proved && r.reused_splits && r.reused_leaves && r.nodes == 1);
  const auto& left = plan.nodes[1];
  bool moved{};
  for (size_t i = 0; i < left.count; ++i) {
    const auto row = plan.terms[left.first + i].row;
    CHECK(row != 3);
    moved |= row >= 4;
  }
  CHECK(moved);
  buffer<hybrid_range> box{memory, true};
  CHECK(box.resize(grown.columns, err));
  for (auto& range : box) range.high = 3;
  size_t next{};
  audit(grown, plan, box, 3, next, memory);
  CHECK(next == plan.nodes.size());
}

// Reproduce a legacy fixed-width prefix independently of the new writer.
buffer<uint8_t> legacy(const buffer<uint8_t>& header, const split_plan& plan, size_t count,
                       memory_budget& memory) {
  buffer<uint8_t> out{memory, true};
  error err{};
  CHECK(header.size() >= 89 && count <= plan.nodes.size() && out.resize(88, err));
  __builtin_memcpy(out.data(), header.data(), out.size());
  out[7] = '1';
  auto word = [&](uint64_t value) {
    for (unsigned j = 0; j < 8; ++j) CHECK(out.push(uint8_t(value >> (j * 8)), err));
  };
  for (size_t i = 0; i < count; ++i) {
    const auto& node = plan.nodes[i];
    word(node.count ? 0 : node.column + 1);
    word(node.count ? node.count : node.cut);
    for (size_t j = 0; j < node.count; ++j) {
      const auto& term = plan.terms[node.first + j];
      word(term.row);
      word(term.multiplier);
    }
  }
  CHECK(!compact_branch_checkpoint(out) && !saturated_branch_checkpoint(out));
  return out;
}

void revalidation() {
  memory_budget memory;
  topology_bound_meter work{full};
  error err{};
  hybrid_bank old{memory}, grown{memory};
  triangles(old, 3);
  split_plan original{memory}, plan{memory};
  branch_report source{memory}, r{memory};
  source.compact = source.save_checkpoint = true;
  CHECK(branch_boxes(old, {}, 10, memory, work, original, source, err, 6));
  CHECK(source.proved && source.leaves >= 4);
  const auto splits = source.nodes - source.leaves;
  // Insert before and between old primitives and cuts. All old
  // coefficient offsets change. New repeats use distinct divisors.
  grown.base = old.base;
  grown.sites = grown.columns = old.sites;
  size_t map[9]{};
  for (size_t i = 0; i < old.rows.size(); ++i) {
    if (i % 3 != 2) edge(grown, 0, 1, 13 + i);
    map[i] = grown.rows.size();
    const auto t = old.rows[i];
    edge(grown, old.coefficients[t.first].column, old.coefficients[t.first + 1].column, t.divisor);
  }
  r.compact = r.save_checkpoint = true;
  auto run = [&](const buffer<uint8_t>& prior, size_t count = 9) {
    r.prior = prior.data();
    r.prior_size = prior.size();
    r.revalidation_rows = map;
    r.revalidation_count = count;
    const auto before = work.used;
    CHECK(branch_boxes(grown, {}, 10, memory, work, plan, r, err, 10));
    CHECK(work.stop == topology_bound_stop::none && err.code == errc::none);
    CHECK(!r.revalidation_rows && !r.revalidation_count && r.work == work.used - before);
    if (!r.proved) {
      CHECK(!r.lower && plan.nodes.empty());
      return;
    }
    buffer<hybrid_range> box{memory, true};
    CHECK(box.resize(grown.columns, err));
    for (auto& range : box) range.high = 5;
    size_t next{};
    audit(grown, plan, box, 5, next, memory);
    CHECK(next == plan.nodes.size());
  };
  // Borrowing a map alone cannot opt in.
  run(source.checkpoint);
  CHECK(r.ignored_history && !r.reused_leaves && !r.revalidated_leaves && r.discarded_leaves);
  r.revalidate = true;
  r.nodes_limit = 1;
  run(source.checkpoint);
  CHECK(r.proved && !r.nodes && !r.ignored_history && r.reused_splits == splits);
  CHECK(r.revalidated_leaves == source.leaves && r.reused_leaves == source.leaves && !r.discarded_leaves);
  CHECK(!r.checkpoint_advanced && r.checkpoint_nodes == source.nodes);
  CHECK(plan.terms.size() == original.terms.size());
  for (size_t i = 0; i < original.terms.size(); ++i) {
    CHECK(plan.terms[i].row == map[original.terms[i].row]);
    CHECK(plan.terms[i].multiplier == original.terms[i].multiplier);
  }
  // Stop one leaf short and repair with interleaved rows. A cold cache
  // must check even genuine bytes. Only the live producer can hit.
  branch_leaf_cache live{memory}, cold{memory};
  branch_report partial{memory};
  partial.compact = partial.save_checkpoint = partial.revalidate = partial.cache_leaves = true;
  partial.nodes_limit = source.nodes - 1;
  auto seed = [&] {
    partial.leaf_cache = &live;
    CHECK(branch_boxes(old, {}, 10, memory, work, plan, partial, err, 6));
    CHECK(partial.limited && partial.checkpoint_leaves + 1 == source.leaves);
    CHECK(!partial.leaf_cache && !partial.cached_leaves && partial.cached_work);
  };
  seed();
  r.cache_leaves = true;
  r.leaf_cache = &cold;
  run(partial.checkpoint);
  CHECK(r.proved && r.reused_leaves == partial.leaves && r.leaf_checks == source.leaves);
  CHECK(!r.cached_leaves && !r.skipped_work && r.replayed_leaf_work);
  const auto direct = r.leaf_check_work, replayed = r.replayed_leaf_work;
  r.leaf_cache = &live;
  run(partial.checkpoint);
  CHECK(r.proved && r.leaf_checks == 1 && r.cached_leaves == partial.leaves);
  CHECK(!r.leaf_cache && r.cached_work && r.skipped_work && r.replayed_leaf_work < replayed);
  CHECK(r.leaf_check_work + r.skipped_work == direct);
  // Reusing the address of a checked prefix cannot authorize a different
  // split or altered matrix. A genuine prefix must still pass bank_pin.
  seed();
  partial.checkpoint[90] ^= 1;
  r.leaf_cache = &live;
  run(partial.checkpoint);
  CHECK(!r.cached_leaves && !r.skipped_work);
  seed();
  ++grown.rows[map[2]].rhs;
  r.leaf_cache = &live;
  run(partial.checkpoint);
  CHECK(r.ignored_history && !r.cached_leaves && !r.reused_leaves);
  --grown.rows[map[2]].rhs;
  seed();
  ++grown.columns;
  r.leaf_cache = &live;
  run(partial.checkpoint);
  CHECK(r.proved && r.reused_leaves == partial.leaves && !r.cached_leaves);
  --grown.columns;
  seed();
  ++partial.checkpoint[16];
  r.prior = partial.checkpoint.data();
  r.prior_size = partial.checkpoint.size();
  r.revalidation_rows = map;
  r.revalidation_count = 9;
  r.leaf_cache = &live;
  r.nodes_limit = 127;
  CHECK(branch_boxes(grown, {}, 11, memory, work, plan, r, err, 10));
  CHECK(!r.proved && r.survived && !r.cached_leaves && r.discarded_leaves && !r.lower);
  // Optional cache space may be denied without denying the ordinary
  // arithmetic check or the complete independently audited proof.
  memory_budget tiny{1};
  branch_leaf_cache denied{tiny};
  r.leaf_cache = &denied;
  run(source.checkpoint);
  CHECK(r.proved && !r.cached_leaves && r.leaf_checks == source.leaves && !tiny.current());
  r.cache_leaves = false;
  r.nodes_limit = 1;
  run(source.checkpoint);
  // The new bytes stand alone, with current ordinals and identity.
  r.prior = r.checkpoint.data();
  r.prior_size = r.checkpoint.size();
  r.revalidate = false;
  CHECK(branch_boxes(grown, {}, 10, memory, work, plan, r, err, 10));
  CHECK(r.proved && !r.nodes && !r.ignored_history && r.reused_leaves == source.leaves);
  CHECK(!r.revalidated_leaves && !r.discarded_leaves);
  r.revalidate = true;
  auto& bytes = source.checkpoint;
  // The compact wrapper strips one or two masks before dispatch.
  bytes[88] = 14;
  CHECK(compact_branch_checkpoint(bytes));
  run(bytes);
  CHECK(r.proved && r.revalidated_leaves == source.leaves);
  bytes[88] = 10;
  CHECK(!compact_branch_checkpoint(bytes));
  run(bytes);
  CHECK(!r.proved && r.ignored_history && !r.reused_splits && !r.reused_leaves);
  bytes[88] = 2;
  // A short, non-monotone, out-of-range or forged map grants nothing.
  run(bytes, 8);
  CHECK(r.ignored_history && !r.reused_leaves && r.discarded_leaves);
  auto replace = [&](size_t row) {
    const auto saved = map[1];
    map[1] = row;
    run(bytes);
    CHECK(r.ignored_history && !r.reused_leaves && !r.revalidated_leaves && r.discarded_leaves);
    map[1] = saved;
  };
  replace(SIZE_MAX);
  replace(map[0]);
  replace(map[0] + 1);
  ++grown.rows[map[2]].divisor;
  run(bytes);
  CHECK(r.ignored_history && !r.reused_leaves && r.discarded_leaves);
  --grown.rows[map[2]].divisor;

  // A syntactically valid but weak first leaf must be resolved. Later
  // siblings can still replay, including after a fresh split subtree.
  auto v1 = legacy(bytes, original, original.nodes.size(), memory);
  size_t leaf{};
  while (leaf < original.nodes.size() && !original.nodes[leaf].count) ++leaf;
  CHECK(leaf < original.nodes.size());
  for (size_t j = 0; j < original.nodes[leaf].count; ++j) {
    auto* mass = v1.data() + 88 + (leaf + 1 + j) * 16 + 8;
    __builtin_memset(mass, 0, 8);
    *mass = 1;
  }
  run(v1);
  CHECK(r.proved && r.ignored_history && r.reused_splits == splits && r.discarded_leaves == 1);
  CHECK(r.revalidated_leaves + 1 == source.leaves && r.nodes == 1 && r.checkpoint_advanced == 1);
  // Replace the entire left subtree with a single forged weak leaf.
  // Its sibling's records must wait until the fresh subtree is closed.
  CHECK(leaf > 1);
  constexpr size_t after_root = 88 + 16;
  size_t end = after_root, left_leaves{};
  for (size_t i = 1, open = 1; open; ++i) {
    CHECK(i < original.nodes.size());
    const auto count = original.nodes[i].count;
    end += 16 * (1 + count);
    left_leaves += count != 0;
    if (count)
      --open;
    else
      ++open;
  }
  const auto right = v1.size() - end;
  const auto left = 16 * (1 + original.nodes[leaf].count);
  __builtin_memmove(v1.data() + after_root, v1.data() + 88 + 16 * leaf, left);
  __builtin_memmove(v1.data() + after_root + left, v1.data() + end, right);
  CHECK(v1.resize(after_root + left + right, err));
  r.nodes_limit = 127;
  run(v1);
  CHECK(r.proved && r.nodes > 1 && r.discarded_leaves == 1 && r.checkpoint_advanced == r.nodes);
  CHECK(r.revalidated_leaves + left_leaves == source.leaves);
  // Forge the larger target in the header without changing the map,
  // SHA or masses. Recomputed exclusions cannot hide a feasible point.
  ++bytes[16];
  r.prior = bytes.data();
  r.prior_size = bytes.size();
  r.revalidation_rows = map;
  r.revalidation_count = 9;
  CHECK(branch_boxes(grown, {}, 11, memory, work, plan, r, err, 10));
  CHECK(!r.proved && r.survived && r.discarded_leaves && plan.nodes.empty() && !r.lower);
}

void codec() {
  memory_budget memory;
  hybrid_bank bank{memory};
  triangles(bank, 3);
  split_plan plan{memory};
  topology_bound_meter work{full};
  error err{};
  branch_report r{memory};
  r.save_checkpoint = true;
  auto run = [&] {
    CHECK(branch_boxes(bank, {}, 10, memory, work, plan, r, err));
    CHECK(work.stop == topology_bound_stop::none && err.code == errc::none);
  };
  run();
  CHECK(r.proved && r.checkpoint_leaves == r.leaves);
  CHECK(!__builtin_memcmp(r.checkpoint.data(), "L3BOX002", 8));
  CHECK(!compact_branch_checkpoint(r.checkpoint) && !saturated_branch_checkpoint(r.checkpoint));
  auto old = legacy(r.checkpoint, plan, 4, memory);
  r.prior = old.data();
  r.prior_size = old.size();
  r.nodes_limit = 1;
  run();
  CHECK(r.limited && !r.proved && !r.ignored_history && r.reused_leaves && r.reused_splits);
  CHECK(r.checkpoint_nodes == 5 && r.checkpoint_advanced == 1 && r.checkpoint_bytes < old.size());
  CHECK(r.checkpoint_bytes == r.checkpoint.size() && !r.checkpoint_truncated);
  // The next node cannot fit. Even equal progress must retain the
  // explicit saturation tag. No fragment of that record may escape.
  r.checkpoint_limit = r.checkpoint.size();
  r.prior = r.checkpoint.data();
  r.prior_size = r.checkpoint.size();
  r.compact = true;
  run();
  CHECK(r.limited && !r.proved && !r.checkpoint_advanced && r.checkpoint_nodes == 5);
  CHECK(r.checkpoint_saturated && r.checkpoint_truncated && r.checkpoint.size() == r.checkpoint_limit);
  CHECK(compact_branch_checkpoint(r.checkpoint) && saturated_branch_checkpoint(r.checkpoint));
  r.checkpoint_limit = SIZE_MAX;
  r.prior = r.checkpoint.data();
  r.prior_size = r.checkpoint.size();
  r.nodes_limit = 127;
  run();
  CHECK(r.proved && !r.ignored_history && r.reused_leaves + r.reused_splits == 5);
  CHECK(!r.checkpoint_truncated && !r.checkpoint_saturated && r.checkpoint_advanced);
  CHECK(compact_branch_checkpoint(r.checkpoint) && !saturated_branch_checkpoint(r.checkpoint));
  // Invalid, overflowed, unterminated and non-canonical varints must
  // not grant a leaf or split. The valid header keeps the bank pin.
  auto malformed = [&](const uint8_t* payload, size_t n, bool split) {
    buffer<uint8_t> data{memory, true};
    CHECK(data.resize(89 + n, err));
    __builtin_memcpy(data.data(), r.checkpoint.data(), 89);
    __builtin_memcpy(data.data() + 89, payload, n);
    r.prior = data.data();
    r.prior_size = data.size();
    run();
    CHECK(r.proved && r.ignored_history && !r.reused_leaves && r.reused_splits == uint64_t(split));
  };
  const uint8_t overlong[]{0x81, 0, 0}, unfinished[]{0x81},
      overflow[]{255, 255, 255, 255, 255, 255, 255, 255, 255, 2, 0};
  const uint8_t bad_gap[]{1, 0, 0, 2, 8, 1, 0, 1}, zero[]{1, 0, 0, 1, 0, 0}, fake[]{1, 0, 0, 1, 0, 1};
  malformed(overlong, sizeof(overlong), false);
  malformed(unfinished, sizeof(unfinished), false);
  malformed(overflow, sizeof(overflow), false);
  malformed(bad_gap, sizeof(bad_gap), true);
  malformed(zero, sizeof(zero), true);
  malformed(fake, sizeof(fake), true);
  r.checkpoint_limit = 89;
  run();
  CHECK(r.checkpoint_saturated && r.checkpoint_truncated && !r.checkpoint_nodes && r.checkpoint.empty());
}

void untrusted() {
  memory_budget memory;
  hybrid_bank bank{memory};
  triangles(bank, 2);
  split_plan plan{memory};
  branch_report seed{memory};
  seed.save_checkpoint = true;
  seed.nodes_limit = 2;
  topology_bound_meter work{full};
  error err{};
  CHECK(branch_boxes(bank, {}, 8, memory, work, plan, seed, err));
  CHECK(seed.limited && seed.leaves == 1 && !seed.proved);
  branch_report complete{memory};
  CHECK(branch_boxes(bank, {}, 8, memory, work, plan, complete, err));
  auto bytes = legacy(seed.checkpoint, plan, 2, memory);
  branch_report clipped{memory};
  clipped.save_checkpoint = true;
  clipped.work_limit = seed.work + 1;
  CHECK(branch_boxes(bank, {}, 8, memory, work, plan, clipped, err));
  CHECK(!clipped.proved && clipped.limited && !clipped.lower && clipped.work <= clipped.work_limit);
  CHECK(!clipped.checkpoint.empty() && work.stop == topology_bound_stop::none);
  clipped.prior = clipped.checkpoint.data();
  clipped.prior_size = clipped.checkpoint.size();
  clipped.work_limit = full;
  CHECK(branch_boxes(bank, {}, 8, memory, work, plan, clipped, err));
  CHECK(clipped.proved && clipped.reused_splits && !clipped.ignored_history);
  // Header followed by split, leaf and one or more row/mass pairs.
  constexpr size_t header = 88, record = 16;
  CHECK(bytes.size() >= header + 3 * record);
  branch_report r{memory};
  auto run = [&](uint64_t target, size_t size) {
    r.prior = bytes.data();
    r.prior_size = size;
    const auto before = work.used;
    CHECK(branch_boxes(bank, {}, target, memory, work, plan, r, err));
    CHECK(r.work == work.used - before && r.work <= r.work_limit);
    CHECK(work.stop == topology_bound_stop::none && err.code == errc::none);
  };
  run(8, bytes.size());
  CHECK(r.proved && r.reused_splits == 1 && r.reused_leaves == 1 && r.nodes == 1);
  const auto reused_cost = r.work;
  r.work_limit = reused_cost - 1;
  run(8, bytes.size());
  CHECK(!r.proved && r.limited && !r.lower && plan.nodes.empty());
  r.work_limit = full;
  run(9, bytes.size());
  CHECK(r.ignored_history && !r.reused_splits && !r.reused_leaves && r.survived && !r.proved);
  // Forge the larger target in the header as well. This defeats the
  // target filter but cannot bypass a recomputed integer residual.
  ++bytes[16];
  run(9, bytes.size());
  CHECK(r.ignored_history && r.reused_splits && !r.reused_leaves && r.survived && !r.proved);
  --bytes[16];
  run(8, 8 * 1024 * 1024 + 1);
  CHECK(r.ignored_history && r.proved && !r.reused_splits);
  run(8, bytes.size() - 1);
  CHECK(r.ignored_history && r.proved && !r.reused_splits);
  run(8, bytes.size() - record);
  CHECK(r.ignored_history && r.proved && r.reused_splits && !r.reused_leaves);
  auto exchange = [&](size_t offset, uint64_t value) {
    uint64_t old;
    __builtin_memcpy(&old, bytes.data() + offset, sizeof(old));
    __builtin_memcpy(bytes.data() + offset, &value, sizeof(value));
    return old;
  };
  for (size_t i = 0; i < 2; ++i) {
    const auto pos = header + i * 8;
    auto old = exchange(pos, UINT64_MAX);
    run(8, bytes.size());
    CHECK(r.proved && r.ignored_history && !r.reused_splits && !r.reused_leaves);
    exchange(pos, old);
  }
  // Preserve the signature and all IDs, but supply an insufficient
  // positive mass vector. The leaf must be solved and checked afresh.
  buffer<uint64_t> masses{memory, true};
  for (size_t pos = header + 2 * record + 8; pos < bytes.size(); pos += record)
    CHECK(masses.push(exchange(pos, 1), err));
  run(8, bytes.size());
  CHECK(r.ignored_history && r.proved && r.reused_splits && !r.reused_leaves && r.nodes == 2);
  for (size_t i = 0; i < masses.size(); ++i) exchange(header + (i + 2) * record + 8, masses[i]);
  // Exact prefix extension is safe. Even changing a divisor with the
  // very same integer numerator must invalidate old row identities.
  edge(bank, 0, 1);
  run(8, bytes.size());
  CHECK(r.proved && !r.ignored_history && r.reused_leaves == 1);
  ++bank.rows[0].divisor;
  run(8, bytes.size());
  CHECK(r.proved && r.ignored_history && r.reused_splits && !r.reused_leaves);
  // Same dimensions, genuinely feasible new bank. Check that the old
  // exclusions cannot survive as an unverified claim.
  for (auto& row : bank.rows) row.rhs = 0;
  run(8, bytes.size());
  CHECK(r.ignored_history && !r.proved && !r.reused_leaves && r.survived && !r.lower);
}

void price_fixing() {
  memory_budget memory;
  topology_bound_meter work{full};
  error err{};
  hybrid_bank bank{memory};
  bank.base = 21;
  bank.columns = bank.sites = 4;
  edge(bank, 0, 1, 3);
  edge(bank, 0, 2);
  CHECK(bank.rows.push({4, 1, 1, 5}, err));
  CHECK(bank.coefficients.push({3, 1}, err));
  buffer<hybrid_range> box{memory, true}, ranges{memory, true};
  buffer<hybrid_multiplier> terms{memory, true};
  CHECK(box.resize(4, err));
  for (auto& r : box) r.high = 2;
  // The actual target is 23, independent of any higher incumbent.
  // In recipe units the two prices have different divisors and order.
  topology_weight_selection pick[]{{2, {5, 1}}, {0, {3, 1}}};
  const topology_bound_deviation dev[]{{0, 2}, {1, 2}};
  const topology_bound_column cols[]{{}, {}, {dev, 2, 1}, {}};
  const topology_bound_input input{cols, 4, 3};
  fixing_report stats{};
  fixing_path path{memory};
  const double lp[]{0.5, 0.5, 0, 1, 256};
  auto run = [&](const double* point) {
    stats = {};
    return fix_hybrid_box(bank, {pick, 2}, terms, 1000, box, 2, point, &input,
                          memory, work, ranges, path, stats, err);
  };
  CHECK(run(lp));
  CHECK(stats.roots == 1 && stats.zero_binary == 1 && stats.equalities == 2);
  CHECK(ranges[2].high == 0 && ranges[0].low == 1 && ranges[1].high == 0);
  CHECK(ranges[3].low == 1 && ranges[3].high == 1 && stats.reverse);
  CHECK(path.count == 2 && !path.terminal.count);
  CHECK(path.steps[0].upper && path.steps[0].column == 2 && path.steps[0].cut == 0);
  CHECK(!path.steps[1].upper && path.steps[1].column == 0 && path.steps[1].cut == 0);
  const auto a = path.steps[0].discarded, b = path.steps[1].discarded;
  CHECK(a.count == 2 && path.terms[a.first].row == 0 && path.terms[a.first + 1].row == 2);
  CHECK(b.count == 1 && path.terms[b.first].row == 1 && path.terms[b.first].multiplier == 3000);
  for (const auto& r : box) CHECK(!r.low && r.high == 2);
  // Positive residual does not imply zero when the unrounded slack
  // is affordable. Here the exact gap is 1/2, just enough for z0 or z1.
  pick[1].weight = {3, 2};
  CHECK(run(nullptr));
  CHECK(ranges[0].high == 1 && ranges[0].low == 1 && ranges[1].high == 1);
  CHECK(stats.equalities == 1 && stats.zero_binary == 1);
  // Both conflicts now require positive endpoints of the first row.
  // That violates its forced equality. The final leaf drops row 0.
  pick[1].weight = {3, 1};
  edge(bank, 1, 2);
  CHECK(run(nullptr));
  CHECK(stats.conflicts == 1 && path.terminal.count == 1 && path.count == 3);
  CHECK(path.terms[path.terminal.first].row == 2);
  work.limit = work.used + 1;
  CHECK(!run(nullptr) && work.stop == topology_bound_stop::work_limit && !path.count);
}

void signed_fixing() {
  memory_budget memory;
  topology_bound_meter work{full};
  error err{};
  hybrid_bank bank{memory};
  bank.sites = 2;
  bank.columns = 4;
  // The node dual has negative residuals at x and occurrence p.
  // 2x+p >= 3, z-q >= 0. At budget one this implies x=p=1, z=q=0.
  CHECK(bank.rows.push({0, 2, 3, 7}, err) && bank.rows.push({2, 2, 0, 2}, err));
  CHECK(bank.coefficients.push({0, 2}, err) && bank.coefficients.push({2, 1}, err));
  CHECK(bank.coefficients.push({1, 1}, err) && bank.coefficients.push({3, -1}, err));
  buffer<hybrid_range> box{memory, true}, ranges{memory, true};
  buffer<hybrid_multiplier> terms{memory, true};
  CHECK(terms.push({0, 100}, err) && box.resize(4, err));
  for (auto& r : box) r.high = 1;
  fixing_path path{memory};
  fixing_report stats{};
  const double lp[]{1, 0, 128, 0.75, 0};
  CHECK(fix_hybrid_box(bank, {}, terms, 100, box, 1, lp, nullptr, memory, work, ranges, path, stats, err));
  CHECK(stats.negative == 2 && stats.positive == 1 && stats.forward == 1);
  CHECK(ranges[0].low == 1 && !ranges[1].high && ranges[2].low == 1 && !ranges[3].high);
  CHECK(path.count == 1 && !path.steps[0].upper && path.steps[0].column == 2);
  CHECK(path.terms.size() == 1 && path.terms[0].multiplier == 100);
  box[2].high = 0;
  CHECK(exclude_hybrid_box(bank, path.terms.data(), 1, 100, box, 1, memory, work, err));
  path.terms[0].multiplier = 1;
  CHECK(!exclude_hybrid_box(bank, path.terms.data(), 1, 100, box, 1, memory, work, err));
  bank.rows[0].rhs = UINT64_MAX;
  terms[0].multiplier = UINT64_MAX;
  err = {};
  CHECK(!fix_hybrid_box(bank, {}, terms, 1, box, 1, lp, nullptr, memory, work, ranges, path, stats, err));
  CHECK(err.code == errc::overflow);
}

void fixing_tree() {
  memory_budget memory;
  topology_bound_meter work{full};
  error err{};
  hybrid_bank bank{memory};
  bank.sites = bank.columns = 2;
  for (size_t j = 0; j < 2; ++j) {
    CHECK(bank.rows.push({j, 1, 1, 3}, err));
    CHECK(bank.coefficients.push({j, 2}, err));
  }
  const topology_weight_selection picks[]{{0, {3, 2}}, {1, {3, 2}}};
  split_plan plan{memory};
  branch_report r{memory};
  CHECK(branch_boxes(bank, {picks, 2}, 1, memory, work, plan, r, err));
  CHECK(r.proved && r.nodes == 3);
  r.nodes_limit = 1;
  r.propagate = true;
  r.save_checkpoint = true;
  CHECK(branch_boxes(bank, {picks, 2}, 1, memory, work, plan, r, err));
  CHECK(r.proved && r.nodes == 1 && r.leaves == 2 && plan.nodes.size() == 3);
  CHECK(r.experiments.fixing.closed == 2 && r.experiments.fixing.splits == 1);
  CHECK(!r.experiments.retained_closed && r.checkpoint_nodes == 3);
  buffer<hybrid_range> box{memory, true};
  CHECK(box.resize(2, err));
  for (auto& x : box) x.high = 1;
  size_t next{};
  audit(bank, plan, box, 1, next, memory);
  CHECK(next == 3);
  r.propagate = false;
  r.prior = r.checkpoint.data();
  r.prior_size = r.checkpoint.size();
  CHECK(branch_boxes(bank, {}, 1, memory, work, plan, r, err));
  CHECK(r.proved && !r.nodes && r.reused_splits == 1 && r.reused_leaves == 2);
}

void signed_box_oracle() {
  // Three sites and two zero-objective occurrence variables. Check every
  // feasible integer point, including when both signs occur in a row and
  // when the supplied multipliers are far from an optimal dual.
  uint64_t state = 0x7d13ccba;
  const auto draw = [&](unsigned n) {
    state = state * 2862933555777941757ULL + 3037000493;
    return unsigned((state >> 32) % n);
  };
  constexpr uint64_t d = 10000;
  unsigned feasible{}, explained{}, tightened{};
  for (unsigned sample = 0; sample < 512; ++sample) {
    memory_budget memory{1u<<20};
    topology_bound_meter work{full};
    error err{};
    hybrid_bank bank{memory};
    bank.sites = 3;
    bank.columns = 5;
    const unsigned budget = 2 + draw(2);
    buffer<hybrid_range> box{memory,true}, ranges{memory,true};
    buffer<hybrid_multiplier> terms{memory,true};
    double lp[6]{};
    for (unsigned j = 0; j < 5; ++j) {
      const auto lo = draw(5) ? 0u : 1u;
      CHECK(box.push({lo,budget-draw(2)}, err));
      lp[j+(j>=3)] = double(draw(2*budget+1))/2;
    }
    const auto rows = 1 + draw(5);
    for (unsigned i = 0; i < rows; ++i) {
      const auto first = bank.coefficients.size();
      for (unsigned j = 0; j < 5; ++j) {
        const auto coefficient = int(draw(5))-2;
        if (coefficient) CHECK(bank.coefficients.push({j,coefficient}, err));
      }
      if (first == bank.coefficients.size()) CHECK(bank.coefficients.push({0,1}, err));
      CHECK(bank.rows.push({first,bank.coefficients.size()-first,draw(4),1u+draw(5)}, err));
      if (!i || draw(2)) CHECK(terms.push({i, (1+draw(6)) * (d/4)}, err));
    }
    fixing_report stats{};
    fixing_path path{memory};
    CHECK(fix_hybrid_box(bank, {}, terms, d, box, budget, lp, nullptr, memory, work,
                         ranges, path, stats, err));
    for (unsigned word = 0; word < 1024; ++word) {
      unsigned x[5]{};
      bool valid = true;
      for (unsigned j = 0; j < 5; ++j) {
        x[j] = (word >> (2*j)) & 3u;
        valid &= x[j] >= box[j].low && x[j] <= box[j].high;
      }
      if (!valid || x[0]+x[1]+x[2] > budget) continue;
      for (const auto& r : bank.rows) {
        int64_t value{};
        for (size_t j = r.first; j < r.first+r.count; ++j) {
          const auto a = bank.coefficients[j];
          value += a.value * x[a.column];
        }
        valid &= value >= int64_t(r.rhs);
      }
      if (!valid) continue;
      ++feasible;
      CHECK(!stats.conflicts && !path.terminal.count);
      for (unsigned j = 0; j < 5; ++j) {
        CHECK(ranges[j].low <= x[j] && x[j] <= ranges[j].high);
        tightened += ranges[j].low > box[j].low || ranges[j].high < box[j].high;
      }
    }
    const auto replay = [&](fixing_path::leaf leaf) {
      CHECK(leaf.count && leaf.first+leaf.count <= path.terms.size());
      CHECK(exclude_hybrid_box(bank, path.terms.data()+leaf.first, leaf.count, d, box,
                               budget, memory, work, err));
      ++explained;
    };
    for (size_t k = 0; k < path.count; ++k) {
      const auto step = path.steps[k];
      auto& r = box[step.column];
      const auto before = r;
      CHECK(r.low <= step.cut && step.cut < r.high);
      if (step.upper) r.low = step.cut+1;
      else r.high = step.cut;
      replay(step.discarded);
      r = before;
      if (step.upper) r.high = step.cut;
      else r.low = step.cut+1;
    }
    if (path.terminal.count) replay(path.terminal);
  }
  CHECK(feasible && explained && tightened);
}

void graph_oracle() {
  // Compare exact exclusions and integer challengers against all vertex
  // covers of every nonempty simple graph on five vertices.
  for (unsigned mask = 1; mask < 1024; ++mask) {
    memory_budget memory;
    hybrid_bank bank{memory};
    bank.columns = bank.sites = 5;
    unsigned k{};
    for (size_t a = 0; a < 5; ++a)
      for (size_t b = a + 1; b < 5; ++b, ++k)
        if (mask & (1u << k)) edge(bank, a, b, k + 1);
    unsigned best = 6;
    for (unsigned x = 0; x < 32; ++x) {
      bool feasible = true;
      for (const auto& r : bank.rows) {
        const auto i = bank.coefficients[r.first].column, j = bank.coefficients[r.first + 1].column;
        if (!(x & (1u << i)) && !(x & (1u << j))) feasible = false;
      }
      if (feasible && unsigned(__builtin_popcount(x)) < best) best = unsigned(__builtin_popcount(x));
    }
    exact(bank, best - 1, memory);
    branch_report report{memory};
    split_plan plan{memory};
    topology_bound_meter work{full};
    error err{};
    hybrid_repack fit{memory};
    hybrid_carry source{memory};
    CHECK(repack_hybrid(bank, memory, work, fit, err, {}, 4096, nullptr, false, nullptr, &source,
                        bank.rows.size(), true));
    report.seed = &source;
    CHECK(branch_boxes(bank, {}, best - 1, memory, work, plan, report, err));
    CHECK(report.proved && report.lower == best);
    report.propagate = true;
    CHECK(branch_boxes(bank, {}, best - 1, memory, work, plan, report, err));
    CHECK(report.proved && report.lower == best);
    report.strong = true;
    CHECK(branch_boxes(bank, {}, best - 1, memory, work, plan, report, err));
    CHECK(report.proved && report.lower == best);
    CHECK(branch_boxes(bank, {}, best, memory, work, plan, report, err));
    CHECK(report.survived && !report.seeded && !report.proved);
    report.seed = &source;
    CHECK(branch_boxes(bank, {}, best, memory, work, plan, report, err));
    CHECK(report.survived && !report.limited && !report.proved && report.survivor.size() == 5);
    uint64_t cost{};
    for (auto x : report.survivor) cost += x;
    CHECK(cost == best);
    for (const auto& r : bank.rows)
      CHECK(report.survivor[bank.coefficients[r.first].column] +
                report.survivor[bank.coefficients[r.first + 1].column] >=
            1);
  }
}

// Exercise the actual q-row encoder, split compaction and cold hybrid
// decoder on four taxa. The outer frame is deliberately a minimal stub.
void encode(bool cut) {
  const topology_bound_deviation a[]{{0, 2}, {1, 2}}, b[]{{0, 2}, {2, 2}}, c[]{{1, 2}, {2, 2}};
  const topology_bound_column cols[]{{a, 2, 1}, {b, 2, 1}, {c, 2, 1}, {a, 2, 1}, {b, 2, 1}, {c, 2, 1}};
  const topology_bound_input input{cols, 6, 4};
  memory_budget memory;
  error err{};
  topology_bound_meter work{full};
  structural_check structure{memory};
  weighted_check weights{memory};
  structure.complete = weights.complete = true;
  wide_recipe recipe{memory};
  for (size_t group = 0; group < 6; group += 3)
    for (size_t i = group; i < group + 3; ++i)
      for (size_t j = i + 1; j < group + 3; ++j) {
        CHECK(recipe.primitives.push({hybrid_kind::shape, 4, recipe.labels.size(), 6}, err));
        for (size_t l = 0; l < 4; ++l) CHECK(recipe.labels.push({0, l}, err));
        CHECK(recipe.labels.push({i + 1, 1}, err));
        CHECK(recipe.labels.push({j + 1, 1}, err));
      }
  hybrid_bank bank{memory};
  CHECK(build_hybrid_rows(input, structure.bank, weights.proof.bank, recipe.primitives.data(),
                          recipe.primitives.size(), recipe.labels.data(), recipe.labels.size(), memory, work,
                          bank, err));
  CHECK(bank.base == 6 && bank.rows.size() == 6);
  for (size_t i = 0; i < 6; ++i) CHECK(recipe.selection.push({i, {1, 2}}, err));
  if (cut) {
    for (size_t i = 0; i < 3; ++i) CHECK(recipe.inputs.push({i, 1}, err));
    CHECK(recipe.cuts.push({0, 3, 2}, err));
    CHECK(append_hybrid_cut(bank, recipe.inputs.data(), 3, 2, memory, work, err));
  }
  frame start{memory};
  claim old{};
  old.version = 3;
  old.have_lower = true;
  old.lower = 9;
  old.base = 6;
  start.counts[size_t(row_kind::structure)][0] = 1;
  CHECK(start.header.parse("work=1 distinct_floor=6", 0, work, err));
  branch_report out{memory};
  CHECK(branch_hybrid(start, old, recipe, bank, 9, memory, work, out, err));
  CHECK(out.proved && out.lower == 10 && out.nodes == (cut ? 1 : 3));
  // A local allowance shorter than the full emission must keep the
  // parent meter usable and leave no partial candidate behind.
  branch_report short_run{memory};
  short_run.work_limit = out.work - 1;
  const auto before = work.used;
  CHECK(branch_hybrid(start, old, recipe, bank, 9, memory, work, short_run, err));
  CHECK(!short_run.proved && short_run.limited && !short_run.lower && short_run.candidate.empty());
  CHECK(short_run.work <= short_run.work_limit && short_run.work == work.used - before);
  CHECK(work.stop == topology_bound_stop::none && err.code == errc::none);
  auto replay = [&]() {
    err = {};
    frame checked{memory};
    const string_view bytes{reinterpret_cast<const char*>(out.candidate.data()), out.candidate.size()};
    if (!checked.read(bytes, "S", memory, work, err)) return false;
    bool complete{};
    uint64_t lower{};
    return checked.header.find("proof_version") == "6" &&
           check_hybrid(checked, input, structure, weights, memory, work, lower, complete, err, nullptr) &&
           complete && lower == 10;
  };
  CHECK(replay());
  // Completing the boxes but running out during publication must not
  // lose that work. The next invocation rechecks every leaf from zero.
  branch_report emit{memory};
  emit.save_checkpoint = true;
  CHECK(branch_hybrid(start, old, recipe, bank, 9, memory, work, emit, err));
  CHECK(emit.proved && emit.checkpoint.empty());
  emit.work_limit = emit.work - 1;
  CHECK(branch_hybrid(start, old, recipe, bank, 9, memory, work, emit, err));
  CHECK(emit.limited && !emit.checkpoint.empty() && !emit.proved && emit.candidate.empty());
  emit.work_limit = full;
  emit.prior = emit.checkpoint.data();
  emit.prior_size = emit.checkpoint.size();
  CHECK(branch_hybrid(start, old, recipe, bank, 9, memory, work, emit, err));
  CHECK(emit.proved && !emit.nodes && emit.reused_leaves == out.leaves);
  CHECK(emit.candidate.size() == out.candidate.size() &&
        !__builtin_memcmp(emit.candidate.data(), out.candidate.data(), out.candidate.size()));
  if (!cut) {
    out.nodes_limit = 1;
    out.save_checkpoint = true;
    for (size_t step = 0; step < 3; ++step) {
      out.prior = out.checkpoint.data();
      out.prior_size = out.checkpoint.size();
      CHECK(branch_hybrid(start, old, recipe, bank, 9, memory, work, out, err));
      CHECK(out.nodes == 1 && out.proved == (step == 2));
      if (!out.proved) CHECK(out.limited && !out.lower && out.candidate.empty() && !out.checkpoint.empty());
    }
    CHECK(out.reused_splits == 1 && out.reused_leaves == 1 && replay());
    out.nodes_limit = 3;
    out.reuse_basis = true;
    CHECK(branch_hybrid(start, old, recipe, bank, 9, memory, work, out, err));
    CHECK(out.proved && out.sibling_restores == 1 && replay());
    out.paired_basis = true;
    CHECK(branch_hybrid(start, old, recipe, bank, 9, memory, work, out, err));
    CHECK(out.proved && out.paired_attempts == 1 && out.paired_both_closed == 1 && replay());
    out.paired_basis = false;
    out.strong = true;
    out.nodes_limit = 8;
    CHECK(branch_hybrid(start, old, recipe, bank, 9, memory, work, out, err));
    CHECK(out.proved && out.experiments.retained_closed == 2 && replay());
    // Both fractional sides admit exact residual certificates at the
    // first basis breakpoints. Neither child needs a fresh simplex fit.
    hybrid_repack fit{memory};
    hybrid_carry source{memory};
    CHECK(repack_hybrid(bank, memory, work, fit, err, {}, 4096, nullptr, false, nullptr, &source,
                        bank.rows.size(), true));
    for (unsigned strong = 0; strong <= 1; ++strong) {
      out.strong = strong;
      out.propagate = true;
      out.reuse_basis = false;
      out.nodes_limit = 1;
      out.seed = &source;
      CHECK(branch_hybrid(start, old, recipe, bank, 9, memory, work, out, err));
      CHECK(out.proved && out.nodes == 1 && out.proof_leaves == 2 && replay());
      CHECK(out.experiments.fixing.payments == 2 && out.experiments.fixing.closed == 2);
      CHECK(!out.experiments.trials && !out.experiments.retained_closed);
    }
  }
  const string_view bytes{reinterpret_cast<const char*>(out.candidate.data()), out.candidate.size()};
  const auto field = bytes.find(" kind=leaf d=");
  CHECK(field != string_view::npos);
  out.candidate[field + 13] = '9';
  CHECK(!replay());
}

} // namespace

int main() {
  mixed();
  limits();
  continuation();
  reserved_time();
  basis_transfer();
  sibling_basis();
  paired_basis();
  strong_branching();
  challengers();
  shifted_cuts();
  revalidation();
  codec();
  untrusted();
  price_fixing();
  signed_fixing();
  fixing_tree();
  signed_box_oracle();
  graph_oracle();
  encode(false);
  encode(true);
}
