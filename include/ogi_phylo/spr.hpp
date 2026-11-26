#pragma once

#include <ogi_phylo/graph.hpp>

namespace ogi_phylo {

inline constexpr uint64_t spr_no_id = __UINT64_MAX__;
enum class spr_trial_history : uint8_t { retain_history = 0, reuse_scratch = 1 };
struct spr_node {
  uint64_t source_node{spr_no_id};
  uint64_t parent_edge{spr_no_id}, first_child{spr_no_id}, last_child{spr_no_id}, child_count{};
  genome_handle genome{};
  node_kind kind{node_kind::inner};
  bool active{};
};
struct spr_edge {
  uint64_t parent{}, child{}, previous{spr_no_id}, next{spr_no_id};
  float weight{};
  bool active{};
};
struct spr_result {
  uint64_t src{}, dst{}, old_parent{}, old_destination_parent{}, new_parent{};
  uint64_t bridge_child{spr_no_id};
  uint64_t removed_edges[4]{}, new_edges[4]{};
  uint32_t removed_count{}, new_count{};
  bool suppressed{};
};
// Plans appended stable IDs, not net live-node growth: suppression still
// appends a graft, and failed staged edits can retain unpublished slots.
struct spr_capacity_plan { uint64_t additional_node_slots{}; };
struct spr_contraction_metrics {
  uint64_t work{},contracted{},child_edges_reparented{},total_ns{};
  bool completed{};
};
struct spr_metrics {
  uint64_t attempted{}, accepted{}, rejected{}, budget_failures{}, exhausted{};
  uint64_t local_checks{}, ancestor_steps{};
  uint64_t initial_nodes{}, initial_edges{}, live_nodes{}, live_edges{}, node_slots{}, edge_slots{};
  uint64_t apply_ns{}, snapshot_ns{}, validation_ns{}, verification_ns{};
  uint64_t planned_bytes{}, reserved_bytes{}, metadata_bytes{}, virtual_bytes{};
  uint64_t working_index_bytes{};
  uint64_t planned_additional_node_slots{}, inventory_growths{}, inventory_copied_bytes{};
  uint64_t genome_branch_visits{}, genome_leaf_visits{}, genome_shared_subtrees_skipped{}, genome_shared_entries_skipped{};
  // Attempted snapshot work survives failures, including fresh-output guard
  // rejections. Legacy snapshot_ns/combined genome work remain success-only.
  // Fixed phases exclude each other; finalize includes seed/common/rebuild work.
  uint64_t snapshot_calls{}, snapshot_failures{}, snapshot_attempt_ns{};
  uint64_t snapshot_mutation_count_ns{}, snapshot_emit_ns{}, snapshot_mutation_write_ns{}, snapshot_finalize_ns{};
  // Completed reconstruction and common structure of successful outputs only.
  uint64_t snapshot_genome_ns{}, snapshot_structure_ns{};
  // MAX actual simultaneously live remap/map payload, not historical sums.
  uint64_t snapshot_plan_bytes{};
  uint64_t snapshot_mutation_count_edges{}, snapshot_mutation_write_edges{}, snapshot_mutation_count{}, snapshot_mutation_write{};
  genome_work snapshot_mutation_count_work{}, snapshot_mutation_write_work{};
  // Existing owned-transfer semantics: SUM work, MAX historical/map bounds.
  // Failures count prepare/import errors, not subsequent finalization errors.
  // Inclusive transfer includes allocation/zeroing/import/assignment/cleanup;
  // planning is its subset. Seed checks are separate from reconstruction.
  uint64_t snapshot_transfer_calls{}, snapshot_transfer_failures{}, snapshot_transfer_roots{};
  uint64_t snapshot_transfer_source_branches{}, snapshot_transfer_map_slots{}, snapshot_transfer_map_bytes{};
  uint64_t snapshot_transfer_zeroed_bytes{}, snapshot_transfer_branches{}, snapshot_transfer_memo_hits{};
  uint64_t snapshot_transfer_intern_attempts{}, snapshot_transfer_intern_hits{}, snapshot_transfer_new_branches{};
  uint64_t snapshot_transfer_ns{}, snapshot_transfer_plan_ns{}, snapshot_seed_check_ns{};
  // LAST SUCCESS destination-only retained storage in either genome mode.
  uint64_t snapshot_output_genome_branches{}, snapshot_output_genome_branch_bytes{}, snapshot_output_genome_index_bytes{};
  // Legacy attempted/rejected/accepted include valid tentative publications;
  // score/search acceptance is represented by these explicit resolutions.
  uint64_t trial_started{}, trial_committed{}, trial_rolled_back{};
  uint64_t trial_begin_ns{}, trial_commit_ns{}, trial_rollback_ns{};
};
struct spr_impl;
struct grammar_production_arc;
class sampled_tree_view;
class anchor_handle;
class working_tree;

// Copied provenance, not a merge capability. All IDs refer to the frozen
// source graph's runtime tables; the interval excludes the synthetic UA.
struct spr_anchor_provenance {
  uint64_t generation{}, source_node{spr_no_id}, source_parent{spr_no_id}, source_edge{spr_no_id};
  uint64_t preorder_begin{}, preorder_end{};
};

// A copyable capability for one live owner's single outstanding trial. Copies
// do not own or resolve it. The owner must outlive every use; no destructor
// action or implicit commit occurs. A resolved token is stale, including after
// explicit scratch rollback reuses the discarded trial's physical IDs.
class spr_trial_token {
  friend class working_tree;
  const working_tree* owner_{};
  uint64_t sequence_{};
 public:
  spr_trial_token() noexcept = default;
};

// A serial mutable topology owner borrowing a frozen validated base graph. The
// base (including its genome store) must outlive this owner and all its queries.
// Graph initialization uses base runtime indices as original working IDs;
// view initialization uses dense view IDs. Appended IDs never recycle.
// Records keep their addresses, including tombstones, until owner destruction.
// Existing node genomes never change. A graft inherits its destination parent's
// genome at creation; changed edges receive unit weights, untouched weights stay.
class working_tree {
  memory_budget* memory_{};
  spr_impl* impl_{};
  bool apply_impl(uint64_t, uint64_t, spr_result&, spr_trial_token*, bool, error&) noexcept;
  bool stage_edit(spr_result&, spr_result&, uint64_t, const grammar_production_arc*, uint32_t,
                  spr_trial_token*, uint64_t, error&) noexcept;
 public:
  mutable spr_metrics metrics{};
  working_tree() noexcept = default;
  ~working_tree();
  working_tree(const working_tree&) = delete;
  working_tree& operator=(const working_tree&) = delete;
  // Leaves require unique nonempty explicit names: compatibility sample when
  // present, otherwise the first retained name. No CG-derived renaming/fallback.
  // Index capacity is reserved before initial IDs are filled. An exhausted
  // hint falls back to ordinary budgeted growth; edits may still allocate.
  // An explicit load_options boundary is checked once; snapshots derive it
  // from the frozen base UA and retain the original reference coordinates.
  bool initialize(const graph&, const load_options&, error&, const spr_capacity_plan& = {}) noexcept;
  // Independent topology fork, including inactive stable slots and live-ID
  // draw order. Borrows only the same frozen graph/genomes and fixed boundary;
  // the source WORK may retire immediately. No pending trial/token is copied.
  bool initialize(const working_tree&, const load_options&, error&, const spr_capacity_plan& = {}) noexcept;
  // Copy only the selected mutable topology, borrowing payloads/genomes from
  // the view's frozen source. The view, sampler and selection budget need not
  // survive this call; the source and its budget must outlive this owner.
  // Initial working IDs equal dense BFS view IDs, while source_node records
  // retain source runtime indices. A null boundary inherits the source UA;
  // an explicit boundary must equal it and cannot reseed borrowed genomes.
  // As with other view consumers, source mutation/reallocation is forbidden.
  bool initialize(const sampled_tree_view&, const load_options&, error&, const spr_capacity_plan& = {}) noexcept;
  // Borrow one complete clade from an already validated immutable atlas. Local
  // IDs are 0 for a payload-free synthetic UA and 1..K in source DFS order;
  // edge i-1 ends at local node i. The UA borrows the source attachment parent's
  // exact genome, including a nonreference or empty boundary. Null caller
  // boundary inherits it; an explicit boundary must compare equal, not reseed.
  // Only clade-sized topology/inventories are allocated, with no genome/text
  // copies or source-sized scratch. Atlas, handle and atlas budget may die
  // after this call; frozen source graph and its budget must outlive the owner.
  bool initialize(const anchor_handle&, const load_options&, error&, const spr_capacity_plan& = {}) noexcept;
  bool usable() const noexcept;
  // Frozen source is exposed only for a usable owner. The memory pointer is
  // latched when owner allocation begins (including a failed allocation), not
  // by earlier option/input validation. Neither accessor transfers ownership
  // or permits source mutation while working records borrow it.
  const graph* source() const noexcept;
  memory_budget* memory() const noexcept;
  // Authoritative frozen UA context, independent of resettable metrics and of
  // the original caller's seed owner. Null only when this owner is unusable.
  root_genome_boundary boundary() const noexcept;
  // Private copied attachment/interval identity, or null for ordinary/view
  // owners and unusable owners. It never grants add_anchored authority.
  const spr_anchor_provenance* anchor_provenance() const noexcept;
  uint64_t root() const noexcept;
  uint64_t tree_root() const noexcept;
  uint64_t node_slots() const noexcept;
  uint64_t edge_slots() const noexcept;
  // Authoritative active topology counts, independent of resettable public
  // metrics. Return zero for an unusable owner; use these for admission caps.
  uint64_t live_node_count() const noexcept;
  uint64_t live_edge_count() const noexcept;
  const spr_node& node_at(uint64_t) const noexcept;
  const spr_edge& edge_at(uint64_t) const noexcept;
  // Destination is the child endpoint of the regraft branch, not an adjacency
  // slot. Invalid/budget failures leave active topology and out unchanged; a
  // budget failure can retain inactive unpublished slots/capacity. Retry is safe.
  bool apply(uint64_t src, uint64_t destination_child, spr_result& out, error&) noexcept;
  // Committed regraft for random proposals. Also accepts binary siblings:
  // replace their parent with one new graft under its grandparent, preserving
  // topology while giving all three replacement edges unit weights. The graft
  // inherits its actual regraft parent's genome. Removed-parent destinations
  // remain invalid; ordinary apply/trials keep rejecting topology no-ops.
  bool apply_regraft(uint64_t src, uint64_t destination_child, spr_result& out, error&) noexcept;
  // Publish one reversible tentative topology. All fallible staging precedes
  // publication; failure leaves out/token and active topology unchanged, but
  // may retain unpublished stable slots. Queries (including validate, score,
  // snapshot and merging) observe the tentative topology while it is pending.
  // Ordinary apply/random_step and another trial reject without drawing RNG
  // or changing topology/metrics while a trial is pending. Trial resolutions
  // allocate nothing. Rollback restores exact preexisting records, weights,
  // adjacency and active-ID draw order; newly appended IDs remain inactive
  // tombstones and never recycle. Capacity hints must count ALL valid trials,
  // including trials later rolled back, not only committed search steps.
  bool begin_trial(uint64_t src, uint64_t destination_child, spr_result& out,
                   spr_trial_token&, error&) noexcept;
  // Compile and stage the current TREE's typed production edit. Trial token,
  // stable graft IDs and rollback/publication follow the same storage rules.
  bool begin_grammar_trial(uint64_t src, uint64_t destination_child, spr_result& out,
                           spr_trial_token&, error&) noexcept;
  // Topology-only contraction; caller owns any scientific zero-edge proof.
  // Observed/root/leaf nodes are excluded. Checks/work admission precede
  // allocation-free atomic splicing; children append in existing order and
  // stable slots never recycle. Retire scoring borrows before calling.
  bool contract_internal(uint64_t child,uint64_t max_work,spr_contraction_metrics&,
                         error&,ogi::stop_token = {}) noexcept;
  bool trial_pending() const noexcept;
  // Default, foreign, stale and already-resolved tokens fail without changing
  // records, metrics or the current pending trial. A copied live token works.
  bool commit_trial(const spr_trial_token&, error&) noexcept;
  bool rollback_trial(const spr_trial_token&, error&) noexcept;
  // Explicit scoring scratch resolution. First restore ordinary rollback's
  // exact baseline, then remove only this trial's appended graft/edge/index
  // tails. Their IDs may be reused; all tentative-node/edge borrows must have
  // ended before this call. Earlier record addresses and IDs stay fixed.
  // Allocated chunks are retained; token sequences never rewind. Failed begin
  // staging has no live token and can retain its actual unpublished tail.
  bool rollback_scratch_trial(const spr_trial_token&, error&) noexcept;
  // Draw ordered pairs from active IDs and reject invalid pairs. This
  // reproducible bounded rejection sampler is not a scored SPR search. State
  // advances for rejected proposals too; exhaustion does not change topology.
  bool random_step(uint64_t& state, uint64_t max_attempts, spr_result& out, error&) noexcept;
  // Identical active-ID draws/rejections to random_step, but publish one valid
  // pending trial rather than a permanent edit. Exhaustion is an error, never
  // a no-op candidate; invalid draws advance state and attempted/rejected work.
  bool random_trial(uint64_t& state, uint64_t max_attempts, spr_result& out,
                    spr_trial_token&, error&) noexcept;
  // Fresh outputs only. Snapshots own reference/text/payload/adjacency/genomes,
  // may outlive both owners, and use working IDs as source_id provenance.
  // Mutations are rebuilt from exact endpoint states, not transplanted records.
  // View initialization does not change snapshot ownership/cost: all base text
  // tables are copied, and shared transfer plans against the base store's full
  // retained history, not merely the selected node handles.
  bool snapshot(graph&, const load_options&, error&) const noexcept;
  bool validate(error&) const noexcept;
  // Exact complete topology, weights, samples/reference and ALL node genomes.
  // validate_semantics independently checks snapshot mutation transitions.
  bool verify_snapshot(const graph&, error&) const noexcept;
};

}  // namespace ogi_phylo
