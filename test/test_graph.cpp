#include <ogi_phylo/graph.hpp>

extern "C" int printf(const char*, ...);

using namespace ogi_phylo;
namespace {
int failures = 0;
void check(bool okay, int line) {
  if (!okay) { printf("graph assertion failed at line %d\n", line); ++failures; }
}
#define CHECK(value) check((value), __LINE__)

struct fixture {
  memory_budget memory{64 * 1024 * 1024};
  load_options options{.memory = &memory};
  error err{};
  graph g{};
  bool initialize(uint64_t nodes, uint64_t edges, uint64_t mutations = 0) {
    graph_plan plan{.nodes = nodes, .edges = edges, .mutations = mutations,
                    .alleles = mutations, .strings = 4};
    if (!g.initialize(plan, options, err)) return false;
    const char* reference = "ACGT";
    for (uint64_t i = 0; i < 4; ++i) g.strings[i] = uint8_t(reference[i]);
    g.reference_sequence = {0, 4};
    for (uint64_t i = 0; i < nodes; ++i) g.nodes[i].source_id = int64_t(i);
    return true;
  }
  void edge_at(uint64_t index, uint64_t parent, uint64_t child, uint64_t clade = 0,
               uint64_t mutation_count = 0) {
    g.edges[index] = {.source_id = int64_t(index), .parent = parent, .child = child,
                     .clade = clade, .mutation_begin = 0, .mutation_count = mutation_count};
  }
  void mutate(uint64_t index, int32_t position, int32_t parent, int32_t allele) {
    g.mutations[index] = {.position = position, .parent = parent,
                         .alleles_begin = index, .allele_count = 1};
    g.alleles[index] = allele;
  }
};

void valid_alternatives() {
  fixture f;
  CHECK(f.initialize(5, 6, 1));
  f.mutate(0, 1, 0, 1);
  f.edge_at(0, 0, 1, 0, 1); f.edge_at(1, 0, 2, 0, 1);
  f.edge_at(2, 1, 3, 0); f.edge_at(3, 1, 4, 1);
  f.edge_at(4, 2, 3, 0); f.edge_at(5, 2, 4, 1);
  CHECK(finalize_graph(f.g, f.options, f.err));
  CHECK(validate_semantics(f.g, f.options, f.err));
  CHECK(f.g.root == 0 && f.g.nodes[0].kind == node_kind::ua);
  CHECK(f.g.nodes[3].kind == node_kind::leaf && f.g.nodes[4].kind == node_kind::leaf);
  CHECK(f.g.nodes[3].incoming_count == 2 && f.g.nodes[4].incoming_count == 2);
  CHECK(f.g.nodes[0].outgoing_count == 2);
  for (uint64_t i = 1; i < 5; ++i) {
    CHECK(f.g.nodes[i].genome.count == 1);
    auto cursor = f.g.genome_storage.begin(f.g.nodes[i].genome);
    genome_entry value{};
    CHECK(f.g.genome_storage.next(cursor, value));
    CHECK(value.position == 1 && value.base == 1);
  }
}

void independent_equal_genomes() {
  fixture f;
  CHECK(f.initialize(3, 2));
  f.edge_at(0, 0, 2, 1); f.edge_at(1, 0, 1, 0);
  CHECK(finalize_graph(f.g, f.options, f.err));
  CHECK(validate_semantics(f.g, f.options, f.err));
  CHECK(f.g.outgoing[f.g.nodes[0].outgoing_begin] == 1);
  CHECK(f.g.nodes[1].genome.count == 0 && f.g.nodes[2].genome.count == 0);
}

void inconsistent_genomes() {
  fixture f;
  CHECK(f.initialize(4, 4, 1));
  f.mutate(0, 1, 0, 1);
  f.edge_at(0, 0, 1, 0, 1); f.edge_at(1, 0, 2, 0);
  f.edge_at(2, 1, 3); f.edge_at(3, 2, 3);
  CHECK(finalize_graph(f.g, f.options, f.err));
  CHECK(!validate_semantics(f.g, f.options, f.err));
  CHECK(f.err.code == errc::invalid_graph);
}

void incompatible_clades() {
  {
    fixture f;
    CHECK(f.initialize(3, 2));
    f.edge_at(0, 0, 1, 0); f.edge_at(1, 0, 2, 0);
    CHECK(finalize_graph(f.g, f.options, f.err));
    CHECK(!validate_semantics(f.g, f.options, f.err));
    CHECK(f.err.code == errc::invalid_graph);
  }
  {
    fixture f;
    CHECK(f.initialize(4, 4));
    f.edge_at(0, 0, 1, 0); f.edge_at(1, 0, 2, 1);
    f.edge_at(2, 1, 3); f.edge_at(3, 2, 3);
    CHECK(finalize_graph(f.g, f.options, f.err));
    CHECK(!validate_semantics(f.g, f.options, f.err));
    CHECK(f.err.code == errc::invalid_graph);
  }
}

void invalid_structure() {
  {
    fixture f;
    CHECK(f.initialize(3, 1));
    f.edge_at(0, 0, 1);
    CHECK(!finalize_graph(f.g, f.options, f.err));
    CHECK(f.err.code == errc::invalid_graph); // Isolated second root.
  }
  {
    fixture f;
    CHECK(f.initialize(3, 3));
    f.edge_at(0, 0, 1); f.edge_at(1, 1, 2); f.edge_at(2, 2, 1);
    CHECK(!finalize_graph(f.g, f.options, f.err));
    CHECK(f.err.code == errc::invalid_graph); // Reachable cycle.
  }
  {
    fixture f;
    CHECK(f.initialize(2, 1));
    f.edge_at(0, 0, 1, 1);
    CHECK(!finalize_graph(f.g, f.options, f.err));
    CHECK(f.err.code == errc::invalid_graph); // Clades must start at zero.
  }
  {
    fixture f;
    CHECK(f.initialize(3, 2));
    f.edge_at(0, 0, 1, 0); f.edge_at(1, 0, 2, 2);
    CHECK(!finalize_graph(f.g, f.options, f.err));
    CHECK(f.err.code == errc::invalid_graph); // Gap in clade indices.
  }
  {
    fixture f;
    CHECK(f.initialize(2, 1));
    f.edge_at(0, 0, 2);
    CHECK(!finalize_graph(f.g, f.options, f.err));
    CHECK(f.err.code == errc::invalid_graph); // Missing endpoint.
  }
  {
    fixture f;
    CHECK(f.initialize(2, 2));
    f.edge_at(0, 0, 1); f.edge_at(1, 0, 1);
    // Repeating a child under one parent violates larch2's graph contract,
    // including when the duplicate records have the same clade and payload.
    const bool finalized = finalize_graph(f.g, f.options, f.err);
    CHECK(!finalized || !validate_semantics(f.g, f.options, f.err));
    CHECK(f.err.code == errc::invalid_graph);
  }
}

void mutation_bounds() {
  for (unsigned variant = 0; variant < 4; ++variant) {
    fixture f;
    CHECK(f.initialize(2, 1, 1));
    f.edge_at(0, 0, 1, 0, 1);
    f.mutate(0, variant == 0 ? 0 : variant == 1 ? 5 : 1,
             variant == 2 ? 4 : 0, variant == 3 ? -1 : 1);
    CHECK(!finalize_graph(f.g, f.options, f.err));
    CHECK(f.err.code == errc::invalid_graph);
  }
  {
    fixture f;
    CHECK(f.initialize(4, 4, 1));
    f.mutate(0, 5, 0, 1);
    f.edge_at(0, 0, 1, 0); f.edge_at(1, 0, 2, 0);
    f.edge_at(2, 1, 3); f.edge_at(3, 2, 3, 0, 1);
    // Scalar bounds apply to every edge, including incoming alternatives not
    // selected for the first compact-genome reconstruction.
    CHECK(!finalize_graph(f.g, f.options, f.err));
    CHECK(f.err.code == errc::invalid_graph);
  }
}

void validation_preconditions() {
  fixture f;
  CHECK(!validate_semantics(f.g, f.options, f.err));
  CHECK(f.err.code == errc::invalid_graph);
  CHECK(f.initialize(2, 1));
  f.edge_at(0, 0, 1);
  CHECK(!validate_semantics(f.g, f.options, f.err));
  CHECK(f.err.code == errc::invalid_graph);
}
}  // namespace

int main() {
  valid_alternatives();
  independent_equal_genomes();
  inconsistent_genomes();
  incompatible_clades();
  invalid_structure();
  mutation_bounds();
  validation_preconditions();
  if (!failures) printf("graph validation tests passed\n");
  return failures ? 1 : 0;
}
