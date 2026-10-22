#include "final_context_fixture.hpp"
#include <ogi_phylo/merge_prepare.hpp>
#include <ogi_phylo/sampling.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace tiny = final_context_test;
namespace {
constexpr uint64_t mib = tiny::mib, none = merge_no_id;
int failures{};
void check(bool good, int line) {
  if (!good) {
    fprintf(stderr, "merge preparation assertion at %d\n", line);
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
load_options options(memory_budget &memory, storage_backend pool,
                     genome_mode mode) {
  return {.memory = &memory,
          .storage = pool,
          .genomes = mode,
          .force_hash_collisions = true,
          .workers = 1,
          .max_nodes = 64,
          .max_edges = 128};
}
struct charge {
  uint64_t current, peak, allocations, copies, scratch, scratch_peak;
};
charge observe(const memory_budget &m) {
  return {m.current(),          m.peak(),
          m.allocation_count(), m.tracked_copy_bytes(),
          m.scratch_current(),  m.scratch_peak()};
}
bool same(charge a, charge b) {
  return a.current == b.current && a.peak == b.peak &&
         a.allocations == b.allocations && a.copies == b.copies &&
         a.scratch == b.scratch && a.scratch_peak == b.scratch_peak;
}
tiny::model literal(bool distinct = false, bool reverse = false,
                    bool permuted = false, bool anonymous = false) {
  tiny::model out{};
  out.nodes = 5;
  out.state[1][0] = 1;
  out.state[2][0] = distinct ? 2 : 1;
  if (!anonymous) {
    out.name[3] = 'a';
    out.name[4] = 'b';
  }
  tiny::add(out, 0, 1, 0, 0.0f);
  tiny::add(out, 0, 2, 0, distinct ? -3.0f : -0.0f);
  tiny::add(out, 1, 3, 0, 0.0f);
  tiny::add(out, 1, 4, 1, 9);
  tiny::add(out, 2, 3, 0, -0.0f);
  tiny::add(out, 2, 4, 1, 2);
  if (reverse)
    for (unsigned i = 0; i < 3; ++i) {
      const auto e = out.arcs[i];
      out.arcs[i] = out.arcs[5 - i];
      out.arcs[5 - i] = e;
    }
  if (permuted) {
    constexpr unsigned map[]{2, 0, 1, 3, 4};
    auto copy = out;
    for (unsigned n = 0; n < 5; ++n) {
      out.name[map[n]] = copy.name[n];
      for (unsigned p = 0; p < 3; ++p)
        out.state[map[n]][p] = copy.state[n][p];
    }
    for (unsigned e = 0; e < 6; ++e) {
      out.arcs[e].parent = map[copy.arcs[e].parent];
      out.arcs[e].child = map[copy.arcs[e].child];
    }
  }
  return out;
}
// Unlike the older root0-only fragment emitter, this ordinary-DAG builder
// derives the UA after runtime-ID permutation. It never seeds from node0.
bool emit_input(const tiny::model &m, graph &g, const load_options &requested,
          error &err) {
  uint64_t incoming[5]{}, root = none, mutations{}, samples{};
  if (m.nodes != 5 || m.edges != 6)
    return false;
  for (size_t e = 0; e < m.edges; ++e) {
    ++incoming[m.arcs[e].child];
    for (unsigned p = 0; p < 3; ++p)
      mutations += m.state[m.arcs[e].parent][p] != m.state[m.arcs[e].child][p];
  }
  for (unsigned n = 0; n < 5; ++n) {
    samples += bool(m.name[n]);
    if (!incoming[n]) {
      if (root != none)
        return false;
      root = n;
    }
  }
  if (root == none)
    return false;
  memory_budget seed_memory{8 * mib};
  storage_pool seed_pool{};
  genome_store seed_store{};
  if (!seed_pool.initialize(seed_memory, storage_backend::chain, err) ||
      !seed_store.initialize(seed_memory, seed_pool, genome_mode::shared, err))
    return false;
  genome_entry entries[3]{};
  size_t count{};
  genome_handle seed{};
  for (unsigned p = 0; p < 3; ++p)
    if (m.state[root][p])
      entries[count++] = {int32_t(p + 1), m.state[root][p]};
  if (!seed_store.from_entries(entries, count, seed, err))
    return false;
  auto o = requested;
  if (count)
    o.root_boundary = {&seed_store, seed};
  if (!g.initialize({.nodes = 5,
                     .edges = 6,
                     .mutations = mutations,
                     .alleles = mutations,
                     .strings = 3 + samples,
                     .samples = samples},
                    o, err))
    return false;
  for (unsigned p = 0; p < 3; ++p)
    g.strings[p] = 'A';
  g.reference_sequence = {0, 3};
  uint64_t sample{}, at{};
  for (unsigned n = 0; n < 5; ++n) {
    g.nodes[n].source_id = int64_t(1000 + 17 * n);
    if (!m.name[n])
      continue;
    g.strings[3 + sample] = m.name[n];
    g.samples[sample] = {3 + sample, 1};
    auto &v = g.nodes[n];
    v.compat_sample_present = true;
    v.compat_sample = g.samples[sample];
    v.samples_begin = sample++;
    v.sample_count = 1;
  }
  for (unsigned e = 0; e < 6; ++e) {
    const auto &a = m.arcs[e];
    auto &v = g.edges[e];
    v = {.source_id = int64_t(2000 + 31 * e),
         .parent = a.parent,
         .child = a.child,
         .clade = a.clade,
         .mutation_begin = at,
         .weight = a.weight};
    for (unsigned p = 0; p < 3; ++p)
      if (m.state[a.parent][p] != m.state[a.child][p]) {
        g.mutations[at] = {.position = int32_t(p + 1),
                           .parent = m.state[a.parent][p],
                           .reference = 0,
                           .has_reference = true,
                           .alleles_begin = at,
                           .allele_count = 1};
        g.alleles[at++] = m.state[a.child][p];
        ++v.mutation_count;
      }
  }
  return finalize_graph(g, o, err);
}
tiny::model expected(bool distinct, bool reverse = false, bool mixed = false) {
  if (distinct) {
    auto m = literal(true);
    if (mixed)
      m.arcs[3].weight = 2;
    return m;
  }
  tiny::model out{};
  out.nodes = 4;
  out.state[1][0] = 1;
  out.name[2] = 'a';
  out.name[3] = 'b';
  tiny::add(out, 0, 1, 0, reverse ? -0.0f : 0.0f);
  tiny::add(out, 1, 2, 0, reverse ? -0.0f : 0.0f);
  tiny::add(out, 1, 3, 1, 2);
  return out;
}
bool equivalent(const graph &a, const graph &b) {
  if (a.nodes.size() != b.nodes.size() || a.edges.size() != b.edges.size() ||
      a.mutations.size() != b.mutations.size() ||
      a.alleles.size() != b.alleles.size() ||
      a.samples.size() != b.samples.size() ||
      !fitch_test::same_text(a, a.reference_sequence, b, b.reference_sequence))
    return false;
  for (uint64_t n = 0; n < a.nodes.size(); ++n) {
    if (a.nodes[n].kind != b.nodes[n].kind ||
        a.nodes[n].outgoing_count != b.nodes[n].outgoing_count ||
        a.nodes[n].sample_count != b.nodes[n].sample_count)
      return false;
    for (int32_t p = 1; p <= 3; ++p)
      if (fitch_test::base(a, n, p) != fitch_test::base(b, n, p))
        return false;
    for (uint64_t s = 0; s < a.nodes[n].sample_count; ++s)
      if (!fitch_test::same_text(a, a.samples[a.nodes[n].samples_begin + s], b,
                                 b.samples[b.nodes[n].samples_begin + s]))
        return false;
  }
  for (uint64_t e = 0; e < a.edges.size(); ++e) {
    const auto &x = a.edges[e];
    const auto &y = b.edges[e];
    if (x.parent != y.parent || x.child != y.child || x.clade != y.clade ||
        tiny::bits(x.weight) != tiny::bits(y.weight) ||
        x.mutation_count != y.mutation_count)
      return false;
    for (uint64_t i = 0; i < x.mutation_count; ++i) {
      const auto &m = a.mutations[x.mutation_begin + i];
      const auto &n = b.mutations[y.mutation_begin + i];
      if (m.position != n.position || m.parent != n.parent ||
          m.has_reference != n.has_reference || m.reference != n.reference ||
          m.allele_count != n.allele_count)
        return false;
      for (uint64_t j = 0; j < m.allele_count; ++j)
        if (a.alleles[m.alleles_begin + j] != b.alleles[n.alleles_begin + j])
          return false;
    }
  }
  return true;
}
void history(const merge_dag &owner, uint64_t collapsed, uint64_t genuine) {
  const auto count = collapsed + genuine;
  CHECK(owner.usable() && owner.node_count() == (genuine ? 5u : 4u) &&
        owner.edge_count() == (genuine ? 6u : 3u));
  uint64_t c = none, g = none, leaves{};
  for (uint64_t e = 0; e < owner.edge_count(); ++e)
    if (!owner.edge_at(e).parent) {
      if (owner.edge_at(e).weight == -3)
        g = owner.edge_at(e).child;
      else
        c = owner.edge_at(e).child;
    }
  REQUIRE(c != none);
  CHECK(owner.node_at(0).source_count == count &&
        owner.node_at(c).source_count == 2 * collapsed + genuine);
  if (genuine) {
    REQUIRE(g != none);
    CHECK(owner.node_at(g).source_count == genuine);
  }
  for (uint64_t n = 0; n < owner.node_count(); ++n)
    if (owner.node_at(n).kind == node_kind::leaf) {
      ++leaves;
      CHECK(owner.node_at(n).source_count == count);
    }
  CHECK(leaves == 2 && owner.metrics.graphs_added == count &&
        owner.metrics.source_nodes == 5 * count &&
        owner.metrics.source_edges == 6 * count &&
        owner.metrics.duplicate_nodes == 4 * count - (owner.node_count() - 1) &&
        owner.metrics.duplicate_edges == 6 * count - owner.edge_count());
  for (uint64_t e = 0; e < owner.edge_count(); ++e) {
    const auto &a = owner.edge_at(e);
    const auto parent = a.parent ? a.parent : a.child;
    CHECK(a.source_count == (parent == g ? genuine : 2 * collapsed + genuine));
  }
}
void work(const merge_add_projection_work &r, uint64_t edges,
          genome_mode mode) {
  CHECK(r.edges == edges && r.mutation_records == edges &&
        r.allele_values == edges &&
        r.shared_updates == (mode == genome_mode::shared ? edges : 0) &&
        r.copied_materializations ==
            (mode == genome_mode::copied ? edges : 0) &&
        r.copied_builds == (mode == genome_mode::copied ? edges : 0));
}
void prepared(const merge_preparation &p, const graph &source,
              const memory_budget &memory, const merge_preparation_report &r,
              genome_mode mode) {
  CHECK(!p.fresh() && p.usable() && p.source() == &source &&
        p.memory() == &memory && r.attempted && r.prepared && !r.cancelled &&
        r.problem == errc::none && r.source_nodes == 5 && r.source_edges == 6 &&
        r.alternative_scanned_edges == 6 && r.alternative_checks == 2 &&
        r.payload_bytes >= 5 * sizeof(genome_handle) &&
        r.payload_bytes <= r.budget_current_bytes &&
        r.budget_current_bytes == memory.current() &&
        r.budget_peak_bytes == memory.peak() && memory.current() &&
        !memory.scratch_current());
  work(r.projection_work, 4, mode);
  work(r.alternative_work, 2, mode);
  CHECK(r.projection_ns <= r.total_ns &&
        r.alternative_ns <= r.total_ns - r.projection_ns);
}
void imported(merge_dag &owner, const merge_preparation &p, error &err) {
  const auto old = owner.metrics;
  const auto before = observe(*p.memory());
  merge_prepared_add_report r{};
  REQUIRE(owner.add_prepared(p, r, err));
  CHECK(r.attempted && r.added && r.problem == errc::none &&
        r.source_nodes == 5 && r.source_edges == 6 && r.transfer_roots == 4 &&
        r.transfer_ns <= r.total_ns && same(before, observe(*p.memory())));
  CHECK(!memcmp(&old.add_projection_work, &owner.metrics.add_projection_work,
                sizeof(old.add_projection_work)) &&
        !memcmp(&old.add_alternative_work, &owner.metrics.add_alternative_work,
                sizeof(old.add_alternative_work)) &&
        owner.metrics.add_alternative_scanned_edges ==
            old.add_alternative_scanned_edges &&
        owner.metrics.add_alternative_checks == old.add_alternative_checks);
}
void scientific(storage_backend pool, genome_mode projection,
                genome_mode destination, bool distinct, bool reverse,
                bool permuted, unsigned caches = 0) {
  memory_budget state{32 * mib}, legacy_memory{32 * mib}, out_memory{32 * mib},
      control_memory{32 * mib}, scratch{16 * mib};
  graph output{}, control{};
  error err{};
  {
    merge_dag owner{}, legacy{};
    REQUIRE(owner.initialize(options(state, pool, destination), err) &&
            legacy.initialize(options(legacy_memory, pool, destination), err));
    {
      memory_budget source_memory{16 * mib}, private_memory{16 * mib};
      graph source{};
      REQUIRE(
          emit_input(literal(distinct, reverse, permuted), source,
               options(source_memory,
                       pool == storage_backend::chain ? storage_backend::cdra
                                                      : storage_backend::chain,
                       projection),
               err));
      if (caches) {
        source.nodes[source.root].genome = {__UINT64_MAX__, __UINT64_MAX__};
        for (uint64_t n = 0; n < source.nodes.size(); ++n)
          if (n != source.root)
            source.nodes[n].genome =
                caches == 1 ? genome_handle{}
                            : genome_handle{__UINT64_MAX__, __UINT64_MAX__};
      }
      fitch_test::frozen frozen{source};
      merge_preparation prep{};
      merge_preparation_report report{};
      REQUIRE(prep.initialize(source, options(private_memory, pool, projection),
                              report, err));
      prepared(prep, source, private_memory, report, projection);
      const auto retained = observe(private_memory);
      merge_preparation_report refused{};
      CHECK(!prep.initialize(source, options(private_memory, pool, projection),
                             refused, err) &&
            !refused.attempted && prep.usable() &&
            same(retained, observe(private_memory)));
      imported(owner, prep, err);
      REQUIRE(owner.usable());
      REQUIRE(legacy.add(source, err));
      const merge_node *nodes[5]{};
      const merge_edge *edges[6]{};
      for (uint64_t n = 0; n < owner.node_count(); ++n)
        nodes[n] = &owner.node_at(n);
      for (uint64_t e = 0; e < owner.edge_count(); ++e)
        edges[e] = &owner.edge_at(e);
      imported(owner, prep, err);
      REQUIRE(legacy.add(source, err));
      history(owner, distinct ? 0 : 2, distinct ? 2 : 0);
      for (uint64_t n = 0; n < owner.node_count(); ++n)
        CHECK(nodes[n] == &owner.node_at(n));
      for (uint64_t e = 0; e < owner.edge_count(); ++e)
        CHECK(edges[e] == &owner.edge_at(e));
      CHECK(frozen.unchanged(source) &&
            same(retained, observe(private_memory)));
    } // BOTH borrowed source and preparation retire before any snapshot.
    REQUIRE(
        owner.snapshot(output, options(out_memory, pool, destination), err) &&
        legacy.snapshot(control, options(control_memory, pool, destination),
                        err));
    const auto want = expected(distinct, !distinct && reverse);
    CHECK(tiny::science(output, want, scratch, err) &&
          equivalent(output, control));
  } // Merge owners retire; snapshots independently own samples/reference/DNA.
  CHECK(!state.current() && !legacy_memory.current() &&
        tiny::science(output, expected(distinct, !distinct && reverse), scratch,
                      err) &&
        equivalent(output, control));
}
void order_and_generated(bool reverse, bool generated) {
  constexpr auto pool = storage_backend::chain;
  constexpr auto mode = genome_mode::shared;
  memory_budget state{32 * mib}, old{32 * mib}, source_memory{16 * mib},
      pm0{16 * mib}, pm1{16 * mib}, out_memory{32 * mib},
      legacy_output{32 * mib}, scratch{16 * mib};
  error err{};
  graph first{}, second{}, output{}, control{};
  REQUIRE(emit_input(literal(false, false, false, generated), first,
               options(source_memory, pool, mode), err) &&
          emit_input(literal(false, true, true, generated), second,
               options(source_memory, pool, mode), err));
  merge_dag owner{}, legacy{};
  REQUIRE(owner.initialize(options(state, pool, mode), err) &&
          legacy.initialize(options(old, pool, mode), err));
  fitch_test::frozen f{first}, s{second};
  merge_preparation a{}, b{};
  merge_preparation_report ar{}, br{};
  // Preparation order differs from subsequent logical import order.
  REQUIRE(b.initialize(second, options(pm1, pool, mode), br, err) &&
          a.initialize(first, options(pm0, pool, mode), ar, err));
  const merge_preparation *records[]{reverse ? &b : &a, reverse ? &a : &b};
  const graph *sources[]{reverse ? &second : &first,
                         reverse ? &first : &second};
  for (unsigned i = 0; i < 2; ++i) {
    imported(owner, *records[i], err);
    REQUIRE(legacy.add(*sources[i], err));
  }
  history(owner, 2, 0);
  CHECK(f.unchanged(first) && s.unchanged(second));
  REQUIRE(owner.snapshot(output, options(out_memory, pool, mode), err) &&
          legacy.snapshot(control, options(legacy_output, pool, mode), err));
  CHECK(equivalent(output, control) &&
        validate_semantics(output, options(scratch, pool, mode), err));
  if (!generated)
    CHECK(tiny::science(output, expected(false, reverse), scratch, err));
  else {
    CHECK(output.nodes.size() == 4 && output.edges.size() == 3 &&
          output.samples.size() == 2 && output.mutations.size() == 3);
    uint64_t plain{}, suffix{};
    for (uint64_t n = 0; n < output.nodes.size(); ++n)
      if (output.nodes[n].kind == node_kind::leaf) {
        const auto name = output.samples[output.nodes[n].samples_begin];
        const auto is_plain = name.size == 2 &&
                              output.strings[name.offset] == '<' &&
                              output.strings[name.offset + 1] == '>';
        const auto is_suffix =
            name.size == 4 && !memcmp(&output.strings[name.offset], "<>#1", 4);
        plain += is_plain;
        suffix += is_suffix;
        CHECK(fitch_test::base(output, n, 1) == 0);
      }
    CHECK(plain == 1 && suffix == 1);
  }
}
void preparation_failure(unsigned variant) {
  constexpr auto pool = storage_backend::chain;
  constexpr auto mode = genome_mode::shared;
  memory_budget state{32 * mib}, source_memory{16 * mib},
      private_memory{variant == 0 ? 1 : 16 * mib};
  graph source{};
  error err{};
  auto model = literal();
  if (variant == 5)
    model.state[0][0] = 1;
  REQUIRE(emit_input(model, source, options(source_memory, pool, mode), err));
  if (variant == 1)
    source.alleles[source.mutations[source.edges[4].mutation_begin]
                       .alleles_begin] = 3;
  if (variant == 2)
    source.nodes[source.root].genome = source.nodes[1].genome;
  if (variant == 3) {
    uint32_t bits = 0x7fc00000U;
    memcpy(&source.edges[0].weight, &bits, 4);
  }
  fitch_test::frozen frozen{source};
  merge_dag owner{};
  REQUIRE(owner.initialize(options(state, pool, mode), err));
  const auto dest = observe(state);
  const auto metrics = owner.metrics;
  merge_preparation p{};
  merge_preparation_report report{};
  ogi::stop_source stop{};
  if (variant == 4)
    REQUIRE(stop.request_stop());
  auto o = options(private_memory, pool, mode);
  if (variant == 6)
    o.max_nodes = 4;
  CHECK(!p.initialize(source, o, report, err, stop.get_token()) && !p.fresh() &&
        !p.usable() && !p.source() && report.attempted && !report.prepared &&
        report.problem == err.code && owner.usable() &&
        !owner.metrics.graphs_added && owner.node_count() == 1 &&
        !owner.edge_count() && same(dest, observe(state)) &&
        !memcmp(&metrics, &owner.metrics, sizeof(metrics)) &&
        frozen.unchanged(source));
  if (variant == 1)
    CHECK(report.projection_work.edges == 4 && report.alternative_checks == 1 &&
          report.alternative_work.edges == 1 &&
          report.problem == errc::invalid_graph);
  if (variant == 2 || variant == 5)
    CHECK(report.problem == errc::unsupported && !report.projection_work.edges);
  if (variant == 4)
    CHECK(report.cancelled && !report.projection_work.edges &&
          !private_memory.current());
  merge_preparation_report again{};
  CHECK(!p.initialize(source, o, again, err) && !again.attempted);
}
void import_failure(unsigned variant) {
  constexpr auto pool = storage_backend::chain;
  constexpr auto mode = genome_mode::shared;
  memory_budget state{32 * mib}, source_memory{16 * mib}, pm0{16 * mib},
      pm1{16 * mib}, output_memory{32 * mib}, scratch{16 * mib};
  error err{};
  graph first{}, later{}, old{};
  REQUIRE(emit_input(literal(), first, options(source_memory, pool, mode), err));
  auto changed = literal(variant == 3 || variant == 4);
  if (variant == 0)
    changed.state[3][0] = 1;
  if (variant == 2)
    changed.name[4] = 'c';
  REQUIRE(emit_input(changed, later, options(source_memory, pool, mode), err));
  if (variant == 1)
    later.strings[later.reference_sequence.offset] = 'C';
  fitch_test::frozen first_frozen{first}, later_frozen{later};
  merge_preparation a{}, b{};
  merge_preparation_report ar{}, br{};
  REQUIRE(a.initialize(first, options(pm0, pool, mode), ar, err) &&
          b.initialize(later, options(pm1, pool, mode), br, err));
  auto o = options(state, pool, mode);
  if (variant == 3)
    o.max_nodes = 4;
  if (variant == 4)
    o.max_edges = 4;
  merge_dag owner{};
  REQUIRE(owner.initialize(o, err));
  imported(owner, a, err);
  REQUIRE(owner.usable());
  REQUIRE(owner.snapshot(old, options(output_memory, pool, mode), err));
  fitch_test::frozen old_frozen{old};
  void *held{};
  if (variant == 5) {
    const auto before = state.current();
    auto *probe = state.allocate(1, err);
    REQUIRE(probe);
    const auto overhead = state.current() - before - 1;
    state.deallocate(probe);
    held =
        state.allocate(size_t(state.limit() - state.current() - overhead), err);
    REQUIRE(held);
  }
  merge_prepared_add_report report{};
  const auto before = observe(pm1);
  CHECK(!owner.add_prepared(b, report, err) && report.attempted &&
        !report.added && !owner.usable() && owner.metrics.graphs_added == 1 &&
        owner.metrics.source_nodes == 5 && owner.metrics.source_edges == 6 &&
        owner.metrics.add_calls == 2 && owner.metrics.add_successes == 1 &&
        owner.metrics.add_failures == 1 && same(before, observe(pm1)) &&
        first_frozen.unchanged(first) && later_frozen.unchanged(later) &&
        old_frozen.unchanged(old));
  if (variant == 4)
    CHECK(owner.node_count() == 5 && owner.edge_count() == 4);
  if (held)
    state.deallocate(held);
  memory_budget rejected{16 * mib};
  graph blocked{};
  CHECK(!owner.snapshot(blocked, options(rejected, pool, mode), err));
  CHECK(tiny::science(old, expected(false), scratch, err));
}
struct record {
  memory_budget memory{16 * mib};
  merge_preparation output{};
};
void batch(storage_backend pool, uint32_t workers, bool failed,
           bool first_tiny = false) {
  constexpr auto mode = genome_mode::shared;
  memory_budget source_memory{16 * mib}, controller{16 * mib}, state{32 * mib},
      out_memory{32 * mib}, scratch{16 * mib}, tiny_memory{1};
  graph output{};
  error err{};
  {
    merge_dag owner{};
    REQUIRE(owner.initialize(options(state, pool, mode), err));
    {
      graph source{}, alternate{};
      REQUIRE(
          emit_input(literal(), source, options(source_memory, pool, mode), err) &&
          emit_input(literal(true), alternate, options(source_memory, pool, mode),
               err));
      if (failed)
        alternate.alleles[alternate.mutations[alternate.edges[4].mutation_begin]
                              .alleles_begin] = 3;
      fitch_test::frozen frozen{source}, other{alternate};
      record private_records[4]{};
      merge_preparation_job jobs[4]{};
      // Nonmonotonic logical IDs deliberately do not define import chronology.
      const uint64_t ids[]{90, 3, 71, 1};
      for (unsigned i = 0; i < 4; ++i)
        jobs[i] = {.id = ids[i],
                   .source = i % 2 ? &alternate : &source,
                   .output = &private_records[i].output,
                   .options = options(private_records[i].memory, pool, mode)};
      if (first_tiny)
        jobs[0].options.memory = &tiny_memory;
      const auto destination = observe(state);
      const auto metrics = owner.metrics;
      {
        sampling_executor executor{};
        REQUIRE(
            executor.initialize(4,
                                {.memory = &controller,
                                 .workers = workers,
                                 .aggregate_owned_bytes = uint64_t{256} << 20},
                                err));
        const auto control = observe(controller);
        uint64_t admission{};
        REQUIRE(merge_preparation_detail::check_jobs(
            jobs, 4, &controller, uint64_t{256} << 20, admission, err));
        uint64_t expected_admission =
            controller.current() + source_memory.current();
        for (const auto &j : jobs)
          expected_admission += j.options.memory->limit();
        CHECK(admission == expected_admission);
        uint64_t denied{};
        CHECK(!merge_preparation_detail::check_jobs(
                  jobs, 4, &controller, admission - 1, denied, err) &&
              err.code == errc::resource_limit);
        merge_preparation_batch_metrics result{};
        CHECK(executor.run_merge_preparation(jobs, 4, result, err) == !failed &&
              result.started && result.submitted == 4 &&
              result.succeeded == (failed ? first_tiny ? 1u : 2u : 4u) &&
              result.failed == (failed ? first_tiny ? 3u : 2u : 0u) &&
              !result.cancelled && result.workers_used == workers &&
              result.aggregate_reserved_bytes == admission &&
              controller.current() == control.current &&
              controller.scratch_current() == control.scratch &&
              same(destination, observe(state)) &&
              !memcmp(&metrics, &owner.metrics, sizeof(metrics)) &&
              frozen.unchanged(source) && other.unchanged(alternate));
        for (unsigned i = 0; i < 4; ++i)
          CHECK(jobs[i].status == (failed && (i % 2 || (first_tiny && !i))
                                       ? merge_preparation_status::failed
                                       : merge_preparation_status::succeeded));
        // Request order, not the smaller logical ID or completion order,
        // selects a copied error when two DIFFERENT native failures coexist.
        if (first_tiny)
          CHECK(err.code == errc::resource_limit && jobs[0].id == 90 &&
                jobs[1].problem.code == errc::invalid_graph);
        // All-or-zero PREPARATION barrier is caller policy. No destination
        // ingestion occurs if even one joined private preparation failed.
        if (failed) {
          CHECK(!owner.metrics.graphs_added && owner.usable());
        } else {
          uint8_t saved[sizeof jobs]{};
          memcpy(saved, jobs, sizeof jobs);
          merge_preparation_batch_metrics refused{};
          CHECK(!executor.run_merge_preparation(jobs, 4, refused, err) &&
                !memcmp(saved, jobs,
                        sizeof jobs)); // prepared owners are no longer fresh
          for (unsigned i = 0; i < 4; ++i) {
            prepared(private_records[i].output, *jobs[i].source,
                     private_records[i].memory, jobs[i].report, mode);
            imported(owner, private_records[i].output, err);
          }
          history(owner, 2, 2);
        }
        CHECK(frozen.unchanged(source) && other.unchanged(alternate));
      }
      // Join returns frames, but the live executor retains its three scratch
      // backing roots. Only executor destruction releases those roots.
      CHECK(!controller.current() && !controller.scratch_current());
    } // Joined jobs/artifacts/sources all retired; only destination owns
      // science.
    if (failed) {
      CHECK(!source_memory.current() && !controller.current());
      return;
    }
    REQUIRE(owner.snapshot(output, options(out_memory, pool, mode), err));
    CHECK(tiny::science(output, expected(true, false, true), scratch, err));
  }
  CHECK(!state.current() &&
        tiny::science(output, expected(true, false, true), scratch, err));
}
void guards(unsigned variant) {
  constexpr auto pool = storage_backend::chain;
  constexpr auto mode = genome_mode::shared;
  memory_budget source_memory{16 * mib}, controller{16 * mib},
      huge{__UINT64_MAX__};
  graph source{};
  error err{};
  REQUIRE(emit_input(literal(), source, options(source_memory, pool, mode), err));
  record records[2]{};
  merge_preparation_job jobs[2]{};
  for (unsigned i = 0; i < 2; ++i)
    jobs[i] = {.id = i,
               .source = &source,
               .output = &records[i].output,
               .options = options(records[i].memory, pool, mode)};
  fitch_test::frozen frozen{source};
  auto *original_memory = source.memory;
  if (variant == 0)
    jobs[1].output = jobs[0].output;
  if (variant == 1)
    jobs[1].options.memory = jobs[0].options.memory;
  if (variant == 2)
    jobs[1].options.memory = &source_memory;
  if (variant == 3)
    jobs[1].options.memory = &controller;
  if (variant == 4)
    jobs[1].output = reinterpret_cast<merge_preparation *>(&jobs[0]);
  if (variant == 5)
    jobs[1].source = reinterpret_cast<graph *>(&records[0].output);
  if (variant == 6)
    jobs[1].output = reinterpret_cast<merge_preparation *>(&source);
  if (variant == 7)
    jobs[1].options.memory = &huge;
  if (variant == 9)
    jobs[1].source = reinterpret_cast<graph *>(&jobs[0]);
  if (variant == 10)
    jobs[1].source = reinterpret_cast<graph *>(&controller);
  if (variant == 11)
    jobs[1].output = reinterpret_cast<merge_preparation *>(&source_memory);
  if (variant == 12)
    source.memory = reinterpret_cast<memory_budget *>(&source);
  if (variant == 13)
    source.memory = reinterpret_cast<memory_budget *>(
        reinterpret_cast<uint8_t *>(&controller) + alignof(memory_budget));
  if (variant == 14)
    source.memory = reinterpret_cast<memory_budget *>(
        reinterpret_cast<uint8_t *>(&records[1].memory) +
        alignof(memory_budget));
  uint8_t bytes[sizeof jobs]{};
  memcpy(bytes, jobs, sizeof jobs);
  const auto memory = observe(controller);
  uint64_t admission{};
  const auto count =
      variant == 8 ? __SIZE_MAX__ / sizeof(merge_preparation_job) + 1 : 2;
  CHECK(!merge_preparation_detail::check_jobs(
            jobs, count, &controller, uint64_t{256} << 20, admission, err) &&
        !memcmp(bytes, jobs, sizeof jobs) &&
        same(memory, observe(controller)) && records[0].output.fresh() &&
        records[1].output.fresh() && !records[0].memory.current() &&
        !records[1].memory.current());
  source.memory = original_memory;
  CHECK(frozen.unchanged(source));
  if (variant == 0 || variant == 2 || variant == 5 || variant == 8) {
    sampling_executor executor{};
    REQUIRE(executor.initialize(2,
                                {.memory = &controller,
                                 .workers = 4,
                                 .aggregate_owned_bytes = uint64_t{256} << 20},
                                err));
    const auto held = observe(controller);
    merge_preparation_batch_metrics report{};
    CHECK(!executor.run_merge_preparation(jobs, count, report, err) &&
          !memcmp(bytes, jobs, sizeof jobs) &&
          same(held, observe(controller)) && frozen.unchanged(source) &&
          records[0].output.fresh() && records[1].output.fresh());
  }
}
void format_and_bad_artifact() {
  constexpr auto pool = storage_backend::chain;
  constexpr auto mode = genome_mode::shared;
  memory_budget source_memory{16 * mib}, private_memory{16 * mib},
      state{32 * mib};
  graph source{};
  error err{};
  REQUIRE(emit_input(literal(false, false, false, true), source,
               options(source_memory, pool, mode), err));
  source.format = source_format::usher; // no native #ordinal suffix for
                                        // anonymous equal genomes
  fitch_test::frozen frozen{source};
  merge_preparation p{};
  merge_preparation_report r{};
  REQUIRE(p.initialize(source, options(private_memory, pool, mode), r, err));
  merge_dag owner{};
  REQUIRE(owner.initialize(options(state, pool, mode), err));
  merge_prepared_add_report added{};
  CHECK(!owner.add_prepared(p, added, err) && added.attempted && !added.added &&
        !owner.usable() && err.code == errc::invalid_graph &&
        !owner.metrics.graphs_added && frozen.unchanged(source));
  // Repeated exact source pointers and controller==source budget are legal:
  // count that CURRENT once rather than imposing an unnecessary alias ban.
  record records[2]{};
  merge_preparation_job jobs[2]{};
  for (unsigned i = 0; i < 2; ++i)
    jobs[i] = {.id = i,
               .source = &source,
               .output = &records[i].output,
               .options = options(records[i].memory, pool, mode)};
  uint64_t admission{};
  REQUIRE(merge_preparation_detail::check_jobs(
      jobs, 2, &source_memory, uint64_t{256} << 20, admission, err));
  CHECK(admission == source_memory.current() + 2 * records[0].memory.limit() &&
        frozen.unchanged(source));
  memory_budget fresh_state{32 * mib};
  merge_dag fresh{};
  merge_preparation unused{};
  REQUIRE(fresh.initialize(options(fresh_state, pool, mode), err));
  CHECK(!fresh.add_prepared(unused, added, err) && added.attempted &&
        !added.added && !fresh.usable() && !fresh.metrics.graphs_added &&
        fresh.metrics.add_calls == 1 && fresh.metrics.add_failures == 1);
}
void cancelled_batch() {
  constexpr auto pool = storage_backend::chain;
  constexpr auto mode = genome_mode::shared;
  memory_budget source_memory{16 * mib}, controller{16 * mib};
  graph source{};
  error err{};
  REQUIRE(emit_input(literal(), source, options(source_memory, pool, mode), err));
  fitch_test::frozen frozen{source};
  record records[4]{};
  merge_preparation_job jobs[4]{};
  for (unsigned i = 0; i < 4; ++i)
    jobs[i] = {.id = i,
               .source = &source,
               .output = &records[i].output,
               .options = options(records[i].memory, pool, mode)};
  ogi::stop_source stop{};
  {
    sampling_executor executor{};
    REQUIRE(executor.initialize(4,
                                {.memory = &controller,
                                 .workers = 4,
                                 .aggregate_owned_bytes = uint64_t{256} << 20,
                                 .cancellation = stop.get_token()},
                                err));
    REQUIRE(stop.request_stop());
    merge_preparation_batch_metrics report{};
    CHECK(!executor.run_merge_preparation(jobs, 4, report, err) &&
          report.cancelled == 4 && !report.succeeded && !report.failed);
    for (unsigned i = 0; i < 4; ++i)
      CHECK(jobs[i].status == merge_preparation_status::cancelled &&
            !records[i].output.usable());
    CHECK(frozen.unchanged(source));
  }
  CHECK(!controller.current());
}
} // namespace
int main() {
  constexpr storage_backend pools[]{storage_backend::chain,
                                    storage_backend::cdra};
  constexpr genome_mode modes[]{genome_mode::copied, genome_mode::shared};
  constexpr uint32_t worker_counts[]{1, 4};
  for (auto pool : pools)
    for (auto prep : modes)
      for (auto dest : modes) {
        scientific(pool, prep, dest, false, false, false);
        scientific(pool, prep, dest, true, false, true);
        scientific(pool, prep, dest, false, true, true, 1);
        scientific(pool, prep, dest, true, false, false, 2);
      }
  for (bool reverse : fitch_test::booleans) {
    order_and_generated(reverse, false);
    order_and_generated(reverse, true);
  }
  for (unsigned variant = 0; variant < 7; ++variant)
    preparation_failure(variant);
  for (unsigned variant = 0; variant < 6; ++variant)
    import_failure(variant);
  for (auto pool : pools)
    for (uint32_t workers : worker_counts) {
      batch(pool, workers, false);
      batch(pool, workers, true);
    }
  batch(storage_backend::chain, 4, true, true);
  for (unsigned variant = 0; variant < 15; ++variant)
    guards(variant);
  format_and_bad_artifact();
  cancelled_batch();
  if (!failures)
    puts("merge preparation literal "
         "science/history/order/borrowed-lifetimes/parallel-failure tests "
         "passed");
  return failures ? 1 : 0;
}
