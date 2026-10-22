#include "larch3_science_fixture.hpp"
#include "spr_min_feedback_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <unistd.h>
using namespace ogi_phylo;
namespace ft = feedback_test;
namespace rt = radius_test;
namespace {
int failures{};
void check(bool okay, int line) {
  if (!okay) {
    fprintf(stderr, "resident feedback assertion at %d\n", line);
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
constexpr larch3::object_handle sentinel{99, 777, nullptr};
bool same(larch3::object_handle a, larch3::object_handle b) {
  return a.slot == b.slot && a.generation == b.generation && a.owner == b.owner;
}
struct charge {
  uint64_t current{}, peak{}, allocations{}, copies{}, scratch{}, scratch_peak{};
};
charge observe(const memory_budget &m) {
  return {m.current(),         m.peak(),        m.allocation_count(), m.tracked_copy_bytes(),
          m.scratch_current(), m.scratch_peak()};
}
charge observe(anchored_budget_observation m) {
  return {m.current, m.peak, m.allocations, m.copies, 0, m.scratch_peak};
}
bool same(charge a, charge b) {
  return a.current == b.current && a.peak == b.peak && a.allocations == b.allocations &&
         a.copies == b.copies && a.scratch == b.scratch && a.scratch_peak == b.scratch_peak;
}
bool payload(const graph &g, const fitch_test::frozen &before) {
  bool equal = fitch_test::frozen::size(g) == before.count;
  if (equal) before.transfer(g, nullptr, equal);
  return equal && !memcmp(&g.metrics, &before.metrics, sizeof(g.metrics)) &&
         !memcmp(&g.genome_storage.metrics(), &before.genomes, sizeof(before.genomes));
}
byte_view text(const char *s) { return {reinterpret_cast<const uint8_t *>(s), strlen(s)}; }
void released(const larch3::resident_minimum_feedback_report &r) {
  CHECK(!r.controller.current_bytes && !r.merger.current_bytes);
  for (unsigned i = 0; i < r.count && i < 4; ++i)
    CHECK(!r.working[i].current_bytes && !r.assigned[i].current_bytes);
}
void snapshot(const larch3::resident_feedback_snapshot &s, uint64_t n, uint64_t e, uint64_t m) {
  CHECK(s.attempted && s.complete && s.validated && s.nodes == n && s.edges == e && s.mutations == m &&
        s.alleles == m && s.validation.nodes_checked == n && s.validation.edges_checked == e &&
        s.plan.attempted && s.plan.valid && s.plan.source_nodes == n && s.plan.active_edges == e &&
        s.plan.mutations == m);
}
bool last_equal(const radius_spr_report &a, const rt::expected &e) {
  return a.attempted && a.baseline_scored && a.complete && !a.incomplete && a.committed == e.committed &&
         a.selected == e.committed && !a.cancelled && a.baseline_score == e.baseline &&
         !a.baseline_ua_score && a.score == (e.committed ? e.best : e.baseline) && !a.ua_score &&
         a.pairs == e.pairs && a.invalid_pairs == e.invalid && a.scored_pairs == e.scored &&
         a.query_count == e.queries && a.improving == e.improving && a.ties == e.ties && a.worse == e.worse &&
         a.src == e.src && a.dst == e.dst && a.lca == e.lca && a.best_index == e.best_index;
}
void trajectory(const larch3::resident_feedback_round_report &round, size_t count, uint32_t workers,
                unsigned number, graph &literal) {
  rt::model model{};
  REQUIRE(model.initialize(literal));
  rt::expected expected{};
  const unsigned epochs = number ? 1 : 3;
  uint64_t improve{}, ties{}, worse{};
  for (unsigned epoch = 0; epoch < epochs; ++epoch) {
    REQUIRE(rt::scan(model, 2, 20, expected));
    CHECK(expected.complete && expected.pairs == 20 && expected.invalid == 8 && expected.scored == 12 &&
          expected.queries == 13 && !expected.baseline_ua && !expected.best_ua);
    if (!number) {
      constexpr uint64_t src[]{4, 4, ft::none}, dst[]{7, 9, ft::none}, lca[]{3, 22, ft::none},
          index[]{6, 5, ft::none}, ts[]{10, 6, 4}, ws[]{0, 4, 8};
      CHECK(expected.baseline == 4 - epoch && expected.best == (epoch < 2 ? 3 - epoch : 2) &&
            expected.committed == (epoch < 2) && expected.src == src[epoch] && expected.dst == dst[epoch] &&
            expected.lca == lca[epoch] && expected.best_index == index[epoch] &&
            expected.improving == (epoch < 2 ? 2u : 0u) && expected.ties == ts[epoch] &&
            expected.worse == ws[epoch]);
    } else
      CHECK(expected.baseline == 2 && expected.best == 2 && !expected.committed && !expected.improving &&
            expected.ties == 4 && expected.worse == 8);
    improve += expected.improving;
    ties += expected.ties;
    worse += expected.worse;
  }
  const auto &p = round.phase;
  CHECK(round.attempted && round.completed && round.round == number && round.generation == number &&
        round.baseline_added == count && round.endpoint_eligible == (number ? 0 : count) &&
        round.endpoint_added == (number ? 0 : count));
  CHECK(p.count == count && p.start == number * count && p.sample_seed == 1979 && p.radius == 2 &&
        p.pair_cap == 20 && p.max_epochs == 3 && !p.published && !p.cancelled && p.preparation.prepared &&
        p.preparation.minimum_mutations == (number ? 2u : 5u) && p.sampling.succeeded == count &&
        p.search.succeeded == count && p.search.workers_used == (workers < count ? workers : count) &&
        round.baseline_batch.succeeded == count && p.publication.succeeded == (number ? 0 : count));
  for (unsigned i = 0; i < count; ++i) {
    const auto &j = p.jobs[i];
    const auto &s = j.search;
    const auto &b = round.baseline[i];
    const auto &e = round.endpoint[i];
    CHECK(j.id == number * count + i && !j.source.owner && j.initialized &&
          j.search_status == sampling_job_status::succeeded && s.attempted && s.score_known && s.converged &&
          !s.epoch_limit_reached && !s.cancelled && s.attempted_epochs == epochs &&
          s.completed_epochs == epochs && s.committed_epochs == (number ? 0u : 2u) &&
          s.initial_score == (number ? 2u : 4u) && !s.initial_ua_score && s.score == 2 && !s.ua_score &&
          s.pairs == 20 * epochs && s.invalid_pairs == 8 * epochs && s.scored_pairs == 12 * epochs &&
          s.query_count == 13 * epochs && s.improving == improve && s.ties == ties && s.worse == worse &&
          last_equal(s.last, expected));
    CHECK(s.initial_nodes == 10 && s.initial_edges == 9 && s.node_slots == model.slots &&
          s.edge_slots == model.edge_slots && j.working.trial_rolled_back == 12 * epochs &&
          j.working.trial_committed == (number ? 0u : 2u) &&
          p.views[i].selection.selected_mutations == (number ? 2u : 5u) &&
          !p.views[i].selection.choice_groups && !p.views[i].selection.rng_draws);
    CHECK(b.attempted && b.verified && b.add_attempted && b.added &&
          b.status == sampling_job_status::succeeded && b.problem == errc::none &&
          b.score == (number ? 2u : 4u) && !b.ua_score && b.compact_mutations == (number ? 2u : 5u) &&
          b.nodes == 10 && b.edges == 9 && b.mutations == b.score && b.alleles == b.score);
    if (number)
      CHECK(!e.attempted && !e.verified && !e.add_attempted && !e.added && !e.assignment_ns && !e.add_ns &&
            !p.publication.started && !j.reassignment.score && !j.compact.mutations);
    else
      CHECK(e.attempted && e.verified && e.add_attempted && e.added &&
            e.status == sampling_job_status::succeeded && e.score == 2 && !e.ua_score &&
            e.compact_mutations == 5 && e.nodes == 10 && e.edges == 9 && e.mutations == 2 && e.alleles == 2 &&
            j.reassignment.score == 2 && j.compact.mutations == 5);
  }
}
void scientific(const char *path, storage_backend backing, uint32_t workers, size_t count, unsigned rounds,
                unsigned variant = 0) {
  auto o = larch3_test::options(backing, workers);
  memory_budget main{64 * ft::mib}, oracle{32 * ft::mib};
  error err{};
  {
    larch3::workspace w{main, o};
    larch3::object_handle source{}, out{};
    REQUIRE(w.load("source", path, source, err));
    const auto *input = w.graph_view(source, err);
    REQUIRE(input);
    fitch_test::frozen before{*input};
    const auto held = w.reserved_bytes();
    larch3::resident_minimum_feedback_report r{};
    REQUIRE(w.spr_min_feedback("out", source, 1979, count, 2, 20, 3, rounds, out, r, err));
    CHECK(r.published && !r.cancelled && r.problem == errc::none && same(r.source, source) &&
          same(r.result, out) && r.initialized && r.base_attempted && r.base_added &&
          r.attempted_rounds == rounds && r.completed_rounds == rounds &&
          r.reserved_bytes == held + o.merge_bytes + o.output_bytes + o.controller_bytes +
                                  count * (o.working_bytes + o.output_bytes) &&
          w.object_count() == 2 && w.reserved_bytes() == held + o.output_bytes);
    released(r);
    CHECK(input->nodes.size() == (variant == 2 ? 12u : 11u) &&
          input->edges.size() == (variant == 2 ? 15u : 12u) &&
          input->mutations.size() == (variant == 1   ? 12u
                                      : variant == 2 ? 14u
                                                     : 11u));
    snapshot(r.initial, 11, 12, 11);
    CHECK(r.merge.graphs_added == 1 + count * (rounds + 1) && r.merge.add_calls == r.merge.graphs_added &&
          r.merge.add_successes == r.merge.graphs_added && !r.merge.add_failures &&
          r.merge.snapshot_calls == rounds + 1 && !r.merge.snapshot_failures);
    if (!variant)
      CHECK(r.merge.source_nodes == 11 + 10 * count * (rounds + 1) &&
            r.merge.source_edges == 12 + 9 * count * (rounds + 1) &&
            r.merge.duplicate_nodes == 9 * count * (rounds + 1) - 6 &&
            r.merge.duplicate_edges == 9 * count * (rounds + 1) - 14);
    for (unsigned round = 0; round < rounds; ++round) {
      graph literal{};
      REQUIRE(ft::selected_tree(literal, {.memory = &oracle}, err, bool(round)));
      trajectory(r.round[round], count, workers, round, literal);
      snapshot(r.round[round].snapshot, 17, 26, 17);
      CHECK(r.round[round].phase.preparation.source_nodes == (round ? 17u : 11u) &&
            r.round[round].phase.preparation.source_edges == (round ? 26u : 12u));
    }
    const auto *result = w.graph_view(out, err);
    REQUIRE(result);
    CHECK(result->memory != input->memory && r.output.current_bytes == result->memory->current() &&
          payload(*input, before)); // Observe source ledgers before dense oracle materialization.
    CHECK(ft::science(*result));
    fitch_test::frozen immutable{*result};
    REQUIRE(w.drop_graph(source, err));
    CHECK(!w.graph_view(source, err) && w.object_count() == 1);
    larch3::resident_validation_report validation{};
    REQUIRE(w.validate_graphs(&out, 1, validation, err));
    CHECK(validation.batch.succeeded == 1 && immutable.unchanged(*result) && ft::science(*result));
    w.clear();
  }
  CHECK(!main.current() && !oracle.current());
}
void neutral(const char *path) {
  auto o = larch3_test::options(storage_backend::cdra, 4);
  memory_budget main{64 * ft::mib};
  error err{};
  {
    larch3::workspace w{main, o};
    larch3::object_handle source{}, out{};
    REQUIRE(w.load("source", path, source, err));
    larch3::resident_minimum_feedback_report r{};
    REQUIRE(w.spr_min_feedback("zero", source, 1979, 2, 2, 20, 3, 2, out, r, err));
    snapshot(r.initial, 10, 9, 0);
    CHECK(r.merge.graphs_added == 5 && r.completed_rounds == 2);
    for (unsigned round = 0; round < 2; ++round) {
      const auto &rr = r.round[round];
      snapshot(rr.snapshot, 10, 9, 0);
      CHECK(rr.baseline_added == 2 && !rr.endpoint_added && !rr.endpoint_eligible &&
            rr.phase.preparation.prepared && !rr.phase.preparation.minimum_mutations &&
            !rr.phase.publication.started);
      for (unsigned i = 0; i < 2; ++i) {
        const auto &s = rr.phase.jobs[i].search;
        CHECK(s.score_known && !s.initial_score && !s.score && !s.ua_score && s.converged &&
              s.completed_epochs == 1 && !s.committed_epochs && rr.baseline[i].added &&
              !rr.baseline[i].score && !rr.endpoint[i].attempted && !rr.endpoint[i].add_attempted);
      }
    }
    released(r);
    CHECK(!w.graph_view(out, err)->mutations.size());
    w.clear();
  }
  CHECK(!main.current());
}
errc reject(larch3::workspace &w, memory_budget &main, const char *dest, larch3::object_handle source,
            size_t count, uint64_t radius, uint64_t cap, uint64_t epochs, uint64_t rounds,
            bool cancel = false) {
  const auto before = observe(main);
  const auto owned = w.owned_bytes(), reserved = w.reserved_bytes();
  const auto objects = w.object_count();
  auto out = sentinel;
  error err{};
  larch3::resident_minimum_feedback_report r{};
  r.initialized = true;
  r.published = true;
  CHECK(!w.spr_min_feedback(dest, source, 1979, count, radius, cap, epochs, rounds, out, r, err) &&
        same(out, sentinel) && same(r.source, source) && !r.initialized && !r.base_attempted &&
        !r.initial.attempted && !r.published && r.cancelled == cancel && same(before, observe(main)) &&
        owned == w.owned_bytes() && reserved == w.reserved_bytes() && objects == w.object_count());
  return err.code;
}
void guards_and_slots(const char *path) {
  auto o = larch3_test::options(storage_backend::chain, 1);
  ogi::stop_source stop{};
  o.cancellation = stop.get_token();
  memory_budget main{64 * ft::mib}, other_memory{64 * ft::mib};
  error err{};
  {
    larch3::workspace w{main, o}, other{other_memory, o};
    larch3::object_handle source{}, foreign{}, tree{}, fragment{}, fill{}, missing{};
    REQUIRE(w.load("source", path, source, err) && other.load("foreign", path, foreign, err));
    CHECK(reject(w, main, "bad-name", source, 1, 2, 20, 3, 2) == errc::malformed);
    for (unsigned variant = 0; variant < 7; ++variant)
      CHECK(reject(w, main, "out", source,
                   variant == 0   ? 0
                   : variant == 1 ? 5
                                  : 1,
                   variant == 2 ? 0 : 2, variant == 3 ? 0 : 20, variant == 4 ? 0 : 3,
                   variant == 5   ? 0
                   : variant == 6 ? 3
                                  : 2) ==
            errc::resource_limit); // Explicit overflow cases follow, without invoking a native epoch.
    CHECK(reject(w, main, "out", source, 1, 2, __UINT64_MAX__, 3, 2) == errc::overflow &&
          reject(w, main, "out", source, 1, 2, 20, __UINT64_MAX__, 2) == errc::overflow);
    reject(w, main, "out", {}, 1, 2, 20, 3, 2);
    reject(w, main, "out", foreign, 1, 2, 20, 3, 2);
    REQUIRE(w.sample("tree", source, 1979, 0, tree, err));
    larch3::resident_extraction_report extracted{};
    REQUIRE(w.extract_clade("fragment", tree, 2, fragment, extracted, err));
    reject(w, main, "out", fragment, 1, 2, 20, 3, 2);
    REQUIRE(w.drop_graph(fragment, err) && w.drop_graph(tree, err));
    while (w.object_count() < 15) {
      char name[32]{};
      snprintf(name, sizeof name, "fill_%llu", (unsigned long long)w.object_count());
      REQUIRE(w.load(name, path, fill, err));
    }
    auto out = source;
    larch3::resident_minimum_feedback_report r{};
    REQUIRE(w.spr_min_feedback("one", source, 1979, 1, 2, 20, 3, 2, out, r, err));
    CHECK(same(r.source, source) && !same(out, source) && w.object_count() == 16);
    const auto old = out;
    reject(w, main, "full", source, 1, 2, 20, 3, 2);
    REQUIRE(w.drop_graph(old, err));
    REQUIRE(w.spr_min_feedback("one", source, 1979, 1, 2, 20, 3, 1, out, r, err));
    CHECK(out.slot == old.slot && out.generation > old.generation && !w.graph_view(old, err));
    reject(w, main, "one", source, 1, 2, 20, 3, 2);
    REQUIRE(w.drop_graph(fill, err) && stop.request_stop());
    reject(w, main, "stop", source, 1, 2, 20, 3, 2, true);
    CHECK(!w.lookup("full", missing, err));
    w.clear();
    other.clear();
  }
  CHECK(!main.current() && !other_memory.current());
}
void failures_prefix(const char *path, unsigned kind) {
  auto o = larch3_test::options(storage_backend::chain, 1);
  if (kind == 0) o.max_nodes = 13;
  if (kind == 1) o.max_edges = 18;
  if (kind == 2) o.max_nodes = 16;
  if (kind == 3) o.max_edges = 25;
  if (kind == 5) o.controller_bytes = 1;
  if (kind == 6) o.working_bytes = 1;
  if (kind == 7) o.output_bytes = 1;
  if (kind == 8) {
    o.emission = fitch_emission::transition_journal;
    o.max_journal_entries = 1;
  }
  memory_budget main{64 * ft::mib};
  error err{};
  {
    larch3::workspace w{main, o};
    larch3::object_handle source{}, out = sentinel, missing{};
    REQUIRE(w.load("source", path, source, err));
    const auto *input = w.graph_view(source, err);
    REQUIRE(input);
    fitch_test::frozen before{*input};
    const auto owned = w.owned_bytes(), reserved = w.reserved_bytes();
    larch3::resident_minimum_feedback_report r{};
    CHECK(!w.spr_min_feedback("retry", source, 1979, 2, 2, kind == 4 ? 19 : 20, 3, 2, out, r, err) &&
          same(out, sentinel) && !r.published && r.problem != errc::none && w.object_count() == 1 &&
          w.owned_bytes() == owned && w.reserved_bytes() == reserved && !w.lookup("retry", missing, err) &&
          payload(*input, before));
    released(r);
    CHECK(!r.output.current_bytes);
    const auto &rr = r.round[0];
    if (kind < 4) {
      CHECK(r.initial.validated && rr.baseline[0].verified && rr.baseline[1].verified);
      if (kind < 2)
        CHECK(rr.baseline[0].add_attempted && !rr.baseline[0].added && !rr.baseline[1].add_attempted &&
              !rr.baseline_added && !rr.phase.search.started && r.merge.graphs_added == 1 &&
              r.merge.add_calls == 2 && r.merge.add_failures == 1);
      else
        CHECK(rr.baseline_added == 2 && rr.phase.search.succeeded == 2 && rr.endpoint[0].verified &&
              rr.endpoint[1].verified && rr.endpoint[0].add_attempted && !rr.endpoint[0].added &&
              !rr.endpoint[1].add_attempted && r.merge.graphs_added == 3 && r.merge.add_calls == 4 &&
              r.merge.add_failures == 1);
      CHECK(!rr.snapshot.attempted && !r.completed_rounds);
    }
    if (kind == 4) {
      CHECK(rr.baseline_added == 2 && rr.phase.search.failed == 2 && !rr.endpoint_eligible &&
            !rr.endpoint[0].attempted && !rr.snapshot.attempted && r.merge.graphs_added == 3);
      for (unsigned i = 0; i < 2; ++i)
        CHECK(rr.phase.jobs[i].search.score_known && rr.phase.jobs[i].search.score == 4 &&
              !rr.phase.jobs[i].search.committed_epochs && rr.phase.jobs[i].search.last.incomplete &&
              rr.phase.jobs[i].search.last.best_score == 3);
      REQUIRE(w.spr_min_feedback("retry", source, 1979, 2, 2, 20, 3, 2, out, r, err));
      CHECK(r.published && ft::science(*w.graph_view(out, err)));
    }
    if (kind == 8)
      CHECK(rr.baseline_batch.started && !rr.baseline_added && !rr.baseline[0].add_attempted &&
            !rr.baseline[1].add_attempted && !rr.phase.search.started && r.merge.graphs_added == 1);
    w.clear();
  }
  CHECK(!main.current());
}
void quota(const char *path, bool short_by_one) {
  auto o = larch3_test::options(storage_backend::chain, 1);
  o.aggregate_bytes = 272 * ft::mib - uint64_t(short_by_one);
  memory_budget main{64 * ft::mib};
  error err{};
  {
    larch3::workspace w{main, o};
    larch3::object_handle source{}, out = sentinel;
    REQUIRE(w.load("source", path, source, err));
    larch3::resident_minimum_feedback_report r{};
    const auto before = observe(main);
    const bool okay = w.spr_min_feedback("out", source, 1979, 2, 2, 20, 3, 2, out, r, err);
    CHECK(r.reserved_bytes == 272 * ft::mib);
    if (short_by_one)
      CHECK(!okay && same(out, sentinel) && !r.initialized && !r.initial.attempted &&
            same(before, observe(main)));
    else
      CHECK(okay && r.published && w.object_count() == 2);
    w.clear();
  }
  CHECK(!main.current());
}
void held_owners(const char *path) {
  auto o = larch3_test::options(storage_backend::cdra, 4);
  o.aggregate_bytes = 1024 * ft::mib;
  memory_budget main{64 * ft::mib};
  error err{};
  {
    larch3::workspace w{main, o};
    larch3::object_handle source{}, tree{}, out{};
    REQUIRE(w.load("source", path, source, err) && w.sample("tree", source, 1979, 0, tree, err));
    constexpr uint64_t roots[]{1, 1, 1, 1};
    larch3::run_handle run{};
    REQUIRE(w.begin_run("held", tree, roots, 4, 2, 1, 2718, run, err));
    larch3::merger_handle merger{};
    larch3::resident_merger_begin_report opened{};
    REQUIRE(w.begin_merger("builder", source, merger, opened, err));
    const auto *view = w.search_view(run, err);
    REQUIRE(view && view->atlas());
    larch3::run_stats before{}, after{};
    larch3::merger_stats mb{}, ma{};
    REQUIRE(w.inspect(run, before, err) && w.inspect_merger(merger, mb, err));
    charge budgets[14]{};
    budgets[0] = observe(*view->atlas()->memory());
    budgets[1] = observe(view->metrics().merge_budget);
    const graph *graphs[8]{};
    for (unsigned i = 0; i < 4; ++i) {
      graphs[i] = view->projection(i);
      graphs[i + 4] = view->output(i);
      for (unsigned p = 0; p < 3; ++p) budgets[2 + 3 * i + p] = observe(view->graph_budget(i, p));
    }
    const auto reserved = w.reserved_bytes();
    // Each journal product fits, but the combined candidate + epoch span does
    // not. Reject before any private owner or source work, with held owners live.
    constexpr uint64_t huge_cap = __SIZE_MAX__ / sizeof(radius_spr_candidate);
    uint64_t candidate_bytes{}, combined_bytes{};
    CHECK(checked_mul(huge_cap, sizeof(radius_spr_candidate), candidate_bytes) &&
          !checked_add(candidate_bytes, sizeof(radius_spr_report), combined_bytes));
    const auto *unchanged_source = w.graph_view(source, err);
    REQUIRE(unchanged_source);
    fitch_test::frozen source_before{*unchanged_source};
    CHECK(reject(w, main, "overflow", source, 1, 2, huge_cap, 1, 2) == errc::overflow);
    CHECK(payload(*unchanged_source, source_before));
    larch3::resident_minimum_feedback_report r{};
    REQUIRE(w.spr_min_feedback("out", source, 1979, 2, 2, 20, 3, 2, out, r, err));
    REQUIRE(w.inspect(run, after, err) && w.inspect_merger(merger, ma, err));
    CHECK(r.reserved_bytes == reserved + o.merge_bytes + o.output_bytes + o.controller_bytes +
                                  2 * (o.working_bytes + o.output_bytes) &&
          after.reserved_bytes == before.reserved_bytes + o.output_bytes && before.phase == after.phase &&
          before.completed_waves == after.completed_waves &&
          before.completed_trials == after.completed_trials && before.query_count == after.query_count &&
          mb.phase == ma.phase && mb.nodes == ma.nodes && mb.edges == ma.edges &&
          mb.merger.current_bytes == ma.merger.current_bytes &&
          mb.merger.allocations == ma.merger.allocations && w.search_view(run, err) == view &&
          same(budgets[0], observe(*view->atlas()->memory())) &&
          same(budgets[1], observe(view->metrics().merge_budget)));
    for (unsigned i = 0; i < 4; ++i) {
      CHECK(graphs[i] == view->projection(i) && graphs[i + 4] == view->output(i));
      for (unsigned p = 0; p < 3; ++p) CHECK(same(budgets[2 + 3 * i + p], observe(view->graph_budget(i, p))));
    }
    CHECK(ft::science(*w.graph_view(out, err)));
    w.clear();
  }
  CHECK(!main.current());
}
void commands(const char *path) {
  auto o = larch3_test::options(storage_backend::cdra, 4);
  memory_budget main{64 * ft::mib}, parse{16 * ft::mib};
  error err{};
  {
    larch3::workspace w{main, o};
    larch3::object_handle source{}, out{};
    REQUIRE(w.load("source", path, source, err));
    larch3::command_frontend front{parse};
    larch3::dispatch_result r{};
    REQUIRE(front.begin(text("spr_min_feedback(out,source,1979,2,2,"), err));
    CHECK(front.refine(4, err) == larch3::parse_status::need_input);
    REQUIRE(front.append(text("20,3,2);"), err));
    CHECK(front.refine(4, err) == larch3::parse_status::ready);
    REQUIRE(front.dispatch(w, nullptr, r, err) && w.lookup("out", out, err));
    CHECK(r.committed_commands == 1 && ft::science(*w.graph_view(out, err)));
    const auto once = observe(main);
    REQUIRE(front.dispatch(w, nullptr, r, err));
    CHECK(r.committed_commands == 1 && same(once, observe(main)));
    REQUIRE(front.begin(text("spr_min_feedback(truncated,source,1979,2,2,19,3,2); drop(source);"), err));
    CHECK(front.refine(4, err) == larch3::parse_status::ready && !front.dispatch(w, nullptr, r, err) &&
          !r.committed_commands && w.graph_view(source, err) && !w.lookup("truncated", out, err));
    const auto failed = observe(main);
    CHECK(!front.dispatch(w, nullptr, r, err) && same(failed, observe(main)));
    REQUIRE(front.begin(text("spr_min_feedback(written,source,1979,1,2,20,3,2); drop(source);"), err));
    CHECK(front.refine(4, err) == larch3::parse_status::ready);
    auto *file = fopen("/dev/full", "w");
    REQUIRE(file);
    CHECK(!setvbuf(file, nullptr, _IONBF, 0));
    CHECK(!front.dispatch(w, file, r, err) && r.committed_commands == 1 && err.code == errc::io &&
          w.graph_view(source, err));
    fclose(file);
    REQUIRE(w.lookup("written", out, err));
    const auto written = observe(main);
    CHECK(!front.dispatch(w, nullptr, r, err) && r.committed_commands == 1 && same(written, observe(main)));
    w.clear();
  }
  CHECK(!main.current() && !parse.current());
}
} // namespace
int main() {
  char directory[] = "/tmp/ogi-min-feedback-XXXXXX";
  if (!mkdtemp(directory)) {
    perror("mkdtemp");
    return 1;
  }
  char paths[4][512]{};
  for (unsigned variant = 0; variant < 4; ++variant) {
    snprintf(paths[variant], sizeof paths[variant], "%s/source%u.pb", directory, variant);
    memory_budget memory{32 * ft::mib};
    graph source{};
    error err{};
    if (!ft::emit(source, {.memory = &memory}, err, variant) ||
        !save_native(source, paths[variant], memory, err))
      return 1;
  }
  scientific(paths[0], storage_backend::chain, 1, 1, 1);
  scientific(paths[0], storage_backend::chain, 1, 2, 2);
  scientific(paths[0], storage_backend::cdra, 4, 4, 2);
  scientific(paths[1], storage_backend::chain, 1, 1, 2, 1);
  scientific(paths[2], storage_backend::cdra, 4, 2, 2, 2);
  neutral(paths[3]);
  guards_and_slots(paths[0]);
  for (unsigned kind = 0; kind < 9; ++kind) failures_prefix(paths[0], kind);
  quota(paths[0], false);
  quota(paths[0], true);
  held_owners(paths[0]);
  commands(paths[0]);
  for (auto &path : paths) CHECK(!unlink(path));
  CHECK(!rmdir(directory));
  if (!failures)
    puts("resident private canonical baseline-first feedback science/history/atomicity tests passed");
  return failures ? 1 : 0;
}
