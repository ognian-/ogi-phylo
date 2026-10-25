#pragma once

#include <ogi_phylo/sampling.hpp>

namespace ogi_phylo {

// Immutable projection, deliberately NOT a graph or a graph conversion. The
// source, its budget and every payload/genome owner MUST outlive this object and
// all consumers. Source mutation/reallocation while borrowed is forbidden.
// Only source IDs, source->view remapping and BFS adjacency are owned here.
// It is never mutated by Fitch/SPR. working_tree can explicitly initialize its
// own mutable topology from this view, borrowing only the immutable source.
// A complete independently owned graph still requires explicit materialization.
class sampled_tree_view {
  storage_pool pool_{}; // Declared before tables: backing dies last.
  table<uint64_t> nodes_{}, edges_{}, remap_{}, outgoing_{};
  const graph* source_{};
  memory_budget* memory_{};
  uint64_t node_count_{}, edge_count_{}, source_edges_{}, seed_{}, logical_id_{};
  graph_plan plan_{};
  sampling_metrics selection_{};
  bool ready_{}, minimum_policy_{};
  minimum_sampling_policy policy_{minimum_sampling_policy::local_edges};
  tree_sampling_domain domain_{tree_sampling_domain::all_local};
  mutation_record_root_policy root_policy_{mutation_record_root_policy::include_ua};
  friend class tree_sampler;
 public:
  sampled_tree_view() noexcept = default;
  sampled_tree_view(const sampled_tree_view&) = delete;
  sampled_tree_view& operator=(const sampled_tree_view&) = delete;
  bool usable() const noexcept { return ready_; }
  const graph* source() const noexcept { return source_; }
  memory_budget* memory() const noexcept { return memory_; }
  uint64_t node_count() const noexcept { return node_count_; }
  uint64_t edge_count() const noexcept { return edge_count_; }
  uint64_t root() const noexcept { return ready_ ? 0 : __UINT64_MAX__; }
  uint64_t seed() const noexcept { return seed_; }
  uint64_t logical_id() const noexcept { return logical_id_; }
  bool minimum_policy() const noexcept { return minimum_policy_; }
  minimum_sampling_policy sampling_policy() const noexcept { return policy_; }
  tree_sampling_domain sampling_domain() const noexcept { return domain_; }
  mutation_record_root_policy root_policy() const noexcept { return root_policy_; }
  // IDs and addresses are stable until destruction. As with graph tables,
  // callers must supply an in-range view node/edge ID.
  const uint64_t& source_node_id(uint64_t i) const noexcept { return nodes_[i]; }
  const uint64_t& source_edge_id(uint64_t i) const noexcept { return edges_[i]; }
  uint64_t outgoing_begin(uint64_t i) const noexcept { return outgoing_[i]; }
  uint64_t outgoing_count(uint64_t i) const noexcept { return outgoing_[i + 1] - outgoing_[i]; }
  uint64_t edge_parent(uint64_t i) const noexcept { return remap_[edge_payload(i).parent]; }
  uint64_t edge_child(uint64_t i) const noexcept { return remap_[edge_payload(i).child]; }
  const node& node_payload(uint64_t i) const noexcept { return source_->nodes[nodes_[i]]; }
  const edge& edge_payload(uint64_t i) const noexcept { return source_->edges[edges_[i]]; }
  graph_metrics pool_metrics() const noexcept { return pool_.metrics; }
};

// Complete deterministic read-only consumer of a previously verified sample:
// topology/provenance, selected node text/sample/annotations, edge float bits,
// mutation/chromosome/all alleles and ALL sparse genome entries. Signature is
// diagnostic, never a substitute for exact scientific validation. These calls
// allocate nothing and do not update borrowed source budgets/query counters.
bool consume_sample(const graph&, sampling_consumer_metrics&, error&) noexcept;
bool consume_sample(const sampled_tree_view&, sampling_consumer_metrics&, error&) noexcept;
// The same complete read-only traversal for an owned finalized DAG with
// nonnegative node/edge identities, without the sampled-tree shape restriction.
// Caller performs semantic validation;
// this consumer checks payload ranges and visits every node/edge/genome entry,
// but its diagnostic signature is not a substitute for scientific proof.
bool consume_graph(const graph&, sampling_consumer_metrics&, error&) noexcept;

// sample_view uses sampling_metrics.workspace_bytes for RETAINED logical
// topology bounds (4*source_nodes uint64 slots), unlike owned sampling's
// temporary selection workspace. Pool geometry/private budgets are separate.
// verify_view proves projection, exact keyed choices and all runtime leaves
// against the ONCE exactly validated immutable source; it does not rerun payload
// or genome semantics. Thus its genome counters and semantics_ns remain zero.
// A view stores its selection policy, never a minimum-plan pointer. Minimum
// replay also proves exact eligible ties, optional integer count prefixes and
// policy-selected root mutation-record minimum. The copied root policy binds
// include/exclude-UA eligibility even when the selected edges happen to agree.
// The dedicated edge-weight domain instead
// proves every clade-local tolerance tie and its keyed choice. Its sampled
// edge-weight sum may differ from the strict root minimum through nested ties.
// RF replay proves exact signed clade optima, keyed choices and the natural
// selected RF sum. Distinct minimum/maximum RF domains bind the objective.
// Both verification and materialization require the sampler's matching policy;
// ALL-uniform replay also requires its bound ALL count plan; edge-weight replay
// requires its dedicated weight plan, and RF replay its dedicated RF plan.
// all_local remains source-only. The view copies the objective domain, never
// a plan pointer. The view and plan need not
// survive an initialized working tree.
// The immutable source still outlives that working owner and all its queries.
// View root state is inherited from that source; load_options.root_boundary
// does not replace borrowed genomes. It applies to owned materialization only.
// materialize_view uses STORED choices, emits/finalizes an independent graph,
// and never mutates this view. Caller must run tree_sampler::verify on that
// graph before publication; the batch/session bridge always does so.

}  // namespace ogi_phylo
