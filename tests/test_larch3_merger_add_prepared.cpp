#include "final_context_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <unistd.h>

using namespace ogi_phylo;
namespace fc = final_context_test;
namespace {
int failures{};
void check(bool good, int line) {
  if (!good) { fprintf(stderr, "retained prepared ingestion assertion at %d\n", line); ++failures; }
}
#define CHECK(v) check(bool(v), __LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false, __LINE__); return; } } while (false)
bool equal(larch3::object_handle a, larch3::object_handle b) {
  return a.owner == b.owner && a.slot == b.slot && a.generation == b.generation;
}
struct charge { uint64_t current, peak, allocations, copies, scratch, scratch_peak; };
charge observe(const memory_budget& m) {
  return {m.current(), m.peak(), m.allocation_count(), m.tracked_copy_bytes(), m.scratch_current(), m.scratch_peak()};
}
bool same(charge a, charge b) {
  return a.current == b.current && a.peak == b.peak && a.allocations == b.allocations &&
    a.copies == b.copies && a.scratch == b.scratch && a.scratch_peak == b.scratch_peak;
}
bool same(const larch3::merger_stats& a, const larch3::merger_stats& b) {
  const auto& x = a.merger; const auto& y = b.merger;
  return a.handle.owner == b.handle.owner && a.handle.generation == b.handle.generation &&
    a.phase == b.phase && a.nodes == b.nodes && a.edges == b.edges && a.problem == b.problem &&
    a.problem_offset == b.problem_offset && a.retained.intent_count == b.retained.intent_count &&
    a.retained.matched_intents == b.retained.matched_intents &&
    a.retained.reconciled_prefix_nodes == b.retained.reconciled_prefix_nodes && a.retained.dirty == b.retained.dirty &&
    x.limit_bytes == y.limit_bytes && x.current_bytes == y.current_bytes && x.peak_bytes == y.peak_bytes &&
    x.scratch_peak_bytes == y.scratch_peak_bytes && x.allocations == y.allocations && x.tracked_copy_bytes == y.tracked_copy_bytes;
}
larch3::workspace_options retained_prepared_options(storage_backend storage, uint32_t workers) {
  larch3::workspace_options o{}; o.storage = storage; o.workers = workers;
  o.max_nodes = 64; o.max_edges = 128; o.aggregate_bytes = 512 * fc::mib;
  o.controller_bytes = o.merge_preparation_bytes = 8 * fc::mib;
  o.merge_bytes = o.output_bytes = 16 * fc::mib;
  return o;
}
// All leaves AAA; each source arc is one mutation. AB and AC are genuinely
// different topologies, with equal-genome roots distinguished by PARTITION.
fc::model retained_prepared_tree(unsigned variant) {
  fc::model m{}; m.nodes = 6; m.state[1][0] = 1; m.state[2][0] = variant == 6 ? 3 : 2;
  m.name[3] = 'a'; m.name[4] = 'b'; m.name[5] = variant == 4 ? 'd' : 'c';
  const bool ac = variant == 2 || variant == 6;
  const float w = ac ? 1.25f : variant == 1 ? 0.0f : variant == 3 ? 2.5f : -0.0f;
  fc::add(m, 0, 1, 0, w); fc::add(m, 1, 2, 0, w); fc::add(m, 1, ac ? 4 : 5, 1, w);
  fc::add(m, 2, 3, 0, w); fc::add(m, 2, ac ? 5 : 4, 1, w); return m;
}
fc::model retained_prepared_union(float first, bool mixed = false) {
  fc::model m{}; m.nodes = mixed ? 9 : 8;
  m.state[1][0] = m.state[3][0] = 1; m.state[2][0] = m.state[4][0] = 2;
  m.name[5] = 'a'; m.name[6] = 'b'; m.name[7] = 'c';
  fc::add(m, 0, 1, 0, first); fc::add(m, 1, 2, 0, first); fc::add(m, 1, 7, 1, first);
  fc::add(m, 2, 5, 0, first); fc::add(m, 2, 6, 1, first);
  fc::add(m, 0, 3, 0, 1.25f); fc::add(m, 3, 4, 0, 1.25f); fc::add(m, 3, 6, 1, 1.25f);
  fc::add(m, 4, 5, 0, 1.25f); fc::add(m, 4, 7, 1, 1.25f);
  if (mixed) {
    m.state[8][0] = 3; fc::add(m, 3, 8, 0, 1.25f);
    fc::add(m, 8, 5, 0, 1.25f); fc::add(m, 8, 7, 1, 1.25f);
  }
  return m;
}
bool retained_prepared_science(const graph& g, const fc::model& m, memory_budget& scratch, error& err) {
  if (!g.finalized || g.nodes.size() != m.nodes || g.edges.size() != m.edges || g.reference_sequence.size != 3) return false;
  for (unsigned p = 0; p < 3; ++p) if (g.strings[g.reference_sequence.offset + p] != 'A') return false;
  uint8_t wanted[32]{}, actual[32]{}; uint64_t role[32]{}; bool used[32]{}, found[64]{};
  for (size_t n = 0; n < m.nodes; ++n) if (m.name[n]) wanted[n] = uint8_t(1u << (m.name[n] - 'a'));
  for (size_t n = 0; n < g.nodes.size(); ++n) if (g.nodes[n].kind == node_kind::leaf) {
    const auto name = fc::name(g, n); if (name < 'a' || name > 'c') return false;
    actual[n] = uint8_t(1u << (name - 'a'));
  }
  for (size_t pass = 0; pass < m.nodes; ++pass) {
    for (size_t e = 0; e < m.edges; ++e) wanted[m.arcs[e].parent] |= wanted[m.arcs[e].child];
    for (size_t e = 0; e < g.edges.size(); ++e) actual[g.edges[e].parent] |= actual[g.edges[e].child];
  }
  for (size_t n = 0; n < g.nodes.size(); ++n) {
    role[n] = fc::none;
    for (size_t k = 0; k < m.nodes; ++k) {
      const auto kind = !k ? node_kind::ua : m.name[k] ? node_kind::leaf : node_kind::inner;
      if (used[k] || g.nodes[n].kind != kind || actual[n] != wanted[k] || (m.name[k] && fc::name(g, n) != m.name[k])) continue;
      bool equal = true; uint8_t a[4]{}, b[4]{};
      for (int32_t p = 1; p <= 3; ++p) equal &= fitch_test::base(g, n, p) == m.state[k][p - 1];
      for (size_t e = 0; e < g.edges.size(); ++e) if (g.edges[e].parent == n) {
        if (g.edges[e].clade >= 4) return false; a[g.edges[e].clade] |= actual[g.edges[e].child];
      }
      for (size_t e = 0; e < m.edges; ++e) if (m.arcs[e].parent == k) b[m.arcs[e].clade] |= wanted[m.arcs[e].child];
      if (equal && !memcmp(a, b, sizeof a)) { role[n] = k; used[k] = true; break; }
    }
    if (role[n] == fc::none) return false;
  }
  uint64_t total{};
  for (size_t e = 0; e < g.edges.size(); ++e) {
    const auto& edge = g.edges[e]; size_t k{};
    for (; k < m.edges; ++k) if (!found[k] && role[edge.parent] == m.arcs[k].parent && role[edge.child] == m.arcs[k].child &&
      edge.clade == m.arcs[k].clade && fc::bits(edge.weight) == fc::bits(m.arcs[k].weight)) break;
    if (k == m.edges) return false; found[k] = true; uint64_t at{};
    for (int32_t p = 1; p <= 3; ++p) {
      const auto from = m.state[m.arcs[k].parent][p - 1], to = m.state[m.arcs[k].child][p - 1];
      if (from == to) continue; if (at >= edge.mutation_count) return false;
      const auto& mutation = g.mutations[edge.mutation_begin + at++];
      if (mutation.position != p || mutation.parent != from || mutation.has_reference || mutation.reference ||
        mutation.allele_count != 1 || mutation.chromosome.size || g.alleles[mutation.alleles_begin] != to) return false;
    }
    if (at != edge.mutation_count) return false; total += at;
  }
  return total == g.mutations.size() && total == g.alleles.size() &&
    validate_semantics(g, {.memory=&scratch}, err) && validate_semantics_dense(g, {.memory=&scratch}, err);
}
void retired(const larch3::resident_merger_prepared_add_report& r) {
  CHECK(!r.controller.current_bytes);
  for (const auto& row : r.preparations) CHECK(!row.memory.current_bytes);
}
bool begin(larch3::workspace& w, larch3::object_handle base, larch3::merger_handle& h, error& err) {
  larch3::resident_merger_begin_report r{}; return w.begin_merger("builder", base, h, r, err);
}
void primary(const char* const* paths, storage_backend storage, uint32_t workers, bool minus_first) {
  auto o = retained_prepared_options(storage, workers); memory_budget main{32 * fc::mib}, scratch{16 * fc::mib}; error err{};
  {
    larch3::workspace w{main, o}; larch3::object_handle base{}, a{}, b{}, c{}; larch3::merger_handle h{};
    REQUIRE(w.load("base", paths[3], base, err) && w.load("a", paths[minus_first ? 0 : 1], a, err) &&
      w.load("b", paths[minus_first ? 1 : 0], b, err) && w.load("c", paths[2], c, err) && begin(w, base, h, err));
    const larch3::object_handle input[]{a, b, c, a};
    fitch_test::frozen fa{*w.graph_view(a, err)}, fb{*w.graph_view(b, err)}, fc_before{*w.graph_view(c, err)};
    const auto history = observe(main); const auto held = w.reserved_bytes(), objects = w.object_count();
    larch3::resident_merger_prepared_add_report r{};
    REQUIRE(w.add_merger_prepared(h, input, 4, r, err)); retired(r);
    CHECK(r.count == 4 && r.added == 4 && r.unique_sources == 3 && !r.cancelled &&
      r.before.nodes == 6 && r.before.edges == 5 && r.after.nodes == 8 && r.after.edges == 10 &&
      r.before.phase == larch3::merger_phase::ready && r.after.phase == larch3::merger_phase::ready &&
      !r.after.retained.intent_count && r.reserved_bytes == held + o.controller_bytes + 3 * o.merge_preparation_bytes);
    CHECK(r.input_to_preparation[0] == 0 && r.input_to_preparation[1] == 1 && r.input_to_preparation[2] == 2 && r.input_to_preparation[3] == 0 &&
      r.batch.started && r.batch.submitted == 3 && r.batch.succeeded == 3 && !r.batch.failed &&
      r.batch.workers_requested == workers && r.batch.workers_used == (workers < 3 ? workers : 3));
    CHECK(r.source_current_bytes == history.current && r.controller_current_bytes > 0 &&
      r.batch.aggregate_reserved_bytes == history.current + r.controller_current_bytes + 3 * o.merge_preparation_bytes &&
      r.cumulative.graphs_added == 5 && r.cumulative.source_nodes == 30 && r.cumulative.source_edges == 25 &&
      r.cumulative.duplicate_nodes == 18 && r.cumulative.duplicate_edges == 15 && r.cumulative.add_calls == 5 &&
      r.cumulative.add_successes == 5 && !r.cumulative.add_failures && !r.cumulative.snapshot_calls);
    for (size_t i = 0; i < 4; ++i) CHECK(equal(r.inputs[i].source, input[i]) && r.inputs[i].attempted && r.inputs[i].added &&
      r.imports[i].attempted && r.imports[i].added && r.imports[i].transfer_roots == 5);
    for (size_t i = 0; i < 3; ++i) CHECK(r.preparations[i].status == merge_preparation_status::succeeded &&
      r.preparations[i].input_index == i && r.preparations[i].preparation.projection_work.edges == 5 &&
      r.preparations[i].preparation.projection_work.mutation_records == 5);
    CHECK(same(history, observe(main)) && w.object_count() == objects && w.reserved_bytes() == held &&
      fa.unchanged(*w.graph_view(a, err)) && fb.unchanged(*w.graph_view(b, err)) && fc_before.unchanged(*w.graph_view(c, err)));
    const larch3::object_handle drops[]{base, a, b, c}; for (auto graph : drops) REQUIRE(w.drop_graph(graph, err));
    larch3::object_handle output{}; larch3::resident_merger_prepared_publish_report published{};
    REQUIRE(w.publish_merger_prepared("out", h, output, published, err));
    CHECK(published.common.published && published.common.output_nodes == 8 && published.common.output_edges == 10 &&
      published.common.output_mutations == 10 && published.common.merge.graphs_added == 5);
    const auto expected = retained_prepared_union(minus_first ? -0.0f : 0.0f);
    CHECK(retained_prepared_science(*w.graph_view(output, err), expected, scratch, err));
    fitch_test::frozen survivor{*w.graph_view(output, err)}; larch3::resident_merger_retire_report done{};
    REQUIRE(w.retire_merger(h, done, err));
    CHECK(!done.released.current_bytes && survivor.unchanged(*w.graph_view(output, err)) &&
      retained_prepared_science(*w.graph_view(output, err), expected, scratch, err));
    w.clear();
  }
  CHECK(!main.current() && !scratch.current());
}
void unchanged_failure(larch3::workspace& w, memory_budget& main, larch3::merger_handle h,
                       const larch3::object_handle* input, size_t count, bool cancelled = false,
                       const merge_metrics* expected = nullptr, bool preparation_failed = false) {
  error err{}; larch3::merger_stats before{}, after{}; REQUIRE(w.inspect_merger(h, before, err));
  const auto history = observe(main); const auto objects = w.object_count(), held = w.reserved_bytes();
  larch3::resident_merger_prepared_add_report r{};
  CHECK(!w.add_merger_prepared(h, input, count, r, err) && !r.added && r.cancelled == cancelled &&
    same(history, observe(main)) && w.object_count() == objects && w.reserved_bytes() == held);
  retired(r); REQUIRE(w.inspect_merger(h, after, err)); CHECK(same(before, after));
  // Complete copied native history, including timers/work/MAX fields, is
  // unchanged when independent preparation never enters a native import.
  if (expected) CHECK(!memcmp(expected, &r.cumulative, sizeof r.cumulative));
  if (preparation_failed) CHECK(r.batch.started && r.batch.failed && !r.added);
  for (const auto& row : r.imports) CHECK(!row.attempted && !row.added);
}
void quotas_slots_aliases(const char* const* paths) {
  for (unsigned mode = 0; mode < 3; ++mode) {
    auto o = retained_prepared_options(storage_backend::cdra, 4); memory_budget main{32 * fc::mib}; error err{};
    const auto exact = main.limit() + o.merge_bytes + o.controller_bytes + o.merge_preparation_bytes;
    o.aggregate_bytes = exact - (mode == 1); if (mode == 2) o.output_bytes = 0;
    larch3::workspace w{main, o}; larch3::object_handle a{}, twin{}, filler{}; larch3::merger_handle h{};
    REQUIRE(w.load("a", paths[0], a, err) && w.load("twin", paths[0], twin, err) && begin(w, a, h, err));
    const larch3::object_handle same_handle[]{a, a, a, a}, distinct[]{a, twin};
    unchanged_failure(w, main, h, distinct, 2);
    if (mode == 1) unchanged_failure(w, main, h, same_handle, 4);
    else {
      while (w.object_count() < 16) { char name[32]{}; snprintf(name, sizeof name, "fill_%llu", (unsigned long long)w.object_count());
        REQUIRE(w.load(name, paths[0], filler, err)); }
      const auto history = observe(main); larch3::resident_merger_prepared_add_report r{};
      REQUIRE(w.add_merger_prepared(h, same_handle, 4, r, err)); retired(r);
      CHECK(r.added == 4 && r.unique_sources == 1 && r.reserved_bytes == exact && r.cumulative.graphs_added == 5 &&
        same(history, observe(main)) && w.object_count() == 16 && r.after.merger.limit_bytes == o.merge_bytes);
      larch3::object_handle output{}; larch3::resident_merger_publish_report published{};
      CHECK(!w.publish_merger("full", h, output, published, err) && !published.snapshot_attempted);
      if (mode == 0) {
        REQUIRE(w.drop_graph(filler, err) && w.publish_merger("freed_slot", h, output, published, err));
        CHECK(published.published && published.output_nodes == 6 && published.output_edges == 5);
      }
    }
    w.clear(); CHECK(!main.current());
  }
  auto o = retained_prepared_options(storage_backend::chain, 1); memory_budget main{32 * fc::mib}; error err{};
  larch3::workspace w{main, o}; larch3::object_handle a{}, twin{}; larch3::merger_handle h{};
  REQUIRE(w.load("a", paths[0], a, err) && w.load("twin", paths[0], twin, err) && begin(w, a, h, err));
  larch3::resident_merger_prepared_add_report r{}; r.preparations[0].source = a;
  REQUIRE(w.add_merger_prepared(h, &r.preparations[0].source, 1, r, err));
  CHECK(r.added == 1 && r.unique_sources == 1 && equal(r.inputs[0].source, a));
  r.inputs[0].source = twin;
  REQUIRE(w.add_merger_prepared(h, &r.inputs[0].source, 1, r, err));
  CHECK(r.added == 1 && equal(r.inputs[0].source, twin));
  const larch3::object_handle two[]{a, twin}; REQUIRE(w.add_merger_prepared(h, two, 2, r, err));
  CHECK(r.unique_sources == 2 && r.cumulative.graphs_added == 5); w.clear(); CHECK(!main.current());
}
void mixed_waiting(const char* const* paths) {
  auto o = retained_prepared_options(storage_backend::cdra, 4); memory_budget main{32 * fc::mib}, scratch{16 * fc::mib}; error err{};
  {
    larch3::workspace w{main, o}; larch3::object_handle base{}, ac{}, raw{}, parent{}, fragment{}, old{}, output{}, bad{};
    larch3::merger_handle h{}; REQUIRE(w.load("base", paths[0], base, err) && w.load("ac", paths[2], ac, err) &&
      w.load("raw", paths[6], raw, err) && w.sample("parent", raw, 1979, 12, parent, err) && begin(w, base, h, err));
    larch3::resident_merger_prepared_publish_report initial{};
    REQUIRE(w.publish_merger_prepared("old", h, old, initial, err)); fitch_test::frozen frozen{*w.graph_view(old, err)};
    larch3::resident_extraction_report extraction{}; larch3::resident_merger_fragment_report staged_fragment{};
    larch3::resident_merger_stage_report staged_dag{};
    REQUIRE(w.extract_clade("fragment", parent, 2, fragment, extraction, err) &&
      w.stage_merger_fragment(h, fragment, staged_fragment, err) && w.stage_merger(h, ac, 1, staged_dag, err));
    CHECK(staged_fragment.stage.retained && staged_dag.stage.retained && staged_dag.status.retained.intent_count == 2);
    larch3::object_handle untouched{99, 777, nullptr}; larch3::resident_merger_prepared_publish_report waiting{};
    REQUIRE(w.publish_merger_prepared("future", h, untouched, waiting, err));
    CHECK(!waiting.common.published && waiting.common.reconciliation.waiting && !waiting.common.snapshot_attempted &&
      waiting.common.status.phase == larch3::merger_phase::waiting && waiting.common.status.nodes == 8 && waiting.common.status.edges == 9);
    unchanged_failure(w, main, h, &fragment, 1, false, &waiting.common.merge);
    REQUIRE(w.load("bad", paths[5], bad, err));
    const larch3::object_handle failed[]{ac, bad, ac};
    unchanged_failure(w, main, h, failed, 3, false, &waiting.common.merge, true);
    larch3::resident_merger_prepared_add_report r{};
    REQUIRE(w.add_merger_prepared(h, &ac, 1, r, err)); retired(r);
    CHECK(r.before.phase == larch3::merger_phase::waiting && r.after.phase == larch3::merger_phase::staged &&
      r.after.retained.intent_count == 2 && !r.after.retained.matched_intents && r.after.retained.dirty &&
      r.after.nodes == 9 && r.after.edges == 12 && r.cumulative.graphs_added == 2 &&
      r.cumulative.source_nodes == 12 && r.cumulative.source_edges == 10);
    const larch3::object_handle drops[]{base, ac, raw, parent, fragment, bad}; for (auto graph : drops) REQUIRE(w.drop_graph(graph, err));
    larch3::resident_merger_prepared_publish_report reconciled{};
    REQUIRE(w.publish_merger_prepared("future", h, output, reconciled, err));
    CHECK(reconciled.common.published && reconciled.plan.invalidated && reconciled.common.reconciliation.ready &&
      reconciled.common.reconciliation.work.context_attachments == 2 && reconciled.common.output_nodes == 9 &&
      reconciled.common.output_edges == 13 && reconciled.common.output_mutations == 13 && frozen.unchanged(*w.graph_view(old, err)));
    larch3::resident_merger_retire_report retired_owner{}; REQUIRE(w.retire_merger(h, retired_owner, err));
    CHECK(frozen.unchanged(*w.graph_view(old, err)) && retained_prepared_science(*w.graph_view(output, err), retained_prepared_union(-0.0f, true), scratch, err));
    w.clear();
  }
  CHECK(!main.current() && !scratch.current());
}
void failures_and_guards(const char* const* paths) {
  for (unsigned mode = 0; mode < 6; ++mode) {
    auto o = retained_prepared_options(storage_backend::chain, 1); memory_budget main{32 * fc::mib}; error err{};
    if (mode == 2) o.merge_preparation_bytes = 1;
    if (mode == 3) o.controller_bytes = 1;
    if (mode == 4) o.max_nodes = 7;
    if (mode == 5) o.max_edges = 9;
    larch3::workspace w{main, o}; larch3::object_handle a{}, ac{}, bad{}; larch3::merger_handle h{};
    REQUIRE(w.load("a", paths[0], a, err) && w.load("ac", paths[2], ac, err) &&
      w.load("bad", paths[mode == 0 ? 5 : 4], bad, err) && begin(w, a, h, err));
    const larch3::object_handle input[]{a, mode < 2 ? bad : ac, a};
    if (mode == 0 || mode == 2 || mode == 3) unchanged_failure(w, main, h, input, 3, false, nullptr, mode != 3);
    else {
      const auto history = observe(main); larch3::resident_merger_prepared_add_report r{};
      CHECK(!w.add_merger_prepared(h, input, 3, r, err) && r.added == 1 && r.unique_sources == 2 &&
        r.batch.succeeded == 2 && r.imports[0].added && r.imports[1].attempted && !r.imports[1].added &&
        !r.imports[2].attempted && r.after.phase == larch3::merger_phase::failed && r.cumulative.graphs_added == 2 &&
        r.cumulative.add_calls == 3 && r.cumulative.add_successes == 2 && r.cumulative.add_failures == 1 && same(history, observe(main)));
      retired(r); unchanged_failure(w, main, h, &a, 1);
    }
    w.clear(); CHECK(!main.current());
  }
  auto o = retained_prepared_options(storage_backend::cdra, 4); ogi::stop_source stop{}; o.cancellation = stop.get_token();
  memory_budget main{32 * fc::mib}, other_main{32 * fc::mib}; error err{};
  larch3::workspace w{main, o}, other{other_main, o}; larch3::object_handle a{}, stale{}, foreign{}; larch3::merger_handle h{};
  REQUIRE(w.load("a", paths[0], a, err) && begin(w, a, h, err) && other.load("foreign", paths[0], foreign, err) &&
    w.load("stale", paths[0], stale, err) && w.drop_graph(stale, err));
  unchanged_failure(w, main, h, nullptr, 1); unchanged_failure(w, main, h, &a, 0); unchanged_failure(w, main, h, &a, __SIZE_MAX__);
  const larch3::object_handle invalid[]{stale, foreign, {}, {99, 1, &w}};
  for (auto graph : invalid) unchanged_failure(w, main, h, &graph, 1);
  REQUIRE(stop.request_stop()); unchanged_failure(w, main, h, &a, 1, true);
  larch3::resident_merger_retire_report done{}; REQUIRE(w.retire_merger(h, done, err));
  const auto history = observe(main); larch3::resident_merger_prepared_add_report r{};
  CHECK(!w.add_merger_prepared(h, &a, 1, r, err) && !r.added && same(history, observe(main)));
  w.clear(); other.clear(); CHECK(!main.current() && !other_main.current());
}
byte_view text(const char* s) { return {reinterpret_cast<const uint8_t*>(s), strlen(s)}; }
void commands(const char* const* paths) {
  auto o = retained_prepared_options(storage_backend::chain, 4); memory_budget main{32 * fc::mib}, parse{8 * fc::mib}; error err{};
  {
    larch3::workspace w{main, o}; larch3::object_handle a{}, ac{}, incompatible{}, bad{}; larch3::merger_handle h{};
    REQUIRE(w.load("a", paths[0], a, err) && w.load("ac", paths[2], ac, err) && w.load("incompatible", paths[4], incompatible, err) &&
      w.load("bad", paths[5], bad, err) && begin(w, a, h, err));
    larch3::command_frontend front{parse}; larch3::dispatch_result result{};
    REQUIRE(front.begin(text("const prior=2;merger_add_prepared(builder,a,"), err));
    const auto pending = observe(main); CHECK(front.refine(4, err) == larch3::parse_status::need_input && same(pending, observe(main)));
    REQUIRE(front.append(text("ac,a);"), err)); CHECK(front.refine(4, err) == larch3::parse_status::ready);
    REQUIRE(front.dispatch(w, nullptr, result, err)); CHECK(result.committed_commands == 1);
    larch3::merger_stats before{}, after{}; REQUIRE(w.inspect_merger(h, before, err));
    const auto once = observe(main); REQUIRE(front.dispatch(w, nullptr, result, err));
    REQUIRE(w.inspect_merger(h, after, err)); CHECK(result.committed_commands == 1 && same(before, after) && same(once, observe(main)));
    REQUIRE(front.begin(text("merger_add_prepared(builder,a,bad);merger_retire(builder);"), err));
    CHECK(front.refine(4, err) == larch3::parse_status::ready && !front.dispatch(w, nullptr, result, err) && !result.committed_commands);
    REQUIRE(w.inspect_merger(h, after, err)); CHECK(same(before, after));
    CHECK(!front.dispatch(w, nullptr, result, err) && !result.committed_commands);
    REQUIRE(front.begin(text("merger_add_prepared(builder,incompatible);merger_retire(builder);"), err));
    CHECK(front.refine(4, err) == larch3::parse_status::ready && !front.dispatch(w, nullptr, result, err) && result.committed_commands == 1);
    REQUIRE(w.inspect_merger(h, before, err)); CHECK(before.phase == larch3::merger_phase::failed);
    CHECK(!front.dispatch(w, nullptr, result, err) && result.committed_commands == 1);
    REQUIRE(w.inspect_merger(h, after, err)); CHECK(same(before, after));
    larch3::resident_merger_retire_report done{}; REQUIRE(w.retire_merger(h, done, err) && begin(w, a, h, err));
    REQUIRE(front.begin(text("merger_add_prepared(builder,a,ac);merger_retire(builder);"), err));
    CHECK(front.refine(4, err) == larch3::parse_status::ready); auto* full = fopen("/dev/full", "w"); REQUIRE(full);
    CHECK(!setvbuf(full, nullptr, _IONBF, 0) && !front.dispatch(w, full, result, err) && result.committed_commands == 1 && err.code == errc::io);
    fclose(full); REQUIRE(w.inspect_merger(h, before, err));
    CHECK(!front.dispatch(w, nullptr, result, err) && result.committed_commands == 1);
    REQUIRE(w.inspect_merger(h, after, err)); CHECK(same(before, after)); w.clear();
  }
  CHECK(!main.current() && !parse.current());
}
} // namespace
int main() {
  char directory[] = "/tmp/ogi-retained-prepared-XXXXXX"; if (!mkdtemp(directory)) return 1;
  char names[7][256]{}; const char* paths[7]{};
  for (unsigned i = 0; i < 7; ++i) {
    snprintf(names[i], sizeof names[i], "%s/input-%u.pb", directory, i); paths[i] = names[i];
    memory_budget memory{32 * fc::mib}; graph g{}; error err{};
    const auto model = i == 5 ? retained_prepared_union(-0.0f) : retained_prepared_tree(i);
    if (!fc::emit(model, g, {.memory=&memory}, err)) return 2;
    if (i == 5) { const auto& mutation = g.mutations[g.edges[8].mutation_begin]; g.alleles[mutation.alleles_begin] = 1; }
    if (!save_native(g, paths[i], memory, err)) return 3;
  }
  primary(paths, storage_backend::chain, 1, false); primary(paths, storage_backend::cdra, 4, true);
  quotas_slots_aliases(paths); mixed_waiting(paths); failures_and_guards(paths); commands(paths);
  for (auto path : paths) unlink(path); rmdir(directory); return failures ? 1 : 0;
}
