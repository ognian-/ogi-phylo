#include "larch3_science_fixture.hpp"
#include "spr_min_collect_fixture.hpp"
#include "subdags_final_context_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <unistd.h>

using namespace ogi_phylo;
namespace ct = collect_test;
namespace ft = feedback_test;
namespace sd = subdag_test;
namespace sf = subdags_test;
namespace {
int failures{};
void check(bool good, int line) {
  if (!good) {
    fprintf(stderr, "retained collect assertion at %d\n", line);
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
bool equal(larch3::object_handle a, larch3::object_handle b) {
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
bool temporary_descriptors_retired(charge before, charge after) {
  // The shared factory allocates MAIN working/graph descriptors, not public
  // objects. Their allocation/peak history remains real after destruction.
  return before.current == after.current && before.copies == after.copies &&
         before.scratch == after.scratch && before.allocations <= after.allocations &&
         before.peak <= after.peak && before.scratch_peak <= after.scratch_peak;
}
bool same(larch3::resident_merge_budget a, larch3::resident_merge_budget b) {
  return a.limit_bytes == b.limit_bytes && a.current_bytes == b.current_bytes &&
         a.peak_bytes == b.peak_bytes && a.scratch_peak_bytes == b.scratch_peak_bytes &&
         a.allocations == b.allocations && a.tracked_copy_bytes == b.tracked_copy_bytes;
}
bool same(retained_subdag_state a, retained_subdag_state b) {
  return a.intent_count == b.intent_count && a.matched_intents == b.matched_intents &&
         a.reconciled_prefix_nodes == b.reconciled_prefix_nodes && a.dirty == b.dirty;
}
bool same_native(const larch3::merger_stats &a, const larch3::merger_stats &b) {
  return a.handle.owner == b.handle.owner && a.handle.generation == b.handle.generation &&
         a.phase == b.phase && a.nodes == b.nodes && a.edges == b.edges && same(a.retained, b.retained) &&
         same(a.merger, b.merger) && a.problem == b.problem && a.problem_offset == b.problem_offset;
}
bool payload(const graph &g, const fitch_test::frozen &before) {
  bool good = fitch_test::frozen::size(g) == before.count;
  if (good) before.transfer(g, nullptr, good);
  return good && !memcmp(&g.metrics, &before.metrics, sizeof(g.metrics)) &&
         !memcmp(&g.genome_storage.metrics(), &before.genomes, sizeof(before.genomes));
}
bool begin(larch3::workspace &w, larch3::object_handle base, larch3::merger_handle &h, error &err) {
  larch3::resident_merger_begin_report r{};
  return w.begin_merger("builder", base, h, r, err) && r.base_added && r.status.nodes == 11 &&
         r.status.edges == 12;
}
void released(const larch3::resident_merger_collect_report &r) {
  CHECK(!r.source_budget.current_bytes && !r.controller.current_bytes);
  for (size_t i = 0; i < r.count && i < 4; ++i)
    CHECK(!r.working[i].current_bytes && !r.assigned[i].current_bytes);
}
void snapshot(const larch3::resident_feedback_snapshot &s, uint64_t n, uint64_t e, uint64_t m) {
  CHECK(s.attempted && s.complete && s.validated && s.nodes == n && s.edges == e && s.mutations == m &&
        s.alleles == m && s.validation.nodes_checked == n && s.validation.edges_checked == e &&
        s.plan.attempted && s.plan.valid);
}
void inventory(larch3::workspace &w, larch3::merger_handle h) {
  error err{};
  larch3::workspace_snapshot all{};
  larch3::merger_stats status{};
  REQUIRE(w.list_objects(all, err) && w.inspect_merger(h, status, err));
  CHECK(all.has_merger && same_native(all.merger.status, status) && all.graph_count == w.object_count() &&
        all.owned_bytes == all.main_owned_bytes + all.private_owned_bytes + all.run_owned_bytes +
                               status.merger.current_bytes &&
        all.reserved_bytes == all.main_reserved_bytes + all.private_reserved_bytes + all.run_reserved_bytes +
                                  status.merger.limit_bytes &&
        all.owned_bytes == w.owned_bytes() && all.reserved_bytes == w.reserved_bytes());
}
void phase(const larch3::resident_merger_collect_report &r, uint32_t workers, bool second) {
  const auto count = r.count;
  const auto &p = r.phase;
  const uint64_t minimum = second ? 2 : 5, baseline = second ? 2 : 4, ranked = second ? 0 : 2;
  CHECK(r.attempted && r.completed && !r.cancelled && r.problem == errc::none && r.baseline_added == count &&
        r.alternatives_added == count * ranked && p.sample_seed == 1979 && p.start == r.start &&
        p.count == count && p.radius == 3 && p.pair_cap == 28 && p.max_moves == 2 && !p.published &&
        !p.cancelled && p.preparation.prepared && p.preparation.minimum_mutations == minimum &&
        p.sampling.succeeded == count && p.search.succeeded == count &&
        p.search.workers_used == (workers < count ? workers : count) && r.baseline_batch.succeeded == count &&
        p.native_source_current_bytes == p.search_source_current_bytes &&
        p.native_source_current_bytes == r.baseline_source_current_bytes &&
        p.native_controller_current_bytes && p.search_controller_current_bytes &&
        r.baseline_controller_current_bytes);
  for (size_t i = 0; i < count; ++i) {
    const auto &j = p.jobs[i];
    const auto &s = j.search;
    const auto &b = r.baseline[i];
    CHECK(j.id == r.start + i && !j.source.owner && j.initialized &&
          j.search_status == sampling_job_status::succeeded && s.attempted && s.baseline_scored &&
          s.complete && !s.incomplete && !s.cancelled && s.baseline_score == baseline &&
          !s.baseline_ua_score && s.pairs == 28 && s.invalid_pairs == 8 && s.scored_pairs == 20 &&
          s.profitable_pairs == (second ? 0u : 6u) && s.ties == (second ? 4u : 14u) &&
          s.worse == (second ? 16u : 0u) && s.query_count == 21 && s.ranked_moves == ranked &&
          s.live_nodes == 10 && s.live_edges == 9 && s.node_slots == 30 && s.edge_slots == 89 &&
          j.working.trial_committed == 0 && j.working.trial_rolled_back == 20 + ranked && b.attempted &&
          b.verified && b.add_attempted && b.added && b.score == baseline && !b.ua_score &&
          b.compact_mutations == minimum && b.nodes == 10 && b.edges == 9 && b.mutations == baseline &&
          b.alleles == baseline && p.views[i].selection.selected_mutations == minimum);
    if (second)
      CHECK(!p.views[i].selection.choice_groups && !p.views[i].selection.rng_draws &&
            p.views[i].selection.source_edges_examined == 12);
  }
  for (unsigned k = 0; k < 4; ++k) {
    const auto &rank = r.rank[k];
    if (k >= ranked) {
      CHECK(!rank.eligible && !rank.added && !rank.batch.started);
      for (size_t i = 0; i < count; ++i)
        CHECK(!rank.jobs[i].eligible && !rank.jobs[i].begun && !rank.jobs[i].assignment.attempted);
      continue;
    }
    const auto &witness = ct::ranked[k];
    CHECK(rank.rank == k && rank.eligible == count && rank.added == count && rank.batch.succeeded == count &&
          rank.batch.workers_used == (workers < count ? workers : count) &&
          rank.source_current_bytes == p.search_source_current_bytes && rank.controller_current_bytes);
    for (size_t i = 0; i < count; ++i) {
      const auto &j = rank.jobs[i];
      const auto &a = j.assignment;
      CHECK(j.eligible && j.begun && j.rolled_back && j.problem == errc::none &&
            j.selected.candidate_index == witness.index && j.selected.src == witness.src &&
            j.selected.dst == witness.dst && j.selected.lca == witness.lca &&
            j.selected.score == witness.score && !j.selected.ua_score && a.attempted && a.verified &&
            a.add_attempted && a.added && a.score == witness.score && !a.ua_score && a.nodes == 10 &&
            a.edges == 9 && a.mutations == witness.score && a.alleles == witness.score);
    }
  }
  if (second)
    CHECK(!p.publication.started && !p.publication_source_current_bytes &&
          !p.publication_controller_current_bytes);
  else
    CHECK(p.publication.succeeded == count);
  released(r);
}
void scientific(const char *path, storage_backend backing, uint32_t workers) {
  auto options = larch3_test::options(backing, workers);
  memory_budget main{64 * ct::mib};
  error err{};
  {
    larch3::workspace w{main, options};
    larch3::object_handle source{}, first{}, last{};
    larch3::merger_handle h{};
    REQUIRE(w.load("source", path, source, err) && begin(w, source, h, err));
    const auto stale_source = source;
    REQUIRE(w.drop_graph(source, err)); // Collection has NO public source to pin or reload.
    const auto held = w.reserved_bytes();
    const auto history = observe(main);
    larch3::resident_merger_collect_report r{};
    REQUIRE(w.collect_merger(h, 1979, 0, 3, 3, 28, 2, r, err));
    phase(r, workers, false);
    snapshot(r.initial, 11, 12, 11);
    CHECK(r.before.nodes == 11 && r.before.edges == 12 && r.status.nodes == 19 && r.status.edges == 31 &&
          r.status.phase == larch3::merger_phase::ready && !r.status.retained.dirty &&
          r.reserved_bytes == held + options.output_bytes + options.controller_bytes +
                                  3 * (options.working_bytes + options.output_bytes) &&
          w.reserved_bytes() == held && w.object_count() == 0 &&
          temporary_descriptors_retired(history, observe(main)) && r.merge.graphs_added == 10 &&
          r.merge.source_nodes == 101 && r.merge.source_edges == 93 && r.merge.duplicate_nodes == 73 &&
          r.merge.duplicate_edges == 62 && r.merge.add_calls == 10 && r.merge.add_successes == 10 &&
          !r.merge.add_failures && r.merge.snapshot_calls == 1 && r.merge.add_projection_work.edges == 91 &&
          r.merge.add_projection_work.mutation_records == 34 && r.merge.add_alternative_work.edges == 2 &&
          r.merge.add_alternative_work.mutation_records == 4);
    larch3::resident_merger_prepared_publish_report published{};
    REQUIRE(w.publish_merger_prepared("first", h, first, published, err));
    CHECK(published.common.published && published.common.validated && published.plan.built &&
          published.plan.invalidated && published.common.merge.snapshot_calls == 2 &&
          ct::science(*w.graph_view(first, err)));
    const auto *old = w.graph_view(first, err);
    REQUIRE(old);
    fitch_test::frozen frozen{*old};
    REQUIRE(w.collect_merger(h, 1979, 3, 3, 3, 28, 2, r, err));
    phase(r, workers, true);
    snapshot(r.initial, 19, 31, 20);
    CHECK(r.initial.plan.hit && !r.initial.plan.built && r.merge.snapshot_calls == 3 &&
          r.merge.graphs_added == 13 && r.merge.add_calls == 13 && r.merge.add_successes == 13 &&
          r.merge.source_nodes == 131 && r.merge.source_edges == 120 && r.merge.duplicate_nodes == 100 &&
          r.merge.duplicate_edges == 89 && r.merge.add_projection_work.edges == 118 &&
          r.merge.add_projection_work.mutation_records == 40 && frozen.unchanged(*old) &&
          w.object_count() == 1);
    REQUIRE(w.publish_merger_prepared("last", h, last, published, err));
    CHECK(published.plan.hit && !published.plan.built && published.common.merge.snapshot_calls == 4 &&
          published.common.merge.graphs_added == 13 && frozen.unchanged(*old) &&
          ct::science(*w.graph_view(last, err)));
    // The earlier output owns an exclusive ledger. Observe it BEFORE dense science charges source copies.
    CHECK(frozen.unchanged(*old) && ct::science(*old));
    inventory(w, h);
    larch3::resident_merger_retire_report retired{};
    REQUIRE(w.retire_merger(h, retired, err));
    CHECK(!retired.released.current_bytes);
    const larch3::object_handle outputs[]{first, last};
    larch3::resident_validation_report valid{};
    REQUIRE(w.validate_graphs(outputs, 2, valid, err));
    CHECK(valid.batch.succeeded == 2);
    REQUIRE(w.load("replacement", path, source, err));
    CHECK(!w.graph_view(stale_source, err));
    REQUIRE(w.drop_graph(source, err) && w.drop_graph(first, err));
    REQUIRE(w.load("replacement", path, source, err));
    CHECK(source.slot == first.slot && source.generation > first.generation && !w.graph_view(first, err));
    w.clear();
  }
  CHECK(!main.current());
}
errc cheap(larch3::workspace &w, memory_budget &main, larch3::merger_handle h, uint64_t start = 0,
           size_t count = 1, uint64_t radius = 3, uint64_t cap = 28, uint64_t k = 2, bool cancelled = false) {
  error err{};
  larch3::merger_stats before{}, after{};
  const bool valid = w.inspect_merger(h, before, err);
  const auto history = observe(main);
  const auto owned = w.owned_bytes(), reserved = w.reserved_bytes(), objects = w.object_count();
  larch3::resident_merger_collect_report r{};
  r.completed = true;
  CHECK(!w.collect_merger(h, 1979, start, count, radius, cap, k, r, err) && !r.attempted && !r.completed &&
        !r.initial.attempted && r.cancelled == cancelled && r.problem == err.code &&
        same(history, observe(main)) && w.owned_bytes() == owned && w.reserved_bytes() == reserved &&
        w.object_count() == objects);
  const auto code = err.code;
  if (valid) {
    CHECK(w.inspect_merger(h, after, err) && same_native(before, after));
  }
  return code;
}
void guards_and_slots(const char *path) {
  auto options = larch3_test::options(storage_backend::chain, 1);
  ogi::stop_source stop{};
  options.cancellation = stop.get_token();
  memory_budget main{64 * ct::mib}, other_memory{64 * ct::mib};
  error err{};
  {
    larch3::workspace w{main, options}, other{other_memory, options};
    larch3::object_handle base{}, other_base{}, fill{}, out = sentinel;
    larch3::merger_handle h{}, foreign{};
    REQUIRE(w.load("base", path, base, err) && other.load("base", path, other_base, err) &&
            begin(w, base, h, err) && begin(other, other_base, foreign, err));
    CHECK(cheap(w, main, h, 0, 0) == errc::resource_limit);
    CHECK(cheap(w, main, h, 0, 5) == errc::resource_limit);
    CHECK(cheap(w, main, h, 0, 1, 0) == errc::resource_limit);
    CHECK(cheap(w, main, h, 0, 1, 3, 0) == errc::resource_limit);
    CHECK(cheap(w, main, h, 0, 1, 3, 28, 0) == errc::resource_limit);
    CHECK(cheap(w, main, h, 0, 1, 3, 28, 5) == errc::resource_limit);
    CHECK(cheap(w, main, h, __UINT64_MAX__, 2) == errc::overflow);
    CHECK(cheap(w, main, h, 0, 1, 3, __UINT64_MAX__) == errc::overflow);
    // Actual candidate/rank sizes, rather than fabricated graph counters, exercise the combined-byte guard.
    const uint64_t cap = __SIZE_MAX__ / sizeof(radius_spr_candidate);
    uint64_t candidate_bytes{}, rank_bytes{}, combined{};
    CHECK(checked_mul(cap, sizeof(radius_spr_candidate), candidate_bytes) &&
          checked_mul(2, sizeof(radius_spr_rank), rank_bytes) &&
          !checked_add(candidate_bytes, rank_bytes, combined));
    CHECK(cheap(w, main, h, 0, 1, 3, cap) == errc::overflow);
    cheap(w, main, {});
    cheap(w, main, foreign);
    cheap(w, main, {h.generation + 1, &w});
    while (w.object_count() < 16) {
      char name[32]{};
      snprintf(name, sizeof name, "fill_%llu", (unsigned long long)w.object_count());
      REQUIRE(w.load(name, path, fill, err));
    }
    const auto *input = w.graph_view(base, err);
    REQUIRE(input);
    fitch_test::frozen original{*input};
    larch3::resident_merger_collect_report r{};
    REQUIRE(w.collect_merger(h, 1979, 7, 2, 3, 28, 2, r, err));
    CHECK(r.completed && r.phase.jobs[0].id == 7 && r.phase.jobs[1].id == 8 && w.object_count() == 16 &&
          payload(*input, original));
    larch3::resident_merger_prepared_publish_report publication{};
    CHECK(!w.publish_merger_prepared("full", h, out, publication, err) && equal(out, sentinel) &&
          !publication.common.snapshot_attempted);
    REQUIRE(w.drop_graph(fill, err) && w.publish_merger_prepared("full", h, out, publication, err));
    CHECK(publication.common.published && ct::science(*w.graph_view(out, err)));
    const auto stale = h;
    larch3::resident_merger_retire_report retired{};
    REQUIRE(w.retire_merger(h, retired, err));
    cheap(w, main, stale);
    REQUIRE(begin(w, base, h, err));
    CHECK(h.generation > stale.generation);
    cheap(w, main, stale);
    REQUIRE(stop.request_stop());
    cheap(w, main, h, 0, 1, 3, 28, 2, true);
    w.clear();
    other.clear();
  }
  CHECK(!main.current() && !other_memory.current());
}
void incomplete_prefix(const char *path, uint64_t cap) {
  auto options = larch3_test::options(storage_backend::cdra, 4);
  memory_budget main{64 * ct::mib};
  error err{};
  {
    larch3::workspace w{main, options};
    larch3::object_handle base{}, prefix{}, final{};
    larch3::merger_handle h{};
    REQUIRE(w.load("base", path, base, err) && begin(w, base, h, err) && w.drop_graph(base, err));
    larch3::resident_merger_collect_report failed{};
    CHECK(!w.collect_merger(h, 1979, 0, 2, 3, cap, 2, failed, err));
    released(failed);
    CHECK(failed.attempted && !failed.completed && failed.problem != errc::none &&
          failed.baseline_added == 2 && !failed.alternatives_added && failed.status.nodes == 14 &&
          failed.status.edges == 19 && failed.status.phase == larch3::merger_phase::ready &&
          failed.merge.graphs_added == 3 && failed.merge.add_calls == 3 && !failed.merge.add_failures &&
          failed.phase.search.failed == 2 && !failed.rank[0].eligible && !failed.rank[0].batch.started &&
          failed.merge.snapshot_calls == 1);
    for (unsigned i = 0; i < 2; ++i)
      CHECK(failed.baseline[i].verified && failed.baseline[i].added &&
            failed.phase.jobs[i].search.incomplete && !failed.phase.jobs[i].search.complete &&
            failed.phase.jobs[i].search.pairs == cap && !failed.phase.jobs[i].search.ranked_moves);
    larch3::resident_merger_prepared_publish_report publication{};
    REQUIRE(w.publish_merger_prepared("prefix", h, prefix, publication, err));
    CHECK(ct::science(*w.graph_view(prefix, err), 1, 0));
    fitch_test::frozen frozen{*w.graph_view(prefix, err)};
    larch3::resident_merger_collect_report retry{};
    REQUIRE(w.collect_merger(h, 1979, 2, 2, 3, 28, 2, retry, err));
    released(retry);
    // Failure kept public baselines: the retry is a DIFFERENT current minimum, not a replay of raw BASE.
    CHECK(retry.initial.nodes == 14 && retry.initial.edges == 19 && retry.initial.mutations == 15 &&
          retry.phase.preparation.minimum_mutations == 4 && retry.baseline[0].compact_mutations == 4 &&
          retry.baseline[1].compact_mutations == 4 && retry.baseline_added == 2 &&
          retry.alternatives_added == 4 && retry.merge.graphs_added == 9 && retry.merge.source_nodes == 91 &&
          retry.merge.source_edges == 84 && retry.merge.duplicate_nodes == 64 &&
          retry.merge.duplicate_edges == 53 && frozen.unchanged(*w.graph_view(prefix, err)));
    REQUIRE(w.publish_merger_prepared("final", h, final, publication, err));
    CHECK(ct::science(*w.graph_view(final, err)) && frozen.unchanged(*w.graph_view(prefix, err)));
    w.clear();
  }
  CHECK(!main.current());
}
void failure(const char *path, unsigned kind) {
  auto options = larch3_test::options(storage_backend::chain, 1);
  if (kind == 0) options.max_nodes = 13;
  if (kind == 1) options.max_edges = 18;
  if (kind == 2) options.max_nodes = 18;
  if (kind == 3) options.max_edges = 30;
  if (kind == 4) options.output_bytes = 1;
  if (kind == 5) options.controller_bytes = 1;
  if (kind == 6) options.working_bytes = 1;
  if (kind == 7) {
    options.emission = fitch_emission::transition_journal;
    options.max_journal_entries = 1;
  }
  memory_budget main{64 * ct::mib};
  error err{};
  {
    larch3::workspace w{main, options};
    larch3::object_handle base{}, old{};
    larch3::merger_handle h{};
    REQUIRE(w.load("base", path, base, err) && begin(w, base, h, err));
    if (kind < 4) {
      larch3::resident_merger_prepared_publish_report published{};
      REQUIRE(w.publish_merger_prepared("old", h, old, published, err));
      CHECK(ft::science(*w.graph_view(old, err), false));
    }
    const auto *input = w.graph_view(base, err);
    REQUIRE(input);
    fitch_test::frozen frozen{*input};
    const auto *previous = kind < 4 ? w.graph_view(old, err) : input;
    REQUIRE(previous);
    fitch_test::frozen previous_frozen{*previous};
    const auto objects = w.object_count();
    const auto history = observe(main);
    const auto reserved = w.reserved_bytes();
    larch3::resident_merger_collect_report r{};
    CHECK(!w.collect_merger(h, 1979, 0, 3, 3, 28, 2, r, err) && r.attempted && !r.completed &&
          r.problem == err.code && r.problem != errc::none && w.object_count() == objects &&
          temporary_descriptors_retired(history, observe(main)) && w.reserved_bytes() == reserved &&
          payload(*input, frozen));
    released(r);
    if (kind < 4) {
      CHECK(r.status.phase == larch3::merger_phase::failed && r.merge.add_failures == 1);
      if (kind < 2) {
        CHECK(!r.baseline_added && !r.phase.search.started && r.merge.graphs_added == 1 &&
              r.merge.add_calls == 2 && r.baseline[0].add_attempted && !r.baseline[0].added);
        for (unsigned i = 0; i < 3; ++i)
          CHECK(r.baseline[i].verified && (i == 0 || !r.baseline[i].add_attempted));
        CHECK(kind ? r.status.edges == 18 : r.status.nodes == 13);
      } else {
        CHECK(r.baseline_added == 3 && r.alternatives_added == 3 && r.rank[0].added == 3 &&
              r.rank[1].eligible == 3 && !r.rank[1].added && r.merge.graphs_added == 7 &&
              r.merge.add_calls == 8 && r.merge.add_successes == 7);
        for (unsigned i = 0; i < 3; ++i)
          CHECK(r.rank[1].jobs[i].assignment.verified && r.rank[1].jobs[i].rolled_back &&
                r.rank[1].jobs[i].assignment.add_attempted == (i == 0) &&
                !r.rank[1].jobs[i].assignment.added);
        CHECK(kind == 3 ? r.status.edges == 30 : r.status.nodes == 18);
      }
      cheap(w, main, h);
      larch3::resident_merger_prepared_publish_report denied{};
      old = sentinel;
      CHECK(!w.publish_merger_prepared("denied", h, old, denied, err) && equal(old, sentinel) &&
            !denied.common.snapshot_attempted && !denied.common.reconciliation.attempted);
    } else {
      CHECK(r.status.phase == larch3::merger_phase::ready && r.status.nodes == 11 && r.status.edges == 12 &&
            r.merge.graphs_added == 1 && r.merge.add_calls == 1 && !r.baseline_added &&
            !r.alternatives_added);
      if (kind == 4)
        CHECK(!r.initial.complete && !r.initial.validated);
      else
        CHECK(r.initial.complete && r.initial.validated);
      // Cache/allocation work need not roll back, but the native owner remains reusable after temporary
      // failure.
      larch3::resident_merger_add_report added{};
      REQUIRE(w.add_merger(h, base, added, err));
      CHECK(added.input.added && added.status.phase == larch3::merger_phase::ready);
    }
    if (kind < 4)
      CHECK(previous_frozen.unchanged(*previous));
    else
      CHECK(payload(*previous, previous_frozen));
    larch3::resident_merger_retire_report retired{};
    REQUIRE(w.retire_merger(h, retired, err));
    CHECK(!retired.released.current_bytes);
    if (kind < 4) CHECK(previous_frozen.unchanged(*previous) && ft::science(*previous, false));
    // Retiring deallocates MAIN owner descriptors, so compare source science,
    // not its shared MAIN current/allocation ledger, after that lifecycle step.
    CHECK(payload(*input, frozen));
    w.clear();
  }
  CHECK(!main.current());
}
void quota(const char *path, bool enough) {
  auto options = larch3_test::options(storage_backend::chain, 1);
  options.aggregate_bytes = 272 * ct::mib - !enough;
  memory_budget main{64 * ct::mib};
  error err{};
  {
    larch3::workspace w{main, options};
    larch3::object_handle base{};
    larch3::merger_handle h{};
    REQUIRE(w.load("base", path, base, err) && begin(w, base, h, err));
    const auto history = observe(main);
    larch3::resident_merger_collect_report r{};
    const bool good = w.collect_merger(h, 1979, 0, 2, 3, 28, 2, r, err);
    CHECK(r.reserved_bytes == 272 * ct::mib &&
          (enough ? temporary_descriptors_retired(history, observe(main)) : same(history, observe(main))) &&
          w.reserved_bytes() == 96 * ct::mib);
    if (enough)
      CHECK(good && r.completed && r.merge.graphs_added == 7);
    else
      CHECK(!good && !r.attempted && !r.initial.attempted && r.merge.graphs_added == 1);
    released(r);
    w.clear();
  }
  CHECK(!main.current());
}
void readiness(const char *path, const char *waiting_path) {
  auto options = larch3_test::options(storage_backend::cdra, 4);
  memory_budget main{64 * ct::mib};
  error err{};
  {
    larch3::workspace w{main, options};
    larch3::object_handle base{}, tree{}, fragment{}, out{}, donor{};
    larch3::merger_handle h{};
    REQUIRE(w.load("base", path, base, err) && begin(w, base, h, err) &&
            w.sample("tree", base, 1979, 0, tree, err));
    larch3::resident_extraction_report extracted{};
    REQUIRE(w.extract_clade("a", tree, 2, fragment, extracted, err));
    larch3::resident_merger_fragment_report staged{};
    REQUIRE(w.stage_merger_fragment(h, fragment, staged, err));
    CHECK(staged.stage.retained && staged.status.retained.dirty);
    cheap(w, main, h);
    larch3::resident_merger_prepared_publish_report publication{};
    REQUIRE(w.publish_merger_prepared("ready", h, out, publication, err));
    CHECK(publication.common.reconciliation.ready && publication.common.status.retained.matched_intents == 1);
    larch3::resident_merger_collect_report collected{};
    REQUIRE(w.collect_merger(h, 1979, 0, 1, 3, 28, 2, collected, err));
    CHECK(collected.completed && collected.status.phase == larch3::merger_phase::staged &&
          collected.status.retained.dirty);
    cheap(w, main, h);
    REQUIRE(w.publish_merger_prepared("reconciled", h, out, publication, err));
    CHECK(publication.common.status.phase == larch3::merger_phase::ready &&
          !publication.common.status.retained.dirty);
    larch3::resident_merger_retire_report retired{};
    REQUIRE(w.retire_merger(h, retired, err) && begin(w, base, h, err));
    REQUIRE(w.load("donor", waiting_path, donor, err));
    larch3::resident_merger_stage_report selected{};
    REQUIRE(w.stage_merger(h, donor, sf::selected(sf::first(), true), selected, err));
    cheap(w, main, h);
    out = sentinel;
    REQUIRE(w.publish_merger_prepared("waiting", h, out, publication, err));
    CHECK(publication.common.reconciliation.waiting && !publication.common.published &&
          equal(out, sentinel) && publication.common.status.phase == larch3::merger_phase::waiting &&
          !publication.common.snapshot_attempted);
    cheap(w, main, h);
    w.clear();
  }
  CHECK(!main.current());
}
void held_run(const char *path) {
  auto options = larch3_test::options(storage_backend::cdra, 4);
  options.aggregate_bytes = 1024 * ct::mib;
  memory_budget main{64 * ct::mib};
  error err{};
  {
    larch3::workspace w{main, options};
    larch3::object_handle source{}, tree{};
    larch3::merger_handle h{};
    REQUIRE(w.load("source", path, source, err) && w.sample("tree", source, 1979, 0, tree, err) &&
            begin(w, source, h, err));
    constexpr uint64_t roots[]{1, 1, 1, 1};
    larch3::run_handle run{};
    REQUIRE(w.begin_run("held", tree, roots, 4, 2, 1, 2718, run, err));
    const auto *view = w.search_view(run, err);
    REQUIRE(view && view->atlas());
    larch3::run_stats before{}, after{};
    REQUIRE(w.inspect(run, before, err));
    charge budgets[14]{};
    const graph *graphs[8]{};
    budgets[0] = observe(*view->atlas()->memory());
    budgets[1] = observe(view->metrics().merge_budget);
    for (unsigned i = 0; i < 4; ++i) {
      graphs[i] = view->projection(i);
      graphs[i + 4] = view->output(i);
      for (unsigned p = 0; p < 3; ++p) budgets[2 + 3 * i + p] = observe(view->graph_budget(i, p));
    }
    const auto held = w.reserved_bytes();
    larch3::resident_merger_collect_report r{};
    REQUIRE(w.collect_merger(h, 1979, 0, 2, 3, 28, 2, r, err) && w.inspect(run, after, err));
    CHECK(r.reserved_bytes == held + options.output_bytes + options.controller_bytes +
                                  2 * (options.working_bytes + options.output_bytes) &&
          before.phase == after.phase && before.completed_trials == after.completed_trials &&
          before.query_count == after.query_count && w.reserved_bytes() == held &&
          w.search_view(run, err) == view && same(budgets[0], observe(*view->atlas()->memory())) &&
          same(budgets[1], observe(view->metrics().merge_budget)));
    for (unsigned i = 0; i < 4; ++i) {
      CHECK(graphs[i] == view->projection(i) && graphs[i + 4] == view->output(i));
      for (unsigned p = 0; p < 3; ++p) CHECK(same(budgets[2 + 3 * i + p], observe(view->graph_budget(i, p))));
    }
    inventory(w, h);
    w.clear();
  }
  CHECK(!main.current());
}
byte_view text(const char *value) { return {reinterpret_cast<const uint8_t *>(value), strlen(value)}; }
void commands(const char *path) {
  auto options = larch3_test::options(storage_backend::chain, 1);
  memory_budget main{64 * ct::mib}, parse{16 * ct::mib};
  error err{};
  {
    larch3::workspace w{main, options};
    larch3::object_handle base{}, out{};
    larch3::merger_handle h{};
    REQUIRE(w.load("base", path, base, err) && begin(w, base, h, err));
    larch3::command_frontend front{parse};
    larch3::dispatch_result result{};
    REQUIRE(front.begin(text("const prior=2;merger_collect(builder,1979,0,2,3,"), err));
    CHECK(front.refine(4, err) == larch3::parse_status::need_input);
    REQUIRE(front.append(text("28,2);"), err));
    CHECK(front.refine(4, err) == larch3::parse_status::ready);
    REQUIRE(front.dispatch(w, nullptr, result, err));
    CHECK(result.committed_commands == 1 && w.object_count() == 1);
    larch3::merger_stats before{}, after{};
    REQUIRE(w.inspect_merger(h, before, err));
    const auto history = observe(main);
    REQUIRE(front.dispatch(w, nullptr, result, err) && w.inspect_merger(h, after, err));
    CHECK(result.committed_commands == 1 && same_native(before, after) && same(history, observe(main)));
    REQUIRE(front.begin(text("merger_collect(builder,1979,2,1,3,11,2);drop(base);"), err));
    CHECK(front.refine(4, err) == larch3::parse_status::ready && !front.dispatch(w, nullptr, result, err) &&
          !result.committed_commands && w.graph_view(base, err));
    REQUIRE(w.inspect_merger(h, before, err));
    CHECK(!front.dispatch(w, nullptr, result, err));
    REQUIRE(w.inspect_merger(h, after, err));
    CHECK(same_native(before, after));
    REQUIRE(front.begin(text("merger_collect(builder,1979,3,1,3,28,2);drop(base);"), err));
    CHECK(front.refine(4, err) == larch3::parse_status::ready);
    auto *file = fopen("/dev/full", "w");
    REQUIRE(file);
    CHECK(!setvbuf(file, nullptr, _IONBF, 0));
    CHECK(!front.dispatch(w, file, result, err) && result.committed_commands == 1 && err.code == errc::io);
    fclose(file);
    REQUIRE(w.graph_view(base, err) && w.inspect_merger(h, before, err));
    CHECK(!front.dispatch(w, nullptr, result, err) && result.committed_commands == 1);
    REQUIRE(w.inspect_merger(h, after, err));
    CHECK(same_native(before, after));
    larch3::resident_merger_prepared_publish_report publication{};
    REQUIRE(w.publish_merger_prepared("out", h, out, publication, err));
    CHECK(ct::science(*w.graph_view(out, err)));
    w.clear();
  }
  CHECK(!main.current() && !parse.current());
}
} // namespace
int main() {
  char directory[] = "/tmp/ogi-retained-collect-XXXXXX";
  if (!mkdtemp(directory)) return 1;
  char path[512]{}, waiting[512]{};
  snprintf(path, sizeof path, "%s/source.pb", directory);
  snprintf(waiting, sizeof waiting, "%s/waiting.pb", directory);
  {
    memory_budget memory{32 * ct::mib};
    graph source{}, donor{};
    error err{};
    if (!ct::emit(source, {.memory = &memory}, err) || !save_native(source, path, memory, err) ||
        !sd::tiny::emit(sf::first(), donor, {.memory = &memory}, err) ||
        !save_native(donor, waiting, memory, err))
      return 1;
  }
  const storage_backend backings[]{storage_backend::chain, storage_backend::cdra};
  const uint32_t worker_counts[]{1, 4};
  for (auto backing : backings)
    for (auto workers : worker_counts) scientific(path, backing, workers);
  guards_and_slots(path);
  incomplete_prefix(path, 11);
  incomplete_prefix(path, 27);
  for (unsigned kind = 0; kind < 8; ++kind) failure(path, kind);
  quota(path, false);
  quota(path, true);
  readiness(path, waiting);
  held_run(path);
  commands(path);
  CHECK(!unlink(path) && !unlink(waiting) && !rmdir(directory));
  if (!failures)
    puts("retained current-owner ranked collection science, public prefixes and lifecycle tests passed");
  return failures ? 1 : 0;
}
