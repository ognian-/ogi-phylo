#include <ogi_phylo/graph.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Independent public-consumer original; constants precede producer admission.
namespace {
using namespace ogi_phylo;
constexpr uint64_t mib = uint64_t{1} << 20;
const char* stage = "setup";
unsigned graph_cases{}, usher_cases{}, owners{}, retired_pairs{};
unsigned loads{}, finalizes{}, validations{}, accepted{}, rejected{};
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "heap_adoptions:%d %s stage=%s\n", __LINE__, #x, stage); abort(); } } while (false)

struct ledger {
  uint64_t current{}, peak{}, allocations{}, copies{}, scratch{}, scratch_peak{};
  friend bool operator==(ledger, ledger) = default;
};
ledger observe(const memory_budget& m) {
  return {m.current(), m.peak(), m.allocation_count(), m.tracked_copy_bytes(),
          m.scratch_current(), m.scratch_peak()};
}
void drained(const memory_budget& m) { CHECK(!m.current() && !m.scratch_current()); }
bool same(text_ref a, text_ref b) { return a.offset == b.offset && a.size == b.size; }
uint32_t weight_bits(float value) { uint32_t bits{}; ::memcpy(&bits, &value, sizeof bits); return bits; }
void set_weight(float& value, uint32_t bits) { ::memcpy(&value, &bits, sizeof bits); }
void diagnostic(const error& e, errc code, uint64_t offset, const char* message) {
  CHECK(e.code == code && e.offset == offset && !::strcmp(e.message, message));
}
void plan_is(const graph_plan& p, graph_plan expected) {
#define FIELD(f) CHECK(p.f == expected.f)
  FIELD(nodes); FIELD(edges); FIELD(mutations); FIELD(alleles); FIELD(strings);
  FIELD(samples); FIELD(annotations);
#undef FIELD
}
void metrics_are(const graph_metrics& a, const graph_metrics& b) {
#define FIELD(f) CHECK(a.f == b.f)
  FIELD(workers_used); FIELD(worker_stack_bytes); FIELD(scan_ns); FIELD(materialize_ns);
  FIELD(validation_ns); FIELD(genome_ns); FIELD(source_records); FIELD(copied_bytes);
  FIELD(planned_bytes); FIELD(reserved_bytes); FIELD(metadata_bytes); FIELD(virtual_bytes);
#undef FIELD
}
void node_is(const node& a, const node& b) {
#define FIELD(f) CHECK(a.f == b.f)
  FIELD(source_id); FIELD(kind); FIELD(compat_sample_present); FIELD(samples_begin);
  FIELD(sample_count); FIELD(annotations_begin); FIELD(annotation_count);
  FIELD(outgoing_begin); FIELD(outgoing_count); FIELD(incoming_begin); FIELD(incoming_count);
#undef FIELD
  CHECK(same(a.label, b.label) && same(a.compat_sample, b.compat_sample));
  CHECK(a.genome.id == b.genome.id && a.genome.count == b.genome.count);
}
void edge_is(const edge& a, const edge& b) {
  CHECK(a.source_id == b.source_id && a.parent == b.parent && a.child == b.child && a.clade == b.clade);
  CHECK(a.mutation_begin == b.mutation_begin && a.mutation_count == b.mutation_count);
  CHECK(weight_bits(a.weight) == weight_bits(b.weight));
}
void mutation_is(const mutation& a, const mutation& b) {
  CHECK(a.position == b.position && a.parent == b.parent && a.reference == b.reference);
  CHECK(a.has_reference == b.has_reference && a.alleles_begin == b.alleles_begin && a.allele_count == b.allele_count);
  CHECK(same(a.chromosome, b.chromosome));
}

// Bounded snapshots check read-only calls, independently of literal outcomes.
// Fields are compared explicitly: neither padding nor cross-owner handles form an oracle.
struct image {
  node nodes[8]{}; edge edges[8]{}; mutation mutations[4]{};
  int32_t alleles[4]{}; uint8_t strings[64]{}; text_ref samples[4]{};
  uint64_t outgoing[8]{}, incoming[8]{}, topological[8]{};
  uint64_t nn{}, ne{}, nm{}, na{}, ns{}, np{};
  graph_plan plan{}; text_ref reference_id{}, reference_sequence{}, newick{};
  graph_metrics metrics{}, pool_metrics{}; memory_budget* memory{};
  uint64_t root{}, stored_nodes{}, stored_entries{}, updates{}, intern_hits{};
  source_format format{}; bool finalized{}; ledger budget{};
  image(const graph& g, const memory_budget& owner)
    : nn(g.nodes.size()), ne(g.edges.size()), nm(g.mutations.size()), na(g.alleles.size()),
      ns(g.strings.size()), np(g.samples.size()), plan(g.plan), reference_id(g.reference_id),
      reference_sequence(g.reference_sequence), newick(g.newick), metrics(g.metrics),
      pool_metrics(g.pool.metrics), memory(g.memory), root(g.root),
      stored_nodes(g.genome_storage.stored_nodes()), stored_entries(g.genome_storage.stored_entries()),
      updates(g.genome_storage.metrics().updates), intern_hits(g.genome_storage.metrics().intern_hits),
      format(g.format), finalized(g.finalized), budget(observe(owner)) {
    CHECK(nn <= 8 && ne <= 8 && nm <= 4 && na <= 4 && ns <= 64 && np <= 4);
    CHECK(!g.annotations.size() && g.outgoing.size() == ne && g.incoming.size() == ne && g.topological.size() == nn);
    for (uint64_t i = 0; i < nn; ++i) { nodes[i] = g.nodes[i]; topological[i] = g.topological[i]; }
    for (uint64_t i = 0; i < ne; ++i) { edges[i] = g.edges[i]; outgoing[i] = g.outgoing[i]; incoming[i] = g.incoming[i]; }
    for (uint64_t i = 0; i < nm; ++i) mutations[i] = g.mutations[i];
    for (uint64_t i = 0; i < na; ++i) alleles[i] = g.alleles[i];
    for (uint64_t i = 0; i < ns; ++i) strings[i] = g.strings[i];
    for (uint64_t i = 0; i < np; ++i) samples[i] = g.samples[i];
  }
  void unchanged(const graph& g, const memory_budget& owner) const {
    CHECK(g.nodes.size() == nn && g.edges.size() == ne && g.mutations.size() == nm && g.alleles.size() == na);
    CHECK(g.strings.size() == ns && g.samples.size() == np && !g.annotations.size());
    CHECK(g.outgoing.size() == ne && g.incoming.size() == ne && g.topological.size() == nn);
    plan_is(g.plan, plan); CHECK(same(g.reference_id, reference_id) && same(g.reference_sequence, reference_sequence) && same(g.newick, newick));
    CHECK(g.memory == memory && g.root == root && g.format == format && g.finalized == finalized);
    metrics_are(g.metrics, metrics); metrics_are(g.pool.metrics, pool_metrics);
    CHECK(g.genome_storage.stored_nodes() == stored_nodes && g.genome_storage.stored_entries() == stored_entries);
    CHECK(g.genome_storage.metrics().updates == updates && g.genome_storage.metrics().intern_hits == intern_hits);
    CHECK(observe(owner) == budget);
    for (uint64_t i = 0; i < nn; ++i) { node_is(g.nodes[i], nodes[i]); CHECK(g.topological[i] == topological[i]); }
    for (uint64_t i = 0; i < ne; ++i) { edge_is(g.edges[i], edges[i]); CHECK(g.outgoing[i] == outgoing[i] && g.incoming[i] == incoming[i]); }
    for (uint64_t i = 0; i < nm; ++i) mutation_is(g.mutations[i], mutations[i]);
    for (uint64_t i = 0; i < na; ++i) CHECK(g.alleles[i] == alleles[i]);
    for (uint64_t i = 0; i < ns; ++i) CHECK(g.strings[i] == strings[i]);
    for (uint64_t i = 0; i < np; ++i) CHECK(same(g.samples[i], samples[i]));
  }
};

void values(const table<uint64_t>& actual, const uint64_t* expected, size_t count) {
  CHECK(actual.size() == count);
  for (size_t i = 0; i < count; ++i) CHECK(actual[i] == expected[i]);
}
void text_bytes(const graph& g, const char* expected, size_t count) {
  CHECK(g.strings.size() == count);
  for (size_t i = 0; i < count; ++i) CHECK(g.strings[i] == uint8_t(expected[i]));
}
void sparse(const graph& g, uint64_t id, bool changed) {
  CHECK(g.nodes[id].genome.count == (changed ? 3u : 0u));
  auto cursor = g.genome_storage.begin(g.nodes[id].genome); genome_entry entry{};
  const genome_entry expected[]{{1, 2}, {2, 1}, {3, 3}};
  if (changed) for (const auto& e : expected) {
    CHECK(g.genome_storage.next(cursor, entry)); CHECK(entry.position == e.position && entry.base == e.base);
  }
  CHECK(!g.genome_storage.next(cursor, entry));
}
void zero_metrics(const validation_metrics& m) {
#define ZERO(f) CHECK(!m.f)
  ZERO(tree_fast_path); ZERO(nodes_checked); ZERO(edges_checked); ZERO(leaf_set_nodes); ZERO(leaf_set_index_bytes);
  ZERO(leaf_union_visits); ZERO(leaf_multiway_calls); ZERO(leaf_multiway_operands); ZERO(leaf_multiway_node_visits);
  ZERO(leaf_multiway_new_branches); ZERO(leaf_multiway_workspace_bytes); ZERO(genome_branch_visits);
  ZERO(genome_leaf_visits); ZERO(genome_shared_subtrees_skipped); ZERO(genome_shared_entries_skipped);
#undef ZERO
}

void graph_controls() {
  stage = "G1 shuffled adjacency and sequential last-write values";
  memory_budget source{16 * mib}, private_memory{16 * mib};
  {
    graph g{}; error e{}; load_options options{.memory = &source};
    const graph_plan plan{.nodes=5, .edges=6, .mutations=4, .alleles=4, .strings=5, .samples=2};
    CHECK(g.initialize(plan, options, e));
    const char payload[] = "AAAXY";
    for (uint64_t i = 0; i < 5; ++i) { g.strings[i] = uint8_t(payload[i]); g.nodes[i].source_id = int64_t(100 + i); }
    g.reference_sequence = {0, 3};
    for (uint64_t i = 0; i < 2; ++i) {
      auto& n = g.nodes[3 + i]; n.label = {3 + i, 1}; n.compat_sample = n.label;
      n.compat_sample_present = true; n.samples_begin = i; n.sample_count = 1; g.samples[i] = n.label;
    }
    const uint64_t parent[]{2,0,1,0,2,1}, child[]{4,2,4,1,3,3}, clade[]{1,0,1,0,0,0};
    const int64_t source_ids[]{901,7,103,2,611,4};
    const uint32_t weights[]{0x80000000u,0x3f800000u,0x40000000u,0x40400000u,0x40800000u,0x40a00000u};
    for (uint64_t i = 0; i < 6; ++i) {
      g.edges[i] = {.source_id=source_ids[i], .parent=parent[i], .child=child[i], .clade=clade[i],
                    .mutation_count=(i == 1 || i == 3) ? uint64_t{4} : uint64_t{0}};
      set_weight(g.edges[i].weight, weights[i]);
    }
    const int32_t positions[]{3,1,3,2}, alleles[]{1,2,3,1};
    for (uint64_t i = 0; i < 4; ++i) {
      g.mutations[i] = {.position=positions[i], .alleles_begin=i, .allele_count=1}; g.alleles[i] = alleles[i];
    }
    CHECK(finalize_graph(g, options, e)); ++finalizes; ++accepted;
    CHECK(g.finalized && g.root == 0 && g.memory == &source && g.format == source_format::native);
    plan_is(g.plan, plan); text_bytes(g, payload, 5);
    CHECK(same(g.reference_sequence,{0,3}) && same(g.reference_id,{}) && same(g.newick,{}));
    CHECK(same(g.samples[0],{3,1}) && same(g.samples[1],{4,1}));
    const uint64_t outgoing[]{1,3,5,2,4,0}, incoming[]{3,1,4,5,0,2}, topological[]{0,2,1,3,4};
    values(g.outgoing, outgoing, 6); values(g.incoming, incoming, 6); values(g.topological, topological, 5);
    const uint64_t ob[]{0,2,4,6,6}, oc[]{2,2,2,0,0}, ib[]{0,0,1,2,4}, ic[]{0,1,1,2,2};
    const node_kind kinds[]{node_kind::ua,node_kind::inner,node_kind::inner,node_kind::leaf,node_kind::leaf};
    for (uint64_t i = 0; i < 5; ++i) {
      const auto& n = g.nodes[i]; CHECK(n.source_id == int64_t(100 + i) && n.kind == kinds[i]);
      CHECK(n.outgoing_begin == ob[i] && n.outgoing_count == oc[i] && n.incoming_begin == ib[i] && n.incoming_count == ic[i]);
      CHECK(same(n.label, i >= 3 ? text_ref{i,1} : text_ref{}));
      CHECK(n.compat_sample_present == (i >= 3) && same(n.compat_sample,n.label));
      CHECK(n.samples_begin == (i == 4 ? 1u : 0u) && n.sample_count == (i >= 3 ? 1u : 0u));
      CHECK(!n.annotations_begin && !n.annotation_count);
      sparse(g, i, i != 0);
    }
    for (uint64_t i = 0; i < 6; ++i) {
      CHECK(g.edges[i].source_id == source_ids[i] && g.edges[i].parent == parent[i] && g.edges[i].child == child[i] && g.edges[i].clade == clade[i]);
      CHECK(!g.edges[i].mutation_begin && g.edges[i].mutation_count == ((i == 1 || i == 3) ? 4u : 0u));
      CHECK(weight_bits(g.edges[i].weight) == weights[i]);
    }
    for (uint64_t i = 0; i < 4; ++i) {
      const auto& m = g.mutations[i]; CHECK(m.position == positions[i] && g.alleles[i] == alleles[i]);
      CHECK(!m.parent && !m.reference && !m.has_reference && m.alleles_begin == i && m.allele_count == 1 && same(m.chromosome,{}));
    }
    CHECK(!source.scratch_current());
    const image original{g, source}; validation_metrics metrics{}; e = {};
    CHECK(validate_semantics(g, {.memory=&private_memory}, e, &metrics)); ++validations; ++accepted;
    CHECK(!metrics.tree_fast_path && metrics.nodes_checked == 5 && metrics.edges_checked == 6);
    original.unchanged(g, source); drained(private_memory); ++graph_cases;

    stage = "G2 last original mutation mismatch is edge1";
    g.alleles[2] = 1; const image changed{g, source}; e = {}; metrics = {};
    CHECK(!validate_semantics(g, {.memory=&private_memory}, e, &metrics)); ++validations; ++rejected;
    diagnostic(e, errc::invalid_graph, 1, "inconsistent genome across incoming edges");
    CHECK(!metrics.tree_fast_path && metrics.nodes_checked == 5 && metrics.edges_checked == 6 && !metrics.leaf_set_nodes);
    changed.unchanged(g, source); drained(private_memory); g.alleles[2] = 3; original.unchanged(g, source); ++graph_cases;

    stage = "G3 one-byte private denial before structure completion";
    memory_budget tiny{1}; e = {}; metrics = {}; metrics.nodes_checked = 999;
    CHECK(!validate_semantics(g, {.memory=&tiny}, e, &metrics)); ++validations; ++rejected;
    diagnostic(e, errc::resource_limit, 0, "owned-memory budget exceeded");
    zero_metrics(metrics); CHECK(observe(tiny) == ledger{}); original.unchanged(g, source); ++graph_cases;
  }
  drained(source); drained(private_memory); ++owners;
}

struct owned_input {
  uint8_t* allocation{}; const uint8_t* literal{}; size_t count{}; uint64_t offset{};
  owned_input(const uint8_t* p, size_t n, uint64_t at) : literal(p), count(n), offset(at) {
    allocation = static_cast<uint8_t*>(malloc(n + 2)); CHECK(allocation);
    allocation[0] = 0x5a; allocation[n + 1] = 0xa5; if (n) ::memcpy(allocation + 1, p, n);
  }
  owned_input(const owned_input&) = delete; owned_input& operator=(const owned_input&) = delete;
  ~owned_input() { retire(); }
  byte_view view() const { CHECK(allocation); return {allocation + 1, count, offset}; }
  void intact() const {
    CHECK(allocation && allocation[0] == 0x5a && allocation[count + 1] == 0xa5);
    CHECK(!count || !::memcmp(allocation + 1, literal, count));
  }
  void retire() { if (allocation) { intact(); ::memset(allocation, 0xcc, count + 2); free(allocation); allocation = nullptr; } }
};

constexpr uint8_t quoted_wire[]{0x0a,0x0e,0x28,0x27,0x71,0x27,0x27,0x78,0x27,0x2c,0x62,0x2c,0x61,0x29,0x72,0x3b,
                               0x1a,0x0d,0x0a,0x03,0x71,0x27,0x78,0x12,0x02,0x53,0x32,0x12,0x02,0x53,0x31};
constexpr uint8_t singleton_wire[]{0x0a,0x02,0x7a,0x3b,0x1a,0x09,0x0a,0x01,0x7a,0x12,0x01,0x75,0x12,0x01,0x76};
constexpr uint8_t ambiguous_wire[]{0x0a,0x07,0x28,0x61,0x2c,0x61,0x29,0x72,0x3b,0x1a,0x03,0x0a,0x01,0x61};
constexpr uint8_t missing_wire[]{0x0a,0x07,0x28,0x61,0x2c,0x62,0x29,0x72,0x3b,0x1a,0x03,0x0a,0x01,0x63};
constexpr uint8_t duplicate_wire[]{0x0a,0x07,0x28,0x61,0x2c,0x62,0x29,0x72,0x3b,0x1a,0x03,0x0a,0x01,0x61,0x1a,0x03,0x0a,0x01,0x61};
constexpr uint8_t reference_ac[]{'A','C'}, reference_a[]{'A'};
static_assert(sizeof quoted_wire == 31 && sizeof singleton_wire == 15 && sizeof ambiguous_wire == 14 && sizeof missing_wire == 14 && sizeof duplicate_wire == 19);

void usher_content(const graph& g, bool singleton, bool finalized) {
  CHECK(g.format == source_format::usher && g.finalized == finalized && !g.mutations.size() && !g.alleles.size() && !g.annotations.size());
  const uint64_t nn = singleton ? 3 : 6, ne = singleton ? 2 : 5, np = singleton ? 2 : 4;
  CHECK(g.nodes.size() == nn && g.edges.size() == ne && g.samples.size() == np && g.root == (singleton ? 1u : 4u));
  plan_is(g.plan, {.nodes=nn, .edges=ne, .strings=singleton ? uint64_t{6} : uint64_t{26}, .samples=np});
  CHECK(same(g.reference_id, {})); CHECK(g.metrics.source_records == 2 && g.metrics.copied_bytes == (singleton ? 6u : 26u));
  if (singleton) {
    text_bytes(g, "z;Azuv", 6); CHECK(same(g.newick, {0,2}) && same(g.reference_sequence, {2,1}));
    const text_ref labels[]{{3,1},{0,0},{3,1}}, samples[]{{4,1},{5,1}};
    const int64_t ids[]{0,-1,0}; const uint64_t sn[]{0,2};
    for (uint64_t i = 0; i < nn; ++i) {
      CHECK(same(g.nodes[i].label, labels[i]) && g.nodes[i].source_id == ids[i]);
      CHECK(g.nodes[i].kind == (i == 1 ? node_kind::ua : node_kind::leaf));
    }
    for (uint64_t i = 0; i < np; ++i) { CHECK(same(g.samples[i], samples[i])); CHECK(g.nodes[sn[i]].samples_begin == i && g.nodes[sn[i]].sample_count == 1); }
    for (uint64_t i = 0; i < ne; ++i) { CHECK(g.edges[i].parent == 1 && g.edges[i].child == (i ? 2u : 0u) && g.edges[i].clade == i && g.edges[i].source_id == 0); }
    if (finalized) {
      const uint64_t out[]{0,1}, in[]{0,1}, topo[]{1,0,2};
      values(g.outgoing,out,2); values(g.incoming,in,2); values(g.topological,topo,3);
    }
  } else {
    text_bytes(g, "('q''x',b,a)r;ACrq'xbaS2S1", 26); CHECK(same(g.newick, {0,14}) && same(g.reference_sequence, {14,2}));
    const text_ref labels[]{{16,1},{17,3},{20,1},{21,1},{0,0},{17,3}}, samples[]{{22,2},{24,2},{20,1},{21,1}};
    const int64_t ids[]{0,1,2,3,-1,1}; const uint64_t sn[]{1,5,2,3};
    for (uint64_t i = 0; i < nn; ++i) {
      CHECK(same(g.nodes[i].label, labels[i]) && g.nodes[i].source_id == ids[i]);
      CHECK(g.nodes[i].kind == (i == 4 ? node_kind::ua : i == 0 ? node_kind::inner : node_kind::leaf));
    }
    for (uint64_t i = 0; i < np; ++i) { CHECK(same(g.samples[i], samples[i])); CHECK(g.nodes[sn[i]].samples_begin == i && g.nodes[sn[i]].sample_count == 1); }
    const uint64_t parents[]{4,0,0,0,0}, children[]{0,1,2,3,5}, clades[]{0,0,1,2,3}; const int64_t ei[]{0,1,2,3,1};
    for (uint64_t i = 0; i < ne; ++i) { CHECK(g.edges[i].parent == parents[i] && g.edges[i].child == children[i] && g.edges[i].clade == clades[i] && g.edges[i].source_id == ei[i]); }
    if (finalized) {
      const uint64_t out[]{1,2,3,4,0}, in[]{0,1,2,3,4}, topo[]{4,0,1,2,3,5};
      values(g.outgoing,out,5); values(g.incoming,in,5); values(g.topological,topo,6);
    }
  }
  for (uint64_t i = 0; i < nn; ++i) {
    CHECK(!g.nodes[i].compat_sample_present && same(g.nodes[i].compat_sample, {}));
    CHECK(!g.nodes[i].annotations_begin && !g.nodes[i].annotation_count);
    if (i == g.root || (!singleton && i == 0)) CHECK(!g.nodes[i].sample_count);
    if (finalized) sparse(g, i, false);
  }
  for (uint64_t i = 0; i < ne; ++i) CHECK(!weight_bits(g.edges[i].weight) && !g.edges[i].mutation_begin && !g.edges[i].mutation_count);
}

void usher_success(bool singleton) {
  stage = singleton ? "U2 one-entry index and cloned source identity" : "U1 quoted name, sample order and retired input owners";
  memory_budget owner{16 * mib}, private_memory{16 * mib};
  {
    graph g{}; error e{}; load_options options{.memory=&owner};
    owned_input input{singleton ? singleton_wire : quoted_wire, singleton ? sizeof singleton_wire : sizeof quoted_wire, 700};
    owned_input reference{singleton ? reference_a : reference_ac, singleton ? sizeof reference_a : sizeof reference_ac, 900};
    CHECK(load_usher(input.view(), reference.view(), options, g, e)); ++loads; ++accepted;
    input.retire(); reference.retire(); ++retired_pairs;
    usher_content(g, singleton, false); CHECK(!owner.scratch_current());
    CHECK(finalize_graph(g, options, e)); ++finalizes; ++accepted;
    usher_content(g, singleton, true); CHECK(!owner.scratch_current());
    const image saved{g, owner}; e = {}; validation_metrics metrics{};
    CHECK(validate_semantics(g, {.memory=&private_memory}, e, &metrics)); ++validations; ++accepted;
    saved.unchanged(g, owner); drained(private_memory); usher_content(g, singleton, true); ++usher_cases;
  }
  drained(owner); drained(private_memory); ++owners;
}

void usher_rejections() {
  struct row { const uint8_t* wire; size_t bytes; uint64_t offset; const char* message; };
  const row cases[]{
    {ambiguous_wire,sizeof ambiguous_wire,713,"ambiguous condensed-node name"},
    {missing_wire,sizeof missing_wire,713,"condensed-node name is not a Newick leaf"},
    {duplicate_wire,sizeof duplicate_wire,718,"duplicate condensed group for a Newick leaf"}
  };
  for (unsigned i = 0; i < 3; ++i) {
    stage = i == 0 ? "U3 ambiguous exact name" : i == 1 ? "U4 missing exact name" : "U5 second duplicate group";
    memory_budget owner{16 * mib};
    {
      graph g{}; error e{}; const image fresh{g, owner};
      owned_input input{cases[i].wire, cases[i].bytes, 700}, reference{reference_a, sizeof reference_a, 900};
      CHECK(!load_usher(input.view(), reference.view(), {.memory=&owner}, g, e)); ++loads; ++rejected;
      diagnostic(e, errc::invalid_graph, cases[i].offset, cases[i].message);
      // Parsing allocations retire, but their lifetime history is not rollback.
      CHECK(!g.memory && !g.finalized && g.root == __UINT64_MAX__);
      CHECK(!g.nodes.size() && !g.edges.size() && !g.mutations.size() && !g.alleles.size() && !g.strings.size() && !g.samples.size() && !g.annotations.size());
      CHECK(!g.outgoing.size() && !g.incoming.size() && !g.topological.size());
      plan_is(g.plan, {}); CHECK(!g.metrics.copied_bytes && same(g.reference_id,{}) && same(g.reference_sequence,{}) && same(g.newick,{}));
      metrics_are(g.metrics, fresh.metrics); metrics_are(g.pool.metrics, fresh.pool_metrics);
      CHECK(g.format == fresh.format && !g.genome_storage.stored_nodes() && !g.genome_storage.stored_entries());
      CHECK(!g.genome_storage.metrics().updates && !g.genome_storage.metrics().intern_hits);
      input.intact(); reference.intact(); drained(owner); ++usher_cases;
    }
    drained(owner);
  }
}
}

int main() {
  graph_controls(); usher_success(false); usher_success(true); usher_rejections();
  CHECK(graph_cases == 3 && usher_cases == 5 && owners == 3 && retired_pairs == 2);
  CHECK(loads == 5 && finalizes == 3 && validations == 5 && accepted == 8 && rejected == 5);
  printf("heap_adoptions cases=8 graph=3 usher=5 owners=3 retired_input_pairs=2 public_calls=13 accepted=8 intended_rejections=5 copied_text=26/6: PASS\n");
}
