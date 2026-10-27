#include "spr_min_collect_fixture.hpp"
#include "spr_min_collect_neutral_fixture.hpp"
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <stdio.h>
using namespace ogi_phylo;
namespace ct = collect_test;
namespace rt = radius_test;
namespace nt = neutral_collect_test;
namespace {
int failures{};
void check(bool okay, int line) {
  if (!okay) {
    fprintf(stderr, "radius collect assertion at %d\n", line);
    ++failures;
  }
}
#define CHECK(v) check(bool(v), __LINE__)
#define REQUIRE(v)                                                                                           \
  do {                                                                                                       \
    if (!(v)) {                                                                                              \
      check(false, __LINE__);                                                                                \
      return;                                                                                                \
    }                                                                                                        \
  } while (false)
load_options options(memory_budget &memory, storage_backend pool, genome_mode mode,
                     const graph *source = nullptr) {
  load_options out{
      .memory = &memory, .storage = pool, .genomes = mode, .workers = 1, .max_nodes = 128, .max_edges = 512};
  if (source) out.root_boundary = {&source->genome_storage, source->nodes[source->root].genome};
  return out;
}
radius_spr_collect_job job(working_tree &tree, memory_budget &memory, radius_spr_candidate *candidates,
                           radius_spr_rank *ranks, storage_backend pool, genome_mode mode,
                           uint64_t radius = 3, uint64_t cap = 28, uint64_t k = 4, uint64_t id = 12) {
  return {.id = id,
          .working = &tree,
          .memory = &memory,
          .options = options(memory, pool, mode),
          .algorithm = {2, 8, 1000000},
          .operation = {radius, cap, k},
          .candidates = candidates,
          .candidate_capacity = 28,
          .ranks = ranks,
          .rank_capacity = 4};
}
bool live(const working_tree &actual, const rt::model &m) {
  if (!actual.usable() || actual.trial_pending() || actual.node_slots() != m.slots ||
      actual.edge_slots() != m.edge_slots || actual.live_node_count() != m.count ||
      actual.live_edge_count() + 1 != m.count || actual.root() != m.root)
    return false;
  const auto *source = actual.source();
  if (!source) return false;
  for (uint64_t n = 0; n < m.slots; ++n) {
    const auto &a = actual.node_at(n);
    const auto &b = m.nodes[n];
    if (a.active != b.active) return false;
    if (!a.active) continue;
    if (a.kind != b.kind || a.child_count != b.degree || (n != m.root && a.parent_edge != b.incoming))
      return false;
    auto edge = a.first_child;
    for (uint64_t c = 0; c < b.degree; ++c) {
      if (edge == spr_no_id || actual.edge_at(edge).child != b.children[c]) return false;
      edge = actual.edge_at(edge).next;
    }
    if (edge != spr_no_id) return false;
    for (int32_t p = 1; p <= 3; ++p) {
      int32_t base{};
      auto cursor = source->genome_storage.begin(a.genome);
      genome_entry entry{};
      while (source->genome_storage.next(cursor, entry))
        if (entry.position == p) base = entry.base;
      if (base != b.bases[p - 1]) return false;
    }
  }
  for (uint64_t e = 0; e < m.edge_slots; ++e) {
    const auto &a = actual.edge_at(e);
    if (a.active != m.edges[e].active) return false;
    if (a.active) {
      uint32_t x{}, y{};
      memcpy(&x, &a.weight, 4);
      memcpy(&y, &m.edges[e].weight, 4);
      if (a.parent != m.edges[e].parent || a.child != m.edges[e].child || x != y) return false;
    }
  }
  return true;
}
struct prediction {
  rt::pair pairs[rt::pair_capacity]{};
  ct::witness ranks[4]{};
  uint64_t baseline{}, ua{}, count{}, invalid{}, valid{}, profitable{}, ties{}, worse{}, ranked{};
  bool complete{};
};
bool predict(rt::model &m, uint64_t radius, uint64_t cap, uint64_t k, prediction &out,
             bool nonworsening = false) {
  out = {};
  int32_t assigned[rt::capacity][3]{};
  if (!m.score(out.baseline, out.ua, assigned)) return false;
  size_t available{};
  if (!m.enumerate(radius, out.pairs, available)) return false;
  out.complete = available <= cap;
  out.count = available < cap ? available : cap;
  ct::witness eligible[rt::pair_capacity]{};
  uint64_t eligible_count{};
  for (uint64_t i = 0; i < out.count; ++i) {
    const auto &p = out.pairs[i];
    if (!p.valid) {
      ++out.invalid;
      continue;
    }
    const auto before = m;
    m.apply(p.src, p.dst);
    ++out.valid;
    if (p.score < out.baseline)
      ++out.profitable;
    else if (p.score == out.baseline)
      ++out.ties;
    else
      ++out.worse;
    if (p.score < out.baseline || (nonworsening && p.score == out.baseline))
      eligible[eligible_count++] = {p.score, p.src, p.dst, i, p.lca};
    const auto nodes = m.slots, edges = m.edge_slots;
    m = before;
    m.slots = nodes;
    m.edge_slots = edges;
  }
  for (uint64_t i = 1; i < eligible_count; ++i) {
    auto value = eligible[i];
    uint64_t at = i;
    while (at) {
      const auto &b = eligible[at - 1];
      if (value.score > b.score ||
          (value.score == b.score && (value.src > b.src || (value.src == b.src && value.dst >= b.dst))))
        break;
      eligible[at] = b;
      --at;
    }
    eligible[at] = value;
  }
  if (out.complete) {
    out.ranked = eligible_count < k ? eligible_count : k;
    for (uint64_t i = 0; i < out.ranked; ++i) out.ranks[i] = eligible[i];
  }
  return true;
}
void compare(const radius_spr_collect_job &actual, const prediction &p, const rt::model &initial,
             const rt::model &final) {
  const auto &r = actual.report;
  CHECK(r.attempted && r.baseline_scored && !r.cancelled && r.complete == p.complete &&
        r.incomplete == !p.complete && r.baseline_score == p.baseline && r.baseline_ua_score == p.ua &&
        r.pairs == p.count && r.invalid_pairs == p.invalid && r.scored_pairs == p.valid &&
        r.profitable_pairs == p.profitable && r.ties == p.ties && r.worse == p.worse &&
        r.query_count == 1 + p.valid && r.ranked_moves == p.ranked);
  CHECK(r.initial_nodes == initial.count && r.initial_edges + 1 == initial.count &&
        r.initial_node_slots == initial.slots && r.initial_edge_slots == initial.edge_slots &&
        r.live_nodes == final.count && r.live_edges + 1 == final.count && r.node_slots == final.slots &&
        r.edge_slots == final.edge_slots && live(*actual.working, final) &&
        actual.status == (p.complete ? sampling_job_status::succeeded : sampling_job_status::failed));
  auto nodes = initial.slots, edges = initial.edge_slots;
  for (uint64_t i = 0; i < p.count; ++i) {
    const auto &a = actual.candidates[i];
    const auto &e = p.pairs[i];
    if (e.valid) {
      ++nodes;
      edges += initial.nodes[initial.nodes[e.src].parent].degree == 2 ? 4 : 3;
    }
    CHECK(a.attempted && a.src == e.src && a.dst == e.dst && a.lca == e.lca && a.valid == e.valid &&
          a.scored == e.valid && a.node_slots == nodes && a.edge_slots == edges &&
          a.problem == (e.valid ? errc::none : errc::invalid_graph));
    if (e.valid) CHECK(a.score == e.score && a.ua_score == e.ua);
  }
  for (uint64_t i = 0; i < actual.operation.max_moves; ++i) {
    const auto &rank = actual.ranks[i];
    if (i < p.ranked) {
      const auto &e = p.ranks[i];
      CHECK(rank.candidate_index == e.index && rank.src == e.src && rank.dst == e.dst && rank.lca == e.lca &&
            rank.score == e.score && rank.ua_score == p.pairs[e.index].ua);
    } else
      CHECK(rank.candidate_index == spr_no_id && rank.src == spr_no_id && rank.dst == spr_no_id);
  }
}
void science(storage_backend pool, genome_mode mode, uint64_t radius, uint64_t cap, uint64_t k,
             bool fresh = false, bool nonworsening = false) {
  memory_budget outputs[4]{memory_budget{32 * ct::mib}, memory_budget{32 * ct::mib},
                           memory_budget{32 * ct::mib}, memory_budget{32 * ct::mib}},
      scratch{32 * ct::mib};
  graph results[4]{};
  uint64_t retained{};
  error err{};
  {
    memory_budget source_memory{32 * ct::mib}, working_memory{32 * ct::mib}, score{16 * ct::mib};
    graph source{};
    REQUIRE(ct::selected_tree(source, options(source_memory, pool, mode), err));
    rt::model initial{};
    REQUIRE(initial.initialize(source) && ct::literal_scan(initial));
    auto model = initial;
    prediction p{};
    REQUIRE(predict(model, radius, cap, k, p, nonworsening));
    working_tree working{};
    REQUIRE(working.initialize(source, options(working_memory, pool, mode, &source), err, {96}));
    const spr_node *stable_nodes[10]{};
    const spr_edge *stable_edges[9]{};
    for (unsigned n = 0; n < 10; ++n) stable_nodes[n] = &working.node_at(n);
    for (unsigned e = 0; e < 9; ++e) stable_edges[e] = &working.edge_at(e);
    fitch_test::frozen source_before{source};
    radius_spr_candidate candidates[28]{};
    radius_spr_rank ranks[4]{};
    auto search = job(working, score, candidates, ranks, pool, mode, radius, cap, k);
    if (nonworsening) search.operation.acceptance = radius_spr_collect_acceptance::nonworsening;
    CHECK(run_radius_spr_collect(search) == p.complete);
    compare(search, p, initial, model);
    CHECK(source_before.unchanged(source) && !score.current() && !working.metrics.trial_committed &&
          working.metrics.trial_rolled_back == p.valid && working.metrics.trial_started == p.valid);
    if (radius == 3 && cap == 28) {
      CHECK(p.count == 28 && p.valid == 20 && p.invalid == 8 && p.profitable == 6 && p.ties == 14 &&
            !p.worse && search.report.query_count == 21 && working.node_slots() == 30 &&
            working.edge_slots() == 89);
      for (uint64_t i = 0; i < k; ++i)
        CHECK(p.ranks[i].src == ct::ranked[i].src && p.ranks[i].dst == ct::ranked[i].dst &&
              p.ranks[i].score == ct::ranked[i].score && p.ranks[i].index == ct::ranked[i].index);
      CHECK(candidates[3].score == 4 && candidates[3].ua_score == 1);
    }
    if (!p.complete)
      CHECK(!search.report.ranked_moves && search.problem.code == errc::resource_limit && p.profitable > 0);
    if (radius == 2 && cap == 20) CHECK(p.profitable == 2 && p.ranked == (k < 2 ? k : 2));
    if (radius == 1) CHECK(!p.profitable && !p.ranked && p.invalid == 8);
    // Replay each independently witnessed pair on the SAME restored baseline.
    // The independently assigned outputs survive all sources/working owners.
    for (uint64_t rank = 0; rank < p.ranked; ++rank) {
      const auto before = model;
      auto tentative = model;
      const auto move = tentative.apply(ranks[rank].src, ranks[rank].dst);
      spr_result actual{};
      spr_trial_token token{};
      REQUIRE(working.begin_trial(ranks[rank].src, ranks[rank].dst, actual, token, err));
      CHECK(actual.new_parent == move.new_parent && working.trial_pending());
      {
        graph projection{};
        working_fitch_job publish{.id = 12,
                                  .input = &working,
                                  .memory = &outputs[rank],
                                  .options = options(outputs[rank], pool, mode),
                                  .algorithm = {2, 8, 1000000},
                                  .mode = working_fitch_mode::compact_snapshot,
                                  .projection = &projection,
                                  .output = &results[rank]};
        REQUIRE(run_working_fitch(publish));
        CHECK(publish.score == ranks[rank].score && publish.ua_score == ranks[rank].ua_score &&
              publish.compact.mutations == 5 && rt::exact_output(source, tentative, results[rank]));
      }
      REQUIRE(working.rollback_trial(token, err));
      model = before;
      model.slots = tentative.slots;
      model.edge_slots = tentative.edge_slots;
      CHECK(live(working, model) && source_before.unchanged(source));
      ++retained;
    }
    if (radius == 3 && cap == 28 && k == 4)
      CHECK(working.node_slots() == 34 && working.edge_slots() == 105 &&
            working.metrics.trial_rolled_back == 24 && !working.metrics.trial_committed);
    for (unsigned n = 0; n < 10; ++n) CHECK(stable_nodes[n] == &working.node_at(n));
    for (unsigned e = 0; e < 9; ++e) CHECK(stable_edges[e] == &working.edge_at(e));
    if (fresh) {
      working.metrics = {};
      const auto before = model;
      prediction again{};
      REQUIRE(predict(model, radius, cap, k, again, nonworsening));
      search = job(working, score, candidates, ranks, pool, mode, radius, cap, k);
      if (nonworsening) search.operation.acceptance = radius_spr_collect_acceptance::nonworsening;
      REQUIRE(run_radius_spr_collect(search));
      compare(search, again, before, model);
      CHECK(working.metrics.trial_rolled_back == 20 && !working.metrics.trial_committed &&
            source_before.unchanged(source));
    }
  }
  for (uint64_t i = 0; i < retained; ++i)
    CHECK(validate_semantics(results[i], options(scratch, pool, mode), err) &&
          results[i].nodes.size() == 10 && results[i].edges.size() == 9 && results[i].mutations.size() > 0);
}
void failure(storage_backend pool, genome_mode mode, unsigned variant, bool nonworsening = false) {
  memory_budget source_memory{32 * ct::mib}, work_memory{32 * ct::mib},
      score{variant == 0 ? 1 : 16 * ct::mib};
  graph source{};
  error err{};
  const bool poly = variant >= 2 && variant <= 4;
  if (poly)
    REQUIRE(rt::fixture(source, options(source_memory, pool, mode), err, 3));
  else
    REQUIRE(ct::selected_tree(source, options(source_memory, pool, mode), err));
  working_tree working{};
  REQUIRE(working.initialize(source, options(work_memory, pool, mode, &source), err, {32}));
  rt::model model{};
  REQUIRE(model.initialize(source));
  fitch_test::frozen frozen{source};
  radius_spr_candidate records[28]{};
  radius_spr_rank ranks[4]{};
  records[0].src = 99;
  ranks[0].src = 99;
  auto search = job(working, score, records, ranks, pool, mode, poly ? 1 : 3, poly ? 12 : 28);
  if (nonworsening) search.operation.acceptance = radius_spr_collect_acceptance::nonworsening;
  if (variant == 1) search.algorithm.max_node_site_work = 19;
  if (variant == 2) search.algorithm.max_node_site_work = 6;
  if (variant == 3) search.options.max_nodes = 6;
  if (variant == 4) search.options.max_edges = 5;
  ogi::stop_source stop{};
  if (variant == 5) REQUIRE(stop.request_stop());
  CHECK(!run_radius_spr_collect(search, stop.get_token()) && !working.trial_pending() && working.usable() &&
        !score.current() && frozen.unchanged(source) && !search.report.ranked_moves &&
        ranks[0].src == spr_no_id);
  if (variant == 5)
    CHECK(search.status == sampling_job_status::cancelled && search.report.cancelled &&
          !search.report.query_count && !search.report.pairs && !records[0].attempted);
  else {
    CHECK(search.status == sampling_job_status::failed && search.problem.code == errc::resource_limit);
    if (variant < 2)
      CHECK(!search.report.baseline_scored && search.report.query_count == 1 && !search.report.pairs);
    else {
      ++model.slots;
      model.edge_slots += 3;
      CHECK(search.report.baseline_scored && search.report.pairs == 1 && !search.report.invalid_pairs &&
            records[0].valid && !records[0].scored && working.metrics.trial_rolled_back == 1 &&
            search.report.query_count == (variant == 2 ? 2u : 1u));
    }
  }
  CHECK(live(working, model));
}
void zero(storage_backend pool, genome_mode mode, bool nonworsening = false, bool fixed_ua = false) {
  memory_budget source_memory{32 * ct::mib}, work_memory{32 * ct::mib}, score{16 * ct::mib};
  graph source{};
  error err{};
  REQUIRE(rt::fixture(source, options(source_memory, pool, mode), err, 1, fixed_ua));
  working_tree working{};
  REQUIRE(working.initialize(source, options(work_memory, pool, mode, &source), err, {12}));
  rt::model initial{};
  REQUIRE(initial.initialize(source));
  auto final = initial;
  prediction p{};
  REQUIRE(predict(final, 2, 8, 4, p, nonworsening));
  radius_spr_candidate candidates[28]{};
  radius_spr_rank ranks[4]{};
  auto search = job(working, score, candidates, ranks, pool, mode, 2, 8, 4);
  if (nonworsening) search.operation.acceptance = radius_spr_collect_acceptance::nonworsening;
  fitch_test::frozen before{source};
  REQUIRE(run_radius_spr_collect(search));
  compare(search, p, initial, final);
  CHECK(search.report.baseline_scored && search.report.baseline_score == uint64_t(fixed_ua) &&
        search.report.baseline_ua_score == uint64_t(fixed_ua) && !search.report.profitable_pairs &&
        search.report.ranked_moves == (nonworsening ? 4u : 0u) && before.unchanged(source) &&
        !score.current());
}
void guards(unsigned variant) {
  constexpr auto pool = storage_backend::chain;
  constexpr auto mode = genome_mode::shared;
  memory_budget source_memory{32 * ct::mib}, work_memory{32 * ct::mib}, score{16 * ct::mib},
      controller{16 * ct::mib};
  graph source{};
  error err{};
  REQUIRE(ct::selected_tree(source, options(source_memory, pool, mode), err));
  working_tree tree{};
  REQUIRE(tree.initialize(source, options(work_memory, pool, mode), err, {32}));
  rt::model model{};
  REQUIRE(model.initialize(source));
  radius_spr_candidate candidates[28]{};
  radius_spr_rank ranks[4]{};
  candidates[0].src = 91;
  ranks[0].src = 92;
  auto search = job(tree, score, candidates, ranks, pool, mode);
  if (variant == 0) search.operation.max_moves = 0;
  if (variant == 1) search.operation.max_moves = 51;
  if (variant == 2) search.operation.pair_cap = 0;
  if (variant == 3) search.operation.radius = 0;
  if (variant == 4) search.rank_capacity = 3;
  if (variant == 5) search.candidate_capacity = 27;
  if (variant == 6) search.ranks = reinterpret_cast<radius_spr_rank *>(candidates);
  if (variant == 7) search.ranks = reinterpret_cast<radius_spr_rank *>(&search);
  if (variant == 8) search.rank_capacity = __SIZE_MAX__;
  if (variant == 9) search.candidate_capacity = __SIZE_MAX__;
  if (variant == 10) search.operation.pair_cap = __UINT64_MAX__;
  if (variant == 11) search.memory = search.options.memory = &source_memory;
  if (variant == 12) search.options.memory = &work_memory;
  if (variant >= 14) search.operation.acceptance = static_cast<radius_spr_collect_acceptance>(255);
  if (variant == 15) search.working = reinterpret_cast<working_tree *>(uintptr_t(alignof(working_tree)));
  spr_result pending{};
  spr_trial_token token{};
  if (variant == 13) REQUIRE(tree.begin_trial(4, 9, pending, token, err));
  uint8_t jb[sizeof search]{}, cb[sizeof candidates]{}, rb[sizeof ranks]{};
  memcpy(jb, &search, sizeof search);
  memcpy(cb, candidates, sizeof candidates);
  memcpy(rb, ranks, sizeof ranks);
  uint64_t admission{};
  CHECK(!radius_spr_collect_detail::check_jobs(&search, 1, &controller, uint64_t{1} << 30, admission, err) &&
        !memcmp(jb, &search, sizeof search) && !memcmp(cb, candidates, sizeof candidates) &&
        !memcmp(rb, ranks, sizeof ranks));
  if (variant >= 14)
    CHECK(!run_radius_spr_collect(search) && search.status == sampling_job_status::failed &&
          search.problem.code == errc::invalid_graph && !search.report.attempted &&
          !memcmp(cb, candidates, sizeof candidates) && !memcmp(rb, ranks, sizeof ranks));
  if (variant == 13) {
    CHECK(tree.trial_pending());
    REQUIRE(tree.rollback_trial(token, err));
    ++model.slots;
    model.edge_slots += 4;
  }
  CHECK(live(tree, model));
}
void batch(storage_backend pool, genome_mode mode, uint32_t workers, bool mixed) {
  memory_budget source_memory{32 * ct::mib}, controller{16 * ct::mib};
  graph source{};
  error err{};
  REQUIRE(ct::selected_tree(source, options(source_memory, pool, mode), err));
  memory_budget work[4]{memory_budget{32 * ct::mib}, memory_budget{32 * ct::mib}, memory_budget{32 * ct::mib},
                        memory_budget{32 * ct::mib}},
      score[4]{memory_budget{16 * ct::mib}, memory_budget{16 * ct::mib}, memory_budget{16 * ct::mib},
               memory_budget{16 * ct::mib}};
  working_tree trees[4]{};
  radius_spr_candidate candidates[4][28]{};
  radius_spr_rank ranks[4][4]{};
  radius_spr_collect_job jobs[4]{};
  constexpr uint64_t ids[]{15, 12, 14, 13};
  for (unsigned i = 0; i < 4; ++i) {
    REQUIRE(trees[i].initialize(source, options(work[i], pool, mode), err, {32}));
    jobs[i] =
        job(trees[i], score[i], candidates[i], ranks[i], pool, mode, 3, mixed && i == 1 ? 11 : 28, 4, ids[i]);
  }
  fitch_test::frozen frozen{source};
  sampling_batch_options b{
      .memory = &controller, .workers = workers, .aggregate_owned_bytes = uint64_t{1} << 30};
  sampling_spr_batch_metrics report{};
  {
    sampling_executor executor{};
    REQUIRE(executor.initialize(4, b, err));
    const uint64_t expected = controller.current() + source_memory.current() + 192 * ct::mib;
    uint64_t charge{};
    REQUIRE(
        radius_spr_collect_detail::check_jobs(jobs, 4, &controller, b.aggregate_owned_bytes, charge, err));
    CHECK(charge == expected);
    CHECK(executor.run_radius_spr_collect(jobs, 4, report, err) == !mixed &&
          report.succeeded == (mixed ? 3u : 4u) && report.failed == (mixed ? 1u : 0u) &&
          report.workers_used == workers && report.aggregate_reserved_bytes == expected &&
          frozen.unchanged(source));
    for (unsigned i = 0; i < 4; ++i) {
      rt::model initial{};
      REQUIRE(initial.initialize(source));
      auto final = initial;
      prediction p{};
      REQUIRE(predict(final, 3, mixed && i == 1 ? 11 : 28, 4, p));
      compare(jobs[i], p, initial, final);
      CHECK(!score[i].current());
    }
  }
  CHECK(!controller.current());
}
// Neutral replay uses the NEW minimum2 tree and exact independently assigned
// outputs. It does not call either production selector to establish witnesses.
void neutral(storage_backend pool, genome_mode mode, uint64_t k, uint64_t cap = 28) {
  memory_budget outputs[4]{memory_budget{32 * ct::mib}, memory_budget{32 * ct::mib},
                           memory_budget{32 * ct::mib}, memory_budget{32 * ct::mib}},
      scratch{32 * ct::mib};
  graph results[4]{};
  uint64_t retained{};
  error err{};
  {
    memory_budget source_memory{32 * ct::mib}, work_memory{32 * ct::mib}, score{16 * ct::mib};
    graph source{};
    REQUIRE(nt::selected_tree(source, options(source_memory, pool, mode), err));
    rt::model initial{};
    REQUIRE(initial.initialize(source) && nt::literal_scan(initial));
    auto final = initial;
    prediction p{};
    REQUIRE(predict(final, 3, cap, k, p, true));
    working_tree tree{};
    REQUIRE(tree.initialize(source, options(work_memory, pool, mode, &source), err, {32}));
    fitch_test::frozen source_frozen{source};
    radius_spr_candidate candidates[28]{};
    radius_spr_rank ranks[4]{};
    auto search = job(tree, score, candidates, ranks, pool, mode, 3, cap, k);
    search.operation.acceptance = radius_spr_collect_acceptance::nonworsening;
    CHECK(run_radius_spr_collect(search) == p.complete);
    compare(search, p, initial, final);
    CHECK(!p.profitable && p.ties == (cap == 4 ? 1u : 4u) && !tree.trial_pending() &&
          !tree.metrics.trial_committed && tree.metrics.trial_rolled_back == p.valid && !score.current() &&
          source_frozen.unchanged(source));
    if (!p.complete)
      CHECK(!search.report.ranked_moves && search.problem.code == errc::resource_limit);
    else
      CHECK(p.count == 28 && p.invalid == 8 && p.valid == 20 && p.worse == 16 && p.ranked == k);
    for (uint64_t i = 0; i < p.ranked; ++i) {
      const auto &expected = nt::ties[i];
      const auto &actual = ranks[i];
      CHECK(actual.candidate_index == expected.index && actual.src == expected.src &&
            actual.dst == expected.dst && actual.lca == expected.lca && actual.score == 2 &&
            !actual.ua_score);
      const auto before = final;
      auto candidate = final;
      candidate.apply(expected.src, expected.dst);
      spr_trial_token token{};
      spr_result move{};
      REQUIRE(tree.begin_trial(expected.src, expected.dst, move, token, err));
      {
        graph projection{};
        working_fitch_job assignment{.id = i,
                                     .input = &tree,
                                     .memory = &outputs[i],
                                     .options = options(outputs[i], pool, mode),
                                     .algorithm = {2, 8, 1000000},
                                     .mode = working_fitch_mode::compact_snapshot,
                                     .projection = &projection,
                                     .output = &results[i]};
        REQUIRE(run_working_fitch(assignment));
        CHECK(assignment.score == 2 && !assignment.ua_score && assignment.compact.mutations == 2 &&
              rt::exact_output(source, candidate, results[i]));
      }
      REQUIRE(tree.rollback_trial(token, err));
      final = before;
      final.slots = candidate.slots;
      final.edge_slots = candidate.edge_slots;
      CHECK(live(tree, final) && source_frozen.unchanged(source));
      ++retained;
    }
    if (p.complete)
      CHECK(tree.node_slots() == 30 + k && tree.edge_slots() == 89 + 4 * k &&
            tree.metrics.trial_rolled_back == 20 + k && !tree.metrics.trial_committed);
  }
  // Frozen source and every working owner have died; assigned outputs own all
  // their text, genotypes, topology and mutation records independently.
  for (uint64_t i = 0; i < retained; ++i)
    CHECK(validate_semantics(results[i], options(scratch, pool, mode), err) &&
          results[i].nodes.size() == 10 && results[i].edges.size() == 9 && results[i].mutations.size() == 2);
}
void mixed_policy_batch(storage_backend pool, uint32_t workers, bool incomplete) {
  constexpr auto mode = genome_mode::shared;
  memory_budget source_memory{32 * ct::mib}, controller{16 * ct::mib};
  graph source{};
  error err{};
  REQUIRE(nt::selected_tree(source, options(source_memory, pool, mode), err));
  rt::model initial{};
  REQUIRE(initial.initialize(source));
  memory_budget work[4]{memory_budget{32 * ct::mib}, memory_budget{32 * ct::mib}, memory_budget{32 * ct::mib},
                        memory_budget{32 * ct::mib}},
      score[4]{memory_budget{16 * ct::mib}, memory_budget{16 * ct::mib}, memory_budget{16 * ct::mib},
               memory_budget{16 * ct::mib}};
  working_tree trees[4]{};
  radius_spr_candidate candidates[4][28]{};
  radius_spr_rank ranks[4][4]{};
  radius_spr_collect_job jobs[4]{};
  for (unsigned i = 0; i < 4; ++i) {
    REQUIRE(trees[i].initialize(source, options(work[i], pool, mode, &source), err, {96}));
    jobs[i] = job(trees[i], score[i], candidates[i], ranks[i], pool, mode, 3, incomplete && i == 1 ? 27 : 28,
                  4, 15 - i);
    if (i % 2) jobs[i].operation.acceptance = radius_spr_collect_acceptance::nonworsening;
  }
  fitch_test::frozen frozen{source};
  {
    sampling_executor executor{};
    REQUIRE(executor.initialize(
        4, {.memory = &controller, .workers = workers, .aggregate_owned_bytes = uint64_t{1} << 30}, err));
    const auto saved = jobs[1];
    jobs[1].operation.acceptance = static_cast<radius_spr_collect_acceptance>(255);
    jobs[1].working = reinterpret_cast<working_tree *>(uintptr_t(alignof(working_tree)));
    uint8_t jb[sizeof jobs]{}, cb[sizeof candidates]{}, rb[sizeof ranks]{};
    memcpy(jb, jobs, sizeof jobs);
    memcpy(cb, candidates, sizeof candidates);
    memcpy(rb, ranks, sizeof ranks);
    sampling_spr_batch_metrics report{};
    CHECK(!executor.run_radius_spr_collect(jobs, 4, report, err) && err.code == errc::invalid_graph &&
          !memcmp(jb, jobs, sizeof jobs) && !memcmp(cb, candidates, sizeof candidates) &&
          !memcmp(rb, ranks, sizeof ranks));
    jobs[1] = saved;
    CHECK(executor.run_radius_spr_collect(jobs, 4, report, err) == !incomplete &&
          report.succeeded == (incomplete ? 3u : 4u) && report.failed == (incomplete ? 1u : 0u) &&
          report.workers_used == workers);
    for (unsigned i = 0; i < 4; ++i) {
      auto final = initial;
      prediction p{};
      REQUIRE(predict(final, 3, incomplete && i == 1 ? 27 : 28, 4, p, bool(i % 2)));
      compare(jobs[i], p, initial, final);
      CHECK(!jobs[i].report.profitable_pairs && jobs[i].report.ties == 4 && !score[i].current() &&
            trees[i].usable() && !trees[i].trial_pending());
    }
    // No global mode: the default row0 is strict both before and AFTER another
    // row selected neutral ranks, even after public observation counters reset.
    auto final = initial;
    final.slots = trees[0].node_slots();
    final.edge_slots = trees[0].edge_slots();
    const auto current = final;
    prediction again{};
    REQUIRE(predict(final, 3, 28, 4, again));
    trees[0].metrics = {};
    auto strict = job(trees[0], score[0], candidates[0], ranks[0], pool, mode);
    REQUIRE(run_radius_spr_collect(strict));
    compare(strict, again, current, final);
    CHECK(strict.operation.acceptance == radius_spr_collect_acceptance::strict_profitable &&
          !strict.report.ranked_moves && !strict.report.profitable_pairs && frozen.unchanged(source));
  }
  CHECK(!controller.current());
}
void sibling_alias(unsigned variant) {
  constexpr auto pool = storage_backend::chain;
  constexpr auto mode = genome_mode::shared;
  memory_budget source_memory{32 * ct::mib}, controller{16 * ct::mib},
      work[2]{memory_budget{32 * ct::mib}, memory_budget{32 * ct::mib}},
      score[2]{memory_budget{16 * ct::mib}, memory_budget{16 * ct::mib}};
  graph source{};
  error err{};
  REQUIRE(ct::selected_tree(source, options(source_memory, pool, mode), err));
  working_tree trees[2]{};
  radius_spr_candidate candidates[2][28]{};
  radius_spr_rank ranks[2][4]{};
  radius_spr_collect_job jobs[2]{};
  for (unsigned i = 0; i < 2; ++i) {
    REQUIRE(trees[i].initialize(source, options(work[i], pool, mode), err, {32}));
    jobs[i] = job(trees[i], score[i], candidates[i], ranks[i], pool, mode, 3, 28, 4, 12 + i);
    candidates[i][0].src = 71 + i;
    ranks[i][0].src = 81 + i;
  }
  if (variant == 0) jobs[1].ranks = ranks[0];
  if (variant == 1) jobs[1].ranks = reinterpret_cast<radius_spr_rank *>(candidates[0]);
  if (variant == 2) jobs[1].candidates = reinterpret_cast<radius_spr_candidate *>(ranks[0]);
  if (variant == 3) jobs[1].working = reinterpret_cast<working_tree *>(&jobs[0]);
  if (variant == 4) jobs[1].memory = jobs[1].options.memory = &controller;
  if (variant == 5) jobs[1].id = jobs[0].id;
  uint8_t jb[sizeof jobs]{}, cb[sizeof candidates]{}, rb[sizeof ranks]{};
  memcpy(jb, jobs, sizeof jobs);
  memcpy(cb, candidates, sizeof candidates);
  memcpy(rb, ranks, sizeof ranks);
  uint64_t admission{};
  sampling_spr_batch_metrics report{};
  {
    sampling_executor executor{};
    sampling_batch_options b{.memory = &controller, .workers = 4, .aggregate_owned_bytes = uint64_t{1} << 30};
    REQUIRE(executor.initialize(2, b, err));
    CHECK(!executor.run_radius_spr_collect(jobs, 2, report, err) && !memcmp(jb, jobs, sizeof jobs) &&
          !memcmp(cb, candidates, sizeof candidates) && !memcmp(rb, ranks, sizeof ranks));
  }
  for (auto &t : trees)
    CHECK(t.usable() && !t.trial_pending() && t.node_slots() == 10 && t.edge_slots() == 9);
  CHECK(!controller.current());
}
} // namespace
int main() {
  constexpr storage_backend pools[]{storage_backend::chain, storage_backend::cdra};
  constexpr genome_mode modes[]{genome_mode::copied, genome_mode::shared};
  constexpr uint32_t workers[]{1, 4};
  for (auto pool : pools)
    for (auto mode : modes) {
      for (unsigned k = 1; k <= 4; ++k) science(pool, mode, 3, 28, k, k == 4);
      science(pool, mode, 3, 11, 4);
      science(pool, mode, 3, 27, 4);
      science(pool, mode, 2, 20, 4);
      science(pool, mode, 1, 8, 4);
      zero(pool, mode);
      neutral(pool, mode, 1);
      neutral(pool, mode, 2);
      neutral(pool, mode, 4);
      for (unsigned variant = 0; variant < 6; ++variant) failure(pool, mode, variant);
      for (auto count : workers) {
        batch(pool, mode, count, false);
        batch(pool, mode, count, true);
      }
    }
  neutral(storage_backend::chain, genome_mode::shared, 1, 4);
  neutral(storage_backend::cdra, genome_mode::copied, 4, 27);
  science(storage_backend::chain, genome_mode::shared, 3, 28, 4, false, true);
  zero(storage_backend::chain, genome_mode::shared, true);
  zero(storage_backend::cdra, genome_mode::copied, true, true);
  for (auto pool : pools) {
    failure(pool, genome_mode::shared, 0, true);
    failure(pool, genome_mode::shared, 2, true);
    failure(pool, genome_mode::shared, 5, true);
  }
  mixed_policy_batch(storage_backend::chain, 1, false);
  mixed_policy_batch(storage_backend::chain, 1, true);
  mixed_policy_batch(storage_backend::cdra, 4, false);
  mixed_policy_batch(storage_backend::cdra, 4, true);
  for (unsigned v = 0; v < 16; ++v) guards(v);
  for (unsigned v = 0; v < 6; ++v) sibling_alias(v);
  if (!failures)
    puts("radius collect literal rankings/UA/complete-cap/rollback/science/alias/join tests passed");
  return failures ? 1 : 0;
}
