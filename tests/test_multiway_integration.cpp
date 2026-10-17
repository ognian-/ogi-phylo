#include <ogi_phylo/merge.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value, int line) {
  if (!value) { printf("multiway integration assertion failed at %d\n", line); ++failures; }
}
#define CHECK(value) check(bool(value), __LINE__)
constexpr storage_backend backends[]{storage_backend::chain, storage_backend::cdra};
constexpr genome_mode modes[]{genome_mode::copied, genome_mode::shared};
constexpr bool collision_modes[]{false, true};

// Two genuinely distinct root alternatives share the same named leaves. The
// internal genomes are C/G, while every leaf is A. Internal clade permutations
// and unrelated source IDs must not change canonical merged output.
bool fanout(graph& g, const load_options& options, error& err, uint64_t leaves,
            bool reverse = false, bool missing = false, bool overlap = false) {
  const uint64_t edges = 2 + 2 * leaves - uint64_t(missing);
  if (!g.initialize({.nodes = leaves + 3, .edges = edges, .mutations = edges,
                     .alleles = edges, .strings = 1 + 8 * leaves, .samples = leaves}, options, err)) return false;
  g.strings[0] = 'A'; g.reference_sequence = {0, 1};
  for (uint64_t i = 0; i < g.nodes.size(); ++i)
    g.nodes[i].source_id = int64_t(reverse ? 900000 - i * 7 : 300 + i * 11);
  for (uint64_t i = 0; i < leaves; ++i) {
    const auto begin = 1 + i * 8;
    g.strings[begin] = 'l'; g.strings[begin+1] = 'e'; g.strings[begin+2] = 'a'; g.strings[begin+3] = 'f';
    for (uint64_t j = 0; j < 4; ++j) g.strings[begin+4+j] = uint8_t(i >> (8*j));
    auto& n = g.nodes[i+3]; n.compat_sample_present = true; n.compat_sample = {begin,8};
    n.samples_begin = i; n.sample_count = 1; g.samples[i] = n.compat_sample;
  }
  uint64_t written{};
  auto edge = [&](uint64_t parent, uint64_t child, uint64_t clade, int32_t from, int32_t to) {
    g.edges[written] = {.source_id = int64_t(reverse ? 700000 - written * 5 : written * 19),
      .parent = parent, .child = child, .clade = clade, .mutation_begin = written,
      .mutation_count = 1, .weight = 1.0f};
    g.mutations[written] = {.position = 1, .parent = from, .alleles_begin = written, .allele_count = 1};
    g.alleles[written++] = to;
  };
  edge(0, 1, 0, 0, 1); edge(0, 2, overlap ? 1 : 0, 0, 2);
  for (uint64_t i = 0; i < leaves; ++i) edge(1, i+3, reverse ? leaves-i-1 : i, 1, 0);
  const auto second_leaves = leaves - uint64_t(missing);
  for (uint64_t i = 0; i < second_leaves; ++i)
    edge(2, i+3, reverse ? second_leaves-i-1 : i, 2, 0);
  return written == edges && finalize_graph(g, options, err);
}

bool equal_dump(const graph& left, const graph& right, error& err) {
  auto* a = tmpfile(); auto* b = tmpfile();
  if (!a || !b) { if (a) fclose(a); if (b) fclose(b); return false; }
  bool equal = dump_graph(left, fileno(a), err) && dump_graph(right, fileno(b), err);
  if (equal) equal = !fseek(a, 0, SEEK_SET) && !fseek(b, 0, SEEK_SET);
  while (equal) {
    const auto x = fgetc(a), y = fgetc(b);
    if (x != y) { equal = false; break; }
    if (x == EOF) { equal = !ferror(a) && !ferror(b); break; }
  }
  if (fclose(a)) equal = false;
  if (fclose(b)) equal = false;
  return equal;
}

void scientific_shape(const graph& g, uint64_t leaves, error& err) {
  CHECK(g.nodes.size() == leaves + 3 && g.edges.size() == 2 + 2 * leaves);
  CHECK(g.reference_sequence.size == 1 && g.strings[g.reference_sequence.offset] == 'A');
  uint64_t leaf_count{}, inner_count{}, alternatives{};
  for (uint64_t i = 0; i < g.nodes.size(); ++i) {
    const auto& n = g.nodes[i];
    auto cursor = g.genome_storage.begin(n.genome); genome_entry value{};
    if (n.kind == node_kind::leaf) {
      ++leaf_count; CHECK(n.incoming_count == 2 && n.sample_count == 1 && n.compat_sample.size == 8);
      CHECK(!g.genome_storage.next(cursor, value));
    } else if (n.kind == node_kind::inner) {
      ++inner_count; CHECK(n.outgoing_count == leaves && n.incoming_count == 1);
      CHECK(g.genome_storage.next(cursor, value)); CHECK(value.position == 1 && (value.base == 1 || value.base == 2));
      CHECK(!g.genome_storage.next(cursor, value));
    } else {
      CHECK(i == g.root && n.outgoing_count == 2);
      for (uint64_t j = 0; j < n.outgoing_count; ++j) {
        CHECK(g.edges[g.outgoing[n.outgoing_begin+j]].clade == 0); ++alternatives;
      }
    }
  }
  CHECK(leaf_count == leaves && inner_count == 2 && alternatives == 2);
  CHECK(validate_semantics_dense(g, {.memory = g.memory}, err));
}

void canonical_and_lifetime(storage_backend backend, genome_mode mode, bool collisions) {
  constexpr uint64_t leaves = 257;
  memory_budget memory{uint64_t{64} << 20};
  {
    load_options options{.memory = &memory, .storage = backend, .genomes = mode, .force_hash_collisions = collisions};
    error err{}; graph forward{}, backward{};
    {
      graph first{}, second{};
      CHECK(fanout(first, options, err, leaves)); CHECK(fanout(second, options, err, leaves, true));
      scientific_shape(first, leaves, err); scientific_shape(second, leaves, err);
      const auto source_nodes = first.genome_storage.stored_nodes(), source_entries = first.genome_storage.stored_entries();
      const auto before = memory.current(); validation_metrics stats{};
      CHECK(validate_semantics(first, options, err, &stats));
      CHECK(!stats.tree_fast_path && stats.leaf_union_visits == 0);
      CHECK(stats.leaf_multiway_calls == 3 && stats.leaf_multiway_operands == 2 * leaves + 1);
      CHECK(stats.leaf_multiway_node_visits > 0 && stats.leaf_multiway_workspace_bytes >= leaves * sizeof(uint64_t));
      CHECK(stats.leaf_set_nodes == leaves - 1 && stats.leaf_multiway_new_branches == leaves - 1);
      CHECK(memory.current() == before && memory.scratch_current() == 0);
      CHECK(first.genome_storage.stored_nodes() == source_nodes && first.genome_storage.stored_entries() == source_entries);
      merge_dag a{}, b{}; CHECK(a.initialize(options, err)); CHECK(b.initialize(options, err));
      CHECK(a.add(first, err)); CHECK(a.add(second, err)); CHECK(b.add(second, err)); CHECK(b.add(first, err));
      CHECK(a.metrics.graphs_added == 2 && a.metrics.leaf_union_calls == 0 && a.metrics.leaf_union_visits == 0);
      CHECK(a.metrics.leaf_multiway_calls == 6 && a.metrics.leaf_multiway_operands == 4 * leaves + 2);
      CHECK(a.metrics.stored_leaf_set_nodes == leaves - 1 && a.metrics.leaf_multiway_new_branches == leaves - 1);
      CHECK(a.metrics.leaf_multiway_workspace_bytes > 0 && memory.scratch_current() == 0);
      CHECK(a.snapshot(forward, options, err)); CHECK(b.snapshot(backward, options, err));
      CHECK(equal_dump(forward, backward, err)); scientific_shape(forward, leaves, err);
    }
    // Fully owned snapshots remain exact after both sources and merge owners die.
    CHECK(equal_dump(forward, backward, err)); CHECK(validate_semantics(forward, options, err));
    CHECK(validate_semantics_dense(backward, options, err)); CHECK(memory.scratch_current() == 0);
  }
  CHECK(memory.current() == 0 && memory.scratch_current() == 0);
}

void invalid_clades(storage_backend backend, genome_mode mode, bool collisions) {
  for (unsigned failure = 0; failure < 2; ++failure) {
    memory_budget memory{uint64_t{16} << 20};
    {
      load_options options{.memory = &memory, .storage = backend, .genomes = mode, .force_hash_collisions = collisions};
      error err{}; graph g{}; CHECK(fanout(g, options, err, 9, false, failure == 0, failure == 1));
      const auto before = memory.current();
      CHECK(!validate_semantics(g, options, err)); CHECK(err.code == errc::invalid_graph);
      CHECK(!validate_semantics_dense(g, options, err)); CHECK(err.code == errc::invalid_graph);
      CHECK(memory.current() == before && memory.scratch_current() == 0);
      merge_dag merged{}; CHECK(merged.initialize(options, err));
      CHECK(!merged.add(g, err)); CHECK(err.code == errc::invalid_graph && !merged.usable());
      CHECK(!merged.add(g, err)); CHECK(!merged.usable()); CHECK(memory.scratch_current() == 0);
    }
    CHECK(memory.current() == 0);
  }
}

bool many_alternatives(graph& g, const load_options& options, error& err, uint64_t leaves) {
  constexpr uint64_t alternatives = 64, positions = 6;
  // All six-bit patterns occur once, hence 6 * 32 mutated positions total.
  const uint64_t edges = alternatives * (leaves + 1), mutations = 192 * (leaves + 1);
  if (!g.initialize({.nodes = 1 + alternatives + leaves, .edges = edges, .mutations = mutations,
                     .alleles = mutations, .strings = positions + leaves * 8, .samples = leaves}, options, err)) return false;
  for (uint64_t i = 0; i < positions; ++i) g.strings[i] = 'A';
  g.reference_sequence = {0, positions};
  for (uint64_t i = 0; i < leaves; ++i) {
    const auto begin = positions + i * 8;
    g.strings[begin] = 'l'; g.strings[begin+1] = 'e'; g.strings[begin+2] = 'a'; g.strings[begin+3] = 'f';
    for (uint64_t j = 0; j < 4; ++j) g.strings[begin+4+j] = uint8_t(i >> (8*j));
    auto& n = g.nodes[1+alternatives+i]; n.compat_sample_present = true; n.compat_sample = {begin,8};
    n.samples_begin = i; n.sample_count = 1; g.samples[i] = n.compat_sample;
  }
  for (uint64_t i = 0; i < g.nodes.size(); ++i) g.nodes[i].source_id = int64_t(70000 - i * 19);
  uint64_t written{}, changes{};
  auto edge = [&](uint64_t parent, uint64_t child, uint64_t clade, uint64_t mask, bool reverting) {
    auto& e = g.edges[written];
    e = {.source_id = int64_t(written), .parent = parent, .child = child, .clade = clade,
         .mutation_begin = changes, .weight = 1.0f};
    for (uint64_t bit = 0; bit < positions; ++bit) if ((mask >> bit) & 1) {
      g.mutations[changes] = {.position = int32_t(bit+1), .parent = reverting ? 1 : 0,
                              .alleles_begin = changes, .allele_count = 1};
      g.alleles[changes++] = reverting ? 0 : 1; ++e.mutation_count;
    }
    ++written;
  };
  for (uint64_t mask = 0; mask < alternatives; ++mask) {
    edge(0, mask+1, 0, mask, false);
    for (uint64_t i = 0; i < leaves; ++i) edge(mask+1, 1+alternatives+i, i, mask, true);
  }
  return written == edges && changes == mutations && finalize_graph(g, options, err);
}

void alternative_heavy_plans(storage_backend backend, genome_mode mode, bool collisions) {
  memory_budget memory{uint64_t{32} << 20};
  {
    load_options options{.memory = &memory, .storage = backend, .genomes = mode, .force_hash_collisions = collisions};
    error err{};
    for (uint64_t leaves = 1; leaves <= 2; ++leaves) {
      graph source{}; CHECK(many_alternatives(source, options, err, leaves));
      CHECK(source.nodes[source.root].outgoing_count == 64);
      validation_metrics stats{}; const auto before = memory.current();
      CHECK(validate_semantics(source, options, err, &stats)); CHECK(validate_semantics_dense(source, options, err));
      const uint64_t expected_workspace = leaves == 1 ? 0 : 2 * 64 * sizeof(uint64_t);
      CHECK(!stats.tree_fast_path && stats.leaf_multiway_calls == 65 && stats.leaf_multiway_operands == 64 * leaves + 1);
      CHECK(stats.leaf_multiway_workspace_bytes == expected_workspace && stats.leaf_set_nodes == leaves - 1);
      CHECK(memory.current() == before && memory.scratch_current() == 0);
      // The two-clade graph needs only 1 KiB of frontier, not 32 KiB for its
      // 64 alternatives. The exact persistent set block fits this bound too.
      memory_budget bounded{64 * 1024};
      CHECK(validate_semantics(source, {.memory = &bounded, .force_hash_collisions = collisions}, err));
      CHECK(bounded.current() == 0 && bounded.scratch_current() == 0);
      merge_dag merged{}; CHECK(merged.initialize(options, err)); CHECK(merged.add(source, err));
      CHECK(merged.metrics.leaf_multiway_workspace_bytes == expected_workspace);
      CHECK(merged.metrics.stored_leaf_set_nodes == leaves - 1);
      graph snapshot{}; CHECK(merged.snapshot(snapshot, options, err));
      CHECK(snapshot.nodes.size() == 65 + leaves && snapshot.edges.size() == 64 * (leaves + 1));
      CHECK(validate_semantics(snapshot, options, err)); CHECK(validate_semantics_dense(snapshot, options, err));
      bool seen[64]{}; uint64_t inner_count{}, leaf_count{};
      for (uint64_t i = 0; i < snapshot.nodes.size(); ++i) {
        const auto& n = snapshot.nodes[i]; auto cursor = snapshot.genome_storage.begin(n.genome);
        genome_entry value{}; uint64_t mask{};
        while (snapshot.genome_storage.next(cursor, value)) {
          CHECK(value.position >= 1 && value.position <= 6 && value.base == 1);
          if (value.position >= 1 && value.position <= 6) mask |= uint64_t{1} << (value.position - 1);
        }
        if (n.kind == node_kind::inner) { ++inner_count; CHECK(!seen[mask]); seen[mask] = true; CHECK(n.outgoing_count == leaves); }
        else if (n.kind == node_kind::leaf) { ++leaf_count; CHECK(mask == 0 && n.incoming_count == 64); }
        else CHECK(i == snapshot.root && n.outgoing_count == 64 && mask == 0);
      }
      CHECK(inner_count == 64 && leaf_count == leaves);
      for (bool present : seen) CHECK(present);
    }
  }
  CHECK(memory.current() == 0 && memory.scratch_current() == 0);
}

void budgets_and_universe(storage_backend backend) {
  memory_budget source_memory{uint64_t{32} << 20};
  load_options source{.memory = &source_memory}; error err{};
  graph first{}, renamed{}; CHECK(fanout(first, source, err, 257)); CHECK(fanout(renamed, source, err, 257, true));
  renamed.strings[renamed.nodes[3].compat_sample.offset] = 'x';
  const auto source_nodes = first.genome_storage.stored_nodes();
  {
    memory_budget limited{64 * 1024};
    load_options options{.memory = &limited, .storage = backend};
    CHECK(!validate_semantics(first, options, err)); CHECK(err.code == errc::resource_limit);
    CHECK(limited.current() == 0 && limited.scratch_current() == 0);
    CHECK(first.genome_storage.stored_nodes() == source_nodes);
  }
  memory_budget memory{uint64_t{32} << 20};
  {
    load_options options{.memory = &memory, .storage = backend}; merge_dag merged{};
    CHECK(merged.initialize(options, err)); CHECK(merged.add(first, err));
    CHECK(!merged.add(renamed, err)); CHECK(err.code == errc::unsupported && !merged.usable());
    CHECK(memory.scratch_current() == 0);
  }
  CHECK(memory.current() == 0);
}
} // namespace

int main() {
  for (auto backend : backends) {
    for (auto mode : modes) for (bool collisions : collision_modes) {
      canonical_and_lifetime(backend, mode, collisions); invalid_clades(backend, mode, collisions);
      alternative_heavy_plans(backend, mode, collisions);
    }
    budgets_and_universe(backend);
  }
  if (!failures) printf("multiway consumer integration tests passed\n");
  return failures ? 1 : 0;
}
