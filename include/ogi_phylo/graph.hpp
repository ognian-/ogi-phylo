#pragma once

#include <ogi_phylo/genome.hpp>
#include <ogi/coro/stop_token.hpp>

namespace ogi_phylo {

// Explicit borrowed context for a synthetic boundary UA. Sparse states retain
// the graph's ORIGINAL reference coordinates. The store outlives this call;
// finalization imports an independently owned root into the destination.
struct root_genome_boundary {
  const genome_store* storage{};
  genome_handle genome{};
};

struct load_options {
  memory_budget* memory{};
  storage_backend storage{storage_backend::chain};
  genome_mode genomes{genome_mode::shared};
  bool force_hash_collisions{};
  uint32_t workers{1};
  uint64_t max_record_bytes{uint64_t{64} << 20};
  uint64_t max_nodes{100000000};
  uint64_t max_edges{400000000};
  // Null preserves the ordinary reference-UA contract. A nonnull store fixes
  // UA to this exact genome, including when its handle is empty.
  root_genome_boundary root_boundary{};
  // Native MAT import alone may split a raw sibling-clade group whose distinct
  // full logical leaf-set classes are pairwise disjoint; equal alternatives
  // remain together. The independent repair meter
  // covers scans, exact set operations and conservative sort bounds; it is
  // not the RS search WORK allowance. No clade edits publish on failure.
  uint64_t max_native_clade_work{__UINT64_MAX__};
  ogi::stop_token native_clade_cancellation{};
};
struct text_ref { uint64_t offset{}; uint64_t size{}; };
enum class node_kind : uint8_t { ua, inner, leaf };
enum class source_format : uint8_t { native, usher, fasta_newick };
struct node {
  int64_t source_id{};
  node_kind kind{node_kind::inner};
  text_ref label{};
  text_ref compat_sample{};
  bool compat_sample_present{};
  uint64_t samples_begin{}, sample_count{};
  uint64_t annotations_begin{}, annotation_count{};
  uint64_t outgoing_begin{}, outgoing_count{};
  uint64_t incoming_begin{}, incoming_count{};
  genome_handle genome{};
};
struct edge {
  int64_t source_id{};
  uint64_t parent{}, child{}, clade{};
  uint64_t mutation_begin{}, mutation_count{};
  float weight{};
};
struct mutation {
  int32_t position{}, parent{}, reference{};
  bool has_reference{};
  uint64_t alleles_begin{}, allele_count{};
  text_ref chromosome{};
};
struct graph_plan {
  uint64_t nodes{}, edges{}, mutations{}, alleles{}, strings{}, samples{}, annotations{};
};

struct graph {
  // Pool precedes tables so every table is destroyed before its backing owner.
  storage_pool pool{};
  table<node> nodes{};
  table<edge> edges{};
  table<mutation> mutations{};
  table<int32_t> alleles{};
  table<uint8_t> strings{};
  table<text_ref> samples{}, annotations{};
  table<uint64_t> outgoing{}, incoming{}, topological{};
  genome_store genome_storage{};
  text_ref reference_id{}, reference_sequence{}, newick{};
  uint64_t root{__UINT64_MAX__};
  source_format format{source_format::native};
  graph_plan plan{};
  graph_metrics metrics{};
  memory_budget* memory{};
  bool finalized{};
  bool initialize(const graph_plan&, const load_options&, error&) noexcept;
  bool text_equal(text_ref, byte_view) const noexcept;
};

bool load_native(byte_view, const load_options&, graph&, error&) noexcept;
bool load_usher(byte_view, byte_view reference, const load_options&, graph&, error&) noexcept;
bool finalize_graph(graph&, const load_options&, error&) noexcept;
bool materialize_genome(const graph&, uint64_t node_id, buffer<genome_entry>&, error&) noexcept;
struct validation_metrics {
  bool tree_fast_path{};
  uint64_t nodes_checked{}, edges_checked{};
  uint64_t leaf_set_nodes{}, leaf_set_index_bytes{}, leaf_union_visits{};
  uint64_t leaf_multiway_calls{}, leaf_multiway_operands{}, leaf_multiway_node_visits{};
  uint64_t leaf_multiway_new_branches{}, leaf_multiway_workspace_bytes{};
  uint64_t genome_branch_visits{}, genome_leaf_visits{};
  uint64_t genome_shared_subtrees_skipped{}, genome_shared_entries_skipped{};
};
bool validate_genome_consistency(const graph&, const load_options&, error&) noexcept;
// Read-only exact validation, including adjacency/topological integrity. Tree
// inputs need no descendant sets; general DAGs use persistent runtime-leaf sets.
// Sample-name uniqueness is a separate merge/application policy, not this API.
bool validate_semantics(const graph&, const load_options&, error&, validation_metrics* = nullptr) noexcept;
// Independent bounded oracle retained for small tests, never an automatic
// large-input fallback. The explicit cap applies to its dense leaf-set matrix.
bool validate_semantics_dense(const graph&, const load_options&, error&,
                             uint64_t max_matrix_bytes = uint64_t{64} << 20) noexcept;
bool dump_graph(const graph&, int fd, error&) noexcept;

}  // namespace ogi_phylo
