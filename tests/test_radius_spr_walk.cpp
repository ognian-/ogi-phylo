#include "radius_spr_walk_fixture.hpp"
#include <ogi_phylo/radius_spr_walk.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace wt = radius_walk_test;
namespace rt = radius_test;
namespace ct = collect_test;
namespace nt = neutral_collect_test;
namespace {
int failures{};
void check(bool value, int line) {
  if (!value) {
    fprintf(stderr, "radius walk assertion at %d\n", line);
    ++failures;
  }
}
#define CHECK(v) check(bool(v), __LINE__)
#define REQUIRE(v)                                                             \
  do {                                                                         \
    if (!(v)) {                                                                \
      check(false, __LINE__);                                                  \
      return;                                                                  \
    }                                                                          \
  } while (false)
load_options options(memory_budget &m, storage_backend pool, genome_mode mode,
                     const graph *source = nullptr) {
  load_options out{.memory = &m,
                   .storage = pool,
                   .genomes = mode,
                   .workers = 1,
                   .max_nodes = 160,
                   .max_edges = 640};
  if (source)
    out.root_boundary = {&source->genome_storage,
                         source->nodes[source->root].genome};
  return out;
}
radius_spr_walk_job job(working_tree &tree, memory_budget &score,
                        radius_spr_candidate *candidates,
                        radius_spr_walk_step *steps, storage_backend pool,
                        genome_mode mode, uint64_t radius, uint64_t cap,
                        uint64_t count, uint64_t id = 12) {
  return {.id = id,
          .working = &tree,
          .memory = &score,
          .options = options(score, pool, mode),
          .algorithm = {2, 8, 1000000},
          .operation = {radius, cap, count, 2718},
          .candidates = candidates,
          .candidate_capacity = 32,
          .steps = steps,
          .step_capacity = 4};
}
bool live(const working_tree &tree, const wt::model &m) {
  if (!tree.usable() || tree.trial_pending() || tree.node_slots() != m.slots ||
      tree.edge_slots() != m.edge_slots || tree.live_node_count() != m.count ||
      tree.live_edge_count() + 1 != m.count || tree.root() != m.root)
    return false;
  const auto *source = tree.source();
  if (!source)
    return false;
  for (uint64_t n = 0; n < m.slots; ++n) {
    const auto &a = tree.node_at(n);
    const auto &b = m.nodes[n];
    if (a.active != b.active)
      return false;
    if (!a.active)
      continue;
    if (a.kind != b.kind || a.child_count != b.degree ||
        (n != m.root && a.parent_edge != b.incoming))
      return false;
    auto e = a.first_child;
    for (uint64_t c = 0; c < b.degree; ++c) {
      if (e == spr_no_id || tree.edge_at(e).child != b.children[c])
        return false;
      e = tree.edge_at(e).next;
    }
    if (e != spr_no_id)
      return false;
    for (unsigned p = 0; p < 3; ++p) {
      int32_t actual{};
      genome_entry entry{};
      auto cursor = source->genome_storage.begin(a.genome);
      while (source->genome_storage.next(cursor, entry))
        if (entry.position == int32_t(p + 1))
          actual = entry.base;
      if (actual != b.bases[p])
        return false;
    }
  }
  for (uint64_t e = 0; e < m.edge_slots; ++e) {
    const auto &a = tree.edge_at(e);
    const auto &b = m.edges[e];
    if (a.active != b.active)
      return false;
    if (a.active) {
      uint32_t x{}, y{};
      memcpy(&x, &a.weight, 4);
      memcpy(&y, &b.weight, 4);
      if (a.parent != b.parent || a.child != b.child || x != y)
        return false;
    }
  }
  return true;
}
void step(const radius_spr_walk_step &actual, const wt::step &p) {
  const auto &r = actual.scan;
  CHECK(actual.attempted && actual.completed == p.complete &&
        actual.selected == p.committed && actual.committed == p.committed &&
        !actual.cancelled && actual.eligible == (p.complete ? p.eligible : 0) &&
        actual.chosen_index == p.chosen && actual.chosen_ordinal == p.ordinal &&
        actual.initial_rng_state == p.initial_rng &&
        actual.final_rng_state == p.final_rng && actual.rng_draws == p.draws);
  CHECK(r.attempted && r.baseline_scored && r.complete == p.complete &&
        r.incomplete == !p.complete && !r.selected && !r.committed &&
        !r.cancelled && r.baseline_score == p.baseline &&
        r.baseline_ua_score == p.ua && r.score == p.baseline &&
        r.ua_score == p.ua && r.best_score == p.best_score &&
        r.best_ua_score == p.best_ua && r.best_index == p.best &&
        r.pairs == p.count && r.invalid_pairs == p.invalid &&
        r.scored_pairs == p.scored && r.improving == p.improving &&
        r.ties == p.ties && r.worse == p.worse &&
        r.query_count == 1 + p.scored &&
        r.initial_node_slots == p.initial_nodes &&
        r.initial_edge_slots == p.initial_edges &&
        r.node_slots == p.scan_nodes && r.edge_slots == p.scan_edges);
  if (p.best != wt::none)
    CHECK(r.src == p.pairs[p.best].src && r.dst == p.pairs[p.best].dst &&
          r.lca == p.pairs[p.best].lca);
  else
    CHECK(r.src == spr_no_id && r.dst == spr_no_id && r.lca == spr_no_id);
  if (p.committed) {
    const auto &e = p.pairs[p.chosen];
    CHECK(actual.src == e.src && actual.dst == e.dst && actual.lca == e.lca &&
          actual.chosen_score == e.score && actual.chosen_ua_score == e.ua &&
          actual.move.new_parent == p.move.new_parent &&
          actual.move.suppressed == p.move.suppressed &&
          actual.problem == errc::none);
  } else
    CHECK(actual.src == spr_no_id && actual.dst == spr_no_id &&
          actual.problem == (p.complete ? errc::none : errc::resource_limit));
}
void compare(const radius_spr_walk_job &actual, const wt::transcript &t,
             const wt::model &initial, const wt::model &final) {
  const auto &r = actual.report;
  CHECK(r.attempted && r.score_known && !r.cancelled &&
        r.no_eligible == t.no_eligible &&
        r.step_limit_reached == (t.complete && !t.no_eligible) &&
        r.attempted_steps == t.attempted && r.completed_steps == t.completed &&
        r.accepted_steps == t.accepted &&
        r.profitable_commits == t.profitable &&
        r.neutral_commits == t.neutral && r.initial_score == t.initial_score &&
        r.initial_ua_score == t.initial_ua && r.score == t.score &&
        r.ua_score == t.ua && r.pairs == t.pairs &&
        r.invalid_pairs == t.invalid && r.scored_pairs == t.scored &&
        r.query_count == t.queries && r.improving == t.improving &&
        r.ties == t.ties && r.worse == t.worse &&
        r.initial_rng_state == t.initial_rng &&
        r.final_rng_state == t.final_rng && r.rng_draws == t.draws &&
        r.initial_nodes == initial.count &&
        r.initial_edges + 1 == initial.count &&
        r.initial_node_slots == initial.slots &&
        r.initial_edge_slots == initial.edge_slots &&
        r.live_nodes == final.count && r.live_edges + 1 == final.count &&
        r.node_slots == final.slots && r.edge_slots == final.edge_slots &&
        live(*actual.working, final));
  CHECK(actual.status == (t.complete ? sampling_job_status::succeeded
                                     : sampling_job_status::failed) &&
        actual.problem.code ==
            (t.complete ? errc::none : errc::resource_limit));
  for (uint64_t i = 0; i < t.attempted; ++i)
    step(actual.steps[i], t.steps[i]);
  step(r.last, t.steps[t.attempted - 1]);
  for (uint64_t i = t.attempted; i < actual.operation.max_steps; ++i)
    CHECK(!actual.steps[i].attempted);
  // The reused journal is the LAST step, including invalid/no-op records.
  const auto &last = t.steps[t.attempted - 1];
  auto nodes = last.initial_nodes, edges = last.initial_edges;
  for (uint64_t i = 0; i < last.count; ++i) {
    const auto &p = last.pairs[i];
    const auto &a = actual.candidates[i];
    if (p.valid) {
      ++nodes;
      edges += 4;
    } // Scientific cases here are binary.
    CHECK(a.attempted && a.src == p.src && a.dst == p.dst && a.lca == p.lca &&
          a.valid == p.valid && a.scored == p.valid &&
          a.problem == (p.valid ? errc::none : errc::invalid_graph) &&
          a.node_slots == nodes && a.edge_slots == edges);
    if (p.valid)
      CHECK(a.score == p.score && a.ua_score == p.ua);
  }
}
enum class source_kind { tiny, rich, stale, profitable };
void science(storage_backend pool, genome_mode mode, source_kind kind,
             bool positive = false, uint64_t id = 12, uint64_t count = 3,
             uint64_t radius = 2, uint64_t cap = 8, bool again = false) {
  memory_budget output_memory{32 * wt::mib}, scratch{32 * wt::mib};
  graph output{};
  error err{};
  uint64_t endpoint{};
  {
    memory_budget source_memory{32 * wt::mib}, work_memory{32 * wt::mib},
        score{16 * wt::mib};
    graph source{};
    if (kind == source_kind::tiny)
      REQUIRE(rt::fixture(source, options(source_memory, pool, mode), err, 1,
                          positive));
    else if (kind == source_kind::profitable)
      REQUIRE(rt::fixture(source, options(source_memory, pool, mode), err, 0));
    else if (kind == source_kind::rich)
      REQUIRE(
          nt::selected_tree(source, options(source_memory, pool, mode), err));
    else
      REQUIRE(
          ct::selected_tree(source, options(source_memory, pool, mode), err));
    wt::model initial{};
    REQUIRE(initial.initialize(source));
    auto final = initial;
    wt::transcript t{};
    REQUIRE(wt::predict(final, 2718, id, radius, cap, count, t));
    if (kind == source_kind::tiny && id == 12 && count == 3)
      CHECK(wt::tiny_literal(t, positive));
    if (kind == source_kind::rich && radius == 3 && count >= 2 && count <= 3)
      CHECK(wt::rich_literal(t, id, count, cap));
    if (kind == source_kind::stale) {
      CHECK(t.steps[0].eligible == 20 && t.steps[0].chosen == 24 &&
            t.steps[0].ordinal == 17 && t.steps[0].pairs[24].src == 8 &&
            t.steps[0].pairs[24].dst == 4 && t.steps[0].pairs[24].lca == 3 &&
            t.steps[0].best_score == 2 && t.score == 4 &&
            final.endpoint() == 5);
    }
    if (kind == source_kind::profitable)
      CHECK(t.initial_score == 2 && t.score == 1 && !t.ua &&
            t.profitable == 1 && !t.neutral && t.steps[0].eligible == 4 &&
            t.steps[0].chosen == 3 && t.steps[0].pairs[3].src == 3 &&
            t.steps[0].pairs[3].dst == 5 && t.queries == 5);
    working_tree tree{};
    REQUIRE(tree.initialize(source, options(work_memory, pool, mode, &source),
                            err, {160}));
    const spr_node *nodes[10]{};
    const spr_edge *edges[9]{};
    for (uint64_t n = 0; n < source.nodes.size(); ++n)
      nodes[n] = &tree.node_at(n);
    for (uint64_t e = 0; e < source.edges.size(); ++e)
      edges[e] = &tree.edge_at(e);
    fitch_test::frozen frozen{source};
    radius_spr_candidate candidates[32]{};
    radius_spr_walk_step steps[4]{};
    auto search =
        job(tree, score, candidates, steps, pool, mode, radius, cap, count, id);
    CHECK(run_radius_spr_walk(search) == t.complete);
    compare(search, t, initial, final);
    CHECK(frozen.unchanged(source) && !score.current() &&
          tree.metrics.trial_committed == t.accepted &&
          tree.metrics.trial_rolled_back == t.scored &&
          tree.metrics.trial_started == t.accepted + t.scored);
    for (uint64_t n = 0; n < source.nodes.size(); ++n)
      CHECK(nodes[n] == &tree.node_at(n));
    for (uint64_t e = 0; e < source.edges.size(); ++e)
      CHECK(edges[e] == &tree.edge_at(e));
    if (kind == source_kind::tiny && count == 3) {
      // A real revisit is still THREE accepted neutral records, not
      // convergence.
      CHECK(final.nodes[final.nodes[final.root].children[0]].degree == 2 &&
            search.report.neutral_commits == 3 && !search.report.no_eligible);
    }
    if (again) {
      const auto before = final;
      wt::transcript next{};
      REQUIRE(wt::predict(final, 2718, id, radius, 32, 1, next));
      tree.metrics = {};
      search =
          job(tree, score, candidates, steps, pool, mode, radius, 32, 1, id);
      CHECK(run_radius_spr_walk(search) == next.complete);
      compare(search, next, before, final);
      CHECK(tree.metrics.trial_committed == next.accepted &&
            tree.metrics.trial_rolled_back == next.scored &&
            frozen.unchanged(source));
    }
    {
      graph projection{};
      working_fitch_job assignment{.id = id,
                                   .input = &tree,
                                   .memory = &output_memory,
                                   .options =
                                       options(output_memory, pool, mode),
                                   .algorithm = {2, 8, 1000000},
                                   .mode = working_fitch_mode::compact_snapshot,
                                   .projection = &projection,
                                   .output = &output};
      REQUIRE(run_working_fitch(assignment));
      // Check frozen ledgers BEFORE independent dense scientific observation.
      CHECK(frozen.unchanged(source) && assignment.score == t.score &&
            assignment.ua_score == t.ua);
      if (kind == source_kind::stale)
        CHECK(assignment.compact.mutations == 5 &&
              output.mutations.size() == 4);
      CHECK(wt::exact_output(source, final, output));
      endpoint = output.mutations.size();
    }
  }
  // Frozen source, cost/scoring owners, all trials and working topology died.
  if (positive) {
    // This survivor has the explicit fixed C boundary, not reference-UA mode.
    auto cursor = output.genome_storage.begin(output.nodes[output.root].genome);
    genome_entry entry{};
    CHECK(output.nodes[output.root].genome.count == 1 &&
          output.genome_storage.next(cursor, entry) && entry.position == 1 &&
          entry.base == 1 && !output.genome_storage.next(cursor, entry));
  }
  CHECK(output.finalized && output.mutations.size() == endpoint &&
        validate_semantics(output,
                           options(scratch, pool, mode, positive ? &output : nullptr), err));
}
void failure(unsigned variant) {
  constexpr auto pool = storage_backend::chain;
  constexpr auto mode = genome_mode::shared;
  memory_budget source_memory{32 * wt::mib}, work_memory{32 * wt::mib},
      score{variant == 0 ? 1 : 16 * wt::mib};
  graph source{};
  error err{};
  REQUIRE(rt::fixture(source, options(source_memory, pool, mode), err,
                      variant >= 2 && variant <= 4 ? 3 : 0));
  wt::model m{};
  REQUIRE(m.initialize(source));
  working_tree tree{};
  REQUIRE(tree.initialize(source, options(work_memory, pool, mode, &source),
                          err, {160}));
  fitch_test::frozen frozen{source};
  radius_spr_candidate candidates[32]{};
  radius_spr_walk_step steps[4]{};
  candidates[0].src = 99;
  steps[0].src = 99;
  auto search = job(tree, score, candidates, steps, pool, mode,
                    variant >= 2 && variant <= 4 ? 1 : 2,
                    variant >= 2 && variant <= 4 ? 12 : 8, 3);
  if (variant == 1)
    search.algorithm.max_node_site_work = 1;
  if (variant == 2)
    search.algorithm.max_node_site_work = 6;
  if (variant == 3)
    search.options.max_nodes = 6;
  if (variant == 4)
    search.options.max_edges = 5;
  ogi::stop_source stop{};
  if (variant == 5)
    REQUIRE(stop.request_stop());
  CHECK(!run_radius_spr_walk(search, stop.get_token()) &&
        !tree.trial_pending() && tree.usable() && !score.current() &&
        frozen.unchanged(source) && search.report.attempted &&
        search.report.attempted_steps == 1 && !search.report.completed_steps &&
        !search.report.accepted_steps && !search.report.rng_draws &&
        search.report.initial_rng_state == wt::keyed(2718, 12) &&
        search.report.final_rng_state == search.report.initial_rng_state &&
        !steps[0].selected);
  if (variant == 5)
    CHECK(search.status == sampling_job_status::cancelled &&
          search.report.cancelled && !search.report.score_known &&
          !search.report.query_count && !search.report.pairs &&
          !candidates[0].attempted);
  else {
    CHECK(search.status == sampling_job_status::failed &&
          search.problem.code == errc::resource_limit);
    if (variant < 2)
      CHECK(!search.report.score_known && search.report.query_count == 1 &&
            !search.report.pairs);
    else {
      ++m.slots;
      m.edge_slots += 3;
      CHECK(search.report.score_known && search.report.pairs == 1 &&
            candidates[0].valid && !candidates[0].scored &&
            tree.metrics.trial_rolled_back == 1 &&
            search.report.query_count == (variant == 2 ? 2u : 1u));
    }
  }
  CHECK(live(tree, m));
}
void guards(unsigned variant) {
  constexpr auto pool = storage_backend::chain;
  constexpr auto mode = genome_mode::shared;
  memory_budget source_memory{32 * wt::mib}, work_memory{32 * wt::mib},
      score{16 * wt::mib}, controller{16 * wt::mib};
  graph source{};
  error err{};
  REQUIRE(nt::selected_tree(source, options(source_memory, pool, mode), err));
  working_tree tree{};
  REQUIRE(
      tree.initialize(source, options(work_memory, pool, mode), err, {160}));
  wt::model m{};
  REQUIRE(m.initialize(source));
  radius_spr_candidate candidates[32]{};
  radius_spr_walk_step steps[4]{};
  candidates[0].src = 71;
  steps[0].src = 81;
  auto search = job(tree, score, candidates, steps, pool, mode, 3, 32, 3);
  if (variant == 0)
    search.operation.max_steps = 0;
  if (variant == 1)
    search.operation.pair_cap = 0;
  if (variant == 2)
    search.operation.radius = 0;
  if (variant == 3)
    search.step_capacity = 2;
  if (variant == 4)
    search.candidate_capacity = 31;
  if (variant == 5)
    search.steps = reinterpret_cast<radius_spr_walk_step *>(candidates);
  if (variant == 6)
    search.steps = reinterpret_cast<radius_spr_walk_step *>(&search);
  if (variant == 7)
    search.step_capacity = __SIZE_MAX__;
  if (variant == 8)
    search.candidate_capacity = __SIZE_MAX__;
  if (variant == 9)
    search.operation.max_steps = search.step_capacity =
        __UINT64_MAX__ / sizeof(radius_spr_walk_step);
  if (variant == 10)
    search.memory = search.options.memory = &source_memory;
  if (variant == 11)
    search.memory = search.options.memory = &work_memory;
  if (variant == 12)
    search.working = reinterpret_cast<working_tree *>(steps);
  if (variant == 13)
    search.candidates = reinterpret_cast<radius_spr_candidate *>(&search);
  if (variant == 14)
    search.leaf_access = static_cast<working_fitch_leaf_access>(99);
  spr_result move{};
  spr_trial_token token{};
  if (variant == 15)
    REQUIRE(tree.begin_trial(2, 4, move, token, err));
  uint8_t jb[sizeof search]{}, cb[sizeof candidates]{}, sb[sizeof steps]{};
  memcpy(jb, &search, sizeof search);
  memcpy(cb, candidates, sizeof candidates);
  memcpy(sb, steps, sizeof steps);
  fitch_test::frozen frozen{source};
  const auto before_work = work_memory.current(),
             before_score = score.current();
  uint64_t admission{};
  CHECK(!radius_spr_walk_detail::check_jobs(
            &search, 1, &controller, uint64_t{1} << 30, admission, err) &&
        !memcmp(jb, &search, sizeof search) &&
        !memcmp(cb, candidates, sizeof candidates) &&
        !memcmp(sb, steps, sizeof steps));
  CHECK(!run_radius_spr_walk(search) &&
        search.status == sampling_job_status::failed &&
        !search.report.attempted &&
        !memcmp(cb, candidates, sizeof candidates) &&
        !memcmp(sb, steps, sizeof steps) &&
        before_work == work_memory.current() &&
        before_score == score.current() && frozen.unchanged(source));
  if (variant == 15) {
    CHECK(tree.trial_pending());
    REQUIRE(tree.rollback_trial(token, err));
    return;
  }
  CHECK(live(tree, m));
}
void batch(storage_backend pool, uint32_t workers, bool mixed) {
  constexpr auto mode = genome_mode::shared;
  memory_budget source_memory{32 * wt::mib}, controller{16 * wt::mib};
  memory_budget work[4]{
      memory_budget{32 * wt::mib}, memory_budget{32 * wt::mib},
      memory_budget{32 * wt::mib}, memory_budget{32 * wt::mib}},
      score[4]{memory_budget{16 * wt::mib}, memory_budget{16 * wt::mib},
               memory_budget{16 * wt::mib}, memory_budget{16 * wt::mib}};
  graph source{};
  error err{};
  REQUIRE(nt::selected_tree(source, options(source_memory, pool, mode), err));
  working_tree trees[4]{};
  radius_spr_candidate candidates[4][32]{};
  radius_spr_walk_step steps[4][4]{};
  radius_spr_walk_job jobs[4]{};
  for (unsigned i = 0; i < 4; ++i) {
    REQUIRE(
        trees[i].initialize(source, options(work[i], pool, mode), err, {160}));
    jobs[i] = job(trees[i], score[i], candidates[i], steps[i], pool, mode, 3,
                  mixed && i == 1 ? 28 : 32, i == 1 ? 3 : 2, 3 + i);
  }
  fitch_test::frozen frozen{source};
  {
    sampling_executor executor{};
    REQUIRE(executor.initialize(4,
                                {.memory = &controller,
                                 .workers = workers,
                                 .aggregate_owned_bytes = uint64_t{1} << 30},
                                err));
    for (unsigned variant = 0; variant < 6; ++variant) {
      const auto saved = jobs[1];
      if (variant == 0)
        jobs[1].steps = steps[0];
      if (variant == 1)
        jobs[1].candidates = reinterpret_cast<radius_spr_candidate *>(steps[0]);
      if (variant == 2)
        jobs[1].working = reinterpret_cast<working_tree *>(steps[0]);
      if (variant == 3)
        jobs[1].memory = jobs[1].options.memory = &controller;
      if (variant == 4)
        jobs[1].id = jobs[0].id;
      if (variant == 5)
        jobs[1].working = reinterpret_cast<working_tree *>(&jobs[0]);
      uint8_t jb[sizeof jobs]{}, cb[sizeof candidates]{}, sb[sizeof steps]{};
      memcpy(jb, jobs, sizeof jobs);
      memcpy(cb, candidates, sizeof candidates);
      memcpy(sb, steps, sizeof steps);
      sampling_spr_batch_metrics report{};
      CHECK(!executor.run_radius_spr_walk(jobs, 4, report, err) &&
            !memcmp(jb, jobs, sizeof jobs) &&
            !memcmp(cb, candidates, sizeof candidates) &&
            !memcmp(sb, steps, sizeof steps));
      jobs[1] = saved;
    }
    uint64_t admission{};
    REQUIRE(radius_spr_walk_detail::check_jobs(
        jobs, 4, &controller, uint64_t{1} << 30, admission, err));
    CHECK(admission == controller.current() + source_memory.current() +
                           4 * (work[0].limit() + score[0].limit()));
    uint64_t rejected{};
    CHECK(!radius_spr_walk_detail::check_jobs(jobs, 4, &controller,
                                              admission - 1, rejected, err) &&
          err.code == errc::resource_limit);
    sampling_spr_batch_metrics report{};
    CHECK(executor.run_radius_spr_walk(jobs, 4, report, err) == !mixed &&
          report.succeeded == (mixed ? 3u : 4u) &&
          report.failed == (mixed ? 1u : 0u) &&
          report.workers_used == workers && frozen.unchanged(source));
    for (unsigned i = 0; i < 4; ++i) {
      wt::model initial{};
      REQUIRE(initial.initialize(source));
      auto final = initial;
      wt::transcript t{};
      REQUIRE(wt::predict(final, 2718, 3 + i, 3, mixed && i == 1 ? 28 : 32,
                          i == 1 ? 3 : 2, t));
      compare(jobs[i], t, initial, final);
      CHECK(!score[i].current() && !trees[i].trial_pending());
    }
  }
  CHECK(!controller.current());
}
} // namespace
int main() {
  constexpr storage_backend pools[]{storage_backend::chain, storage_backend::cdra};
  constexpr genome_mode modes[]{genome_mode::copied, genome_mode::shared};
  constexpr uint32_t workers[]{1, 4};
  for (auto pool : pools)
    for (auto mode : modes) {
      science(pool, mode, source_kind::tiny);
      science(pool, mode, source_kind::rich, false, 3, 2, 3, 32);
      science(pool, mode, source_kind::rich, false, 4, 3, 3, 32);
      science(pool, mode, source_kind::rich, false, 4, 3, 3, 28);
    }
  science(storage_backend::chain, genome_mode::shared, source_kind::tiny, true);
  science(storage_backend::chain, genome_mode::shared, source_kind::profitable,
          false, 12, 1, 2, 8);
  science(storage_backend::cdra, genome_mode::copied, source_kind::stale, false,
          12, 1, 3, 28);
  science(storage_backend::chain, genome_mode::shared, source_kind::rich, false,
          3, 2, 3, 32, true);
  science(storage_backend::chain, genome_mode::shared, source_kind::rich, false,
          4, 4, 1, 8);
  for (unsigned variant = 0; variant < 6; ++variant)
    failure(variant);
  for (unsigned variant = 0; variant < 16; ++variant)
    guards(variant);
  for (auto pool : pools)
    for (uint32_t count : workers) {
      batch(pool, count, false);
      batch(pool, count, true);
    }
  if (!failures)
    puts("radius walk literal evolving "
         "RNG/revisit/UA/final-Fitch/ownership/alias/join controls passed");
  return failures ? 1 : 0;
}
