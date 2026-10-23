#pragma once

#include <ogi_phylo/scored_spr.hpp>

namespace ogi_phylo {

class anchored_source;
class merge_dag;

// Source runtime IDs, never archival source_id values. Preparing through a
// merger additionally binds the destination owner; ordinary atlas handles may
// extract/verify but cannot be committed directly. Values do not move owners.
class anchor_handle {
  friend class anchored_source;
  friend class merge_dag;
  const anchored_source* source_{};
  const void* merge_owner_{};
  uint64_t generation_{}, source_node_{}, source_parent_{}, source_edge_{};
  uint64_t preorder_begin_{}, preorder_end_{};
 public:
  const anchored_source* source() const noexcept { return source_; }
  uint64_t generation() const noexcept { return generation_; }
  uint64_t source_node() const noexcept { return source_node_; }
  uint64_t source_parent() const noexcept { return source_parent_; }
  uint64_t source_edge() const noexcept { return source_edge_; }
  uint64_t preorder_begin() const noexcept { return preorder_begin_; }
  uint64_t preorder_end() const noexcept { return preorder_end_; }
};

struct anchored_source_metrics {
  uint64_t nodes{}, edges{}, leaves{}, index_bytes{};
  uint64_t validation_ns{}, plan_ns{}, total_ns{};
};
struct anchored_extraction_metrics {
  // Fragment counts INCLUDE its synthetic UA; source interval excludes it.
  uint64_t nodes{}, edges{}, leaves{}, workspace_bytes{}, payload_copied_bytes{};
  uint64_t plan_ns{}, emit_ns{}, finalize_ns{}, total_ns{};
};
struct anchored_clade_selection_report {
  bool attempted{}, selected{}, no_eligible{}, full_tree{};
  uint64_t eligible{}, total_weight{}, selected_weight{}, selected_mutations{}, selected_leaves{};
  uint64_t selected_node{__UINT64_MAX__}, selected_parent{}, selected_edge{}, ticket{};
  uint64_t initial_rng_state{}, final_rng_state{}, rng_draws{}, total_ns{};
  errc problem{errc::none}; uint64_t problem_offset{};
};
struct anchored_source_impl;
// One immutable eligible TREE and source generation. Source graph AND budgets
// outlive atlas, bound merger and active jobs. Global DFS/rank planning occurs
// once; subsequent extraction/verification uses fragment-sized scratch only.
class anchored_source {
  memory_budget* memory_{};
  anchored_source_impl* impl_{};
 public:
  anchored_source() noexcept = default;
  ~anchored_source();
  anchored_source(const anchored_source&) = delete;
  anchored_source& operator=(const anchored_source&) = delete;
  bool initialize(const graph&, uint64_t generation, const load_options&, error&) noexcept;
  const graph* source() const noexcept;
  memory_budget* memory() const noexcept { return memory_; }
  uint64_t generation() const noexcept;
  const anchored_source_metrics& metrics() const noexcept;
  // Includes singleton leaves, but never UA; caller chooses useful SPR clades.
  bool prepare_anchor(uint64_t source_node, anchor_handle&, error&) const noexcept;
  // Physical-node order; eligible non-UA inner nodes include the real root.
  // Exact checked weights are parent mutation-record count squared plus one.
  // Keyed SplitMix64/rejection CDF is independent of scheduling (not mt19937
  // bit parity). Empty/singleton candidate sets consume no draws. No member
  // array/allocation is needed; output anchor changes only on selected success.
  // Initial state is scored_spr_seed(seed,id); each draw adds the SplitMix64
  // golden increment before mixing. Reject below (-total_weight)%total_weight.
  bool select_clade(uint64_t seed, uint64_t logical_id, uint64_t min_leaves,
                     uint64_t max_leaves, anchor_handle&,
                     anchored_clade_selection_report&, error&) const noexcept;
  bool validate_anchor(const anchor_handle&, error&) const noexcept;
  uint64_t preorder_node(uint64_t rank) const noexcept;
  uint64_t preorder_rank(uint64_t source_node) const noexcept;
  uint64_t subtree_nodes(uint64_t source_node) const noexcept;
  uint64_t subtree_leaves(uint64_t source_node) const noexcept;
  // Borrowed seed for this synchronous call; fragment owns its imported copy.
  root_genome_boundary boundary(const anchor_handle&) const noexcept;
  // Fresh independent output. Node0 is synthetic boundary UA; nodes1..K follow
  // the complete source-clade DFS interval. Original reference coordinates and
  // real payloads remain; the incoming source edge becomes the sole UA clade0.
  bool extract(const anchor_handle&, graph&, const load_options&,
               anchored_extraction_metrics&, error&) const noexcept;
  // Exact unchanged extraction, not a predicate for reassigned/SPR variants.
  bool verify(const anchor_handle&, const graph&, const load_options&, error&) const noexcept;
};

enum class anchored_job_status { pending, running, succeeded, failed, cancelled };
// Extraction only: one fresh stable output/private budget. Atlas, source,
// anchor and every owning budget outlive the synchronous call/enclosing join.
// Repeated/overlapping anchors are permitted with distinct output owners.
struct anchored_extraction_job {
  uint64_t id{};
  const anchor_handle* anchor{};
  graph* output{};
  load_options options{}; // Fixed boundary comes only from the anchor.
  anchored_job_status status{anchored_job_status::pending};
  error problem{};
  bool attempted{}, extracted{}, verified{};
  anchored_extraction_metrics extraction{};
  uint64_t extract_ns{}, verification_ns{}, total_ns{};
};
struct anchored_extraction_batch_metrics {
  uint32_t workers_requested{}, workers_used{};
  uint64_t submitted{}, succeeded{}, failed{}, cancelled{}, aggregate_reserved_bytes{}, total_ns{};
  bool started{};
};
bool run_anchored_extraction(anchored_extraction_job&, ogi::stop_token = {}) noexcept;
namespace anchored_extraction_detail {
// Batch preflight changes no records, owners or source/atlas history. Admit
// controller CURRENT + distinct source/atlas budget CURRENT + private LIMITs.
bool check_jobs(const anchored_extraction_job*, size_t, memory_budget* controller,
                 uint64_t aggregate, uint64_t& admission, error&) noexcept;
}
struct anchored_job {
  uint64_t id{};
  const anchor_handle* anchor{};
  // Four fresh stable graphs with distinct PRIVATE budgets. Keep all budgets
  // and graph objects alive through join and subsequent proof/merge consumers.
  graph* fragment{};
  graph* normalized{};
  graph* snapshot{};
  graph* output{};
  load_options fragment_options{}, normalization_options{};
  scored_spr_options candidate_options{};
  scored_spr_proposal* proposals{};
  size_t proposal_capacity{};
  anchored_extraction_metrics extraction{};
  fitch_metrics normalization{};
  fitch_validation_metrics normalization_validation{};
  scored_spr_metrics candidate{};
  scored_spr_status candidate_status{scored_spr_status::pending};
  anchored_job_status status{anchored_job_status::pending};
  error problem{};
  uint64_t original_score{}, normalized_score{}, selected_score{};
  bool improved{}, selected_candidate{};
  // Successful best result (normalization wins ties); publish only if improved
  // against ORIGINAL fragment. All-exhausted can still normalize successfully.
  const graph* selected{};
  uint64_t extraction_ns{}, normalization_ns{}, total_ns{};
};
using anchored_batch_options = fitch_batch_options;
struct anchored_batch_metrics : fitch_batch_metrics {
  uint64_t improved{}, exhausted{};
};
// Distinct IDs, disjoint owners/log spans. Source/atlas/controller current
// charges count once; all four private LIMITS count per job. Caller reserves
// any external retained merge quota separately. Any error/cancellation blocks
// controller publication; successful siblings remain independently owned.
bool anchored_batch(const anchored_source&, anchored_job*, size_t,
                    const anchored_batch_options&, anchored_batch_metrics&, error&) noexcept;

}  // namespace ogi_phylo
