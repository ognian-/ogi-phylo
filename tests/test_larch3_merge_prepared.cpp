#include "final_context_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/sampling.hpp>
#include <unistd.h>

using namespace ogi_phylo;
namespace fc = final_context_test;
namespace {
int failures{};
constexpr larch3::object_handle sentinel{99, 777, nullptr};
void check(bool good, int line) {
  if (!good) { fprintf(stderr, "resident prepared merge assertion at %d\n", line); ++failures; }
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
bool payload_unchanged(const graph& g, const fitch_test::frozen& before) {
  bool same = before.count == fitch_test::frozen::size(g);
  if (same) before.transfer(g, nullptr, same);
  return same && !memcmp(&before.metrics, &g.metrics, sizeof(g.metrics)) &&
    !memcmp(&before.genomes, &g.genome_storage.metrics(), sizeof(genome_metrics));
}
larch3::workspace_options options(storage_backend storage, uint32_t workers) {
  larch3::workspace_options out{};
  out.storage = storage; out.workers = workers;
  out.max_nodes = 64; out.max_edges = 128;
  out.aggregate_bytes = 512 * fc::mib; out.controller_bytes = 8 * fc::mib;
  out.merge_bytes = out.output_bytes = 16 * fc::mib;
  out.merge_preparation_bytes = 8 * fc::mib;
  return out;
}
// Every leaf is AAA. Root CAA / inner GAA on AB or AC makes all five
// source arcs actual mutations. This differs deliberately from the CLI's
// A/C/G-leaf one-site oracle: this union has TEN, not eight, mutations.
fc::model tree(unsigned variant) {
  fc::model m{}; m.nodes = 6; m.state[1][0] = 1; m.state[2][0] = 2;
  m.name[3] = 'a'; m.name[4] = 'b'; m.name[5] = variant == 4 ? 'd' : 'c';
  if (variant == 5) m.state[3][1] = 1;
  const float weight = variant == 2 ? 1.25f : variant == 1 ? 0.0f : variant == 3 ? 2.5f : -0.0f;
  fc::add(m, 0, 1, 0, weight); fc::add(m, 1, 2, 0, weight);
  fc::add(m, 1, variant == 2 ? 4 : 5, 1, weight);
  fc::add(m, 2, 3, 0, weight); fc::add(m, 2, variant == 2 ? 5 : 4, 1, weight);
  return m;
}
fc::model united(float first = -0.0f) {
  fc::model m{}; m.nodes = 8;
  m.state[1][0] = m.state[3][0] = 1; m.state[2][0] = m.state[4][0] = 2;
  m.name[5] = 'a'; m.name[6] = 'b'; m.name[7] = 'c';
  fc::add(m, 0, 1, 0, first); fc::add(m, 1, 2, 0, first);
  fc::add(m, 1, 7, 1, first); fc::add(m, 2, 5, 0, first); fc::add(m, 2, 6, 1, first);
  fc::add(m, 0, 3, 0, 1.25f); fc::add(m, 3, 4, 0, 1.25f);
  fc::add(m, 3, 6, 1, 1.25f); fc::add(m, 4, 5, 0, 1.25f); fc::add(m, 4, 7, 1, 1.25f);
  return m;
}
// Canonical roles include the PARTITION, not only genome+leaf set: the two
// CAA roots cover the same three leaves but have different AB|C / AC|B clades.
bool prepared_union_science(const graph& g, const fc::model& m, memory_budget& scratch, error& err) {
  if (!g.finalized || g.nodes.size() != m.nodes || g.edges.size() != m.edges || g.reference_sequence.size != 3)
    return false;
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
      if (used[k] || g.nodes[n].kind != kind || actual[n] != wanted[k] ||
          (m.name[k] && fc::name(g, n) != m.name[k])) continue;
      bool equal = true; uint8_t a[4]{}, b[4]{};
      for (int32_t p = 1; p <= 3; ++p) equal &= fitch_test::base(g, n, p) == m.state[k][p - 1];
      for (size_t e = 0; e < g.edges.size(); ++e) if (g.edges[e].parent == n) {
        if (g.edges[e].clade >= 4) return false;
        a[g.edges[e].clade] |= actual[g.edges[e].child];
      }
      for (size_t e = 0; e < m.edges; ++e) if (m.arcs[e].parent == k) b[m.arcs[e].clade] |= wanted[m.arcs[e].child];
      if (equal && !memcmp(a, b, sizeof a)) { role[n] = k; used[k] = true; break; }
    }
    if (role[n] == fc::none) return false;
  }
  uint64_t total{};
  for (size_t e = 0; e < g.edges.size(); ++e) {
    const auto& edge = g.edges[e]; size_t k{};
    for (; k < m.edges; ++k) if (!found[k] && role[edge.parent] == m.arcs[k].parent &&
      role[edge.child] == m.arcs[k].child && edge.clade == m.arcs[k].clade && fc::bits(edge.weight) == fc::bits(m.arcs[k].weight)) break;
    if (k == m.edges) return false; found[k] = true; uint64_t at{};
    for (int32_t p = 1; p <= 3; ++p) {
      const auto from = m.state[m.arcs[k].parent][p - 1], to = m.state[m.arcs[k].child][p - 1];
      if (from == to) continue;
      if (at >= edge.mutation_count) return false; const auto& mutation = g.mutations[edge.mutation_begin + at++];
      if (mutation.position != p || mutation.parent != from || mutation.has_reference || mutation.reference ||
        mutation.allele_count != 1 || mutation.chromosome.size || g.alleles[mutation.alleles_begin] != to) return false;
    }
    if (at != edge.mutation_count) return false; total += at;
  }
  return total == g.mutations.size() && total == g.alleles.size() &&
    validate_semantics(g, {.memory=&scratch}, err) && validate_semantics_dense(g, {.memory=&scratch}, err);
}
void retired(const larch3::resident_prepared_merge_report& r) {
  CHECK(!r.controller.current_bytes && !r.common.merger.current_bytes);
  for (const auto& p : r.preparations) CHECK(!p.memory.current_bytes);
}
void successful(const larch3::resident_prepared_merge_report& r, const larch3::workspace_options& o,
                const larch3::object_handle* input, size_t count, size_t unique,
                uint64_t held, uint64_t source_current) {
  retired(r);
  const auto& c = r.common;
  CHECK(c.count == count && c.added == count && c.published == 1 && c.workers_requested == o.workers &&
    c.workers_used == 1 && c.snapshot_attempted && c.snapshot_complete && c.validated && !c.cancelled);
  CHECK(c.reserved_bytes == held + o.merge_bytes + o.output_bytes + o.controller_bytes + unique * o.merge_preparation_bytes);
  CHECK(r.unique_sources == unique && r.batch.started && r.batch.submitted == unique &&
    r.batch.succeeded == unique && !r.batch.failed && !r.batch.cancelled &&
    r.batch.workers_requested == o.workers && r.batch.workers_used == (unique < o.workers ? unique : o.workers));
  CHECK(r.source_current_bytes == source_current && r.controller_current_bytes > 0 &&
    r.batch.aggregate_reserved_bytes == source_current + r.controller_current_bytes + unique * o.merge_preparation_bytes);
  CHECK(c.merge.graphs_added == count && c.merge.add_calls == count && c.merge.add_successes == count &&
    !c.merge.add_failures && !c.merge.add_projection_work.edges && !c.merge.add_projection_work.mutation_records);
  for (size_t i = 0; i < count; ++i) {
    CHECK(equal(c.inputs[i].source, input[i]) && c.inputs[i].attempted && c.inputs[i].added &&
      r.imports[i].attempted && r.imports[i].added && r.imports[i].source_nodes == 6 &&
      r.imports[i].source_edges == 5 && r.imports[i].transfer_roots == 5);
  }
  for (size_t p = 0; p < unique; ++p) {
    const auto& row = r.preparations[p];
    CHECK(row.status == merge_preparation_status::succeeded && row.preparation.attempted &&
      row.preparation.prepared && !row.preparation.cancelled && row.preparation.source_nodes == 6 &&
      row.preparation.source_edges == 5 && row.preparation.projection_work.edges == 5 &&
      row.preparation.projection_work.mutation_records == 5 && !row.preparation.alternative_checks &&
      row.preparation.budget_current_bytes > 0 && row.memory.peak_bytes >= row.preparation.budget_current_bytes &&
      row.memory.limit_bytes == o.merge_preparation_bytes && row.input_index < count &&
      equal(row.source, input[row.input_index]));
  }
}
void science_and_order(const char* const* paths, const char* saved, storage_backend storage, uint32_t workers) {
  auto o = options(storage, workers); memory_budget main{32 * fc::mib}, scratch{16 * fc::mib}; error err{};
  {
    larch3::workspace w{main, o}; larch3::object_handle a{}, twin{}, b{}, serial{}, output{};
    REQUIRE(w.load("a", paths[0], a, err) && w.load("twin", paths[1], twin, err) && w.load("b", paths[2], b, err));
    const larch3::object_handle input[]{a, twin, b, a};
    larch3::resident_merge_report old{}; REQUIRE(w.merge_graphs("serial", input, 4, serial, old, err));
    CHECK(old.workers_used == 1 && old.merge.source_nodes == 24 && old.merge.source_edges == 20);
    CHECK(prepared_union_science(*w.graph_view(serial, err), united(), scratch, err));
    fitch_test::frozen fa{*w.graph_view(a, err)}, ft{*w.graph_view(twin, err)}, fb{*w.graph_view(b, err)}, fs{*w.graph_view(serial, err)};
    const auto current = main.current(), held = w.reserved_bytes();
    larch3::resident_prepared_merge_report r{};
    REQUIRE(w.merge_graphs_prepared("joined", input, 4, output, r, err));
    successful(r, o, input, 4, 3, held, current);
    CHECK(r.input_to_preparation[0] == 0 && r.input_to_preparation[1] == 1 &&
      r.input_to_preparation[2] == 2 && r.input_to_preparation[3] == 0);
    CHECK(r.common.merge.source_nodes == 24 && r.common.merge.source_edges == 20 &&
      r.common.merge.duplicate_nodes == 13 && r.common.merge.duplicate_edges == 10 &&
      r.common.output_nodes == 8 && r.common.output_edges == 10 && r.common.output_mutations == 10);
    // MAIN also owns output descriptors: freeze source payload/genome metrics,
    // not MAIN's whole-call allocation history. Private serial output stays exact.
    CHECK(payload_unchanged(*w.graph_view(a, err), fa) && payload_unchanged(*w.graph_view(twin, err), ft) &&
      payload_unchanged(*w.graph_view(b, err), fb) && fs.unchanged(*w.graph_view(serial, err)));
    CHECK(prepared_union_science(*w.graph_view(output, err), united(), scratch, err));
    const larch3::object_handle reversed[]{twin, a, b}; larch3::object_handle positive{};
    REQUIRE(w.merge_graphs_prepared("positive", reversed, 3, positive, r, err));
    CHECK(prepared_union_science(*w.graph_view(positive, err), united(0.0f), scratch, err));
    REQUIRE(w.drop_graph(positive, err));
    larch3::object_handle higher{}, minimum{}; REQUIRE(w.load("higher", paths[3], higher, err));
    const larch3::object_handle descending[]{higher, twin, a, b};
    REQUIRE(w.merge_graphs_prepared("minimum", descending, 4, minimum, r, err));
    CHECK(prepared_union_science(*w.graph_view(minimum, err), united(0.0f), scratch, err));
    REQUIRE(w.drop_graph(minimum, err) && w.drop_graph(higher, err));
    const auto old_a = a;
    const larch3::object_handle drops[]{a, twin, b, serial};
    for (auto h : drops) REQUIRE(w.drop_graph(h, err));
    CHECK(prepared_union_science(*w.graph_view(output, err), united(), scratch, err));
    larch3::object_handle sample{}; REQUIRE(w.sample("sample", output, 1979, 12, sample, err));
    CHECK(prepared_union_science(*w.graph_view(sample, err), tree(0), scratch, err) ||
      prepared_union_science(*w.graph_view(sample, err), tree(2), scratch, err));
    REQUIRE(w.drop_graph(sample, err));
    memory_budget writer{128 * 1024}, reload{16 * fc::mib}; native_save_metrics written{}; input_source source{}; graph loaded{};
    REQUIRE(w.save_graph(output, saved, writer, err, written) && source.open(saved, {}, reload, err) &&
      load_native(source.view(), {.memory=&reload}, loaded, err) && finalize_graph(loaded, {.memory=&reload}, err));
    CHECK(prepared_union_science(loaded, united(), scratch, err)); REQUIRE(!unlink(saved));
    const auto stale = output; REQUIRE(w.drop_graph(output, err));
    REQUIRE(w.load("replacement", paths[0], a, err));
    CHECK(a.slot == old_a.slot && a.generation > old_a.generation && !w.graph_view(old_a, err) && !w.graph_view(stale, err));
    w.clear();
  }
  CHECK(!main.current() && !scratch.current());
}
errc cheap(larch3::workspace& w, memory_budget& main, const char* name,
           const larch3::object_handle* input, size_t count, bool cancelled = false) {
  const auto before = observe(main); const auto held = w.reserved_bytes(), owned = w.owned_bytes(), objects = w.object_count();
  auto output = sentinel; larch3::resident_prepared_merge_report r{}; r.common.added = 999; error err{};
  CHECK(!w.merge_graphs_prepared(name, input, count, output, r, err) && equal(output, sentinel) &&
    !r.common.added && !r.common.published && !r.common.snapshot_attempted && !r.batch.started &&
    r.common.cancelled == cancelled && same(before, observe(main)) && w.reserved_bytes() == held &&
    w.owned_bytes() == owned && w.object_count() == objects);
  retired(r);
  for (const auto& row : r.common.inputs) CHECK(!row.attempted && !row.added);
  return err.code;
}
void aliases_limits_and_slots(const char* const* paths) {
  for (unsigned mode = 0; mode < 5; ++mode) {
    auto o = options(storage_backend::chain, 4); memory_budget main{32 * fc::mib}; error err{};
    const auto exact = main.limit() + o.merge_bytes + o.output_bytes + o.controller_bytes + o.merge_preparation_bytes;
    if (mode < 2) o.aggregate_bytes = exact - (mode == 1);
    if (mode == 2) o.merge_preparation_bytes = 0;
    if (mode == 3) o.controller_bytes = 0;
    if (mode == 4) o.merge_preparation_bytes = __UINT64_MAX__;
    larch3::workspace w{main, o}; larch3::object_handle a{}, twin{}, output{};
    REQUIRE(w.load("a", paths[0], a, err) && w.load("twin", paths[0], twin, err));
    const larch3::object_handle repeated[]{a, a, a, a}, distinct[]{a, twin};
    if (mode) {
      CHECK(cheap(w, main, "out", repeated, 4) == (mode == 4 ? errc::overflow : errc::resource_limit));
      if (mode == 2 || mode == 3) {
        larch3::resident_merge_report serial{};
        REQUIRE(w.merge_graphs("old_serial", repeated, 4, output, serial, err));
        CHECK(serial.added == 4 && serial.workers_used == 1); // New limits do not constrain old route.
      }
    } else {
      CHECK(cheap(w, main, "distinct", distinct, 2) == errc::resource_limit);
      larch3::resident_prepared_merge_report r{}; output = a;
      REQUIRE(w.merge_graphs_prepared("out", &output, 1, output, r, err));
      CHECK(r.unique_sources == 1 && equal(r.common.inputs[0].source, a) && r.common.reserved_bytes == exact);
      REQUIRE(w.drop_graph(output, err));
      REQUIRE(w.merge_graphs_prepared("out", repeated, 4, output, r, err));
      CHECK(r.unique_sources == 1 && r.common.added == 4 && r.common.merge.source_nodes == 24 &&
        r.common.merge.source_edges == 20 && r.common.merge.duplicate_nodes == 15 && r.common.merge.duplicate_edges == 15);
      REQUIRE(w.drop_graph(output, err));
    }
    w.clear(); CHECK(!main.current());
  }
  auto o = options(storage_backend::cdra, 4); memory_budget main{32 * fc::mib}, foreign_memory{32 * fc::mib}; error err{};
  larch3::workspace w{main, o}, foreign{foreign_memory, o}; larch3::object_handle a{}, twin{}, other{}, stale{};
  REQUIRE(w.load("a", paths[0], a, err) && w.load("twin", paths[0], twin, err) &&
    foreign.load("other", paths[0], other, err) && w.load("stale", paths[0], stale, err) && w.drop_graph(stale, err));
  const larch3::object_handle input[]{a, twin};
  cheap(w, main, "out", nullptr, 1); cheap(w, main, "out", input, 0); cheap(w, main, "out", input, __SIZE_MAX__);
  const char* invalid_names[]{"", "bad-name", "a"};
  for (const char* name : invalid_names) cheap(w, main, name, input, 2);
  const larch3::object_handle bad[]{other, stale, {}, {99, 1, &w}};
  for (auto h : bad) cheap(w, main, "out", &h, 1);
  larch3::object_handle sampled{}, fragment{}; larch3::resident_extraction_report extracted{};
  REQUIRE(w.sample("tree", a, 1979, 12, sampled, err) && w.extract_clade("fragment", sampled, 2, fragment, extracted, err));
  CHECK(cheap(w, main, "out", &fragment, 1) == errc::unsupported);
  larch3::resident_prepared_merge_report r{}; larch3::object_handle output{};
  REQUIRE(w.merge_graphs_prepared("separate_handles", input, 2, output, r, err));
  CHECK(r.unique_sources == 2 && r.input_to_preparation[0] == 0 && r.input_to_preparation[1] == 1);
  REQUIRE(w.drop_graph(output, err));
  // Requested handles can live in a previous copied report: stage them before
  // resetting that report. The independently supplied result remains separate.
  r.preparations[0].source = a;
  REQUIRE(w.merge_graphs_prepared("report_source", &r.preparations[0].source, 1, output, r, err));
  CHECK(r.unique_sources == 1 && r.common.added == 1 && equal(r.preparations[0].source, a) &&
    equal(r.common.inputs[0].source, a) && r.imports[0].added);
  REQUIRE(w.drop_graph(output, err));
  // A result INSIDE the report cannot survive a report reset/publication.
  // Reject this contract error before touching either report or workspace.
  r.common.added = 999; r.preparations[3].source = sentinel;
  uint8_t saved_report[sizeof r]{}; memcpy(saved_report, &r, sizeof r);
  const auto alias_charge = observe(main); const auto alias_objects = w.object_count();
  const auto alias_owned = w.owned_bytes(), alias_reserved = w.reserved_bytes();
  fitch_test::frozen alias_source{*w.graph_view(a, err)};
  CHECK(!w.merge_graphs_prepared("aliased_result", input, 2, r.preparations[3].source, r, err) &&
    err.code != errc::none && !memcmp(saved_report, &r, sizeof r) && same(alias_charge, observe(main)) &&
    w.object_count() == alias_objects && w.owned_bytes() == alias_owned && w.reserved_bytes() == alias_reserved &&
    alias_source.unchanged(*w.graph_view(a, err)));
  while (w.object_count() < 15) {
    char name[32]{}; snprintf(name, sizeof name, "fill_%llu", (unsigned long long)w.object_count());
    REQUIRE(w.load(name, paths[0], output, err));
  }
  REQUIRE(w.merge_graphs_prepared("last_slot", input, 2, output, r, err));
  CHECK(w.object_count() == 16 && r.common.published == 1);
  cheap(w, main, "full", input, 2);
  w.clear(); foreign.clear(); CHECK(!main.current() && !foreign_memory.current());
}
void failure_phases(const char* const* paths, storage_backend storage, uint32_t workers) {
  for (unsigned mode = 0; mode < 8; ++mode) {
    auto o = options(storage, workers); memory_budget main{32 * fc::mib}; error err{};
    if (mode == 2) o.merge_preparation_bytes = 1;
    if (mode == 3) o.merge_bytes = 1;
    if (mode == 4) o.output_bytes = 1;
    if (mode == 5) o.max_nodes = 7;
    if (mode == 6) o.max_edges = 9;
    if (mode == 7) o.controller_bytes = 1;
    larch3::workspace w{main, o}; larch3::object_handle a{}, b{}, bad{};
    REQUIRE(w.load("a", paths[0], a, err) && w.load("b", paths[2], b, err));
    REQUIRE(w.load("bad", paths[mode == 0 ? 6 : mode == 1 ? 5 : 4], bad, err));
    const larch3::object_handle input[]{a, mode < 2 ? bad : b, a};
    fitch_test::frozen fa{*w.graph_view(a, err)}, fb{*w.graph_view(b, err)}, fx{*w.graph_view(bad, err)};
    const auto current = main.current(), held = w.reserved_bytes(), owned = w.owned_bytes();
    auto output = sentinel; larch3::resident_prepared_merge_report r{};
    CHECK(!w.merge_graphs_prepared("retry", input, 3, output, r, err) && equal(output, sentinel) &&
      !r.common.published && !r.common.validated && !r.common.output.current_bytes && main.current() == current &&
      w.reserved_bytes() == held && w.owned_bytes() == owned && w.object_count() == 3);
    retired(r);
    CHECK(payload_unchanged(*w.graph_view(a, err), fa) && payload_unchanged(*w.graph_view(b, err), fb) &&
      payload_unchanged(*w.graph_view(bad, err), fx));
    larch3::object_handle absent{}; CHECK(!w.lookup("retry", absent, err));
    if (mode == 0 || mode == 2) {
      CHECK(r.batch.started && r.batch.failed && !r.common.added && !r.common.merge.add_calls &&
        !r.common.snapshot_attempted);
      for (const auto& row : r.imports) CHECK(!row.attempted && !row.added);
    } else if (mode == 1 || mode == 5 || mode == 6) {
      CHECK(r.batch.succeeded == 2 && r.common.added == 1 && r.common.merge.graphs_added == 1 &&
        r.common.merge.add_calls == 2 && r.common.merge.add_failures == 1 && r.imports[0].added &&
        r.imports[1].attempted && !r.imports[1].added && !r.imports[2].attempted && !r.common.snapshot_attempted);
    } else if (mode == 4) {
      CHECK(r.batch.succeeded == 2 && r.common.added == 3 && r.common.snapshot_attempted && !r.common.snapshot_complete);
    } else CHECK(!r.common.added && !r.common.snapshot_attempted);
    w.clear(); CHECK(!main.current());
  }
}
void prestopped(const char* const* paths) {
  auto o = options(storage_backend::chain, 4); ogi::stop_source stop{}; o.cancellation = stop.get_token();
  memory_budget main{32 * fc::mib}; error err{};
  larch3::workspace w{main, o}; larch3::object_handle a{};
  REQUIRE(w.load("a", paths[0], a, err) && stop.request_stop());
  cheap(w, main, "out", &a, 1, true); w.clear(); CHECK(!main.current());
}
byte_view text(const char* s) { return {reinterpret_cast<const uint8_t*>(s), strlen(s)}; }
void commands(const char* const* paths) {
  auto o = options(storage_backend::chain, 4); memory_budget main{32 * fc::mib}, parse{8 * fc::mib}; error err{};
  {
    larch3::workspace w{main, o}; larch3::object_handle a{}, b{}, output{};
    REQUIRE(w.load("a", paths[0], a, err) && w.load("b", paths[2], b, err));
    larch3::command_frontend front{parse}; larch3::dispatch_result result{};
    REQUIRE(front.begin(text("const prior=2;merge_prepared(joined,a,"), err));
    const auto pending = observe(main);
    CHECK(front.refine(4, err) == larch3::parse_status::need_input && same(pending, observe(main)));
    REQUIRE(front.append(text("b,a);"), err)); CHECK(front.refine(4, err) == larch3::parse_status::ready);
    REQUIRE(front.dispatch(w, nullptr, result, err) && w.lookup("joined", output, err));
    CHECK(result.committed_commands == 1);
    const auto once = observe(main); const auto objects = w.object_count();
    REQUIRE(front.dispatch(w, nullptr, result, err));
    CHECK(result.committed_commands == 1 && same(once, observe(main)) && w.object_count() == objects);
    REQUIRE(front.begin(text("merge_prepared(joined,a,b);drop(a);"), err));
    CHECK(front.refine(4, err) == larch3::parse_status::ready && !front.dispatch(w, nullptr, result, err) && !result.committed_commands);
    CHECK(!front.dispatch(w, nullptr, result, err) && w.graph_view(a, err));
    REQUIRE(front.begin(text("merge_prepared(io_result,a,b);drop(a);"), err));
    CHECK(front.refine(4, err) == larch3::parse_status::ready);
    auto* file = fopen("/dev/full", "w"); REQUIRE(file); CHECK(!setvbuf(file, nullptr, _IONBF, 0));
    CHECK(!front.dispatch(w, file, result, err) && result.committed_commands == 1 && err.code == errc::io);
    fclose(file);
    REQUIRE(w.lookup("io_result", output, err)); const auto failed_output = observe(main);
    CHECK(!front.dispatch(w, nullptr, result, err) && result.committed_commands == 1 &&
      same(failed_output, observe(main)) && w.graph_view(a, err));
    w.clear();
  }
  CHECK(!main.current() && !parse.current());
}
} // namespace
int main() {
  char directory[] = "/tmp/ogi-resident-prepared-XXXXXX"; if (!mkdtemp(directory)) return 1;
  char names[7][256]{}, saved[256]{}; const char* paths[7]{};
  for (unsigned i = 0; i < 7; ++i) { snprintf(names[i], sizeof names[i], "%s/input-%u.pb", directory, i); paths[i] = names[i]; }
  snprintf(saved, sizeof saved, "%s/saved.pb", directory);
  {
    memory_budget memory{32 * fc::mib}; error err{};
    for (unsigned i = 0; i < 7; ++i) {
      graph g{}; const auto m = i == 6 ? united() : tree(i);
      if (!fc::emit(m, g, {.memory=&memory}, err)) return 2;
      if (i == 6) {
        // a's FIRST incoming path is edge3. Change ONLY edge8's valid allele:
        // mutation-authoritative reconstruction then disagrees on this path.
        const auto& mutation = g.mutations[g.edges[8].mutation_begin]; g.alleles[mutation.alleles_begin] = 1;
      }
      if (!save_native(g, paths[i], memory, err)) return 3;
    }
  }
  science_and_order(paths, saved, storage_backend::chain, 1);
  science_and_order(paths, saved, storage_backend::cdra, 4);
  aliases_limits_and_slots(paths);
  failure_phases(paths, storage_backend::chain, 1);
  failure_phases(paths, storage_backend::cdra, 4);
  prestopped(paths); commands(paths);
  for (auto path : paths) unlink(path); rmdir(directory);
  return failures ? 1 : 0;
}
