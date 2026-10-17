#include <ogi_phylo/merge.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace {
int failures{};
constexpr storage_backend backends[]{storage_backend::chain, storage_backend::cdra};
constexpr genome_mode modes[]{genome_mode::copied, genome_mode::shared};
void check(bool value, int line) { if (!value) { printf("merge assertion failed at %d\n", line); ++failures; } }
#define CHECK(expression) check(bool(expression), __LINE__)

bool tree(graph& g, const load_options& options, error& err, bool alternate = false,
          float weight = 1, bool equal_sequences = false, char first_sample = 'a', char ref = 'A', bool reverse_names = false) {
  graph_plan plan{.nodes = 6, .edges = 5, .mutations = 4, .alleles = 4, .strings = 7, .samples = 3};
  if (!g.initialize(plan, options, err)) return false;
  for (uint64_t i = 0; i < 4; ++i) g.strings[i] = i ? 'A' : uint8_t(ref);
  g.reference_sequence = {0, 4};
  for (uint64_t i = 0; i < 6; ++i) g.nodes[i].source_id = int64_t(100 + i * 7);
  for (uint64_t i = 3; i < 6; ++i) {
    auto text = text_ref{4 + i - 3, 1};
    g.strings[text.offset] = uint8_t(first_sample + (reverse_names ? 5 - i : i - 3));
    g.nodes[i].samples_begin = i - 3; g.nodes[i].sample_count = 1;
    g.nodes[i].compat_sample_present = true; g.nodes[i].compat_sample = text;
    g.samples[i - 3] = text;
  }
  for (uint64_t i = 0; i < 4; ++i) {
    g.mutations[i] = {.position = i ? 2 : 1, .parent = 0, .alleles_begin = i, .allele_count = 1};
    g.alleles[i] = !i || equal_sequences ? 1 : int32_t(i);
  }
  auto outside = alternate ? uint64_t{4} : uint64_t{5};
  auto inside = alternate ? uint64_t{5} : uint64_t{4};
  g.edges[0] = {.parent = 0, .child = 1, .mutation_count = 1, .weight = weight};
  g.edges[1] = {.parent = 1, .child = 2, .weight = weight};
  g.edges[2] = {.parent = 1, .child = outside, .clade = 1, .mutation_begin = outside - 2, .mutation_count = 1, .weight = weight};
  g.edges[3] = {.parent = 2, .child = 3, .mutation_begin = 1, .mutation_count = 1, .weight = weight};
  g.edges[4] = {.parent = 2, .child = inside, .clade = 1, .mutation_begin = inside - 2, .mutation_count = 1, .weight = weight};
  return finalize_graph(g, options, err);
}

// All alternatives have the same two samples, but distinct inherited states.
// Descendants revert those states, so leaves can be shared across all paths.
bool alternatives(graph& g, const load_options& options, error& err, uint64_t width) {
  uint64_t changes{};
  for (uint64_t mask = 1; mask <= width; ++mask) changes += uint64_t(__builtin_popcountll(mask)) * 3;
  graph_plan plan{.nodes = width + 3, .edges = width * 3, .mutations = changes,
                  .alleles = changes, .strings = 14, .samples = 2};
  if (!g.initialize(plan, options, err)) return false;
  for (uint64_t i = 0; i < 12; ++i) g.strings[i] = 'A';
  g.strings[12] = 'a'; g.strings[13] = 'b'; g.reference_sequence = {0, 12};
  for (uint64_t i = 0; i < g.nodes.size(); ++i) g.nodes[i].source_id = int64_t(i);
  for (uint64_t i = 0; i < 2; ++i) {
    auto& n = g.nodes[width + 1 + i];
    n.samples_begin = i; n.sample_count = 1; n.compat_sample_present = true;
    n.compat_sample = {12 + i, 1}; g.samples[i] = n.compat_sample;
  }
  uint64_t mutation{};
  for (uint64_t mask = 1; mask <= width; ++mask) {
    for (uint64_t part = 0; part < 3; ++part) {
      auto edge_id = (mask - 1) * 3 + part;
      auto& e = g.edges[edge_id];
      e = {.source_id = int64_t(edge_id), .parent = part ? mask : 0,
            .child = part ? width + part : mask, .clade = part == 2 ? uint64_t{1} : uint64_t{0},
            .mutation_begin = mutation, .weight = 1};
      for (uint64_t bit = 0; bit < 12; ++bit) if ((mask >> bit) & 1) {
        g.mutations[mutation] = {.position = int32_t(bit + 1), .parent = part ? 1 : 0,
                                  .alleles_begin = mutation, .allele_count = 1};
        g.alleles[mutation++] = part ? 0 : 1; ++e.mutation_count;
      }
    }
  }
  return finalize_graph(g, options, err);
}

bool same_snapshot(const graph& a, const graph& b, memory_budget& memory) {
  if (a.nodes.size() != b.nodes.size() || a.edges.size() != b.edges.size() ||
      a.reference_sequence.size != b.reference_sequence.size) return false;
  buffer<genome_entry> ga{memory}, gb{memory}; error err{};
  for (uint64_t i = 0; i < a.nodes.size(); ++i) {
    const auto& x = a.nodes[i]; const auto& y = b.nodes[i];
    if (x.kind != y.kind || x.compat_sample.size != y.compat_sample.size) return false;
    for (uint64_t j = 0; j < x.compat_sample.size; ++j)
      if (a.strings[x.compat_sample.offset + j] != b.strings[y.compat_sample.offset + j]) return false;
    if (!materialize_genome(a, i, ga, err) || !materialize_genome(b, i, gb, err) || ga.size() != gb.size()) return false;
    for (size_t j = 0; j < ga.size(); ++j)
      if (ga[j].position != gb[j].position || ga[j].base != gb[j].base) return false;
  }
  for (uint64_t i = 0; i < a.edges.size(); ++i) {
    const auto& x = a.edges[i]; const auto& y = b.edges[i];
    if (x.parent != y.parent || x.child != y.child || x.clade != y.clade ||
        x.weight != y.weight || x.mutation_count != y.mutation_count) return false;
    for (uint64_t j = 0; j < x.mutation_count; ++j) {
      const auto& p = a.mutations[x.mutation_begin + j]; const auto& q = b.mutations[y.mutation_begin + j];
      if (p.position != q.position || p.parent != q.parent || p.allele_count != 1 || q.allele_count != 1 ||
          a.alleles[p.alleles_begin] != b.alleles[q.alleles_begin]) return false;
    }
  }
  return true;
}

void merge_roundtrip(storage_backend backend, genome_mode mode, bool collisions) {
  memory_budget memory{uint64_t{256} << 20};
  {
    load_options options{.memory = &memory, .storage = backend, .genomes = mode,
                          .force_hash_collisions = collisions};
    error err{}; graph a{}, b{};
    CHECK(tree(a, options, err, false, .8f)); CHECK(tree(b, options, err, true, .4f));
    merge_dag forward{}, reverse{};
    CHECK(forward.initialize(options, err)); CHECK(reverse.initialize(options, err));
    CHECK(forward.add(a, err));
    graph first{}; CHECK(forward.snapshot(first, options, err));
    CHECK(first.nodes.size() == 6 && first.edges.size() == 5);
    CHECK(validate_semantics(first, options, err));
    // These two internal nodes share one genome. Identity comparisons and
    // unique canonical partitions make constructing either key rank useless.
    CHECK(forward.metrics.snapshot_genome_key_references == 2 && forward.metrics.snapshot_genome_key_eligible_references == 2);
    CHECK(forward.metrics.snapshot_genome_key_selected_keys == 0 && forward.metrics.snapshot_genome_key_comparisons == 0);
    CHECK(forward.metrics.snapshot_partition_key_selected_keys == 0 && forward.metrics.snapshot_partition_key_comparisons == 0);
    CHECK(forward.metrics.snapshot_genome_cached_comparisons == 0 && forward.metrics.snapshot_key_plan_bytes == 2 * sizeof(uint64_t));
    CHECK(forward.metrics.snapshot_sort_calls == 1 && forward.metrics.snapshot_sort_passes == 1 &&
          forward.metrics.snapshot_sort_comparisons == 1);
    CHECK(forward.metrics.snapshot_sort_primary_writes == 2 && forward.metrics.snapshot_sort_auxiliary_writes == 2 &&
          forward.metrics.snapshot_sort_copyback_writes == 2 && forward.metrics.snapshot_sort_workspace_bytes == 2 * sizeof(uint64_t));
    CHECK(forward.add(b, err)); CHECK(forward.add(a, err));
    CHECK(reverse.add(b, err)); CHECK(reverse.add(a, err));
    graph x{}, y{}, repeated{};
    CHECK(forward.snapshot(x, options, err)); CHECK(reverse.snapshot(y, options, err));
    CHECK(forward.snapshot(repeated, options, err));
    CHECK(validate_semantics(x, options, err)); CHECK(validate_semantics(y, options, err));
    CHECK(x.nodes.size() == 8 && x.edges.size() == 10);
    CHECK(same_snapshot(x, y, memory)); CHECK(same_snapshot(x, repeated, memory));
    CHECK(forward.metrics.graphs_added == 3 && forward.metrics.unique_strings == 3);
    CHECK(forward.metrics.duplicate_nodes > 0 && forward.metrics.duplicate_edges > 0);
    CHECK(forward.metrics.index_bytes > 0);
    CHECK(forward.metrics.snapshot_clade_assignments == first.edges.size() + x.edges.size() + repeated.edges.size());
    CHECK(forward.metrics.logical_leaf_memberships >= 3);
    CHECK(forward.metrics.stored_leaf_set_nodes > 0 && forward.metrics.leaf_multiway_node_visits > 0);
    CHECK(forward.metrics.leaf_union_calls == 0 && forward.metrics.leaf_union_visits == 0);
    CHECK(forward.metrics.leaf_multiway_calls > 0 && forward.metrics.leaf_multiway_operands > 0 &&
          forward.metrics.leaf_multiway_new_branches > 0 && forward.metrics.leaf_multiway_workspace_bytes > 0);
    // Previously published snapshots remain independent after further adds.
    CHECK(first.nodes.size() == 6 && first.edges.size() == 5);
    CHECK(validate_semantics(first, options, err));
  }
  CHECK(memory.current() == 0);
}

void lexical_ranks(storage_backend backend, bool collisions) {
  memory_budget memory{uint64_t{64} << 20};
  {
    load_options options{.memory = &memory, .storage = backend, .force_hash_collisions = collisions};
    error err{}; graph a{}, b{};
    CHECK(tree(a, options, err, false, 1, true));
    CHECK(tree(b, options, err, true, 1, true, 'a', 'A', true));
    merge_dag first{}, reversed{};
    CHECK(first.initialize(options, err)); CHECK(reversed.initialize(options, err));
    CHECK(first.add(a, err)); CHECK(first.add(b, err));
    CHECK(reversed.add(b, err)); CHECK(reversed.add(a, err));
    graph x{}, y{};
    CHECK(first.snapshot(x, options, err)); CHECK(reversed.snapshot(y, options, err));
    CHECK(same_snapshot(x, y, memory));
    CHECK(validate_semantics(x, options, err)); CHECK(validate_semantics(y, options, err));
    CHECK(memory.scratch_current() == 0);
    CHECK(memory.scratch_peak() > 0 && memory.scratch_peak() <= memory.peak());
  }
  CHECK(memory.current() == 0 && memory.scratch_current() == 0);
}

void scratch_accounting() {
  memory_budget memory{4096}; error err{};
  {
    buffer<uint8_t> scratch{memory, true};
    CHECK(scratch.reserve(100, err));
    CHECK(memory.scratch_current() == 116);
    CHECK(scratch.reserve(200, err));
    CHECK(memory.scratch_current() == 216 && memory.scratch_peak() == 332);
    buffer<uint8_t> owned{memory}; CHECK(owned.reserve(100, err));
    owned = static_cast<buffer<uint8_t>&&>(scratch);
    CHECK(memory.scratch_current() == 216);
    CHECK(owned.reserve(300, err));
    CHECK(memory.scratch_current() == 316 && memory.scratch_peak() == 532);
    CHECK(!owned.reserve(8192, err));
    CHECK(memory.scratch_current() == 316);
  }
  CHECK(memory.current() == 0 && memory.scratch_current() == 0);
}

void ownership_growth(storage_backend backend) {
  memory_budget memory{uint64_t{256} << 20};
  {
    load_options options{.memory = &memory, .storage = backend}; error err{}; merge_dag merged{};
    CHECK(merged.initialize(options, err));
    {
      graph first{}; CHECK(alternatives(first, options, err, 1)); CHECK(merged.add(first, err));
    }
    const auto* old_node = &merged.node_at(1); const auto* old_edge = &merged.edge_at(0);
    auto node_sample = old_node->sample; auto child = old_edge->child;
    {
      graph larger{}; CHECK(alternatives(larger, options, err, 1100)); CHECK(merged.add(larger, err));
    }
    CHECK(merged.node_count() == 1103 && merged.edge_count() == 3300);
    CHECK(old_node == &merged.node_at(1) && old_edge == &merged.edge_at(0));
    CHECK(old_node->sample == node_sample && old_edge->child == child);
    graph snapshot{}; CHECK(merged.snapshot(snapshot, options, err));
    CHECK(snapshot.nodes.size() == 1103 && snapshot.edges.size() == 3300);
    CHECK(validate_semantics(snapshot, options, err));
  }
  CHECK(memory.current() == 0);
}

void duplicate_minimum_and_identity(storage_backend backend) {
  memory_budget memory{uint64_t{64} << 20};
  {
    load_options options{.memory = &memory, .storage = backend}; error err{};
    graph a{}, b{}; CHECK(tree(a, options, err, false, .9f, true)); CHECK(tree(b, options, err, false, .2f, true));
    merge_dag merged{}; CHECK(merged.initialize(options, err)); CHECK(merged.add(a, err)); CHECK(merged.add(b, err));
    CHECK(merged.node_count() == 6 && merged.edge_count() == 5);
    graph snapshot{}; CHECK(merged.snapshot(snapshot, options, err)); CHECK(validate_semantics(snapshot, options, err));
    uint64_t leaves{};
    for (uint64_t i = 0; i < snapshot.nodes.size(); ++i) if (snapshot.nodes[i].kind == node_kind::leaf) ++leaves;
    CHECK(leaves == 3);
    for (uint64_t i = 0; i < snapshot.edges.size(); ++i) CHECK(snapshot.edges[i].weight == .2f);
  }
  CHECK(memory.current() == 0);
}

void rejection_cases(storage_backend backend) {
  for (unsigned which = 0; which < 5; ++which) {
    memory_budget memory{uint64_t{64} << 20};
    {
      load_options options{.memory = &memory, .storage = backend}; error err{};
      graph a{}, b{}; CHECK(tree(a, options, err));
      CHECK(tree(b, options, err, false, 1, false, which == 2 ? 'x' : 'a', which == 1 ? 'C' : 'A'));
      if (which == 0) b.alleles[1] = 2; // Same sample, different sequence.
      if (which == 3) { uint32_t bits = 0x7fc00000U; memcpy(&b.edges[0].weight, &bits, sizeof(bits)); }
      if (which == 4) b.finalized = false;
      merge_dag merged{}; CHECK(merged.initialize(options, err)); CHECK(merged.add(a, err));
      CHECK(!merged.add(b, err)); CHECK(!merged.usable());
      CHECK(err.code == (which == 2 ? errc::unsupported : errc::invalid_graph));
      graph result{}; CHECK(!merged.snapshot(result, options, err)); CHECK(!merged.add(a, err));
    }
    CHECK(memory.current() == 0);
  }
  for (unsigned which = 0; which < 2; ++which) {
    memory_budget memory{uint64_t{64} << 20};
    {
      load_options options{.memory = &memory, .storage = backend}; error err{}; graph input{};
      CHECK(alternatives(input, options, err, 2));
      if (!which) input.alleles[input.edges[4].mutation_begin] = 1;
      else input.edges[3].clade = 1;
      merge_dag merged{}; CHECK(merged.initialize(options, err)); CHECK(!merged.add(input, err));
      CHECK(err.code == errc::invalid_graph && !merged.usable());
    }
    CHECK(memory.current() == 0);
  }
}

void limits() {
  memory_budget source_memory{uint64_t{64} << 20}; load_options source_options{.memory = &source_memory};
  graph source{}; error err{}; CHECK(alternatives(source, source_options, err, 1100));
  for (auto backend : backends) {
    memory_budget limited{uint64_t{256} << 10};
    {
      load_options options{.memory = &limited, .storage = backend}; merge_dag merged{};
      bool initialized = merged.initialize(options, err);
      if (initialized) { CHECK(!merged.add(source, err)); CHECK(!merged.usable()); }
      CHECK(err.code == errc::resource_limit);
    }
    CHECK(limited.current() == 0);
  }
}

void unary_degeneracy(storage_backend backend) {
  memory_budget memory{uint64_t{64} << 20};
  {
    load_options options{.memory = &memory, .storage = backend}; error err{}; graph source{};
    graph_plan plan{.nodes = 6, .edges = 5, .strings = 6, .samples = 2};
    CHECK(source.initialize(plan, options, err));
    for (uint64_t i = 0; i < 4; ++i) source.strings[i] = 'A';
    source.strings[4] = 'a'; source.strings[5] = 'b'; source.reference_sequence = {0, 4};
    for (uint64_t i = 0; i < 6; ++i) source.nodes[i].source_id = int64_t(i);
    for (uint64_t i = 0; i < 3; ++i) source.edges[i] = {.parent = i, .child = i + 1};
    source.edges[3] = {.parent = 3, .child = 4};
    source.edges[4] = {.parent = 3, .child = 5, .clade = 1};
    for (uint64_t i = 0; i < 2; ++i) {
      auto& n = source.nodes[4 + i]; n.samples_begin = i; n.sample_count = 1;
      n.compat_sample_present = true; n.compat_sample = {4 + i, 1}; source.samples[i] = n.compat_sample;
    }
    CHECK(finalize_graph(source, options, err)); CHECK(validate_semantics(source, options, err));
    merge_dag merged{}; CHECK(merged.initialize(options, err)); CHECK(!merged.add(source, err));
    CHECK(err.code == errc::unsupported && !merged.usable());
  }
  CHECK(memory.current() == 0);
}

void signed_zero_ties() {
  memory_budget memory{uint64_t{64} << 20};
  {
    load_options options{.memory = &memory}; error err{}; graph positive{}, negative{};
    CHECK(tree(positive, options, err, false, 0.0f)); CHECK(tree(negative, options, err, false, -0.0f));
    merge_dag a{}, b{}; CHECK(a.initialize(options, err)); CHECK(b.initialize(options, err));
    CHECK(a.add(positive, err)); CHECK(a.add(negative, err));
    CHECK(b.add(negative, err)); CHECK(b.add(positive, err));
    graph x{}, y{}; CHECK(a.snapshot(x, options, err)); CHECK(b.snapshot(y, options, err));
    for (uint64_t i = 0; i < x.edges.size(); ++i) {
      uint32_t first{}, second{};
      memcpy(&first, &x.edges[i].weight, sizeof(first)); memcpy(&second, &y.edges[i].weight, sizeof(second));
      CHECK(first == 0 && second == 0x80000000U);
    }
  }
  CHECK(memory.current() == 0);
}

void snapshot_failure(storage_backend backend) {
  memory_budget memory{uint64_t{64} << 20};
  {
    load_options options{.memory = &memory, .storage = backend}; error err{}; merge_dag merged{};
    CHECK(merged.initialize(options, err)); CHECK(merged.usable());
    CHECK(!merged.initialize(options, err)); CHECK(merged.usable());
    { graph empty{}; CHECK(!merged.snapshot(empty, options, err)); CHECK(merged.usable()); }
    graph source{}; CHECK(tree(source, options, err)); CHECK(merged.add(source, err));
    graph previous{}; CHECK(merged.snapshot(previous, options, err));
    memory_budget limited{1024};
    {
      load_options bounded{.memory = &limited, .storage = backend}; graph failed{};
      CHECK(!merged.snapshot(failed, bounded, err)); CHECK(err.code == errc::resource_limit);
      CHECK(merged.usable());
    }
    CHECK(limited.current() == 0);
    graph fresh{}; CHECK(merged.snapshot(fresh, options, err));
    CHECK(same_snapshot(previous, fresh, memory));
    CHECK(!merged.snapshot(previous, options, err)); CHECK(err.code == errc::invalid_graph);
    CHECK(merged.usable()); CHECK(validate_semantics(previous, options, err));
  }
  CHECK(memory.current() == 0);
}

bool unary_history(graph& source, const load_options& options, error& err, bool reverse, bool repeated) {
  uint64_t branch = repeated ? 4 : 3;
  graph_plan plan{.nodes = branch + 3, .edges = branch + 2, .mutations = 3,
                  .alleles = 3, .strings = 6, .samples = 2};
  if (!source.initialize(plan, options, err)) return false;
  for (uint64_t i = 0; i < 4; ++i) source.strings[i] = 'A';
  source.strings[4] = 'a'; source.strings[5] = 'b'; source.reference_sequence = {0, 4};
  for (uint64_t i = 0; i < source.nodes.size(); ++i) source.nodes[i].source_id = int64_t(i);
  int32_t first = reverse ? 2 : 1, second = reverse ? 1 : 2;
  for (uint64_t i = 0; i < 3; ++i) {
    source.mutations[i] = {.position = 1, .parent = !i ? 0 : i == 1 ? first : second,
                            .alleles_begin = i, .allele_count = 1};
    source.alleles[i] = !i ? first : i == 1 ? second : repeated ? first : 0;
  }
  for (uint64_t i = 0; i < branch; ++i)
    source.edges[i] = {.parent = i, .child = i + 1, .mutation_begin = i,
                        .mutation_count = i < 3 ? uint64_t{1} : uint64_t{0}};
  source.edges[branch] = {.parent = branch, .child = branch + 1};
  source.edges[branch + 1] = {.parent = branch, .child = branch + 2, .clade = 1};
  for (uint64_t i = 0; i < 2; ++i) {
    auto& n = source.nodes[branch + 1 + i]; n.samples_begin = i; n.sample_count = 1;
    n.compat_sample_present = true; n.compat_sample = {4 + i, 1}; source.samples[i] = n.compat_sample;
  }
  return finalize_graph(source, options, err);
}

void canonical_cycles(storage_backend backend) {
  memory_budget memory{uint64_t{64} << 20};
  {
    load_options options{.memory = &memory, .storage = backend}; error err{};
    graph repeated{}; CHECK(unary_history(repeated, options, err, false, true));
    CHECK(validate_semantics(repeated, options, err));
    merge_dag alone{}; CHECK(alone.initialize(options, err)); CHECK(!alone.add(repeated, err));
    CHECK(err.code == errc::unsupported && !alone.usable());
    graph a{}, b{}; CHECK(unary_history(a, options, err, false, false)); CHECK(unary_history(b, options, err, true, false));
    CHECK(validate_semantics(a, options, err)); CHECK(validate_semantics(b, options, err));
    merge_dag combined{}; CHECK(combined.initialize(options, err)); CHECK(combined.add(a, err));
    graph previous{}; CHECK(combined.snapshot(previous, options, err));
    CHECK(!combined.add(b, err)); CHECK(err.code == errc::unsupported && !combined.usable());
    graph invalid{}; CHECK(!combined.snapshot(invalid, options, err));
    CHECK(validate_semantics(previous, options, err));
  }
  CHECK(memory.current() == 0);
}

void snapshot_outlives_owner(storage_backend backend) {
  memory_budget memory{uint64_t{64} << 20};
  {
    load_options options{.memory = &memory, .storage = backend}; error err{}; graph snapshot{};
    {
      merge_dag merged{}; CHECK(merged.initialize(options, err));
      {
        graph source{}; CHECK(tree(source, options, err)); CHECK(merged.add(source, err));
      }
      CHECK(merged.snapshot(snapshot, options, err));
    }
    // Neither the imported payload owner nor the canonical merge owner remains.
    CHECK(snapshot.nodes.size() == 6 && snapshot.edges.size() == 5);
    CHECK(validate_semantics(snapshot, options, err));
    buffer<genome_entry> entries{memory}; uint64_t leaves{};
    for (uint64_t i = 0; i < snapshot.nodes.size(); ++i) if (snapshot.nodes[i].kind == node_kind::leaf) {
      ++leaves; CHECK(materialize_genome(snapshot, i, entries, err));
      CHECK(entries.size() == 2);
      if (entries.size() == 2) CHECK(entries[0].position == 1 && entries[0].base == 1 && entries[1].position == 2);
    }
    CHECK(leaves == 3);
    auto* output = tmpfile(); CHECK(output != nullptr);
    if (output) {
      CHECK(dump_graph(snapshot, fileno(output), err));
      CHECK(fseek(output, 0, SEEK_END) == 0); CHECK(ftell(output) > 0); CHECK(fclose(output) == 0);
    }
  }
  CHECK(memory.current() == 0);
}
}  // namespace

int main() {
  scratch_accounting();
  for (auto backend : backends) {
    lexical_ranks(backend, false); lexical_ranks(backend, true);
    for (auto mode : modes) {
      merge_roundtrip(backend, mode, false); merge_roundtrip(backend, mode, true);
    }
    ownership_growth(backend); duplicate_minimum_and_identity(backend); rejection_cases(backend); unary_degeneracy(backend);
    snapshot_failure(backend);
    canonical_cycles(backend);
    snapshot_outlives_owner(backend);
  }
  limits(); signed_zero_ties();
  if (!failures) printf("merge tests passed\n");
  return failures ? 1 : 0;
}
