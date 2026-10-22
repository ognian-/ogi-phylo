#include "larch3_science_fixture.hpp"
#include "spr_min_collect_neutral_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <unistd.h>

using namespace ogi_phylo;
namespace nt = neutral_collect_test;
namespace ct = collect_test;
namespace {
constexpr auto neutral = radius_spr_collect_acceptance::nonworsening;
int failures{};
void check(bool good, int line) {
  if (!good) {
    fprintf(stderr, "retained neutral assertion at %d\n", line);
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
struct charge {
  uint64_t current{}, peak{}, allocations{}, copies{}, scratch{}, scratch_peak{};
};
charge observe(const memory_budget &m) {
  return {m.current(),         m.peak(),        m.allocation_count(), m.tracked_copy_bytes(),
          m.scratch_current(), m.scratch_peak()};
}
bool same(charge a, charge b) {
  return a.current == b.current && a.peak == b.peak && a.allocations == b.allocations &&
         a.copies == b.copies && a.scratch == b.scratch && a.scratch_peak == b.scratch_peak;
}
bool temporary_retired(charge a, charge b) {
  return a.current == b.current && a.copies == b.copies && a.scratch == b.scratch &&
         a.allocations <= b.allocations && a.peak <= b.peak && a.scratch_peak <= b.scratch_peak;
}
bool same(const larch3::resident_merge_budget &a, const larch3::resident_merge_budget &b) {
  return a.limit_bytes == b.limit_bytes && a.current_bytes == b.current_bytes &&
         a.peak_bytes == b.peak_bytes && a.allocations == b.allocations &&
         a.tracked_copy_bytes == b.tracked_copy_bytes && a.scratch_peak_bytes == b.scratch_peak_bytes;
}
bool same(const larch3::merger_stats &a, const larch3::merger_stats &b) {
  return a.handle.owner == b.handle.owner && a.handle.generation == b.handle.generation &&
         a.phase == b.phase && a.nodes == b.nodes && a.edges == b.edges &&
         a.retained.intent_count == b.retained.intent_count &&
         a.retained.matched_intents == b.retained.matched_intents &&
         a.retained.reconciled_prefix_nodes == b.retained.reconciled_prefix_nodes &&
         a.retained.dirty == b.retained.dirty && same(a.merger, b.merger) && a.problem == b.problem &&
         a.problem_offset == b.problem_offset;
}
void released(const larch3::resident_merger_collect_report &r) {
  CHECK(!r.source_budget.current_bytes && !r.controller.current_bytes);
  for (size_t i = 0; i < r.count && i < 4; ++i)
    CHECK(!r.working[i].current_bytes && !r.assigned[i].current_bytes);
}
bool open(larch3::workspace &w, const char *path, larch3::merger_handle &h, error &err, bool enrich) {
  larch3::object_handle base{};
  larch3::resident_merger_begin_report begun{};
  if (!w.load("base", path, base, err) || !w.begin_merger("builder", base, h, begun, err) ||
      !w.drop_graph(base, err))
    return false;
  if (enrich) {
    larch3::resident_merger_collect_report r{};
    if (!w.collect_merger(h, 1979, 0, 1, 3, 28, 2, r, err)) return false;
    CHECK(r.completed && r.baseline_added == 1 && r.alternatives_added == 2 && r.merge.graphs_added == 4 &&
          r.status.nodes == 19 && r.status.edges == 31);
    released(r);
  }
  return true;
}
void strict_only(larch3::workspace &w, larch3::merger_handle h, uint64_t start,
                 larch3::resident_merger_collect_report &r, error &err) {
  // Enrichment changes tree shape; ten nodes have at most90 ordered pairs.
  REQUIRE(w.collect_merger(h, 1979, start, 1, 3, 100, 4, r, err));
  CHECK(r.completed && r.baseline_added == 1 && !r.alternatives_added &&
        r.phase.preparation.minimum_mutations == 2 && r.baseline[0].score == 2 && !r.baseline[0].ua_score &&
        !r.phase.jobs[0].search.profitable_pairs && !r.phase.jobs[0].search.ranked_moves &&
        !r.phase.jobs[0].working.trial_committed);
  for (const auto &rank : r.rank) CHECK(!rank.eligible && !rank.added && !rank.batch.started);
  released(r);
}
void phase(const larch3::resident_merger_collect_report &r, size_t count, uint32_t workers, unsigned k) {
  const auto &p = r.phase;
  CHECK(r.attempted && r.completed && !r.cancelled && r.problem == errc::none && r.count == count &&
        r.baseline_added == count && r.alternatives_added == count * k && r.before.nodes == 19 &&
        r.before.edges == 31 && r.status.phase == larch3::merger_phase::ready && !r.status.retained.dirty &&
        r.initial.attempted && r.initial.complete && r.initial.validated && r.initial.nodes == 19 &&
        r.initial.edges == 31 && r.initial.mutations == 20 && p.preparation.prepared &&
        p.preparation.minimum_mutations == 2 && p.preparation.dp_clades == 27 &&
        p.sampling.succeeded == count && p.search.succeeded == count &&
        p.search.workers_used == (workers < count ? workers : count) && !p.published && !p.cancelled &&
        r.baseline_batch.succeeded == count &&
        p.native_source_current_bytes == p.search_source_current_bytes &&
        p.native_source_current_bytes == r.baseline_source_current_bytes);
  for (size_t i = 0; i < count; ++i) {
    const auto &j = p.jobs[i];
    const auto &s = j.search;
    const auto &b = r.baseline[i];
    CHECK(j.id == r.start + i && !j.source.owner && j.initialized &&
          j.search_status == sampling_job_status::succeeded && s.attempted && s.baseline_scored &&
          s.complete && !s.incomplete && !s.cancelled && s.baseline_score == 2 && !s.baseline_ua_score &&
          s.pairs == 28 && s.invalid_pairs == 8 && s.scored_pairs == 20 && !s.profitable_pairs &&
          s.ties == 4 && s.worse == 16 && s.query_count == 21 && s.ranked_moves == k && s.node_slots == 30 &&
          s.edge_slots == 89 && s.live_nodes == 10 && s.live_edges == 9 && !j.working.trial_committed &&
          j.working.trial_rolled_back == 20 + k && b.attempted && b.verified && b.add_attempted && b.added &&
          b.score == 2 && !b.ua_score && b.compact_mutations == 2 && b.nodes == 10 && b.edges == 9 &&
          b.mutations == 2 && b.alleles == 2 && p.views[i].selection.selected_mutations == 2 &&
          !p.views[i].selection.choice_groups && !p.views[i].selection.rng_draws &&
          p.views[i].selection.source_edges_examined == 12);
  }
  for (unsigned rank = 0; rank < 4; ++rank) {
    const auto &a = r.rank[rank];
    if (rank >= k) {
      CHECK(!a.eligible && !a.added && !a.batch.started);
      continue;
    }
    const auto &expected = nt::ties[rank];
    CHECK(a.rank == rank && a.eligible == count && a.added == count && a.batch.succeeded == count &&
          a.batch.workers_used == (workers < count ? workers : count));
    for (size_t i = 0; i < count; ++i) {
      const auto &j = a.jobs[i];
      const auto &f = j.assignment;
      CHECK(j.eligible && j.begun && j.rolled_back && j.problem == errc::none &&
            j.selected.candidate_index == expected.index && j.selected.src == expected.src &&
            j.selected.dst == expected.dst && j.selected.lca == expected.lca && j.selected.score == 2 &&
            !j.selected.ua_score && f.attempted && f.verified && f.add_attempted && f.added && f.score == 2 &&
            !f.ua_score && f.compact_mutations == 2 && f.nodes == 10 && f.edges == 9 && f.mutations == 2 &&
            f.alleles == 2);
    }
  }
  released(r);
}
void scientific(const char *raw, storage_backend backing, uint32_t workers, size_t count, unsigned k) {
  auto options = larch3_test::options(backing, workers);
  memory_budget main{64 * nt::mib};
  error err{};
  {
    larch3::workspace w{main, options};
    larch3::merger_handle h{};
    larch3::object_handle before{}, out{}, last{};
    REQUIRE(open(w, raw, h, err, true));
    larch3::resident_merger_collect_report r{};
    strict_only(w, h, 1, r, err);
    CHECK(r.merge.graphs_added == 5 && r.merge.source_nodes == 51 && r.merge.source_edges == 48);
    larch3::resident_merger_prepared_publish_report publication{};
    REQUIRE(w.publish_merger_prepared("before", h, before, publication, err));
    CHECK(ct::science(*w.graph_view(before, err)));
    const auto *old = w.graph_view(before, err);
    REQUIRE(old);
    fitch_test::frozen frozen{*old};
    const auto held = w.reserved_bytes(), objects = w.object_count();
    const auto history = observe(main);
    REQUIRE(w.collect_merger(h, 1979, 12, count, 3, 28, k, neutral, r, err));
    phase(r, count, workers, k);
    const auto expected = nt::expected(k);
    const uint64_t inputs = 5 + count * (1 + k);
    CHECK(r.status.nodes == expected.nodes && r.status.edges == expected.edges &&
          r.before.merger.limit_bytes == options.merge_bytes &&
          r.status.merger.limit_bytes == options.merge_bytes &&
          r.reserved_bytes == held + options.output_bytes + options.controller_bytes +
                                  count * (options.working_bytes + options.output_bytes) &&
          w.reserved_bytes() == held && w.object_count() == objects &&
          temporary_retired(history, observe(main)) && frozen.unchanged(*old) &&
          r.merge.graphs_added == inputs && r.merge.add_calls == inputs && r.merge.add_successes == inputs &&
          !r.merge.add_failures && r.merge.source_nodes == 51 + 10 * count * (1 + k) &&
          r.merge.source_edges == 48 + 9 * count * (1 + k) &&
          r.merge.duplicate_nodes == r.merge.source_nodes - inputs - (expected.nodes - 1) &&
          r.merge.duplicate_edges == r.merge.source_edges - expected.edges && r.merge.snapshot_calls == 4 &&
          r.initial.plan.hit);
    REQUIRE(w.publish_merger_prepared("neutral", h, out, publication, err));
    CHECK(publication.common.published && publication.common.validated && publication.plan.built &&
          publication.plan.invalidated && publication.common.merge.snapshot_calls == 5 &&
          frozen.unchanged(*old) && nt::science(*w.graph_view(out, err), k));
    const auto *result = w.graph_view(out, err);
    REQUIRE(result);
    fitch_test::frozen survivor{*result};
    // A later DEFAULT call is still strictly profitable, even after equal-score
    // records were accepted. Its baseline is real input history but no new DAG.
    strict_only(w, h, 30, r, err);
    CHECK(r.merge.graphs_added == inputs + 1 && r.status.nodes == expected.nodes &&
          r.status.edges == expected.edges && frozen.unchanged(*old) && survivor.unchanged(*result));
    REQUIRE(w.publish_merger_prepared("last", h, last, publication, err));
    CHECK(publication.plan.hit && publication.common.merge.snapshot_calls == 7 &&
          survivor.unchanged(*result) && nt::science(*w.graph_view(last, err), k));
    larch3::resident_merger_retire_report retired{};
    REQUIRE(w.retire_merger(h, retired, err));
    CHECK(!retired.released.current_bytes);
    // Exclusive private ledgers are checked BEFORE a repeat dense oracle.
    CHECK(frozen.unchanged(*old) && survivor.unchanged(*result) && ct::science(*old) &&
          nt::science(*result, k));
    const larch3::object_handle outputs[]{before, out, last};
    larch3::resident_validation_report valid{};
    REQUIRE(w.validate_graphs(outputs, 3, valid, err));
    CHECK(valid.batch.succeeded == 3);
    w.clear();
  }
  CHECK(!main.current());
}
void cheap(larch3::workspace &w, memory_budget &main, larch3::merger_handle h,
           radius_spr_collect_acceptance acceptance, bool stop = false) {
  error err{};
  larch3::merger_stats before{}, after{};
  REQUIRE(w.inspect_merger(h, before, err));
  const auto history = observe(main);
  const auto owned = w.owned_bytes(), reserved = w.reserved_bytes();
  const auto objects = w.object_count();
  larch3::resident_merger_collect_report r{};
  r.completed = true;
  CHECK(!w.collect_merger(h, 1979, 0, 1, 3, 28, 4, acceptance, r, err) && !r.attempted && !r.completed &&
        !r.initial.attempted && r.cancelled == stop && r.problem == err.code &&
        same(history, observe(main)) && owned == w.owned_bytes() && reserved == w.reserved_bytes() &&
        objects == w.object_count());
  if (acceptance != neutral)
    CHECK(err.code == errc::invalid_graph && !r.before.handle.owner && !r.status.handle.owner);
  REQUIRE(w.inspect_merger(h, after, err));
  CHECK(same(before, after));
}
void guards(const char *current) {
  auto options = larch3_test::options(storage_backend::chain, 1);
  ogi::stop_source stop{};
  options.cancellation = stop.get_token();
  memory_budget main{64 * nt::mib};
  error err{};
  {
    larch3::workspace w{main, options};
    larch3::merger_handle h{};
    REQUIRE(open(w, current, h, err, false));
    cheap(w, main, h, static_cast<radius_spr_collect_acceptance>(255));
    const auto history = observe(main);
    larch3::resident_merger_collect_report bad{};
    CHECK(!w.collect_merger({}, 1979, 0, 1, 3, 28, 4, neutral, bad, err) && !bad.attempted &&
          same(history, observe(main)));
    REQUIRE(stop.request_stop());
    cheap(w, main, h, neutral, true);
    const auto stale = h;
    larch3::resident_merger_retire_report retired{};
    REQUIRE(w.retire_merger(h, retired, err));
    CHECK(!w.collect_merger(stale, 1979, 0, 1, 3, 28, 4, neutral, bad, err) && !bad.attempted);
    w.clear();
  }
  CHECK(!main.current());
}
void incomplete(const char *current) {
  auto options = larch3_test::options(storage_backend::cdra, 4);
  memory_budget main{64 * nt::mib};
  error err{};
  {
    larch3::workspace w{main, options};
    larch3::merger_handle h{};
    REQUIRE(open(w, current, h, err, false));
    larch3::resident_merger_collect_report r{};
    CHECK(!w.collect_merger(h, 1979, 0, 2, 3, 27, 4, neutral, r, err));
    released(r);
    CHECK(r.attempted && !r.completed && r.baseline_added == 2 && !r.alternatives_added &&
          r.status.phase == larch3::merger_phase::ready && r.status.nodes == 19 && r.status.edges == 31 &&
          r.merge.graphs_added == 3 && !r.merge.add_failures && !r.rank[0].eligible);
    for (unsigned i = 0; i < 2; ++i) {
      const auto &s = r.phase.jobs[i].search;
      CHECK(s.incomplete && !s.complete && s.ties == 4 && !s.profitable_pairs && !s.ranked_moves &&
            s.pairs == 27);
    }
    REQUIRE(w.collect_merger(h, 1979, 2, 2, 3, 28, 2, neutral, r, err));
    phase(r, 2, 4, 2);
    CHECK(r.merge.graphs_added == 9 && r.merge.source_nodes == 99 && r.merge.source_edges == 103 &&
          r.merge.duplicate_nodes == 68 && r.merge.duplicate_edges == 62);
    larch3::object_handle out{};
    larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("out", h, out, pub, err));
    CHECK(nt::science(*w.graph_view(out, err), 2));
    w.clear();
  }
  CHECK(!main.current());
}
void failure(const char *current, unsigned kind) {
  auto options = larch3_test::options(storage_backend::chain, 1);
  if (kind == 0) options.max_nodes = 22;
  if (kind == 1) options.max_edges = 40;
  if (kind == 2) options.output_bytes = 1;
  if (kind == 3) options.controller_bytes = 1;
  if (kind == 4) options.working_bytes = 1;
  memory_budget main{64 * nt::mib};
  error err{};
  {
    larch3::workspace w{main, options};
    larch3::merger_handle h{};
    REQUIRE(open(w, current, h, err, false));
    larch3::object_handle old{};
    larch3::resident_merger_prepared_publish_report pub{};
    if (kind < 2) {
      REQUIRE(w.publish_merger_prepared("old", h, old, pub, err));
      CHECK(nt::science(*w.graph_view(old, err), 0));
    }
    const auto *previous = kind < 2 ? w.graph_view(old, err) : nullptr;
    larch3::resident_merger_collect_report r{};
    CHECK(!w.collect_merger(h, 1979, 0, 2, 3, 28, 2, neutral, r, err) && r.attempted && !r.completed &&
          r.problem == err.code);
    released(r);
    if (kind < 2) {
      CHECK(r.status.phase == larch3::merger_phase::failed && r.baseline_added == 2 &&
            r.alternatives_added == 2 && r.rank[0].added == 2 && r.rank[1].eligible == 2 &&
            !r.rank[1].added && r.merge.graphs_added == 5 && r.merge.add_calls == 6 &&
            r.merge.add_failures == 1);
      for (unsigned i = 0; i < 2; ++i)
        CHECK(r.rank[1].jobs[i].assignment.verified && r.rank[1].jobs[i].rolled_back &&
              r.rank[1].jobs[i].assignment.add_attempted == (i == 0) && !r.rank[1].jobs[i].assignment.added);
      CHECK(kind ? r.status.edges == 40 : r.status.nodes == 22);
      CHECK(nt::science(*previous, 0));
    } else
      CHECK(r.status.phase == larch3::merger_phase::ready && r.status.nodes == 19 && r.status.edges == 31 &&
            r.merge.graphs_added == 1 && r.merge.add_calls == 1 && !r.merge.add_failures &&
            !r.baseline_added && !r.alternatives_added);
    larch3::resident_merger_retire_report retired{};
    REQUIRE(w.retire_merger(h, retired, err));
    CHECK(!retired.released.current_bytes);
    w.clear();
  }
  CHECK(!main.current());
}
void quota(const char *current, bool enough) {
  auto options = larch3_test::options(storage_backend::chain, 1);
  options.aggregate_bytes = 272 * nt::mib - !enough;
  memory_budget main{64 * nt::mib};
  error err{};
  {
    larch3::workspace w{main, options};
    larch3::merger_handle h{};
    REQUIRE(open(w, current, h, err, false));
    const auto history = observe(main);
    larch3::resident_merger_collect_report r{};
    const bool good = w.collect_merger(h, 1979, 0, 2, 3, 28, 4, neutral, r, err);
    CHECK(r.reserved_bytes == 272 * nt::mib && w.reserved_bytes() == 96 * nt::mib && !w.object_count());
    if (enough)
      CHECK(good && r.completed && r.merge.graphs_added == 11 && temporary_retired(history, observe(main)));
    else
      CHECK(!good && !r.attempted && same(history, observe(main)) && r.merge.graphs_added == 1);
    released(r);
    w.clear();
  }
  CHECK(!main.current());
}
byte_view text(const char *s) { return {reinterpret_cast<const uint8_t *>(s), strlen(s)}; }
void commands(const char *current) {
  auto options = larch3_test::options(storage_backend::cdra, 4);
  memory_budget main{64 * nt::mib}, parse{16 * nt::mib};
  error err{};
  {
    larch3::workspace w{main, options};
    larch3::merger_handle h{};
    REQUIRE(open(w, current, h, err, false));
    larch3::command_frontend front{parse};
    larch3::dispatch_result result{};
    REQUIRE(front.begin(text("const prior=1;merger_collect_neutral(builder,1979,0,1,3,"), err));
    const auto pending = observe(main);
    CHECK(front.refine(4, err) == larch3::parse_status::need_input && same(pending, observe(main)));
    REQUIRE(front.append(text("28,2);"), err));
    CHECK(front.refine(4, err) == larch3::parse_status::ready);
    REQUIRE(front.dispatch(w, nullptr, result, err));
    CHECK(result.committed_commands == 1 && !w.object_count());
    larch3::merger_stats before{}, after{};
    REQUIRE(w.inspect_merger(h, before, err));
    const auto once = observe(main);
    REQUIRE(front.dispatch(w, nullptr, result, err) && w.inspect_merger(h, after, err));
    CHECK(result.committed_commands == 1 && same(before, after) && same(once, observe(main)));
    REQUIRE(front.begin(text("merger_collect_neutral(builder,1979,1,1,3,1,4);merger_retire(builder);"), err));
    CHECK(front.refine(4, err) == larch3::parse_status::ready && !front.dispatch(w, nullptr, result, err) &&
          !result.committed_commands);
    REQUIRE(w.inspect_merger(h, before, err));
    CHECK(!front.dispatch(w, nullptr, result, err));
    REQUIRE(w.inspect_merger(h, after, err));
    CHECK(same(before, after));
    REQUIRE(
        front.begin(text("merger_collect_neutral(builder,1979,2,1,3,100,2);merger_retire(builder);"), err));
    CHECK(front.refine(4, err) == larch3::parse_status::ready);
    auto *file = fopen("/dev/full", "w");
    REQUIRE(file);
    CHECK(!setvbuf(file, nullptr, _IONBF, 0));
    CHECK(!front.dispatch(w, file, result, err) && result.committed_commands == 1 && err.code == errc::io);
    fclose(file);
    REQUIRE(w.inspect_merger(h, before, err));
    CHECK(!front.dispatch(w, nullptr, result, err) && result.committed_commands == 1);
    REQUIRE(w.inspect_merger(h, after, err));
    CHECK(same(before, after));
    w.clear();
  }
  CHECK(!main.current() && !parse.current());
}
} // namespace
int main() {
  char directory[] = "/tmp/ogi-neutral-collect-XXXXXX";
  if (!mkdtemp(directory)) return 1;
  char raw[512]{}, current[512]{};
  snprintf(raw, sizeof raw, "%s/raw.pb", directory);
  snprintf(current, sizeof current, "%s/current.pb", directory);
  {
    memory_budget memory{32 * nt::mib};
    graph a{}, b{};
    error err{};
    if (!ct::emit(a, {.memory = &memory}, err) || !save_native(a, raw, memory, err) ||
        !nt::emit_current(b, {.memory = &memory}, err) || !save_native(b, current, memory, err))
      return 1;
  }
  scientific(raw, storage_backend::chain, 1, 1, 1);
  scientific(raw, storage_backend::chain, 4, 3, 2);
  scientific(raw, storage_backend::cdra, 1, 2, 4);
  scientific(raw, storage_backend::cdra, 4, 3, 4);
  guards(current);
  incomplete(current);
  for (unsigned kind = 0; kind < 5; ++kind) failure(current, kind);
  quota(current, false);
  quota(current, true);
  commands(current);
  CHECK(!unlink(raw) && !unlink(current) && !rmdir(directory));
  if (!failures)
    puts("retained nonworsening neutral enrichment, literal weights and strict isolation tests passed");
  return failures ? 1 : 0;
}
