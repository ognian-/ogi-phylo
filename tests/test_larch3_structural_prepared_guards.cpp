#include "structural_merge_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace sm = structural_merge_test;
namespace {
constexpr auto structural = merge_preparation_scope::structural;
constexpr uint64_t mib = uint64_t{1} << 20;
int failures{};
void check(bool good, int line) {
  if (!good) { fprintf(stderr, "resident structural guard assertion at %d\n", line); ++failures; }
}
#define CHECK(value) check(bool(value), __LINE__)
#define REQUIRE(value) do { if (!(value)) { check(false, __LINE__); return; } } while (false)

larch3::workspace_options options(storage_backend pool, uint32_t workers) {
  larch3::workspace_options o{}; o.storage = pool; o.workers = workers;
  o.max_nodes = 128; o.max_edges = 512; o.aggregate_bytes = 512 * mib;
  o.merge_bytes = o.output_bytes = 32 * mib; o.controller_bytes = 16 * mib;
  o.merge_preparation_bytes = 16 * mib; return o;
}
struct ledger { uint64_t current, peak, allocations, copies, scratch, scratch_peak; };
ledger observe(const memory_budget& m) {
  return {m.current(), m.peak(), m.allocation_count(), m.tracked_copy_bytes(), m.scratch_current(), m.scratch_peak()};
}
bool same(ledger a, ledger b) {
  return a.current == b.current && a.peak == b.peak && a.allocations == b.allocations &&
    a.copies == b.copies && a.scratch == b.scratch && a.scratch_peak == b.scratch_peak;
}
bool equal(larch3::object_handle a, larch3::object_handle b) {
  return a.owner == b.owner && a.slot == b.slot && a.generation == b.generation;
}
bool same_owner(const larch3::merger_stats& a, const larch3::merger_stats& b) {
  return a.handle.owner == b.handle.owner && a.handle.generation == b.handle.generation &&
    a.phase == b.phase && a.nodes == b.nodes && a.edges == b.edges && a.problem == b.problem &&
    a.problem_offset == b.problem_offset && a.retained.dirty == b.retained.dirty &&
    a.retained.intent_count == b.retained.intent_count && a.retained.matched_intents == b.retained.matched_intents &&
    a.retained.reconciled_prefix_nodes == b.retained.reconciled_prefix_nodes &&
    a.merger.current_bytes == b.merger.current_bytes && a.merger.peak_bytes == b.merger.peak_bytes &&
    a.merger.allocations == b.merger.allocations && a.merger.tracked_copy_bytes == b.merger.tracked_copy_bytes &&
    a.merger.scratch_peak_bytes == b.merger.scratch_peak_bytes;
}
bool payload_unchanged(const graph& g, const fitch_test::frozen& before) {
  bool good = fitch_test::frozen::size(g) == before.count;
  if (good) before.transfer(g, nullptr, good);
  return good && !memcmp(&before.metrics, &g.metrics, sizeof before.metrics) &&
    !memcmp(&before.genomes, &g.genome_storage.metrics(), sizeof before.genomes);
}
bool load_three(larch3::workspace& w, const char* const* paths, larch3::object_handle* h, error& e) {
  return w.load("D", paths[0], h[0], e) && w.load("B", paths[1], h[1], e) && w.load("C", paths[2], h[2], e);
}
bool begin(larch3::workspace& w, larch3::object_handle source, larch3::merger_handle& h, error& e) {
  larch3::resident_merger_begin_report r{}; return w.begin_merger("builder", source, h, r, e);
}
template<class Report> void released(const Report& r) {
  CHECK(!r.controller.current_bytes);
  for (const auto& row : r.preparations) CHECK(!row.memory.current_bytes);
}
template<class Report> void mode_rows(const Report& r, size_t unique, size_t count, merge_preparation_scope scope) {
  released(r); CHECK(r.unique_sources == unique && r.batch.succeeded == unique);
  for (size_t i = 0; i < unique; ++i) CHECK(r.preparations[i].preparation.prepared && r.preparations[i].preparation.scope == scope);
  for (size_t i = 0; i < count; ++i) CHECK(r.imports[i].attempted && r.imports[i].added &&
    r.imports[i].structural == (scope == structural));
}

void aliases_and_invalid_scope(const char* const* paths) {
  auto o = options(storage_backend::chain, 4); memory_budget main{32 * mib}; error e{};
  {
    larch3::workspace w{main, o}; larch3::object_handle h[3]{}, out{}; REQUIRE(load_three(w, paths, h, e));
    larch3::resident_prepared_merge_report whole{};
    REQUIRE(w.merge_graphs_prepared("old", &h[0], 1, out, whole, e));
    mode_rows(whole, 1, 1, merge_preparation_scope::genomes_only);
    larch3::merger_handle merger{}; REQUIRE(begin(w, h[0], merger, e));
    larch3::resident_merger_prepared_add_report retained{};
    REQUIRE(w.add_merger_prepared(merger, &h[0], 1, retained, e));
    mode_rows(retained, 1, 1, merge_preparation_scope::genomes_only);
    const auto* donor = w.graph_view(h[0], e); REQUIRE(donor); fitch_test::frozen source{*donor};
    larch3::merger_stats before{}, after{}; REQUIRE(w.inspect_merger(merger, before, e));
    const auto saved = observe(main); const auto reserved = w.reserved_bytes(); const auto objects = w.object_count();
    uint8_t whole_bytes[sizeof whole]{}, retained_bytes[sizeof retained]{};
    memcpy(whole_bytes, &whole, sizeof whole); memcpy(retained_bytes, &retained, sizeof retained);
    const auto previous = out; const auto bad = static_cast<merge_preparation_scope>(255);
    const auto* unreadable = reinterpret_cast<const larch3::object_handle*>(uintptr_t{1});
    CHECK(!w.merge_graphs_prepared("bad", unreadable, 1, bad, out, whole, e) &&
      e.code == errc::invalid_graph && !e.offset && equal(out, previous) && !memcmp(whole_bytes, &whole, sizeof whole));
    CHECK(!w.add_merger_prepared(merger, unreadable, 1, bad, retained, e) &&
      e.code == errc::invalid_graph && !e.offset && !memcmp(retained_bytes, &retained, sizeof retained));
    REQUIRE(w.inspect_merger(merger, after, e));
    CHECK(same_owner(before, after) && same(saved, observe(main)) && reserved == w.reserved_bytes() && objects == w.object_count());
    // A valid mode cannot make a result inside the reset report a valid output.
    CHECK(!w.merge_graphs_prepared("overlap", &h[0], 1, structural, whole.common.inputs[0].source, whole, e) &&
      e.code == errc::invalid_graph && !memcmp(whole_bytes, &whole, sizeof whole) && same(saved, observe(main)));
    whole.preparations[0].source = h[0];
    REQUIRE(w.merge_graphs_prepared("alias", &whole.preparations[0].source, 1, structural, out, whole, e));
    mode_rows(whole, 1, 1, structural); CHECK(equal(whole.common.inputs[0].source, h[0]));
    retained.inputs[0].source = h[1];
    REQUIRE(w.add_merger_prepared(merger, &retained.inputs[0].source, 1, structural, retained, e));
    mode_rows(retained, 1, 1, structural); CHECK(equal(retained.inputs[0].source, h[1]));
    // Explicit structural selection is per call; both old overloads stay default.
    REQUIRE(w.merge_graphs_prepared("default_again", &h[0], 1, out, whole, e) &&
      w.add_merger_prepared(merger, &h[1], 1, retained, e));
    mode_rows(whole, 1, 1, merge_preparation_scope::genomes_only);
    mode_rows(retained, 1, 1, merge_preparation_scope::genomes_only);
    CHECK(payload_unchanged(*donor, source)); // MAIN descriptor history may grow on whole publication.
  }
  CHECK(!main.current());
}

void whole_quota(const char* const* paths, bool enough) {
  auto o = options(storage_backend::chain, 4);
  // MAIN32 + new MERGE32 + OUTPUT32 + CTRL16 + U3*PREP16.
  constexpr uint64_t exact = 160 * mib; o.aggregate_bytes = exact - !enough;
  memory_budget main{32 * mib}, scratch{16 * mib}; error e{};
  {
    larch3::workspace w{main, o}; larch3::object_handle h[3]{}, out{}; REQUIRE(load_three(w, paths, h, e));
    const auto memory = observe(main); const larch3::object_handle input[]{h[0], h[1], h[2], h[1]};
    larch3::resident_prepared_merge_report r{};
    CHECK(w.merge_graphs_prepared("out", input, 4, structural, out, r, e) == enough && r.common.reserved_bytes == exact);
    released(r); CHECK(!r.common.merger.current_bytes);
    if (!enough) CHECK(!out.owner && !r.batch.started && !r.common.added && !r.common.published && same(memory, observe(main)));
    else {
      mode_rows(r, 3, 4, structural);
      CHECK(r.common.added == 4 && r.common.published == 1 && r.common.workers_used == 1 &&
        r.batch.workers_requested == 4 && r.batch.workers_used == 3 &&
        r.batch.aggregate_reserved_bytes == r.source_current_bytes + r.controller_current_bytes + 3 * o.merge_preparation_bytes);
      for (auto source : h) REQUIRE(w.drop_graph(source, e));
      const auto* g = w.graph_view(out, e); REQUIRE(g);
      CHECK(sm::science(*g, sm::dag(), sm::labels::letters, scratch, e));
    }
  }
  CHECK(!main.current());
}

void resource_guards(const char* const* paths, unsigned variant) {
  auto o = options(storage_backend::cdra, 4); ogi::stop_source stop{}; o.cancellation = stop.get_token();
  if (variant == 0) o.merge_preparation_bytes = 1;
  memory_budget main{32 * mib}; error e{};
  {
    larch3::workspace w{main, o}; larch3::object_handle h[3]{}, result{}; REQUIRE(load_three(w, paths, h, e));
    larch3::merger_handle merger{}; REQUIRE(begin(w, h[0], merger, e));
    if (variant == 1) REQUIRE(stop.request_stop());
    const larch3::object_handle input[]{h[0], h[1], h[2], h[1]}; const auto saved = observe(main);
    larch3::merger_stats before{}, after{}; REQUIRE(w.inspect_merger(merger, before, e));
    larch3::resident_prepared_merge_report whole{};
    CHECK(!w.merge_graphs_prepared("denied", input, 4, structural, result, whole, e) && !result.owner &&
      !whole.common.added && !whole.common.published && whole.common.cancelled == (variant == 1) &&
      whole.batch.started == (variant == 0) && !whole.common.merger.current_bytes && !whole.common.output.current_bytes);
    released(whole); for (const auto& row : whole.imports) CHECK(!row.attempted);
    larch3::resident_merger_prepared_add_report retained{};
    CHECK(!w.add_merger_prepared(merger, input, 4, structural, retained, e) && !retained.added &&
      retained.cancelled == (variant == 1) && retained.batch.started == (variant == 0));
    released(retained); for (const auto& row : retained.imports) CHECK(!row.attempted);
    if (variant == 0) CHECK(whole.batch.failed == 3 && retained.batch.failed == 3);
    REQUIRE(w.inspect_merger(merger, after, e)); CHECK(same_owner(before, after) && same(saved, observe(main)));
  }
  CHECK(!main.current());
}

void quota_and_slots(const char* const* paths, bool enough, bool no_output) {
  auto o = options(storage_backend::chain, 4);
  // MAIN32 + existing MERGE32 + CTRL16 + U3*PREP16. OUTPUT is absent here.
  constexpr uint64_t retained_exact = 128 * mib;
  o.aggregate_bytes = retained_exact - !enough; if (no_output) o.output_bytes = 0;
  memory_budget main{32 * mib}, scratch{16 * mib}; error e{};
  {
    larch3::workspace w{main, o}; larch3::object_handle h[3]{}, held[13]{}; REQUIRE(load_three(w, paths, h, e));
    larch3::merger_handle merger{}; REQUIRE(begin(w, h[0], merger, e));
    const larch3::object_handle input[]{h[0], h[1], h[2], h[1]};
    if (enough) for (unsigned i = 0; i < 13; ++i) {
      char name[16]{}; snprintf(name, sizeof(name), "held%u", i); REQUIRE(w.load(name, paths[0], held[i], e));
    }
    const auto memory = observe(main); const auto reservation = w.reserved_bytes();
    larch3::resident_merger_prepared_add_report retained{};
    const bool good = w.add_merger_prepared(merger, input, 4, structural, retained, e);
    CHECK(good == enough && retained.reserved_bytes == retained_exact && reservation == w.reserved_bytes() &&
      same(memory, observe(main))); released(retained);
    if (!enough) { CHECK(!retained.batch.started && !retained.added); for (const auto& row : retained.imports) CHECK(!row.attempted); }
    else {
      mode_rows(retained, 3, 4, structural);
      CHECK(w.object_count() == 16 && retained.added == 4 && retained.cumulative.graphs_added == 5 &&
        retained.input_to_preparation[0] == 0 && retained.input_to_preparation[1] == 1 &&
        retained.input_to_preparation[2] == 2 && retained.input_to_preparation[3] == 1 &&
        retained.batch.aggregate_reserved_bytes == retained.source_current_bytes + retained.controller_current_bytes + 3 * o.merge_preparation_bytes);
      larch3::resident_prepared_merge_report whole{}; larch3::object_handle out{};
      CHECK(!w.merge_graphs_prepared("full", input, 4, structural, out, whole, e) && !whole.batch.started && !whole.common.published);
      if (!no_output) {
        for (auto source : h) REQUIRE(w.drop_graph(source, e));
        larch3::resident_merger_prepared_publish_report published{};
        REQUIRE(w.publish_merger_prepared("survivor", merger, out, published, e));
        for (auto graph : held) REQUIRE(w.drop_graph(graph, e));
        const auto* g = w.graph_view(out, e); REQUIRE(g); fitch_test::frozen survivor{*g};
        larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(merger, retired, e));
        CHECK(survivor.unchanged(*g) && sm::science(*g, sm::dag(), sm::labels::letters, scratch, e));
      }
    }
  }
  CHECK(!main.current());
}

void transaction_failures(const char* const* paths, storage_backend pool, uint32_t workers, bool local) {
  auto o = options(pool, workers); memory_budget main{32 * mib}, scratch{16 * mib}; error e{};
  {
    larch3::workspace w{main, o}; larch3::object_handle h[3]{}, bad{}, result{}; REQUIRE(load_three(w, paths, h, e));
    REQUIRE(w.load("bad", paths[local ? 3 : 4], bad, e));
    larch3::merger_handle merger{}; REQUIRE(begin(w, h[0], merger, e));
    larch3::resident_merger_prepared_publish_report initial{};
    REQUIRE(w.publish_merger_prepared("old", merger, result, initial, e));
    const auto* old = w.graph_view(result, e); REQUIRE(old); fitch_test::frozen survivor{*old};
    const auto previous = result; const auto objects = w.object_count();
    const auto current = main.current(); const auto reserved = w.reserved_bytes();
    const larch3::object_handle input[]{h[0], bad, h[1]};
    larch3::resident_prepared_merge_report whole{};
    CHECK(!w.merge_graphs_prepared("failed", input, 3, structural, result, whole, e) && equal(result, previous) &&
      !whole.common.published && whole.common.added == (local ? 0u : 1u) && whole.batch.failed == uint64_t(local) &&
      whole.batch.succeeded == (local ? 2u : 3u) && !whole.common.merger.current_bytes && !whole.common.output.current_bytes &&
      w.object_count() == objects && main.current() == current && w.reserved_bytes() == reserved);
    released(whole);
    for (unsigned i = 0; i < 3; ++i) CHECK(whole.imports[i].attempted == (!local && i < 2));
    larch3::merger_stats before{}, after{}; REQUIRE(w.inspect_merger(merger, before, e));
    larch3::resident_merger_prepared_add_report retained{};
    CHECK(!w.add_merger_prepared(merger, input, 3, structural, retained, e) && retained.added == (local ? 0u : 1u) &&
      retained.batch.failed == uint64_t(local) && retained.batch.succeeded == (local ? 2u : 3u)); released(retained);
    REQUIRE(w.inspect_merger(merger, after, e));
    if (local) CHECK(same_owner(before, after) && !memcmp(&retained.cumulative, &initial.common.merge, sizeof retained.cumulative));
    else CHECK(after.phase == larch3::merger_phase::failed && retained.cumulative.graphs_added == 2 &&
      retained.cumulative.add_calls == 3 && retained.cumulative.add_successes == 2 && retained.cumulative.add_failures == 1 &&
      retained.imports[0].added && retained.imports[1].attempted && !retained.imports[1].added && !retained.imports[2].attempted);
    for (auto source : h) REQUIRE(w.drop_graph(source, e)); REQUIRE(w.drop_graph(bad, e));
    larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(merger, retired, e));
    CHECK(survivor.unchanged(*old) && sm::science(*old, sm::dag(), sm::labels::letters, scratch, e));
  }
  CHECK(!main.current());
}

void waiting_intent(const char* const* paths) {
  auto o = options(storage_backend::cdra, 4); memory_budget main{32 * mib}, scratch{16 * mib}; error e{};
  {
    larch3::workspace w{main, o}; larch3::object_handle h[3]{}, bad{}, parent{}, fragment{}, out{};
    REQUIRE(load_three(w, paths, h, e) && w.load("bad", paths[3], bad, e));
    larch3::merger_handle merger{}; REQUIRE(begin(w, h[1], merger, e));
    REQUIRE(w.sample("parent", h[2], 1979, 12, parent, e)); larch3::resident_extraction_report extracted{};
    REQUIRE(w.extract_clade("ABC", parent, 2, fragment, extracted, e));
    CHECK(extracted.source_parent == 1 && extracted.boundary_entries == 1);
    larch3::resident_merger_fragment_report staged{}; REQUIRE(w.stage_merger_fragment(merger, fragment, staged, e));
    larch3::resident_merger_prepared_publish_report waiting{}; REQUIRE(w.publish_merger_prepared("future", merger, out, waiting, e));
    CHECK(!waiting.common.published && waiting.common.status.phase == larch3::merger_phase::waiting &&
      waiting.common.status.retained.intent_count == 1 && !waiting.common.status.retained.matched_intents);
    const auto memory = observe(main); const larch3::object_handle failed[]{h[0], bad};
    larch3::resident_merger_prepared_add_report r{};
    CHECK(!w.add_merger_prepared(merger, failed, 2, structural, r, e) && !r.added && r.batch.failed == 1 &&
      same_owner(waiting.common.status, r.after) && same(memory, observe(main)) &&
      !memcmp(&waiting.common.merge, &r.cumulative, sizeof r.cumulative)); released(r);
    REQUIRE(w.add_merger_prepared(merger, &h[2], 1, structural, r, e)); mode_rows(r, 1, 1, structural);
    CHECK(r.after.phase == larch3::merger_phase::staged && r.after.retained.dirty &&
      r.after.retained.intent_count == 1 && !r.after.retained.matched_intents);
    for (auto source : h) REQUIRE(w.drop_graph(source, e));
    REQUIRE(w.drop_graph(bad, e) && w.drop_graph(parent, e) && w.drop_graph(fragment, e));
    larch3::resident_merger_prepared_publish_report published{};
    REQUIRE(w.publish_merger_prepared("future", merger, out, published, e));
    CHECK(published.common.published && published.common.reconciliation.ready && published.common.reconciliation.work.context_attachments == 1);
    const auto* g = w.graph_view(out, e); REQUIRE(g); larch3::resident_merger_retire_report retired{};
    REQUIRE(w.retire_merger(merger, retired, e)); CHECK(sm::science(*g, sm::dag(), sm::labels::letters, scratch, e));
  }
  CHECK(!main.current());
}
} // namespace

int main() {
  char directory[] = "/tmp/ogi-structural-resident-guards-XXXXXX"; if (!mkdtemp(directory)) return 1;
  char names[5][256]{}; const char* paths[5]{};
  for (unsigned i = 0; i < 5; ++i) {
    snprintf(names[i], sizeof names[i], "%s/input%u.pb", directory, i); paths[i] = names[i];
    auto model = i == 1 ? sm::balanced() : i == 2 ? sm::caterpillar() : sm::dag();
    if (i == 3) model.arcs[3].clade = 0; // Genuine local semantic error; physical counts remain real.
    memory_budget memory{16 * mib}, writer{16 * mib}, validation{16 * mib}; graph g{}; error e{};
    if (!sm::emit(model, g, {.memory = &memory}, e)) return 1;
    if (i == 4) { g.strings[1] = 'C'; if (!validate_semantics(g, {.memory = &validation}, e)) return 1; }
    if (!save_native(g, paths[i], writer, e)) return 1;
  }
  aliases_and_invalid_scope(paths); resource_guards(paths, 0); resource_guards(paths, 1);
  whole_quota(paths, false); whole_quota(paths, true);
  quota_and_slots(paths, false, false); quota_and_slots(paths, true, false); quota_and_slots(paths, true, true);
  transaction_failures(paths, storage_backend::chain, 1, true);
  transaction_failures(paths, storage_backend::cdra, 4, true);
  transaction_failures(paths, storage_backend::chain, 1, false);
  transaction_failures(paths, storage_backend::cdra, 4, false); waiting_intent(paths);
  for (auto path : paths) CHECK(!unlink(path)); CHECK(!rmdir(directory));
  if (!failures) printf("resident structural guards passed; caller reports whole=%zu retained=%zu bytes\n",
    sizeof(larch3::resident_prepared_merge_report), sizeof(larch3::resident_merger_prepared_add_report));
  return failures ? 1 : 0;
}
