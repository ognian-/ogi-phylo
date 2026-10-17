#include <ogi_phylo/graph.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace {
int failures{};
constexpr storage_backend backends[]{storage_backend::chain, storage_backend::cdra};
constexpr genome_mode modes[]{genome_mode::copied, genome_mode::shared};
void check(bool okay, int line) { if (!okay) { printf("validation assertion failed at %d\n", line); ++failures; } }
#define CHECK(expression) check(bool(expression), __LINE__)

// Reordered and repeated positions; first allele only; the contextual parent
// and ref_nuc values deliberately need not agree with the projected sequence.
bool fixture(graph& g, const load_options& options, error& err, bool diamond,
             bool reversion = false, bool empty_alleles = false) {
  graph_plan plan{.nodes = diamond ? uint64_t{5} : uint64_t{4},
                  .edges = diamond ? uint64_t{6} : uint64_t{3},
                  .mutations = 4, .alleles = 5, .strings = 5, .samples = 2};
  if (!g.initialize(plan, options, err)) return false;
  for (uint64_t i = 0; i < 4; ++i) g.strings[i] = 'A';
  g.strings[0] = 'N'; // The existing reference projection maps unknown to A.
  g.strings[4] = 'x'; g.reference_sequence = {0, 4};
  for (uint64_t i = 0; i < g.nodes.size(); ++i) g.nodes[i].source_id = int64_t(i * 17);
  const uint64_t first_leaf = diamond ? 3 : 2;
  for (uint64_t i = 0; i < 2; ++i) {
    auto& n = g.nodes[first_leaf + i]; n.samples_begin = i; n.sample_count = 1;
    n.compat_sample_present = true; n.compat_sample = {4, 1}; g.samples[i] = n.compat_sample;
  }
  g.mutations[0] = {.position = 1, .parent = 0, .reference = 3, .has_reference = true, .allele_count = 2};
  g.mutations[1] = {.position = 2, .parent = 0, .alleles_begin = 2, .allele_count = 1};
  g.mutations[2] = {.position = 1, .parent = 0, .alleles_begin = 3, .allele_count = 1};
  g.mutations[3] = {.position = 1, .parent = 0, .alleles_begin = 4,
                      .allele_count = empty_alleles ? uint64_t{0} : uint64_t{1}};
  g.alleles[0] = 1; g.alleles[1] = 3; g.alleles[2] = 2; g.alleles[3] = 3;
  g.alleles[4] = reversion ? 0 : 1;
  if (diamond) {
    g.edges[0] = {.parent = 0, .child = 1, .mutation_count = 1};
    g.edges[1] = {.parent = 0, .child = 2, .mutation_count = 1};
    g.edges[2] = {.parent = 1, .child = 3, .mutation_begin = 1, .mutation_count = 3};
    g.edges[3] = {.parent = 1, .child = 4, .clade = 1};
    g.edges[4] = {.parent = 2, .child = 3, .mutation_begin = 1, .mutation_count = 3};
    g.edges[5] = {.parent = 2, .child = 4, .clade = 1};
  } else {
    g.edges[0] = {.parent = 0, .child = 1, .mutation_count = 1};
    g.edges[1] = {.parent = 1, .child = 2, .mutation_begin = 1, .mutation_count = 3};
    g.edges[2] = {.parent = 1, .child = 3, .clade = 1};
  }
  return finalize_graph(g, options, err);
}

void equivalence(storage_backend backend, genome_mode mode, bool collisions) {
  memory_budget memory{uint64_t{64} << 20};
  {
    load_options options{.memory = &memory, .storage = backend, .genomes = mode, .force_hash_collisions = collisions};
    for (unsigned variant = 0; variant < 6; ++variant) {
      error err{}; graph g{}; bool diamond = variant & 1;
      CHECK(fixture(g, options, err, diamond, variant >= 2, variant >= 4));
      auto before = memory.current(), nodes = g.genome_storage.stored_nodes(), entries = g.genome_storage.stored_entries();
      auto updates = g.genome_storage.metrics().updates, hits = g.genome_storage.metrics().intern_hits;
      validation_metrics metrics{};
      CHECK(validate_semantics(g, options, err, &metrics));
      CHECK(metrics.tree_fast_path == !diamond);
      CHECK(metrics.nodes_checked == g.nodes.size() && metrics.edges_checked == g.edges.size());
      CHECK(metrics.leaf_union_visits == 0);
      if (diamond) CHECK(metrics.leaf_set_nodes > 0 && metrics.leaf_multiway_node_visits > 0 &&
                         metrics.leaf_multiway_calls > 0 && metrics.leaf_multiway_workspace_bytes > 0);
      else CHECK(metrics.leaf_set_nodes == 0 && metrics.leaf_set_index_bytes == 0 &&
                 metrics.leaf_multiway_calls == 0 && metrics.leaf_multiway_workspace_bytes == 0);
      CHECK(validate_semantics_dense(g, options, err)); CHECK(validate_genome_consistency(g, options, err));
      // Duplicate sample labels on distinct runtime leaves remain legitimate
      // here. Name uniqueness belongs to merging/SPR policy, not validation.
      CHECK(g.nodes[diamond ? 3 : 2].compat_sample.offset == g.nodes[diamond ? 4 : 3].compat_sample.offset);
      CHECK(memory.current() == before && memory.scratch_current() == 0);
      CHECK(g.genome_storage.stored_nodes() == nodes && g.genome_storage.stored_entries() == entries);
      CHECK(g.genome_storage.metrics().updates == updates && g.genome_storage.metrics().intern_hits == hits);
    }
  }
  CHECK(memory.current() == 0 && memory.scratch_current() == 0);
}

void malformed_changes(storage_backend backend, genome_mode mode) {
  for (unsigned variant = 0; variant < 18; ++variant) {
    memory_budget memory{uint64_t{64} << 20};
    {
      load_options options{.memory = &memory, .storage = backend, .genomes = mode}; error err{}; graph g{};
      CHECK(fixture(g, options, err, true));
      if (variant == 0) g.edges[0].child = g.nodes.size();
      if (variant == 1) g.edges[0].mutation_begin = __UINT64_MAX__;
      if (variant == 2) g.mutations[0].alleles_begin = __UINT64_MAX__;
      if (variant == 3) g.mutations[0].position = 0;
      if (variant == 4) g.nodes[3].outgoing_begin = __UINT64_MAX__;
      if (variant == 5) g.reference_sequence.offset = __UINT64_MAX__;
      if (variant == 6) g.incoming[0] = g.edges.size();
      if (variant == 7) g.outgoing[0] = g.edges.size();
      if (variant == 8) g.topological[0] = g.nodes.size();
      if (variant == 9) g.topological[4] = g.topological[3];
      if (variant == 10) g.nodes[3].kind = node_kind::ua;
      if (variant == 11) g.nodes[3].incoming_count = 0;
      if (variant == 12) g.edges[3].clade = 99;
      if (variant == 13) g.root = __UINT64_MAX__;
      if (variant == 14) g.samples[0].offset = __UINT64_MAX__;
      if (variant == 15) g.nodes[3].genome = {123456, 99};
      if (variant == 16) g.nodes[3].genome = g.nodes[1].genome; // Silently changed biological state.
      if (variant == 17) g.alleles[2] = 3; // Source edge no longer derives the stored child.
      auto before = memory.current();
      CHECK(!validate_semantics(g, options, err)); CHECK(err.code == errc::invalid_graph);
      CHECK(!validate_semantics_dense(g, options, err)); CHECK(err.code == errc::invalid_graph);
      CHECK(memory.current() == before && memory.scratch_current() == 0);
    }
    CHECK(memory.current() == 0);
  }
}

void leaf_failures(storage_backend backend, bool collisions) {
  memory_budget memory{uint64_t{64} << 20};
  {
    load_options options{.memory = &memory, .storage = backend, .force_hash_collisions = collisions};
    error err{}; graph alternatives{}; CHECK(fixture(alternatives, options, err, false));
    // E=N-1 and single parentage do not suffice: two independent leaves in one
    // clade are invalid alternatives, not an ordinary tree fast path.
    alternatives.edges[2].clade = 0;
    validation_metrics metrics{};
    CHECK(!validate_semantics(alternatives, options, err, &metrics)); CHECK(!metrics.tree_fast_path);
    CHECK(!validate_semantics_dense(alternatives, options, err));
    graph overlap{}; CHECK(fixture(overlap, options, err, true));
    overlap.edges[1].clade = 1; // Two UA clades now share the same runtime leaves.
    CHECK(!validate_semantics(overlap, options, err)); CHECK(!validate_semantics_dense(overlap, options, err));
  }
  CHECK(memory.current() == 0);
}

void false_finalized_cycle() {
  memory_budget memory{uint64_t{64} << 20};
  {
    load_options options{.memory = &memory}; error err{}; graph g{};
    CHECK(g.initialize({.nodes = 3, .edges = 2, .strings = 4}, options, err));
    for (uint64_t i = 0; i < 4; ++i) g.strings[i] = 'A';
    g.reference_sequence = {0, 4}; g.root = 0; g.nodes[0].kind = node_kind::ua;
    g.nodes[1] = {.kind = node_kind::inner, .outgoing_count = 1, .incoming_count = 1};
    g.nodes[2] = {.kind = node_kind::inner, .outgoing_begin = 1, .outgoing_count = 1,
                   .incoming_begin = 1, .incoming_count = 1};
    g.edges[0] = {.parent = 1, .child = 2}; g.edges[1] = {.parent = 2, .child = 1};
    g.outgoing[0] = 0; g.outgoing[1] = 1; g.incoming[0] = 1; g.incoming[1] = 0;
    for (uint64_t i = 0; i < 3; ++i) g.topological[i] = i;
    g.finalized = true;
    CHECK(!validate_semantics(g, options, err)); CHECK(err.code == errc::invalid_graph);
    CHECK(!validate_semantics_dense(g, options, err));
  }
  CHECK(memory.current() == 0);
}

void lookup_checks(storage_backend backend, genome_mode mode) {
  memory_budget memory{uint64_t{64} << 20};
  {
    storage_pool pool{}; genome_store store{}; error err{};
    CHECK(pool.initialize(memory, backend, err)); CHECK(store.initialize(memory, pool, mode, err, true));
    const genome_entry values[] = {{1, 1}, {4, 0}, {1000, 3}, {__INT32_MAX__, 2}};
    genome_handle genome{}; CHECK(store.from_entries(values, 4, genome, err));
    auto before = memory.current(), allocations = memory.allocation_count();
    const int32_t positions[] = {1, 2, 4, 999, 1000, __INT32_MAX__};
    for (auto position : positions) {
      bool present = true; int32_t base = 777; genome_work work{};
      CHECK(store.lookup(genome, position, present, base, err, &work));
      bool expected = false; int32_t expected_base{};
      for (auto value : values) if (value.position == position) { expected = true; expected_base = value.base; }
      CHECK(present == expected && base == expected_base);
      CHECK(work.branch_visits <= 31 && work.leaf_visits <= 3);
    }
    bool present = true; int32_t base = 777;
    CHECK(store.lookup({}, 1, present, base, err)); CHECK(!present && base == 0);
    present = true; base = 777;
    CHECK(!store.lookup(genome, 0, present, base, err)); CHECK(present && base == 777);
    CHECK(!store.lookup({1, 999}, 1, present, base, err)); CHECK(present && base == 777);
    CHECK(memory.current() == before && memory.allocation_count() == allocations);
  }
  CHECK(memory.current() == 0);
}

void budgets_and_bounds() {
  memory_budget source_memory{uint64_t{64} << 20};
  {
    load_options options{.memory = &source_memory}; error err{}; graph g{};
    CHECK(fixture(g, options, err, true));
    const uint64_t limits[] = {64, 128, 512, 4096};
    for (auto limit : limits) {
      memory_budget limited{limit}; load_options bounded{.memory = &limited};
      CHECK(!validate_semantics(g, bounded, err)); CHECK(err.code == errc::resource_limit);
      CHECK(limited.current() == 0 && limited.scratch_current() == 0);
    }
    CHECK(!validate_semantics_dense(g, options, err, 1)); CHECK(err.code == errc::resource_limit);
    CHECK(validate_semantics(g, options, err));
    graph unfinished{}; CHECK(!validate_semantics(unfinished, options, err));
    load_options no_memory{}; CHECK(!validate_semantics(g, no_memory, err)); CHECK(err.code == errc::resource_limit);
  }
  CHECK(source_memory.current() == 0);
}

void long_inheritance(storage_backend backend, genome_mode mode) {
  memory_budget memory{uint64_t{64} << 20};
  {
    load_options options{.memory = &memory, .storage = backend, .genomes = mode}; error err{}; graph g{};
    constexpr uint64_t length = 4096;
    CHECK(g.initialize({.nodes = 4, .edges = 3, .mutations = length + 1,
                        .alleles = length + 1, .strings = length}, options, err));
    for (uint64_t i = 0; i < length; ++i) {
      g.strings[i] = 'A';
      g.mutations[i] = {.position = int32_t(i + 1), .alleles_begin = i, .allele_count = 1};
      g.alleles[i] = 1;
    }
    g.reference_sequence = {0, length};
    g.mutations[length] = {.position = int32_t(length), .parent = 1, .alleles_begin = length, .allele_count = 1};
    g.alleles[length] = 2;
    g.edges[0] = {.parent = 0, .child = 1, .mutation_count = length};
    g.edges[1] = {.parent = 1, .child = 2, .mutation_begin = length, .mutation_count = 1};
    g.edges[2] = {.parent = 1, .child = 3, .clade = 1};
    CHECK(finalize_graph(g, options, err));
    auto live = memory.current(), nodes = g.genome_storage.stored_nodes(), entries = g.genome_storage.stored_entries();
    auto copies = memory.tracked_copy_bytes();
    validation_metrics metrics{}; CHECK(validate_semantics(g, options, err, &metrics));
    CHECK(metrics.tree_fast_path && !metrics.leaf_set_nodes && !metrics.leaf_union_visits);
    CHECK(!metrics.leaf_multiway_calls && !metrics.leaf_multiway_workspace_bytes);
    if (mode == genome_mode::shared) CHECK(metrics.genome_shared_entries_skipped >= length * 2 - 1);
    CHECK(memory.current() == live && g.genome_storage.stored_nodes() == nodes && g.genome_storage.stored_entries() == entries);
    CHECK(memory.tracked_copy_bytes() == copies);
    CHECK(validate_semantics_dense(g, options, err));
  }
  CHECK(memory.current() == 0);
}
} // namespace

int main() {
  for (auto backend : backends) {
    for (auto mode : modes) {
      equivalence(backend, mode, false); equivalence(backend, mode, true);
      malformed_changes(backend, mode); lookup_checks(backend, mode); long_inheritance(backend, mode);
    }
    leaf_failures(backend, false); leaf_failures(backend, true);
  }
  false_finalized_cycle(); budgets_and_bounds();
  if (!failures) printf("scalable validation tests passed\n");
  return failures ? 1 : 0;
}
