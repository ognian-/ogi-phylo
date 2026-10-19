#include "sampling_fixture.hpp"
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/input.hpp>
#include <signal.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace sampling_test;
namespace {
int failures{};
void check(bool value, int line) {
  if (!value) { printf("native view writer assertion failed at %d\n", line); ++failures; }
}
#define CHECK(expression) check(bool(expression), __LINE__)

uint64_t file_size(const char* path) {
  struct stat info{};
  return stat(path, &info) == 0 && info.st_size >= 0 ? uint64_t(info.st_size) : __UINT64_MAX__;
}
bool same_files(const char* a, const char* b) {
  auto* left = fopen(a, "rb"); auto* right = fopen(b, "rb");
  if (!left || !right) { if (left) fclose(left); if (right) fclose(right); return false; }
  bool same = true; uint8_t x[4096]{}, y[4096]{};
  for (;;) {
    const auto nx = fread(x, 1, sizeof(x), left), ny = fread(y, 1, sizeof(y), right);
    if (nx != ny || memcmp(x, y, nx)) { same = false; break; }
    if (!nx) break;
  }
  same = same && !ferror(left) && !ferror(right); fclose(left); fclose(right); return same;
}
void successful_metrics(const native_save_metrics& m, const char* path,
                        uint64_t nodes, uint64_t edges, uint64_t mutations, uint64_t alleles) {
  CHECK(m.nodes == nodes && m.edges == edges && m.mutations == mutations && m.alleles == alleles);
  CHECK(m.encoded_bytes == m.bytes_written && m.bytes_written == file_size(path));
  CHECK(m.bytes_written > 0 && m.write_calls > 0 && m.buffer_bytes == 65536);
  CHECK(m.scratch_charge_bytes == 65552 && m.allocations == 1 && m.tracked_copy_bytes == 0);
}
void exact_reload(const graph& owned, const char* path, const load_options& original_options) {
  memory_budget memory{uint64_t{32} << 20}; auto options = original_options; options.memory = &memory;
  error err{};
  {
    input_source input{}; graph loaded{};
    CHECK(input.open(path, {}, memory, err));
    CHECK(load_native(input.view(), options, loaded, err));
    CHECK(finalize_graph(loaded, options, err)); CHECK(validate_semantics(loaded, options, err));
    CHECK(loaded.nodes.size() == owned.nodes.size() && loaded.edges.size() == owned.edges.size());
    CHECK(loaded.mutations.size() == owned.mutations.size() && loaded.alleles.size() == owned.alleles.size());
    CHECK(same_text(owned, owned.reference_id, loaded, loaded.reference_id));
    CHECK(same_text(owned, owned.reference_sequence, loaded, loaded.reference_sequence));
    for (uint64_t i = 0; i < owned.nodes.size(); ++i) {
      CHECK(loaded.nodes[i].source_id == int64_t(i)); // The wire carries dense IDs, not provenance.
      CHECK(loaded.nodes[i].kind == owned.nodes[i].kind);
      if (owned.nodes[i].kind == node_kind::leaf)
        CHECK(same_text(owned, owned.nodes[i].compat_sample, loaded, loaded.nodes[i].compat_sample));
      int compared{};
      CHECK(owned.genome_storage.compare(owned.nodes[i].genome, loaded.genome_storage,
                                        loaded.nodes[i].genome, compared, err));
      CHECK(compared == 0);
    }
    for (uint64_t i = 0; i < owned.edges.size(); ++i) {
      const auto& a = owned.edges[i]; const auto& b = loaded.edges[i];
      CHECK(b.source_id == int64_t(i) && a.parent == b.parent && a.child == b.child && a.clade == b.clade);
      uint32_t x{}, y{}; memcpy(&x, &a.weight, sizeof(x)); memcpy(&y, &b.weight, sizeof(y)); CHECK(x == y);
      CHECK(a.mutation_count == b.mutation_count);
      for (uint64_t j = 0; j < a.mutation_count; ++j) {
        const auto& am = owned.mutations[a.mutation_begin + j];
        const auto& bm = loaded.mutations[b.mutation_begin + j];
        CHECK(am.position == bm.position && am.parent == bm.parent && am.allele_count == bm.allele_count);
        CHECK(same_text(owned, am.chromosome, loaded, bm.chromosome));
        for (uint64_t k = 0; k < am.allele_count; ++k)
          CHECK(owned.alleles[am.alleles_begin + k] == loaded.alleles[bm.alleles_begin + k]);
      }
    }
  }
  CHECK(memory.current() == 0 && memory.scratch_current() == 0);
}

void crossing(storage_backend source_pool, storage_backend view_pool,
              genome_mode source_mode, genome_mode owned_mode, bool reordered) {
  char directory[] = "/tmp/ogi-phylo-save-view-XXXXXX";
  CHECK(mkdtemp(directory) != nullptr);
  memory_budget source_memory{uint64_t{32} << 20}, view_memory{uint64_t{32} << 20};
  memory_budget owned_memory{uint64_t{32} << 20}, bridge_memory{uint64_t{32} << 20}, io{uint64_t{1} << 20};
  {
    load_options so{.memory = &source_memory, .storage = source_pool, .genomes = source_mode};
    load_options vo{.memory = &view_memory, .storage = view_pool};
    load_options oo{.memory = &owned_memory, .storage = source_pool, .genomes = owned_mode};
    auto bo = oo; bo.memory = &bridge_memory;
    graph source{}; error err{}; CHECK(fixture(source, so, err, reordered));
    // Exercise both compatibility-primary and first-alias primary projection.
    if (owned_mode == genome_mode::copied)
      source.nodes[runtime_node(6, reordered)].compat_sample_present = false;
    tree_sampler sampler{}; CHECK(sampler.initialize(source, so, err)); frozen_tables frozen{source};
    const uint64_t ids[]{0, 13, __UINT64_MAX__};
    for (const auto id : ids) {
      sampled_tree_view view{}; graph owned{}, bridge{}; sampling_metrics vm{}, om{}, bm{};
      CHECK(sampler.sample_view(1979, id, view, vo, vm, err)); CHECK(sampler.verify_view(view, vo, err));
      CHECK(sampler.sample(1979, id, owned, oo, om, err)); CHECK(sampler.verify(owned, oo, err));
      CHECK(sampler.materialize_view(view, bridge, bo, bm, err)); CHECK(sampler.verify(bridge, bo, err));
      const auto expected = oracle(source, 1979, id);
      for (uint64_t i = 0; i < expected.node_count; ++i) CHECK(view.source_node_id(i) == expected.nodes[i]);
      for (uint64_t i = 0; i < expected.edge_count; ++i) CHECK(view.source_edge_id(i) == expected.edges[i]);
      const auto* stable_node = &view.source_node_id(0); const auto* stable_payload = &view.node_payload(0);
      const auto view_live = view_memory.current(), view_allocations = view_memory.allocation_count();
      sampling_consumer_metrics before{}, after{}; CHECK(consume_sample(view, before, err));
      char direct[160]{}, materialized[160]{}, independent[160]{};
      snprintf(direct, sizeof(direct), "%s/direct-%llu.pb", directory, (unsigned long long)id);
      snprintf(materialized, sizeof(materialized), "%s/materialized-%llu.pb", directory, (unsigned long long)id);
      snprintf(independent, sizeof(independent), "%s/owned-%llu.pb", directory, (unsigned long long)id);
      native_save_metrics dm{}, bm_out{}, om_out{};
      CHECK(save_native(view, direct, io, err, dm));
      CHECK(save_native(bridge, materialized, io, err, bm_out));
      CHECK(save_native(owned, independent, io, err, om_out));
      successful_metrics(dm, direct, vm.selected_nodes, vm.selected_edges, vm.selected_mutations, vm.selected_alleles);
      successful_metrics(bm_out, materialized, vm.selected_nodes, vm.selected_edges, vm.selected_mutations, vm.selected_alleles);
      successful_metrics(om_out, independent, vm.selected_nodes, vm.selected_edges, vm.selected_mutations, vm.selected_alleles);
      CHECK(same_files(direct, materialized) && same_files(direct, independent));
      CHECK(dm.encoded_bytes == om_out.encoded_bytes && dm.write_calls == om_out.write_calls);
      exact_reload(owned, direct, oo);
      CHECK(consume_sample(view, after, err)); before.total_ns = after.total_ns = 0;
      CHECK(!memcmp(&before, &after, sizeof(before)));
      CHECK(&view.source_node_id(0) == stable_node && &view.node_payload(0) == stable_payload);
      CHECK(view_live == view_memory.current() && view_allocations == view_memory.allocation_count());
      CHECK(view_memory.tracked_copy_bytes() == 0 && frozen.unchanged(source));
      CHECK(io.current() == 0 && io.scratch_current() == 0 && io.tracked_copy_bytes() == 0);
      native_save_metrics duplicate{};
      CHECK(!save_native(view, direct, io, err, duplicate) && err.code == errc::io);
      CHECK(duplicate.bytes_written == 0 && duplicate.encoded_bytes == 0 && duplicate.allocations == 1);
      CHECK(same_files(direct, independent));
      CHECK(unlink(direct) == 0 && unlink(materialized) == 0 && unlink(independent) == 0);
    }
  }
  CHECK(source_memory.current() == 0 && view_memory.current() == 0 && owned_memory.current() == 0 && bridge_memory.current() == 0);
  CHECK(rmdir(directory) == 0);
}

void faults_and_caps() {
  char directory[] = "/tmp/ogi-phylo-save-view-faults-XXXXXX";
  CHECK(mkdtemp(directory) != nullptr);
  char path[160]{}; snprintf(path, sizeof(path), "%s/output.pb", directory);
  memory_budget sm{uint64_t{32} << 20}, vm{uint64_t{32} << 20}, io{uint64_t{1} << 20};
  load_options so{.memory = &sm}, vo{.memory = &vm}; graph source{}; error err{};
  CHECK(fixture(source, so, err)); tree_sampler sampler{}; CHECK(sampler.initialize(source, so, err));
  sampled_tree_view view{}; sampling_metrics selection{};
  CHECK(sampler.sample_view(1979, 13, view, vo, selection, err)); CHECK(sampler.verify_view(view, vo, err));
  frozen_tables frozen{source};
  sampled_tree_view blank{}; native_save_metrics m{.nodes = 999, .bytes_written = 999};
  CHECK(!save_native(blank, path, io, err, m) && err.code == errc::invalid_graph);
  CHECK(m.nodes == 0 && m.bytes_written == 0 && io.allocation_count() == 0 && access(path, F_OK) != 0);
  CHECK(!save_native(view, nullptr, io, err, m) && err.code == errc::invalid_graph);
  CHECK(!save_native(view, "", io, err, m) && err.code == errc::invalid_graph);
  CHECK(io.allocation_count() == 0);
  for (bool short_by_one : booleans) {
    memory_budget exact{65552 - uint64_t(short_by_one)};
    CHECK(save_native(view, path, exact, err, m) != short_by_one);
    if (short_by_one) {
      CHECK(err.code == errc::resource_limit && access(path, F_OK) != 0);
      CHECK(m.allocations == 0 && m.buffer_bytes == 0 && m.bytes_written == 0);
    } else {
      CHECK(exact.peak() == 65552 && exact.scratch_peak() == 65552);
      successful_metrics(m, path, selection.selected_nodes, selection.selected_edges,
                         selection.selected_mutations, selection.selected_alleles);
      CHECK(unlink(path) == 0);
    }
    CHECK(exact.current() == 0 && exact.scratch_current() == 0);
  }
  char missing[180]{}; snprintf(missing, sizeof(missing), "%s/missing/output.pb", directory);
  CHECK(!save_native(view, missing, io, err, m) && err.code == errc::io);
  CHECK(m.allocations == 1 && m.bytes_written == 0 && io.current() == 0);

  // Defensive streaming checks reject corrupted IDs/endpoints/ranges before
  // dereferencing them. This is not permission to mutate a live borrowed view.
  for (unsigned variant = 0; variant < 12; ++variant) {
    auto& edge = source.edges[view.source_edge_id(0)]; const auto saved_edge = edge;
    auto& mutation = source.mutations[edge.mutation_begin]; const auto saved_mutation = mutation;
    const auto saved_reference = source.reference_sequence;
    const auto saved_sample = source.nodes[8].compat_sample;
    const auto saved_finalized = source.finalized;
    auto& node_id = const_cast<uint64_t&>(view.source_node_id(0)); const auto saved_node = node_id;
    auto& edge_id = const_cast<uint64_t&>(view.source_edge_id(0)); const auto saved_id = edge_id;
    if (variant == 0) node_id = source.nodes.size();
    if (variant == 1) edge_id = source.edges.size();
    if (variant == 2) edge.parent = source.nodes.size();
    if (variant == 3) edge.child = source.nodes.size();
    if (variant == 4) edge.mutation_begin = source.mutations.size() + 1;
    if (variant == 5) mutation.alleles_begin = source.alleles.size() + 1;
    if (variant == 6) mutation.chromosome = {source.strings.size(), 1};
    if (variant == 7) edge.clade = __UINT64_MAX__;
    if (variant == 8) source.reference_sequence = {source.strings.size(), 1};
    if (variant == 9) source.nodes[8].compat_sample = {source.strings.size(), 1};
    if (variant == 10) source.finalized = false;
    if (variant == 11) {
      for (uint64_t candidate = 0; candidate < source.nodes.size(); ++candidate) {
        bool selected = false;
        for (uint64_t i = 0; i < view.node_count(); ++i) selected |= view.source_node_id(i) == candidate;
        if (!selected) { edge.parent = candidate; break; }
      }
    }
    CHECK(!save_native(view, path, io, err, m) && err.code == errc::invalid_graph);
    edge_id = saved_id; node_id = saved_node; edge = saved_edge; mutation = saved_mutation;
    source.reference_sequence = saved_reference;
    source.nodes[8].compat_sample = saved_sample; source.finalized = saved_finalized;
    if (access(path, F_OK) == 0) CHECK(unlink(path) == 0); // API deliberately leaves new partial files.
    CHECK(io.current() == 0 && io.scratch_current() == 0);
    CHECK(sampler.verify_view(view, vo, err)); CHECK(frozen.unchanged(source));
  }

  // Force a real short kernel write, then EFBIG, without a test hook in the
  // encoder. Restore process-wide limits/signal disposition before assertions.
  struct rlimit previous{}; CHECK(getrlimit(RLIMIT_FSIZE, &previous) == 0);
  auto limited = previous; limited.rlim_cur = 1;
  auto old_signal = signal(SIGXFSZ, SIG_IGN); CHECK(old_signal != SIG_ERR);
  const auto applied = setrlimit(RLIMIT_FSIZE, &limited) == 0;
  bool saved = true; native_save_metrics failed{};
  if (applied) saved = save_native(view, path, io, err, failed);
  const auto restored = setrlimit(RLIMIT_FSIZE, &previous) == 0;
  const auto signal_restored = signal(SIGXFSZ, old_signal) != SIG_ERR;
  CHECK(applied && restored && signal_restored && !saved && err.code == errc::io);
  CHECK(failed.bytes_written == 1 && failed.encoded_bytes > 1 && failed.write_calls == 2);
  CHECK(file_size(path) == 1 && io.current() == 0 && io.scratch_current() == 0);
  CHECK(unlink(path) == 0); CHECK(frozen.unchanged(source));
  CHECK(rmdir(directory) == 0);
}

void multi_buffer_and_singleton() {
  char directory[] = "/tmp/ogi-phylo-save-view-large-XXXXXX";
  CHECK(mkdtemp(directory) != nullptr);
  char direct[160]{}, owned_path[160]{};
  snprintf(direct, sizeof(direct), "%s/direct.pb", directory);
  snprintf(owned_path, sizeof(owned_path), "%s/owned.pb", directory);
  memory_budget sm{uint64_t{16} << 20}, vm{uint64_t{16} << 20}, io{uint64_t{1} << 20};
  load_options so{.memory = &sm}, vo{.memory = &vm}; graph source{}; error err{};
  constexpr uint64_t reference_bytes = 131079;
  CHECK(source.initialize({.nodes = 1, .strings = reference_bytes}, so, err));
  for (uint64_t i = 0; i < reference_bytes; ++i) source.strings[i] = 'A';
  source.reference_sequence = {0, reference_bytes}; CHECK(finalize_graph(source, so, err));
  tree_sampler sampler{}; CHECK(sampler.initialize(source, so, err)); sampled_tree_view view{}; sampling_metrics selection{};
  CHECK(sampler.sample_view(__UINT64_MAX__, __UINT64_MAX__, view, vo, selection, err));
  CHECK(sampler.verify_view(view, vo, err)); native_save_metrics m{};
  CHECK(save_native(view, direct, io, err, m)); CHECK(save_native(source, owned_path, io, err));
  successful_metrics(m, direct, 1, 0, 0, 0); CHECK(m.write_calls == 3 && same_files(direct, owned_path));
  CHECK(selection.rng_draws == 0 && vm.tracked_copy_bytes() == 0);
  CHECK(unlink(direct) == 0 && unlink(owned_path) == 0 && rmdir(directory) == 0);
}
} // namespace

int main() {
  for (auto source_pool : pools) for (auto view_pool : pools)
    for (auto source_mode : modes) for (auto owned_mode : modes) for (bool reordered : booleans)
      crossing(source_pool, view_pool, source_mode, owned_mode, reordered);
  faults_and_caps(); multi_buffer_and_singleton();
  if (!failures) printf("native sampled-view byte identity, borrowed payload, quotas and IO tests passed\n");
  return failures ? 1 : 0;
}
