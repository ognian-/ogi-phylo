#include "radius_spr_walk_fixture.hpp"
#include <ogi_phylo/radius_spr_walk.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace wt = radius_walk_test;
namespace fc = final_context_test;
namespace {
int failures{};
constexpr radius_spr_walk_options old_four_field_options{3,64,3,2718};
static_assert(!old_four_field_options.accept_threshold && !old_four_field_options.worsening_budget);
void check(bool good, int line) {
  if (!good) { fprintf(stderr, "budgeted walk assertion at %d\n", line); ++failures; }
}
#define CHECK(v) check(bool(v), __LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false, __LINE__); return; } } while (false)
load_options budget_options(memory_budget& m, storage_backend pool, genome_mode mode) {
  return {.memory=&m, .storage=pool, .genomes=mode, .workers=1, .max_nodes=160, .max_edges=640};
}
// Six literal taxa, not a production-sampled topology: ((a,b,e),(c,d,f)).
// Site1 separates AAA/CCC groups; site2 is C at EVERY real node and leaf,
// against reference UA A. Baseline=2 and UA=1; UA can change on other trees.
bool budget_fixture(graph& out, const load_options& o, error& err) {
  fc::model m{}; m.nodes = 10;
  for (unsigned n = 1; n < 10; ++n) m.state[n][1] = 1;
  m.state[3][0] = m.state[7][0] = m.state[8][0] = m.state[9][0] = 1;
  constexpr uint8_t names[]{'a','b','e','c','d','f'};
  for (unsigned i = 0; i < 6; ++i) m.name[4+i] = names[i];
  fc::add(m, 0, 1, 0, -0.0f); fc::add(m, 1, 2, 0, 3); fc::add(m, 1, 3, 1, 4);
  for (unsigned i = 0; i < 3; ++i) {
    fc::add(m, 2, 4+i, i, float(5+i)); fc::add(m, 3, 7+i, i, float(8+i));
  }
  return fc::emit(m, out, o, err);
}
struct predicted_step {
  wt::step scan{};
  uint64_t spent_before{}, spent_after{}, delta{};
  bool blocked{}, query_guard{};
};
struct predicted_walk {
  predicted_step steps[3]{};
  uint64_t attempted{}, completed{}, accepted{}, profitable{}, neutral{}, worsening{}, spent{};
  uint64_t pairs{}, invalid{}, scored{}, queries{}, improving{}, ties{}, worse{}, draws{};
  uint64_t initial_score{}, initial_ua{}, score{}, ua{}, initial_rng{}, final_rng{};
  bool complete{}, blocked{}, no_eligible{};
};
// Independent ordered-topology/four-state oracle. Reuse only the OLD test's
// tiny mathematical model and SplitMix arithmetic, never a kernel/scorer call.
bool budget_predict(wt::model& m, uint64_t id, uint64_t cap, uint64_t count,
                    uint64_t threshold, uint64_t budget, predicted_walk& out,
                    uint64_t live_cap = wt::capacity) {
  if (!count || count > 3) return false;
  out = {}; uint64_t rng = wt::keyed(2718, id); out.initial_rng = rng;
  for (uint64_t s = 0; s < count; ++s) {
    auto& step = out.steps[s]; auto& x = step.scan;
    x.initial_rng = rng; x.initial_nodes = m.slots; x.initial_edges = m.edge_slots;
    int32_t assigned[wt::capacity][3]{};
    if (!m.score(x.baseline, x.ua, assigned)) return false;
    if (!s) { out.initial_score = x.baseline; out.initial_ua = x.ua; }
    x.best_score = x.baseline; x.best_ua = x.ua;
    size_t total{}; if (!m.enumerate(3, x.pairs, total)) return false;
    x.complete = total <= cap; x.count = total < cap ? total : cap;
    uint64_t eligible[wt::pair_capacity]{}, eligible_count{};
    for (uint64_t c = 0; c < x.count; ++c) {
      const auto& p = x.pairs[c];
      if (!p.valid) { ++x.invalid; continue; }
      const auto before = m; m.apply(p.src, p.dst);
      const auto nodes = m.slots, edges = m.edge_slots, live = m.count;
      m = before; m.slots = nodes; m.edge_slots = edges;
      if (live > live_cap) { x.count = c+1; x.complete = false; step.query_guard = true; break; }
      ++x.scored;
      if (p.score < x.baseline) ++x.improving;
      else if (p.score == x.baseline) ++x.ties;
      else ++x.worse;
      if (p.score <= x.baseline || p.score-x.baseline <= threshold) eligible[eligible_count++] = c;
      if (p.score < x.best_score || (x.best != wt::none && p.score == x.best_score &&
          (p.src < x.pairs[x.best].src || (p.src == x.pairs[x.best].src && p.dst < x.pairs[x.best].dst)))) {
        x.best = c; x.best_score = p.score; x.best_ua = p.ua;
      }
    }
    x.scan_nodes = m.slots; x.scan_edges = m.edge_slots;
    step.spent_before = step.spent_after = out.spent;
    if (x.complete) {
      x.eligible = eligible_count;
      if (eligible_count) {
        x.ordinal = wt::choose(rng, eligible_count, x.draws); x.chosen = eligible[x.ordinal];
        const auto& p = x.pairs[x.chosen]; step.delta = p.score > x.baseline ? p.score-x.baseline : 0;
        if (step.delta > budget-out.spent) { step.blocked = out.blocked = true; }
        else {
          x.move = m.apply(p.src, p.dst); x.committed = true;
          out.spent += step.delta; step.spent_after = out.spent;
          ++out.accepted;
          if (p.score < x.baseline) ++out.profitable;
          else if (p.score == x.baseline) ++out.neutral;
          else ++out.worsening;
        }
      } else out.no_eligible = true;
      ++out.completed;
    }
    ++out.attempted; out.pairs += x.count; out.invalid += x.invalid; out.scored += x.scored;
    out.queries += 1+x.scored; out.improving += x.improving; out.ties += x.ties; out.worse += x.worse; out.draws += x.draws;
    out.score = x.committed ? x.pairs[x.chosen].score : x.baseline;
    out.ua = x.committed ? x.pairs[x.chosen].ua : x.ua;
    x.final_rng = out.final_rng = rng; x.final_nodes = m.slots; x.final_edges = m.edge_slots;
    if (!x.complete) return true;
    if (step.blocked || out.no_eligible) break;
  }
  out.complete = true; return true;
}
radius_spr_walk_job budget_job(working_tree& tree, memory_budget& score,
                              radius_spr_candidate* candidates, radius_spr_walk_step* steps,
                              storage_backend pool, genome_mode mode, uint64_t id,
                              uint64_t cap, uint64_t count, uint64_t threshold, uint64_t budget) {
  return {.id=id, .working=&tree, .memory=&score, .options=budget_options(score, pool, mode),
    .algorithm={2,8,1000000}, .operation={3,cap,count,2718,threshold,budget},
    .candidates=candidates, .candidate_capacity=64, .steps=steps, .step_capacity=3};
}
bool budget_live(const working_tree& tree, const wt::model& m) {
  if (!tree.usable() || tree.trial_pending() || tree.node_slots() != m.slots || tree.edge_slots() != m.edge_slots ||
      tree.live_node_count() != m.count || tree.live_edge_count()+1 != m.count) return false;
  for (uint64_t n = 0; n < m.slots; ++n) {
    const auto& a = tree.node_at(n); const auto& b = m.nodes[n];
    if (a.active != b.active) return false; if (!a.active) continue;
    if (a.kind != b.kind || a.child_count != b.degree || (n != m.root && a.parent_edge != b.incoming)) return false;
    auto e = a.first_child;
    for (uint64_t c = 0; c < b.degree; ++c) {
      if (e == spr_no_id || tree.edge_at(e).child != b.children[c]) return false; e = tree.edge_at(e).next;
    }
    if (e != spr_no_id) return false;
  }
  for (uint64_t e = 0; e < m.edge_slots; ++e) {
    const auto& a = tree.edge_at(e); const auto& b = m.edges[e];
    if (a.active != b.active || (a.active && (a.parent != b.parent || a.child != b.child || fc::bits(a.weight) != fc::bits(b.weight)))) return false;
  }
  return true;
}
void budget_compare(const radius_spr_walk_job& job, const wt::model& final, const predicted_walk& expected) {
  const auto& r = job.report;
  CHECK(r.attempted && r.score_known && !r.cancelled && r.attempted_steps == expected.attempted &&
    r.completed_steps == expected.completed && r.accepted_steps == expected.accepted && r.profitable_commits == expected.profitable &&
    r.neutral_commits == expected.neutral && r.worsening_commits == expected.worsening && r.worsening_spent == expected.spent &&
    r.worsening_budget_exhausted == expected.blocked && r.no_eligible == expected.no_eligible &&
    r.step_limit_reached == (expected.complete && !expected.blocked && !expected.no_eligible));
  CHECK(r.initial_score == expected.initial_score && r.initial_ua_score == expected.initial_ua && r.score == expected.score &&
    r.ua_score == expected.ua && r.pairs == expected.pairs && r.invalid_pairs == expected.invalid && r.scored_pairs == expected.scored &&
    r.query_count == expected.queries && r.improving == expected.improving && r.ties == expected.ties && r.worse == expected.worse &&
    r.rng_draws == expected.draws && r.initial_rng_state == expected.initial_rng && r.final_rng_state == expected.final_rng &&
    budget_live(*job.working, final) && job.status == (expected.complete ? sampling_job_status::succeeded : sampling_job_status::failed));
  for (uint64_t i = 0; i < expected.attempted; ++i) {
    const auto& a = job.steps[i]; const auto& p = expected.steps[i]; const auto& s = p.scan;
    CHECK(a.attempted && a.completed == s.complete && a.selected == (s.chosen != wt::none) && a.committed == s.committed &&
      a.budget_blocked == p.blocked && a.worsening_delta == p.delta && a.worsening_spent_before == p.spent_before &&
      a.worsening_spent_after == p.spent_after && a.eligible == s.eligible && a.chosen_index == s.chosen &&
      a.chosen_ordinal == s.ordinal && a.initial_rng_state == s.initial_rng && a.final_rng_state == s.final_rng && a.rng_draws == s.draws);
    CHECK(a.scan.baseline_scored && a.scan.complete == s.complete && a.scan.baseline_score == s.baseline && a.scan.baseline_ua_score == s.ua &&
      a.scan.pairs == s.count && a.scan.scored_pairs == s.scored && a.scan.invalid_pairs == s.invalid && a.scan.query_count == 1+s.scored &&
      a.scan.node_slots == s.scan_nodes && a.scan.edge_slots == s.scan_edges && !a.scan.selected && !a.scan.committed);
    if (s.chosen != wt::none) {
      const auto& c = s.pairs[s.chosen];
      CHECK(a.src == c.src && a.dst == c.dst && a.lca == c.lca && a.chosen_score == c.score && a.chosen_ua_score == c.ua);
      if (s.committed) CHECK(a.move.new_parent == s.move.new_parent && a.move.suppressed == s.move.suppressed);
    }
    if (p.blocked) CHECK(a.problem == errc::none && !a.move.new_count && !a.replay_ns && !a.validation_ns);
  }
  const auto& last = expected.steps[expected.attempted-1];
  CHECK(r.blocked_worsening == (last.blocked ? last.delta : 0) && r.last.budget_blocked == last.blocked &&
    r.last.worsening_spent_after == last.spent_after && r.last.chosen_index == last.scan.chosen);
  for (uint64_t i = expected.attempted; i < job.operation.max_steps; ++i) CHECK(!job.steps[i].attempted);
  // Every attempted native scan record is retained, including invalid/no-op
  // pairs and the valid-but-unscored graph-cap failure.
  for (uint64_t i = 0; i < last.scan.count; ++i) {
    const auto& a = job.candidates[i]; const auto& b = last.scan.pairs[i];
    const bool guard = last.query_guard && i+1 == last.scan.count;
    CHECK(a.attempted && a.src == b.src && a.dst == b.dst && a.lca == b.lca && a.valid == b.valid && a.scored == (b.valid && !guard));
    if (a.scored) CHECK(a.score == b.score && a.ua_score == b.ua);
  }
}
void budget_literals(const predicted_walk& t, const wt::model& final, uint64_t id, uint64_t budget, uint64_t threshold) {
  if (threshold != 1) return;
  const auto& first = t.steps[0].scan;
  CHECK(first.count == 44 && first.scored == 42 && first.invalid == 2 && first.ties == 18 && first.worse == 24 && first.eligible == 42 &&
    t.initial_score == 2 && t.initial_ua == 1);
  if (id == 12) {
    CHECK(first.chosen == 17 && first.ordinal == 15 && first.pairs[17].src == 5 && first.pairs[17].dst == 7 &&
      first.pairs[17].lca == 1 && first.pairs[17].score == 3 && first.pairs[17].ua == 1 &&
      first.final_rng == 5102300842184318010ULL);
    if (!budget) CHECK(t.blocked && !t.accepted && !t.spent && t.score == 2 && t.draws == 1 && final.slots == 52 && final.edge_slots == 141);
    if (budget == 1 && t.complete && t.attempted == 3) {
      CHECK(t.blocked && t.accepted == 2 && t.worsening == 1 && t.neutral == 1 && t.spent == 1 && t.score == 3 &&
        t.steps[2].scan.chosen == 27 && t.steps[2].scan.pairs[27].score == 4 && final.slots == 134 && final.edge_slots == 430);
    }
  }
  if (id == 4 && t.complete && t.attempted == 3) {
    constexpr uint64_t pairs[]{44,40,50}, valid[]{42,34,40}, chosen[]{22,35,25}, src[]{6,9,6}, dst[]{3,6,2},
      lca[]{1,52,1}, score[]{2,3,2}, slots[]{53,88,129}, edges[]{144,271,435};
    for (unsigned i = 0; i < 3; ++i) {
      const auto& s = t.steps[i].scan; const auto& p = s.pairs[s.chosen];
      CHECK(s.count == pairs[i] && s.scored == valid[i] && s.chosen == chosen[i] && p.src == src[i] && p.dst == dst[i] &&
        p.lca == lca[i] && p.score == score[i] && p.ua == 1 && s.final_nodes == slots[i] && s.final_edges == edges[i]);
    }
    CHECK(t.spent == 1 && t.worsening == 1 && t.profitable == 1 && t.neutral == 1 && t.score == t.initial_score &&
      t.queries == 119 && t.draws == 3 && !t.blocked);
  }
}
void budget_science(storage_backend pool, genome_mode mode, uint64_t id, uint64_t count,
                    uint64_t threshold, uint64_t budget, uint64_t cap = 64, uint64_t live_cap = wt::capacity) {
  memory_budget output_memory{32 * wt::mib}, scratch{16 * wt::mib}; graph output{}; error err{}; uint64_t endpoint{}, ua{};
  {
    memory_budget source_memory{32 * wt::mib}, work{32 * wt::mib}, score{16 * wt::mib}; graph source{};
    REQUIRE(budget_fixture(source, budget_options(source_memory, pool, mode), err));
    wt::model initial{}; REQUIRE(initial.initialize(source)); auto final = initial; predicted_walk expected{};
    REQUIRE(budget_predict(final, id, cap, count, threshold, budget, expected, live_cap));
    budget_literals(expected, final, id, budget, threshold);
    if (!threshold) {
      auto old_model = initial; wt::transcript old{}; REQUIRE(wt::predict(old_model, 2718, id, 3, cap, count, old));
      CHECK(old.score == expected.score && old.ua == expected.ua && old.final_rng == expected.final_rng && old.draws == expected.draws &&
        old_model.slots == final.slots && old_model.edge_slots == final.edge_slots && old.accepted == expected.accepted);
    }
    working_tree tree{}; REQUIRE(tree.initialize(source, budget_options(work, pool, mode), err, {256}));
    const spr_node* nodes[10]{}; const spr_edge* edges[9]{};
    for (unsigned i = 0; i < 10; ++i) nodes[i] = &tree.node_at(i);
    for (unsigned i = 0; i < 9; ++i) edges[i] = &tree.edge_at(i);
    fitch_test::frozen frozen{source}; radius_spr_candidate candidates[64]{}; radius_spr_walk_step steps[3]{};
    auto job = budget_job(tree, score, candidates, steps, pool, mode, id, cap, count, threshold, budget);
    if (!threshold && !budget) job.operation = {3,cap,count,2718}; // Actual legacy initializer, not merely equivalent six fields.
    job.options.max_nodes = live_cap;
    CHECK(run_radius_spr_walk(job) == expected.complete); budget_compare(job, final, expected);
    CHECK(frozen.unchanged(source) && !score.current() && tree.metrics.trial_committed == expected.accepted &&
      tree.metrics.trial_rolled_back == expected.scored + uint64_t(expected.steps[expected.attempted-1].query_guard));
    for (unsigned i = 0; i < 10; ++i) CHECK(nodes[i] == &tree.node_at(i));
    for (unsigned i = 0; i < 9; ++i) CHECK(edges[i] == &tree.edge_at(i));
    {
      graph projection{};
      working_fitch_job assignment{.id=id, .input=&tree, .memory=&output_memory, .options=budget_options(output_memory, pool, mode),
        .algorithm={2,8,1000000}, .mode=working_fitch_mode::compact_snapshot, .projection=&projection, .output=&output};
      REQUIRE(run_working_fitch(assignment));
      CHECK(frozen.unchanged(source) && assignment.score == expected.score && assignment.ua_score == expected.ua && wt::exact_output(source, final, output));
      endpoint = expected.score; ua = expected.ua;
    }
  }
  CHECK(output.finalized && output.mutations.size() == endpoint && validate_semantics(output, budget_options(scratch, pool, mode), err));
  uint64_t actual_ua{};
  for (uint64_t i = 0; i < output.edges.size(); ++i) {
    const auto& e = output.edges[i]; if (e.parent == output.root) actual_ua += e.mutation_count;
  }
  CHECK(actual_ua == ua);
}
void budget_failures() {
  for (unsigned variant = 0; variant < 4; ++variant) {
    memory_budget source_memory{32 * wt::mib}, work{32 * wt::mib}, score{variant == 1 ? 1u : 16 * wt::mib};
    graph source{}; error err{}; const auto pool = storage_backend::chain; const auto mode = genome_mode::shared;
    REQUIRE(budget_fixture(source, budget_options(source_memory, pool, mode), err));
    working_tree tree{}; REQUIRE(tree.initialize(source, budget_options(work, pool, mode), err, {256}));
    fitch_test::frozen frozen{source}; radius_spr_candidate candidates[64]{}; radius_spr_walk_step steps[3]{};
    auto job = budget_job(tree, score, candidates, steps, pool, mode, 12, 64, 3, 1, 1);
    ogi::stop_source stop{};
    if (!variant) REQUIRE(stop.request_stop());
    if (variant == 2) job.step_capacity = __SIZE_MAX__;
    if (variant == 3) job.steps = reinterpret_cast<radius_spr_walk_step*>(candidates);
    uint8_t cb[sizeof candidates]{}, sb[sizeof steps]{}; memcpy(cb, candidates, sizeof candidates); memcpy(sb, steps, sizeof steps);
    CHECK(!run_radius_spr_walk(job, stop.get_token()) && !tree.trial_pending() && !score.current() && frozen.unchanged(source) &&
      !job.report.accepted_steps && !job.report.worsening_spent && !job.report.worsening_commits && !job.report.worsening_budget_exhausted);
    if (variant >= 2) CHECK(!job.report.attempted && !memcmp(cb, candidates, sizeof candidates) && !memcmp(sb, steps, sizeof steps));
    else CHECK(job.report.attempted && !job.report.score_known && !job.report.rng_draws && !job.report.last.selected &&
      job.report.query_count == uint64_t(variant == 1) && job.status == (variant ? sampling_job_status::failed : sampling_job_status::cancelled));
  }
  // No eligible records is distinct from a selected but unaffordable choice.
  memory_budget source_memory{32 * wt::mib}, work{32 * wt::mib}, score{16 * wt::mib}; graph source{}; error err{};
  REQUIRE(radius_test::fixture(source, budget_options(source_memory, storage_backend::chain, genome_mode::shared), err, 1));
  working_tree tree{}; REQUIRE(tree.initialize(source, budget_options(work, storage_backend::chain, genome_mode::shared), err, {256}));
  radius_spr_candidate candidates[64]{}; radius_spr_walk_step steps[3]{};
  auto job = budget_job(tree, score, candidates, steps, storage_backend::chain, genome_mode::shared, 12, 4, 1, 1, 0);
  job.operation.radius = 1; REQUIRE(run_radius_spr_walk(job));
  CHECK(job.report.no_eligible && !job.report.worsening_budget_exhausted && !job.report.step_limit_reached &&
    !job.report.accepted_steps && !job.report.rng_draws && !steps[0].selected && !steps[0].budget_blocked);
}
void budget_batch(storage_backend pool, uint32_t workers, bool fail_one) {
  memory_budget source_memory{32 * wt::mib}, controller{16 * wt::mib}; graph source{}; error err{};
  REQUIRE(budget_fixture(source, budget_options(source_memory, pool, genome_mode::shared), err));
  memory_budget work[4]{memory_budget{32*wt::mib},memory_budget{32*wt::mib},memory_budget{32*wt::mib},memory_budget{32*wt::mib}},
    score[4]{memory_budget{16*wt::mib},memory_budget{16*wt::mib},memory_budget{16*wt::mib},memory_budget{16*wt::mib}};
  working_tree trees[4]{}; radius_spr_candidate candidates[4][64]{}; radius_spr_walk_step steps[4][3]{}; radius_spr_walk_job jobs[4]{};
  constexpr uint64_t ids[]{4,12,0,3}, counts[]{3,1,2,3}, threshold[]{1,1,0,1}, budget[]{1,0,0,1};
  for (unsigned i = 0; i < 4; ++i) {
    REQUIRE(trees[i].initialize(source, budget_options(work[i], pool, genome_mode::shared), err, {256}));
    jobs[i] = budget_job(trees[i], score[i], candidates[i], steps[i], pool, genome_mode::shared, ids[i], fail_one && !i ? 44 : 64,
      counts[i], threshold[i], budget[i]);
  }
  fitch_test::frozen frozen{source}; sampling_spr_batch_metrics report{};
  {
    sampling_executor executor{}; REQUIRE(executor.initialize(4, {.memory=&controller, .workers=workers, .aggregate_owned_bytes=uint64_t{1}<<30}, err));
    const auto saved = jobs[1]; jobs[1].steps = steps[0];
    uint8_t bytes[sizeof jobs]{}, cb[sizeof candidates]{}, sb[sizeof steps]{};
    memcpy(bytes, jobs, sizeof jobs); memcpy(cb, candidates, sizeof candidates); memcpy(sb, steps, sizeof steps);
    CHECK(!executor.run_radius_spr_walk(jobs, 4, report, err) && !memcmp(bytes, jobs, sizeof jobs) &&
      !memcmp(cb, candidates, sizeof candidates) && !memcmp(sb, steps, sizeof steps)); jobs[1] = saved;
    uint64_t admission{}, rejected{}; REQUIRE(radius_spr_walk_detail::check_jobs(jobs, 4, &controller, uint64_t{1}<<30, admission, err));
    CHECK(admission == controller.current()+source_memory.current()+4*(work[0].limit()+score[0].limit()) &&
      !radius_spr_walk_detail::check_jobs(jobs, 4, &controller, admission-1, rejected, err));
    CHECK(executor.run_radius_spr_walk(jobs, 4, report, err) == !fail_one && report.started && report.submitted == 4 &&
      report.succeeded == (fail_one ? 3u : 4u) && report.failed == uint64_t(fail_one) && !report.cancelled &&
      report.workers_requested == workers && report.workers_used == workers && frozen.unchanged(source));
    uint64_t queries{}, accepted{}, spent{}, allocations{}, copies{}, work_peaks{};
    for (unsigned i = 0; i < 4; ++i) {
      wt::model m{}; REQUIRE(m.initialize(source)); predicted_walk expected{};
      REQUIRE(budget_predict(m, ids[i], fail_one && !i ? 44 : 64, counts[i], threshold[i], budget[i], expected));
      budget_compare(jobs[i], m, expected); CHECK(!score[i].current());
      queries += jobs[i].report.query_count; accepted += jobs[i].report.accepted_steps; spent += jobs[i].report.worsening_spent;
      allocations += jobs[i].report.allocation_delta; copies += jobs[i].report.copy_delta; work_peaks += work[i].peak();
    }
    printf("budgeted_walk_batch workers=%u jobs=4 mixed=%u queries=%llu commits=%llu spent=%llu allocations=%llu copy_bytes=%llu work_peak_sum=%llu batch_ns=%llu\n",
      workers, unsigned(fail_one), (unsigned long long)queries, (unsigned long long)accepted, (unsigned long long)spent,
      (unsigned long long)allocations, (unsigned long long)copies, (unsigned long long)work_peaks, (unsigned long long)report.total_ns);
  }
  CHECK(!controller.current());
}
} // namespace
int main() {
  budget_science(storage_backend::chain, genome_mode::shared, 12, 1, 1, 0);
  budget_science(storage_backend::chain, genome_mode::shared, 12, 1, 1, 1);
  budget_science(storage_backend::chain, genome_mode::shared, 12, 3, 1, 1);
  budget_science(storage_backend::chain, genome_mode::shared, 4, 3, 1, 1);
  budget_science(storage_backend::cdra, genome_mode::copied, 4, 3, 1, 1);
  budget_science(storage_backend::cdra, genome_mode::shared, 12, 1, 1, 0);
  budget_science(storage_backend::chain, genome_mode::copied, 4, 3, 0, 0);
  budget_science(storage_backend::chain, genome_mode::shared, 4, 3, 0, __UINT64_MAX__);
  budget_science(storage_backend::chain, genome_mode::shared, 4, 3, __UINT64_MAX__, __UINT64_MAX__);
  budget_science(storage_backend::chain, genome_mode::shared, 12, 3, 1, 2, 44);
  budget_science(storage_backend::chain, genome_mode::shared, 12, 3, 1, 2, 64, 11);
  budget_failures(); budget_batch(storage_backend::chain, 1, false); budget_batch(storage_backend::cdra, 4, false);
  budget_batch(storage_backend::chain, 4, true); return failures ? 1 : 0;
}
