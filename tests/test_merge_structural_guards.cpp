#include "fitch_fixture.hpp"
#include <ogi_phylo/merge_prepare.hpp>
#include <ogi_phylo/sampling.hpp>
#include "../src/leaf_set_transfer.hpp"
#include <stdio.h>
#include <string.h>

using namespace ogi_phylo;
namespace {
constexpr uint64_t mib = uint64_t{1} << 20;
constexpr auto structural = merge_preparation_scope::structural;
using leaf_transfer = merge_detail::leaf_set_transfer;
static_assert(!__is_constructible(leaf_transfer, const leaf_transfer&));
static_assert(!__is_constructible(leaf_transfer, leaf_transfer&&));
static_assert(!__is_assignable(leaf_transfer&, leaf_transfer&&));
int failures{};
void check(bool okay, int line) {
  if (!okay) { fprintf(stderr, "structural preparation guard assertion at %d\n", line); ++failures; }
}
#define CHECK(value) check(bool(value), __LINE__)
#define REQUIRE(value) do { if (!(value)) { check(false, __LINE__); return; } } while (false)

load_options options(memory_budget& memory, storage_backend pool = storage_backend::chain) {
  return {.memory = &memory, .storage = pool, .workers = 1, .max_nodes = 256, .max_edges = 512};
}
struct ledger { uint64_t current, peak, allocations, copies, scratch, scratch_peak; };
ledger observe(const memory_budget& m) {
  return {m.current(), m.peak(), m.allocation_count(), m.tracked_copy_bytes(), m.scratch_current(), m.scratch_peak()};
}
bool same(ledger a, ledger b) {
  return a.current == b.current && a.peak == b.peak && a.allocations == b.allocations &&
    a.copies == b.copies && a.scratch == b.scratch && a.scratch_peak == b.scratch_peak;
}
uint32_t bits(float value) { uint32_t out{}; memcpy(&out, &value, sizeof(out)); return out; }

// A real binary comb, independently allocated/finalized. Physical leaf order is
// reverse lexical order. Names 1 contain embedded NULs; names 2 are anonymous.
// The deep case has 64 leaves/128 nodes, with no shared-fixture capacity change.
bool comb(graph& out, const load_options& o, error& e, unsigned leaves = 4,
          unsigned names = 0, bool quiet = false, bool other_reference = false,
          bool changed_leaf = false) {
  if (leaves < 2 || leaves > 64) return false;
  const uint64_t nodes = 2 * leaves, edges = nodes - 1;
  uint64_t parent[128]{}, child[128]{}, clade[128]{};
  parent[0] = 0; child[0] = 1;
  for (unsigned k = 0; k + 1 < leaves; ++k) {
    const uint64_t inner = 1 + 2 * k, at = 1 + 2 * k;
    parent[at] = parent[at + 1] = inner;
    child[at] = inner + 1; child[at + 1] = inner + 2; clade[at + 1] = 1;
  }
  const auto state = [&](uint64_t n) -> int32_t {
    if (changed_leaf && n == 2) return 1;
    return !quiet && n && n + 1 < nodes && (n & 1) ? (n == 1 ? 1 : 2) : 0;
  };
  uint64_t mutations{};
  for (uint64_t a = 0; a < edges; ++a) mutations += state(parent[a]) != state(child[a]);
  const uint64_t strings = 3 + (names == 2 ? 0 : 4 * leaves);
  if (!out.initialize({.nodes = nodes, .edges = edges, .mutations = mutations,
        .alleles = mutations, .strings = strings, .samples = leaves}, o, e)) return false;
  memcpy(&out.strings[0], other_reference ? "ACA" : "AAA", 3);
  out.reference_sequence = {0, 3};
  for (uint64_t n = 0; n < nodes; ++n) out.nodes[n].source_id = int64_t(101 + 7 * n);
  for (unsigned i = 0; i < leaves; ++i) {
    const auto n = i + 1 == leaves ? nodes - 1 : uint64_t(2 + 2 * i);
    const uint64_t offset = 3 + (names == 2 ? 0 : 4 * i), length = names == 2 ? 0 : 4;
    if (names != 2) {
      const auto rank = leaves - 1 - i;
      if (names == 1) {
        out.strings[offset] = 'b'; out.strings[offset + 1] = 0;
        out.strings[offset + 2] = uint8_t(rank >> 8); out.strings[offset + 3] = uint8_t(rank);
      } else {
        char label[5]{}; snprintf(label, sizeof(label), "n%03u", rank);
        for (unsigned j = 0; j < 4; ++j) out.strings[offset + j] = uint8_t(label[j]);
      }
    }
    out.samples[i] = {offset, length}; auto& leaf = out.nodes[n];
    leaf.samples_begin = i; leaf.sample_count = 1;
    leaf.compat_sample_present = true; leaf.compat_sample = out.samples[i];
  }
  uint64_t at{};
  for (uint64_t a = 0; a < edges; ++a) {
    auto& edge = out.edges[a]; edge = {.source_id = int64_t(701 + 11 * a),
      .parent = parent[a], .child = child[a], .clade = clade[a], .mutation_begin = at, .weight = float(a) + 0.25f};
    if (state(parent[a]) == state(child[a])) continue;
    out.mutations[at] = {.position = 1, .parent = state(parent[a]), .reference = 0,
      .has_reference = true, .alleles_begin = at, .allele_count = 1};
    out.alleles[at++] = state(child[a]); ++edge.mutation_count;
  }
  return at == mutations && finalize_graph(out, o, e);
}

bool equivalent(const graph& a, const graph& b) {
  if (a.nodes.size() != b.nodes.size() || a.edges.size() != b.edges.size() ||
      a.mutations.size() != b.mutations.size() || a.samples.size() != b.samples.size()) return false;
  for (uint64_t n = 0; n < a.nodes.size(); ++n) {
    const auto& x = a.nodes[n]; const auto& y = b.nodes[n];
    if (x.kind != y.kind || x.sample_count != y.sample_count || x.genome.count != y.genome.count) return false;
    if (x.sample_count) {
      const auto s = a.samples[x.samples_begin], t = b.samples[y.samples_begin];
      if (s.size != t.size) return false;
      for (uint64_t j = 0; j < s.size; ++j) if (a.strings[s.offset + j] != b.strings[t.offset + j]) return false;
    }
    for (int32_t p = 1; p <= 3; ++p) if (fitch_test::base(a, n, p) != fitch_test::base(b, n, p)) return false;
  }
  for (uint64_t k = 0; k < a.edges.size(); ++k) {
    const auto& x = a.edges[k]; const auto& y = b.edges[k];
    if (x.parent != y.parent || x.child != y.child || x.clade != y.clade ||
        x.mutation_count != y.mutation_count || bits(x.weight) != bits(y.weight)) return false;
    for (uint64_t j = 0; j < x.mutation_count; ++j) {
      const auto& u = a.mutations[x.mutation_begin + j]; const auto& v = b.mutations[y.mutation_begin + j];
      if (u.position != v.position || u.parent != v.parent || u.has_reference != v.has_reference ||
          u.allele_count != 1 || v.allele_count != 1 || a.alleles[u.alleles_begin] != b.alleles[v.alleles_begin]) return false;
    }
  }
  return true;
}

bool literal_name_order(const graph& out, unsigned names) {
  if (out.nodes.size() != 8 || out.edges.size() != 7 || out.samples.size() != 4 || out.mutations.size()) return false;
  uint64_t masks[8]{}; bool found[4]{};
  for (uint64_t n = 0; n < 8; ++n) {
    if (out.nodes[n].genome.count) return false;
    if (out.nodes[n].kind != node_kind::leaf) continue;
    const auto ref = out.samples[out.nodes[n].samples_begin]; unsigned ordinal = 4;
    if (names == 1) {
      if (ref.size != 4 || out.strings[ref.offset] != 'b' || out.strings[ref.offset + 1] ||
          out.strings[ref.offset + 2] || out.strings[ref.offset + 3] >= 4) return false;
      ordinal = 3 - out.strings[ref.offset + 3];
    } else for (unsigned k = 0; k < 4; ++k) {
      char expected[8]{};
      const auto length = k ? snprintf(expected, sizeof(expected), "<>#%u", k) : snprintf(expected, sizeof(expected), "<>");
      bool equal = ref.size == uint64_t(length);
      for (uint64_t j = 0; equal && j < ref.size; ++j) equal &= out.strings[ref.offset + j] == uint8_t(expected[j]);
      if (equal) ordinal = k;
    }
    if (ordinal == 4 || found[ordinal]) return false;
    found[ordinal] = true; masks[n] = uint64_t{1} << ordinal;
  }
  for (bool present : found) if (!present) return false;
  for (unsigned pass = 0; pass < 8; ++pass) for (uint64_t e = 0; e < 7; ++e)
    masks[out.edges[e].parent] |= masks[out.edges[e].child];
  for (uint64_t e = 0; e < 7; ++e) {
    const auto& a = out.edges[e]; const auto parent = masks[a.parent], child = masks[a.child];
    uint64_t ordinal = 7;
    if (out.nodes[a.parent].kind == node_kind::ua && child == 15) ordinal = 0;
    else if (parent == 15) ordinal = child == 1 ? 1 : child == 14 ? 2 : 7;
    else if (parent == 14) ordinal = child == 2 ? 3 : child == 12 ? 4 : 7;
    else if (parent == 12) ordinal = child == 4 ? 5 : child == 8 ? 6 : 7;
    if (ordinal == 7 || bits(a.weight) != bits(float(ordinal) + 0.25f)) return false;
  }
  return true;
}

void names_and_default(storage_backend pool, unsigned names) {
  memory_budget source_memory{16 * mib}, private_memory{16 * mib}, old_private{16 * mib};
  memory_budget state{32 * mib}, legacy_state{32 * mib}, output_memory{32 * mib}, old_output{32 * mib}, scratch{16 * mib};
  graph output{}, control{}; error e{};
  {
    merge_dag owner{}, legacy{};
    REQUIRE(owner.initialize(options(state, pool), e) && legacy.initialize(options(legacy_state, pool), e));
    {
      graph source{}; REQUIRE(comb(source, options(source_memory, pool), e, 4, names, true));
      fitch_test::frozen frozen{source}; merge_preparation prepared{}, default_prepared{};
      merge_preparation_report r{}, old{};
      REQUIRE(prepared.initialize(source, options(private_memory, pool), structural, r, e) &&
        default_prepared.initialize(source, options(old_private, pool), old, e));
      CHECK(r.scope == structural && old.scope == merge_preparation_scope::genomes_only &&
        r.structural_names == 4 && r.structural_unique_names == 4 &&
        r.structural_generated_names == (names == 2 ? 4u : 0u) && r.structural_payload_bytes &&
        r.structural_payload_bytes <= r.budget_current_bytes && !old.structural_payload_bytes);
      const auto retained = observe(private_memory), old_retained = observe(old_private);
      for (unsigned i = 0; i < 2; ++i) {
        merge_prepared_add_report added{}, serial{};
        REQUIRE(owner.add_prepared(prepared, added, e) && legacy.add_prepared(default_prepared, serial, e));
        CHECK(added.structural && !serial.structural && added.added && serial.added &&
          added.leaf_transfer_branches <= added.leaf_transfer_source_branches &&
          same(retained, observe(private_memory)) && same(old_retained, observe(old_private)) && frozen.unchanged(source));
      }
      CHECK(owner.metrics.graphs_added == 2 && owner.metrics.source_nodes == 16 && owner.metrics.source_edges == 14);
    } // The exact borrowed source and both preparations retire after all imports.
    REQUIRE(owner.snapshot(output, options(output_memory, pool), e) && legacy.snapshot(control, options(old_output, pool), e));
    CHECK(equivalent(output, control) && literal_name_order(output, names));
  }
  CHECK(!source_memory.current() && !private_memory.current() && !old_private.current() &&
    !state.current() && !legacy_state.current() && equivalent(output, control) &&
    validate_semantics(output, options(scratch), e));
}

void direct_guards(storage_backend pool) {
  memory_budget source_memory{16 * mib}, private_memory{16 * mib}, tiny{1}; error e{}; graph source{};
  REQUIRE(comb(source, options(source_memory, pool), e)); fitch_test::frozen frozen{source};
  {
    merge_preparation invalid{}; merge_preparation_report r{};
    CHECK(!invalid.initialize(source, options(private_memory, pool), static_cast<merge_preparation_scope>(255), r, e) &&
      e.code == errc::invalid_graph && !r.prepared && !private_memory.current() && frozen.unchanged(source));
  }
  {
    ogi::stop_source stop{}; REQUIRE(stop.request_stop()); merge_preparation stopped{}; merge_preparation_report r{};
    CHECK(!stopped.initialize(source, options(private_memory, pool), structural, r, e, stop.get_token()) &&
      r.attempted && r.cancelled && !r.prepared && !stopped.usable() && !private_memory.current() && frozen.unchanged(source));
  }
  {
    merge_preparation denied{}; merge_preparation_report r{};
    CHECK(!denied.initialize(source, options(tiny, pool), structural, r, e) && r.attempted && !r.prepared &&
      !denied.usable() && e.code == errc::resource_limit && frozen.unchanged(source));
  }
  CHECK(!tiny.current() && !private_memory.current());
}

void batch_guards(storage_backend pool, uint32_t workers) {
  memory_budget source_memory{16 * mib}, controller{16 * mib}, destination{32 * mib};
  memory_budget private_memory[2]{memory_budget{16 * mib}, memory_budget{16 * mib}};
  graph good{}, bad{}; error e{};
  REQUIRE(comb(good, options(source_memory, pool), e) && comb(bad, options(source_memory, pool), e));
  // A caller-owned malformed source, not forged counts or an immutable workspace
  // object: distinct children are deliberately labeled as one alternative clade.
  bad.edges[2].clade = 0;
  fitch_test::frozen first{good}, second{bad};
  merge_dag owner{}; REQUIRE(owner.initialize(options(destination, pool), e));
  const auto owner_memory = observe(destination); const auto owner_history = owner.metrics;
  {
    merge_preparation artifacts[2]{}; merge_preparation_job jobs[2]{};
    for (unsigned i = 0; i < 2; ++i) jobs[i] = {.id = uint64_t(90 - i), .source = i ? &bad : &good,
      .output = &artifacts[i], .options = options(private_memory[i], pool), .scope = structural};
    sampling_executor executor{};
    REQUIRE(executor.initialize(2, {.memory = &controller, .workers = workers,
      .aggregate_owned_bytes = 128 * mib}, e));
    const auto control = observe(controller);
    const auto rejected = [&]() {
      uint8_t saved[sizeof jobs]{}; memcpy(saved, jobs, sizeof jobs);
      merge_preparation_batch_metrics r{};
      CHECK(!executor.run_merge_preparation(jobs, 2, r, e) && !r.started &&
        !memcmp(saved, jobs, sizeof jobs) && artifacts[0].fresh() && artifacts[1].fresh() &&
        !private_memory[0].current() && !private_memory[1].current() &&
        controller.current() == control.current && controller.scratch_current() == control.scratch &&
        first.unchanged(good) && second.unchanged(bad));
    };
    jobs[1].scope = static_cast<merge_preparation_scope>(255); rejected(); jobs[1].scope = structural;
    jobs[0].options.memory = &controller; rejected(); jobs[0].options.memory = &private_memory[0];
    uint64_t admission{};
    REQUIRE(merge_preparation_detail::check_jobs(jobs, 2, &controller, 128 * mib, admission, e));
    CHECK(admission == controller.current() + source_memory.current() + private_memory[0].limit() + private_memory[1].limit());
    uint64_t denied{};
    CHECK(!merge_preparation_detail::check_jobs(jobs, 2, &controller, admission - 1, denied, e) &&
      e.code == errc::resource_limit && artifacts[0].fresh() && artifacts[1].fresh());
    merge_preparation_batch_metrics r{};
    const bool joined = executor.run_merge_preparation(jobs, 2, r, e);
    CHECK(!joined && r.started && r.succeeded == 1 && r.failed == 1 && !r.cancelled &&
      r.workers_requested == workers && r.workers_used == (workers < 2 ? workers : 2) &&
      jobs[0].status == merge_preparation_status::succeeded && jobs[1].status == merge_preparation_status::failed &&
      artifacts[0].usable() && !artifacts[1].usable());
    // The caller's complete preparation barrier admits ZERO destination imports.
    if (joined) { merge_prepared_add_report unexpected{}; CHECK(owner.add_prepared(artifacts[0], unexpected, e)); }
    CHECK(owner.usable() && !owner.metrics.graphs_added && same(owner_memory, observe(destination)) &&
      !memcmp(&owner_history, &owner.metrics, sizeof owner_history) && first.unchanged(good) && second.unchanged(bad));
  }
  CHECK(!controller.current() && !controller.scratch_current() && !private_memory[0].current() && !private_memory[1].current());
  // The old default still defers this local clade defect until native import.
  {
    merge_preparation old{}; merge_preparation_report prepared{}; merge_prepared_add_report added{};
    REQUIRE(old.initialize(bad, options(private_memory[0], pool), prepared, e));
    CHECK(prepared.scope == merge_preparation_scope::genomes_only &&
      !owner.add_prepared(old, added, e) && added.attempted && !added.added && !owner.usable() &&
      owner.metrics.add_calls == 1 && owner.metrics.add_failures == 1);
  }
  CHECK(!private_memory[0].current());
}

void destination_prefix(storage_backend pool, unsigned conflict) {
  memory_budget source_memory{16 * mib}, first_memory{16 * mib}, second_memory{16 * mib};
  memory_budget destination{32 * mib}, output_memory{32 * mib}, scratch{16 * mib};
  graph survivor{}; error e{};
  {
    graph first{}, second{};
    REQUIRE(comb(first, options(source_memory, pool), e) &&
      comb(second, options(source_memory, pool), e, conflict == 1 ? 3 : 4, 0, false, conflict == 0, conflict == 2));
    fitch_test::frozen source0{first}, source1{second}; merge_preparation a{}, b{}; merge_preparation_report ar{}, br{};
    REQUIRE(a.initialize(first, options(first_memory, pool), structural, ar, e) &&
      b.initialize(second, options(second_memory, pool), structural, br, e));
    const auto a_memory = observe(first_memory), b_memory = observe(second_memory);
    merge_dag owner{}; REQUIRE(owner.initialize(options(destination, pool), e));
    merge_prepared_add_report imports[3]{};
    REQUIRE(owner.add_prepared(a, imports[0], e) && owner.snapshot(survivor, options(output_memory, pool), e));
    fitch_test::frozen old_output{survivor};
    CHECK(!owner.add_prepared(b, imports[1], e) && imports[0].added && imports[1].attempted &&
      !imports[1].added && !imports[2].attempted && !owner.usable() && owner.metrics.graphs_added == 1 &&
      owner.metrics.add_calls == 2 && owner.metrics.add_successes == 1 && owner.metrics.add_failures == 1 &&
      !destination.scratch_current() && same(a_memory, observe(first_memory)) && same(b_memory, observe(second_memory)) &&
      source0.unchanged(first) && source1.unchanged(second) && old_output.unchanged(survivor));
    // No third import is attempted after the real accepted native failure.
  }
  CHECK(!source_memory.current() && !first_memory.current() && !second_memory.current() &&
    !destination.current() && validate_semantics(survivor, options(scratch), e));
}

void deep_comb(storage_backend pool) {
  memory_budget source_memory{32 * mib}, private_memory{32 * mib}, destination{64 * mib};
  memory_budget output_memory{32 * mib}, scratch{16 * mib}; graph out{}; error e{};
  {
    merge_dag owner{}; REQUIRE(owner.initialize(options(destination, pool), e));
    {
      graph source{}; REQUIRE(comb(source, options(source_memory, pool), e, 64, 0, true));
      fitch_test::frozen frozen{source}; merge_preparation prepared{}; merge_preparation_report r{};
      REQUIRE(prepared.initialize(source, options(private_memory, pool), structural, r, e));
      CHECK(r.structural_names == 64 && r.structural_unique_names == 64 && !r.structural_generated_names &&
        r.structural_leaf_branches && r.structural_leaf_branch_bytes && r.structural_payload_bytes <= private_memory.current());
      const auto retained = observe(private_memory);
      for (unsigned repeat = 0; repeat < 2; ++repeat) {
        merge_prepared_add_report added{}; REQUIRE(owner.add_prepared(prepared, added, e));
        CHECK(added.structural && added.leaf_transfer_source_branches == r.structural_leaf_branches &&
          added.leaf_transfer_branches <= added.leaf_transfer_source_branches && added.leaf_transfer_memo_hits &&
          added.leaf_transfer_map_bytes >= added.leaf_transfer_source_branches * sizeof(uint64_t) &&
          !destination.scratch_current() && same(retained, observe(private_memory)) && frozen.unchanged(source));
      }
      // The transfer uses one historical-branch map. It does not allocate a
      // member sequence for every increasingly large descendant set.
      CHECK(owner.metrics.graphs_added == 2 && owner.metrics.source_nodes == 256 && owner.metrics.source_edges == 254);
    }
    REQUIRE(owner.snapshot(out, options(output_memory, pool), e));
  }
  CHECK(!source_memory.current() && !private_memory.current() && !destination.current() &&
    out.nodes.size() == 128 && out.edges.size() == 127 && out.samples.size() == 64 && !out.mutations.size() &&
    validate_semantics(out, options(scratch), e));
}

bool exact_members(const leaf_set_store& store, leaf_set_handle value, uint64_t first, uint64_t second) {
  auto cursor = store.begin(value); uint64_t rank{};
  return store.next(cursor, rank) && rank == first && store.next(cursor, rank) && rank == second && !store.next(cursor, rank);
}
void transfer_sessions(storage_backend backing) {
  memory_budget source_memory{8 * mib}, other_memory{8 * mib}, destination_memory{8 * mib};
  storage_pool source_pool{}, other_pool{}, destination_pool{}; leaf_set_store source{}, other{}, destination{}; error e{};
  REQUIRE(source_pool.initialize(source_memory, backing, e) && other_pool.initialize(other_memory, backing, e) &&
    destination_pool.initialize(destination_memory, backing, e) && source.initialize(source_memory, source_pool, e) &&
    other.initialize(other_memory, other_pool, e) && destination.initialize(destination_memory, destination_pool, e));
  leaf_set_handle a{}, b{}, root{}, c{}, d{}, other_root{}; bool overlap{};
  REQUIRE(source.singleton(1, a, e) && source.singleton(2, b, e) && source.unite(a, b, root, overlap, e) && !overlap &&
    other.singleton(3, c, e) && other.singleton(4, d, e) && other.unite(c, d, other_root, overlap, e) && !overlap);
  CHECK(root.id == other_root.id); // Local handles may collide in DIFFERENT stores.
  const auto first = observe(source_memory), second = observe(other_memory);
  const auto first_work = source.metrics(), second_work = other.metrics();
  {
    leaf_transfer transfer{}; leaf_set_handle imported{}, repeated{};
    REQUIRE(transfer.prepare(source, destination, e) && transfer.import(root, imported, e) && transfer.import(root, repeated, e));
    CHECK(destination.exact_equal(imported, repeated) && exact_members(destination, imported, 1, 2) &&
      transfer.branches <= transfer.source_branches() && transfer.memo_hits);
    CHECK(!transfer.prepare(other, destination, e));
    const auto saved = repeated;
    CHECK(!transfer.import(root, repeated, e) && repeated.id == saved.id && repeated.count == saved.count);
  }
  CHECK(!destination_memory.scratch_current());
  {
    leaf_transfer fresh{}; leaf_set_handle imported{};
    REQUIRE(fresh.prepare(other, destination, e) && fresh.import(other_root, imported, e));
    CHECK(exact_members(destination, imported, 3, 4));
  }
  CHECK(!destination_memory.scratch_current() && same(first, observe(source_memory)) && same(second, observe(other_memory)) &&
    !memcmp(&first_work, &source.metrics(), sizeof first_work) && !memcmp(&second_work, &other.metrics(), sizeof second_work));
}

} // namespace

int main() {
  constexpr storage_backend pools[]{storage_backend::chain, storage_backend::cdra};
  for (auto pool : pools) {
    names_and_default(pool, 1); names_and_default(pool, 2); direct_guards(pool);
    batch_guards(pool, 1); batch_guards(pool, 4); deep_comb(pool); transfer_sessions(pool);
    for (unsigned conflict = 0; conflict < 3; ++conflict) destination_prefix(pool, conflict);
  }
  if (!failures) puts("structural merge preparation scope/name/binding/barrier/prefix/ownership guards passed");
  return failures ? 1 : 0;
}
