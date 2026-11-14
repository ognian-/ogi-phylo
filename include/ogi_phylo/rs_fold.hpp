#pragma once

#include <ogi_phylo/rs_tree.hpp>
#include <ogi_phylo/leaf_set.hpp>
#include <ogi/coro/stop_token.hpp>
#include <ogi/intrusive_owner.hpp>

namespace ogi_phylo {
namespace rs_locus_trajectory_detail {struct access;}
struct rs_local_scaffold_access;
namespace rs_checkpoint_detail {struct access;struct source_objective;}
namespace rs_local_spr_session_detail {struct access;}
namespace rs_chart_session_detail {struct core;struct batch;}
namespace rs_chart_execution_detail {struct lane;}
namespace rs_chart_builder_detail {struct version;}
class rs_chart_builder;
// Construction provenance, separate from the shared binary objective.
enum class rs_normalization : uint8_t { lexical_left_comb, input_order_left_comb, explicit_binary };
namespace rs_envelope_detail {struct query;struct meter;struct message;struct cost_row;}
namespace rs_materialize_detail {struct tree;}
struct rs_checkpoint_budgets;struct rs_checkpoint_limits;struct rs_checkpoint_metrics;
struct rs_spr_limits;struct rs_spr_metrics;
enum class rs_spr_descent_outcome : uint8_t;
struct rs_spr_descent_limits;struct rs_spr_descent_metrics;
struct rs_context_limits;struct rs_locus_selection_metrics;struct rs_locus_proposal_metrics;
class rs_locus_protection;struct rs_locus_preserving_metrics;
// A node FORM has a clade key and an explicit OR of partitions. A partition
// takes every slot; a slot chooses only from its listed same-clade forms.
// Equal clade keys never imply permission to use every form for that clade.
struct rs_fold_node {
  leaf_set_handle clade{};
  uint64_t partitions_begin{},partition_count{},logical_leaf{__UINT64_MAX__};
};
struct rs_fold_partition {uint64_t slots_begin{},slot_count{};};
struct rs_fold_slot {leaf_set_handle clade{};uint64_t alternatives_begin{},alternative_count{};};
struct rs_fold_metrics {
  rs_normalization normalization{rs_normalization::lexical_left_comb};
  rs_status status{rs_status::unavailable};
  rs_score_metrics observations{};
  // Local stored records, not a count of all reachable pinned ancestors.
  uint64_t nodes{},partitions{},slots{},alternatives{},logical_leaves{},classes{};
  uint64_t contracted_unaries{},condensed_stars{},auxiliary_nodes{},work{};
  // Opt-in only: raw sources with >1 children, their summed child counts,
  // and summed names on condensed physical leaves with >1 retained names.
  uint64_t input_order_nodes{},input_order_children{},input_order_names{};
  uint64_t direct_parents{},parent_depth{};
  uint64_t root_partitions{},root_slots{},root_alternatives{};
  bool prepared{},root_union{};
};
enum class rs_compatibility : uint8_t { unknown, compatible, reference_identity, reference_states, leaf_names, masks, policy };
struct rs_compat_metrics {
  rs_status status{rs_status::unavailable};
  rs_compatibility reason{rs_compatibility::unknown};
  uint64_t work{},names_checked{},payload_pairs{},entries_checked{},reference_sites{},reference_identity_bytes{},cache_hits{},cache_probes{};
  bool completed{},compatible{};
};
// Borrowed owner-qualified refs; their source backing must remain retained.
class rs_form_ref {
  const void* owner_{};uint64_t id_{__UINT64_MAX__};
  rs_form_ref(const void* o,uint64_t i) noexcept:owner_{o},id_{i}{} friend class rs_fold;
 public:rs_form_ref() noexcept=default;friend bool operator==(rs_form_ref,rs_form_ref) noexcept=default;
};
class rs_partition_ref {
  const void* owner_{};uint64_t id_{__UINT64_MAX__};
  rs_partition_ref(const void* o,uint64_t i) noexcept:owner_{o},id_{i}{} friend class rs_fold;
 public:rs_partition_ref() noexcept=default;friend bool operator==(rs_partition_ref,rs_partition_ref) noexcept=default;
};
class rs_slot_ref {
  const void* owner_{};uint64_t id_{__UINT64_MAX__};
  rs_slot_ref(const void* o,uint64_t i) noexcept:owner_{o},id_{i}{} friend class rs_fold;
 public:rs_slot_ref() noexcept=default;friend bool operator==(rs_slot_ref,rs_slot_ref) noexcept=default;
};
class rs_clade_ref {
  const void* owner_{};leaf_set_handle key_{};
  rs_clade_ref(const void* o,leaf_set_handle k) noexcept:owner_{o},key_{k}{} friend class rs_fold;
 public:rs_clade_ref() noexcept=default;
};
class rs_clade_cursor {
  const void* owner_{};leaf_set_cursor cursor_{};friend class rs_fold;
 public:rs_clade_cursor() noexcept=default;
};
struct rs_form_view {rs_clade_ref clade{};uint64_t partition_count{},logical_leaf{__UINT64_MAX__};};
struct rs_partition_view {uint64_t slot_count{};};
struct rs_slot_view {rs_clade_ref clade{};uint64_t alternative_count{};};
struct rs_union_limits {rs_limits work{};uint64_t max_depth{64};};
struct rs_union_metrics {
  rs_status status{rs_status::unavailable};rs_compat_metrics compatibility{};
  uint64_t work{},local_nodes{},local_partitions{},local_slots{},local_alternatives{};
  uint64_t root_partitions{},root_slots{},root_alternatives{},direct_parents{},parent_depth{};
  bool prepared{},shared_fast_path{};
};
inline constexpr uint64_t rs_envelope_infinity=__UINT64_MAX__;
struct rs_envelope_limits {
  rs_limits work{};uint64_t max_classes{1000000},tile_classes{16};
  ogi::stop_token cancellation{};
  bool retain_rows{true};
};
struct rs_envelope_row {
  uint64_t class_id{},representative_site{},weight{};uint8_t reference{};
  uint64_t inside[4]{},message[4]{};
};
struct rs_envelope_metrics {
  rs_status status{rs_status::unavailable};
  uint64_t classes{},classes_completed{},sites{},logical_leaves{};
  uint64_t reachable_forms{},partitions{},slots{},alternatives{},memo_hits{},memo_probes{};
  uint64_t work{},tiles{},max_tile_classes{},node_class_cells{};
  uint64_t relaxed_total{},inside_relaxation{},reference_closure_adjustment{};
  bool completed{},cancelled{},rows_retained{};
};

struct rs_joint_limits {
  // Admission cap for root derivations; no partial enumeration is an optimum.
  rs_limits work{};uint64_t max_classes{1000000},tile_classes{16},max_derivations{100000};
  // ROOT-product-only controls (context uses its separate controls below).
  // Store at most64 scalar candidates, independent of the admitted product
  // count; requests above64 clamp to64, and a smaller batch must be positive.
  // BnB uses that batch path when disabled or only one survivor remains.
  // bound_completion uses a full-raw class-tile tail bound built by the seed.
  // candidate_completion uses that sealed summary only for later nonseed
  // candidates; seed and possible improvements still finish all classes.
  // reduce_dominated additionally removes later original slot alternatives
  // componentwise dominated by an earlier survivor; requires reduce_profiles.
  uint64_t batch_derivations{64};bool reduce_profiles{true},reduce_dominated{true},branch_and_bound{true},bound_completion{true},candidate_completion{true};
  // ROOT-child unweighted response retention policy, not a problem class cap.
  // Keep a whole-tile class prefix within this many message cells;0 is direct.
  uint64_t response_cache_cells{65536};
  // Context identity-plus-listed-parts only. Positive batch requests clamp64;
  // completion OFF retains the same bounded engine and full candidate scans.
  uint64_t context_batch_candidates{64};bool context_candidate_completion{true};
  ogi::stop_token cancellation{};
};
struct rs_joint_metrics {
  rs_status status{rs_status::unavailable};
  uint64_t classes{},classes_completed{},sites{},logical_leaves{};
  uint64_t reachable_forms{},partitions{},slots{},alternatives{},memo_hits{},memo_probes{};
  // derivations and selected_derivation use the ORIGINAL listed radices.
  // Retained products preserve original order; duplicates need not be trees.
  // profile_retained_derivations precedes componentwise dominance; it equals
  // raw derivations when profile reduction is disabled. Retained is final.
  uint64_t root_partitions{},derivations{},profile_retained_derivations{},retained_derivations{},derivations_scored{};
  uint64_t selected_partition{__UINT64_MAX__},selected_derivation{__UINT64_MAX__},selected_slots{};
  // Only alternative occurrences in multichoice ROOT slots participate.
  // Equality compares the complete all-class mask profile, then keeps minimum
  // weighted baseline (first original alternative on a tie). This optimizer
  // reduction does not change full-grammar envelopes and is not BnB.
  uint64_t profile_alternatives{},profile_groups{},profile_removed{};
  // Hash cells visit every class of every participating alternative. Exact
  // comparisons stop at a pair's first mismatch; each equality replay still
  // covers ALL classes. profile_work includes helper setup and kernel replays,
  // including admitted prefixes on failure; skipped profile phases stay zero.
  uint64_t profile_hash_cells{},profile_comparisons{},profile_equality_passes{},profile_work{};
  // Same-slot EARLIER original survivors alone may dominate later choices.
  // Pairs are admitted attempts; cells stop at their first counterexample.
  // Passes start only with a pair; tiles count successful root_tile loads,
  // even when a subsequent comparison fails. Removed counts alternatives,
  // never BnB pruned leaves. Work includes phase scans/replays/recount and
  // admitted failure prefixes. No partial all-class comparison removes a row.
  uint64_t dominance_passes{},dominance_pairs{},dominance_class_cells{},dominance_tiles{},dominance_removed{},dominance_work{};
  // Batches are the exhaustive/fixed-one path. BnB uses one scalar leaf and
  // one DFS path; prefix visit/depth counters exclude complete leaves. Bounds
  // apply once on entry; partial prunes require a retained span greater than1.
  uint64_t batches{},batch_capacity{};
  uint64_t derivations_pruned{},prefixes_visited{},prefixes_pruned{},partial_prefixes_pruned{},max_prefix_depth{};
  // BnB-only phase work includes admitted failure prefixes. Every fully scored
  // leaf (including seed) contributes classes to class_derivation_cells;
  // partial candidate proof cells also count, proper bound cells stay separate.
  // Complete scored+aggregate pruned=retained_derivations.
  uint64_t bound_passes{},bound_class_cells{},bound_work{},leaf_work{};
  // Seed is kernel-scored once, independently checked, then skipped in DFS.
  // Every strict improvement is independently checked before lowering UB.
  // Temporary incumbent records/copies are separate from the final witness.
  uint64_t seed_derivations{},seed_derivation{__UINT64_MAX__};
  uint64_t incumbent_attempts{},incumbents_verified{},incumbent_work{},incumbent_score_work{};
  uint64_t incumbent_materialized_nodes{},incumbent_topology_copy_bytes{};
  // Cache uses unique qualified FORM/query-node IDs, never clade/profile keys.
  // Capacity bytes are the incremental helper allocation peak (including ID
  // capacity and headers), not just response payload. Prepare/copy/work fields
  // include admitted failed prefixes; copy bytes count the ID snapshot and M
  // transfers, excluding sorting/compaction moves. Cap0/rawD1 stays all zero.
  uint64_t response_forms{},response_cached_classes{},response_capacity_cells{},response_capacity_bytes{};
  uint64_t response_prepare_work{},response_fill_cells{},response_restore_cells{},response_hit_tiles{};
  uint64_t response_copy_bytes{},response_work{},response_requests{};
  // Actual BnB only: seed builds a weighted FULL RAW grammar lower-bound
  // prefix at each class-tile boundary from root-child M. Ready only after
  // full seed evaluation and independent verification. Prepare work is
  // separate from coherent leaf_work; all fields stay0 when disabled/bypassed.
  uint64_t completion_capacity_tiles{},completion_capacity_bytes{},completion_classes{},completion_tiles{};
  uint64_t completion_prepare_work{},completion_lower_bound{};
  // Proper bounds may stop after at least one complete class tile.
  // Completed bound_class_cells+bound_skipped_classes=classes*bound_passes.
  // bound_completion_tiles counts successful root_tile retrievals on enabled
  // bounds, including tiles whose subsequent cost loop fails partway through.
  uint64_t bound_completion_tiles{},bound_early_completions{},bound_skipped_classes{},bound_skipped_tiles{};
  // Only nonseed candidates later than the verified winner may prove
  // nonimprovement. No partial TOTAL/UA is a score. candidate_rejected is a
  // subset of aggregate derivations_pruned. Complete class_derivation_cells =
  // classes*full scored + candidate_rejected_class_cells; rejected processed
  // cells + skipped classes = classes*candidate_rejected. Tiles count successful
  // root_tile loads (even if a later loop fails); checks count successful
  // metered tail assessments. Disabled/bypassed candidate fields stay zero.
  uint64_t candidate_rejected{},candidate_completion_tiles{},candidate_checks{};
  uint64_t candidate_rejected_class_cells{},candidate_skipped_classes{},candidate_skipped_tiles{};
  // Actual BnB only: one indexed attached-M observation, then four checked
  // state joins per slot. Reads include invalid values after valid indexing;
  // joins include overflow attempts. RAW additionally requires the seed
  // summary. Each read/join charges one work unit; old combined four-state
  // observation counts and their cap boundaries are not directly comparable.
  uint64_t root_message_reads{},root_state_joins{},raw_message_reads{},raw_state_joins{};
  // Tiles/node cells count ACTUAL full-kernel calls; response_requests/hits
  // distinguish logical root-only replay when caching is enabled. Scoring's
  // classes_completed is a distinct class prefix, not a sum over replays.
  uint64_t work{},tiles{},max_tile_classes{},node_class_cells{},class_derivation_cells{};
  uint64_t materialized_nodes{},materialized_partitions{},materialized_slots{},materialized_alternatives{};
  // Sum of selected child-clade input cardinalities and singleton members;
  // actual explicit topology-record bytes, excluding backend growth copies.
  uint64_t materialized_clade_members{},topology_copy_bytes{},score{},ua_score{};
  rs_score_metrics verification{};
  bool prepared{},completed{},optimal{},verified{},cancelled{},branched{},completion_ready{};
};
// Owned canonical fixed-fold carrier over original raw TREE observations.
// Logical ranks use byte-exact full-name order. Expand each condensed source
// leaf into its independent-terminal free star, order disjoint slots by their
// lexical leaf sets, then resolve by a LEFT comb. The explicit input-order
// overload instead preserves finalized outgoing and complete sample-list order;
// full-name logical ranks remain canonical. This changes the objective
// for a multifurcation; it is distinct from the native-multiway control.
// Contract transparent FREE unary forms, including a unary real display root,
// before emitting forms. The fixed reference UA is a separate retained closure
// policy and is never contracted or introduced as a free form.
//
// initialize() produces one partition and one alternative in each slot.
// union_from() adds root-local choices over retained sources. Local array
// accessors (root/count/node/partition/slot/alternative) are fixed-only; root
// unions use qualified views. score() rejects union choices; it is
// not a joint chart or an optimizer over grammar alternatives. No serialization
// or ordinary graph merger semantics are changed. All sources may retire after
// successful initialization. The private budget outlives this owner and scores
// are serial operations on that budget.
class rs_fold {
  friend struct rs_local_scaffold_access;
  friend struct rs_locus_trajectory_detail::access;
  friend struct rs_checkpoint_detail::access;
  friend struct rs_local_spr_session_detail::access;
  friend class rs_local_spr;
  friend class rs_chart_builder;
  friend struct rs_chart_builder_detail::version;
  friend class rs_spr_session;
  friend class rs_spr_descent_session;
  friend class rs_chart_session;
  friend struct rs_chart_session_detail::core;
  friend struct rs_chart_session_detail::batch;
  friend struct rs_chart_execution_detail::lane;
  friend class rs_locus_protection;
  friend class rs_locus_selection_index;
  friend class rs_context;
  friend class rs_part_family;
  bool emit_fixed_tree(const rs_fold& observation_source,const rs_materialize_detail::tree&,
      const load_options&,memory_budget& query,rs_envelope_detail::meter&,rs_joint_metrics&,rs_normalization,error&) noexcept;
  // Fresh fixed output whose complete observation backing belongs to OUTPUT.
  // The input provider remains pinned until observation and canonical-map
  // copies complete; only the returned private provider domains survive it.
  bool detach_fixed_from(const rs_fold&,const rs_materialize_detail::tree&,
      const load_options&,memory_budget& query,rs_context_limits,uint64_t& work,
      bool& cancelled,uint64_t& copied,error&) noexcept;
  // Construction-only BANK reload seam. Exact observation and class/site
  // equality precedes delegation; local donor forms/IDs never change.
  bool share_checkpoint_observations(const rs_fold&,memory_budget& query,
      const rs_checkpoint_limits&,uint64_t& work,bool& cancelled,error&) noexcept;
  bool checkpoint_native_impl(const char*,rs_checkpoint_budgets,rs_checkpoint_limits,
      rs_checkpoint_metrics&,error&,const rs_checkpoint_detail::source_objective*) const noexcept;
  bool spr_locus_selected_from(const rs_fold&,uint64_t,uint64_t,uint64_t&,const load_options&,
      memory_budget&,rs_context_limits,rs_locus_proposal_metrics&,bool verify_whole,error&) noexcept;
  bool materialize_root_choice(const rs_fold&,uint64_t root_partition,const buffer<uint64_t>& alternatives,
      const load_options&,memory_budget& query,rs_envelope_detail::meter&,rs_joint_metrics&,error&) noexcept;
  bool materialize_context_choice(const rs_fold& carrier,uint64_t cut,const rs_fold& candidate,
      uint64_t root_partition,uint64_t root_slot,uint64_t selected_candidate,const load_options&,
      memory_budget& query,rs_envelope_detail::meter&,rs_joint_metrics&,error&) noexcept;
  bool envelope_slot_roots(uint64_t,uint64_t,rs_envelope_detail::query&,buffer<rs_form_ref>&,
                          uint64_t& slot_leaves,rs_envelope_detail::meter&) const noexcept;
  bool prepare_envelope_query(const rs_form_ref*,size_t,rs_envelope_detail::query&,
                             rs_envelope_detail::meter&) const noexcept;
  bool envelope_inside_row(const rs_tree& global_classes,const rs_envelope_detail::query&,
      uint64_t node,uint64_t class_id,uint64_t column,uint64_t stride,
      const buffer<rs_envelope_detail::message>&,rs_envelope_detail::cost_row&,
      rs_envelope_detail::meter&) const noexcept;
  bool validate_fixed_envelope(const rs_envelope_detail::query&,memory_budget& output,
                               rs_envelope_detail::meter&) const noexcept;
  bool envelope_tile(const rs_tree& global_classes,const rs_envelope_detail::query&,
      uint64_t first_class,uint64_t count,uint64_t stride,buffer<rs_envelope_detail::message>&,
      buffer<rs_envelope_detail::cost_row>&,rs_envelope_detail::meter&,uint64_t& node_class_cells) const noexcept;
  struct backing;
  struct backing_policy {
    static bool try_retain(backing*) noexcept;
    static void release(backing*) noexcept;
  };
  using backing_owner=ogi::intrusive_owner<backing,backing_policy>;
  bool fixed_storage() const noexcept;
  bool compatible_observation_map(const rs_tree&,const uint64_t*,size_t,bool,bool,
      memory_budget&,rs_limits,rs_compat_metrics&,error&) const noexcept;
  backing_owner storage_{};
  // Empty accessors keep safe unavailable records without dynamic singletons;
  // these default objects allocate no payload.
  rs_tree unavailable_observations_{};
  rs_fold_metrics unavailable_metrics_{};
  bool attempted_{};
 public:
  rs_fold() noexcept=default;
  ~rs_fold();
  rs_fold(const rs_fold&)=delete;
  rs_fold& operator=(const rs_fold&)=delete;
  bool initialize(const graph&,const load_options&,rs_limits,rs_fold_metrics&,error&) noexcept;
  bool initialize(const graph&,const load_options&,rs_normalization,rs_limits,rs_fold_metrics&,error&) noexcept;
  // Checkpoint-only reconstruction of an already resolved native binary tree.
  // Rejects unary/multiway descendants and condensed terminals, then retains
  // the validated saved construction provenance (including explicit_binary).
  // No arbitrary graph normalization selector or mutable metadata is exposed.
  // Structural checks and initialization share this work cap. A failed first
  // attempt leaves the owner unavailable and destructible; its budget outlives it.
  bool initialize_checkpoint(const graph&,const load_options&,rs_normalization,
                             rs_limits,rs_fold_metrics&,error&) noexcept;
  // Root-local union only: distinct partitions remain OR; compatible root
  // partitions merge slot alternatives. No enrichment inside child forms.
  // Parents and their budgets outlive all descendants; depth is capped at64.
  bool union_from(const rs_fold&,const rs_fold&,const load_options& output,memory_budget& query,
                  rs_union_limits,rs_union_metrics&,error&) noexcept;
  // O(1), no payload copy. Native backing budget outlives ALL aliases. Retain
  // and release are serial; scores can use independent private scratch.
  // A share from a borrowed workspace view stays workspace-lifetime bounded,
  // although the original named source slot may retire.
  bool share_from(const rs_fold&,error&) noexcept;
  // Exact bounded search of the CURRENT root-partition/slot product language;
  // every descendant must be fixed. Derivations may duplicate a topology.
  // A complete result owns one fixed topology and pins only the original
  // self-owning observation backing. Raw masks/classes/reference are retained.
  // Optimal publishes only after independent fixed TOTAL/UA verification;
  // every resource censor is incomplete and leaves this output unavailable.
  // All phases, including materialization and verification, share one work
  // cap. Fixed verification observes cancellation around its bounded pass.
  // Output and original observation budgets outlive every witness alias;
  // native failed owners release staged allocations/pins at destruction.
  bool optimize_root_from(const rs_fold&,const load_options& output,memory_budget& query,
                          rs_joint_limits,rs_joint_metrics&,error&) noexcept;
  bool checkpoint_native(const char* path,rs_checkpoint_budgets,rs_checkpoint_limits,
                         rs_checkpoint_metrics&,error&) const noexcept;
  bool shares_backing(const rs_fold&) const noexcept;
  uint64_t reference_count() const noexcept;
  // Exact canonical name/reference/mask/policy comparison, independent of
  // topology/class IDs. Query-local cache hashes never establish equality.
  // Scratch differs from both immediate owners and delegated observation
  // owners. Other ancestor budgets are caller-owned lifetime obligations;
  // retain/release and construction remain serial.
  bool compatible_with(const rs_fold&,memory_budget& scratch,rs_limits,rs_compat_metrics&,error&) const noexcept;
  // Same exact sparse observation equality, without building a second fold.
  // Ordinary intake additionally requires singleton masks; it never projects
  // ambiguity to obtain admission. No topology or whole-score claim is made.
  bool compatible_observations(const rs_tree&,memory_budget& scratch,rs_limits,rs_compat_metrics&,error&,
      bool require_singletons=false) const noexcept;
  bool score(rs_limits,rs_score_metrics&,error&,memory_budget* scratch=nullptr) const noexcept;
  bool spr_sweep_from(const rs_fold&,const load_options&,memory_budget& query,
      rs_spr_limits,rs_spr_metrics&,error&) noexcept;
  rs_spr_descent_outcome spr_descent_from(const rs_fold&,const load_options& primary,
      memory_budget& alternate,memory_budget& query,rs_spr_descent_limits,
      rs_spr_descent_metrics&,error&) noexcept;
  // Sample one legal nonidentity SPR wholly within an original ordered child
  // of this fixed proper anchor. Prefer slot0/1, falling back only if its legal
  // pair domain is empty. Source-ID cut/target order defines seeded ordinals;
  // the caller's SplitMix64 state records every admitted raw draw. Neutral and
  // worse proposals remain useful donors. Success with no_eligible leaves this
  // destination unavailable and consumes no RNG. A published proposal has exact
  // anchor/child members, unchanged outside topology and a fresh whole score;
  // it supplies no UB, plateau or unrestricted convergence authority.
  bool spr_locus_proposal_from(const rs_fold&,uint64_t anchor_cut,uint64_t preferred_slot,
      uint64_t& rng_state,const load_options& output,memory_budget& query,rs_context_limits,
      rs_locus_proposal_metrics&,error&) noexcept;
  // The same legal draw and exact owned topology, without scoring. A complete
  // materialization has no verified objective, score or upper-bound authority.
  bool spr_locus_materialize_from(const rs_fold&,uint64_t anchor_cut,uint64_t preferred_slot,
      uint64_t& rng_state,const load_options& output,memory_budget& query,rs_context_limits,
      rs_locus_proposal_metrics&,error&) noexcept;
  // Draw from both fully counted protected-clade-preserving child domains.
  // The index binds the source; no caller report can replace that pin. This
  // emits an owned unscored whole and grants no objective or UB authority.
  bool spr_locus_preserving_materialize_from(const rs_locus_protection&,uint64_t anchor_cut,uint64_t preferred_slot,
      uint64_t& rng_state,const load_options& output,memory_budget& query,rs_context_limits,
      rs_locus_preserving_metrics&,error&) noexcept;
  // Uniform ordinal over ALL proper fixed internal clades in the positive
  // inclusive band, restricted to two ordered children with >=3 names each.
  // Two bounded source-ID scans use only current fixed metadata and no candidate
  // list. Singleton/no-eligible domains consume no raw RNG draw; the continued
  // SplitMix64 state feeds subsequent proposal generation. A resource/cancel
  // stop withdraws selection, while a completed first scan remains prepared.
  bool select_spr_locus(uint64_t min_leaves,uint64_t max_leaves,uint64_t& rng_state,
      rs_context_limits,rs_locus_selection_metrics&,error&) const noexcept;
  // Full grammar per-class relaxation, not a joint optimum/witness. Raw I,
  // across-edge M and fixed-reference closure once. Query owns copied root
  // rows and outlives them; failure preserves rows and publishes no totals.
  bool envelopes(memory_budget& query,rs_envelope_limits,buffer<rs_envelope_row>&,
                 rs_envelope_metrics&,error&) const noexcept;
  bool usable() const noexcept;
  uint64_t root() const noexcept;
  const rs_fold_metrics& metrics() const noexcept;
  const rs_tree& observations() const noexcept;
  uint64_t node_count() const noexcept;
  uint64_t partition_count() const noexcept;
  uint64_t slot_count() const noexcept;
  uint64_t alternative_count() const noexcept;
  // Local-array controls below apply only to fixed folds. Union grammars use
  // these by-value qualified views. Ref lifetime is borrowed, not checked by a
  // registry; returned refs may inspect live pinned ancestors or other live
  // native owners. Workspace ownership handles retain their separate checks.
  rs_form_ref root_form() const noexcept;
  bool form_view(rs_form_ref,rs_form_view&,error&) const noexcept;
  bool partition_at(rs_form_ref,uint64_t,rs_partition_ref&,error&) const noexcept;
  bool partition_view(rs_partition_ref,rs_partition_view&,error&) const noexcept;
  bool slot_at(rs_partition_ref,uint64_t,rs_slot_ref&,error&) const noexcept;
  bool slot_view(rs_slot_ref,rs_slot_view&,error&) const noexcept;
  bool alternative_at(rs_slot_ref,uint64_t,rs_form_ref&,error&) const noexcept;
  bool begin_clade(rs_clade_ref,rs_clade_cursor&,error&) const noexcept;
  bool next_clade(rs_clade_cursor&,uint64_t&) const noexcept;
  const rs_fold_node* node(uint64_t) const noexcept;
  const rs_fold_partition* partition(uint64_t) const noexcept;
  const rs_fold_slot* slot(uint64_t) const noexcept;
  uint64_t alternative(uint64_t) const noexcept;
  byte_view name(uint64_t canonical_leaf) const noexcept;
  bool mask(uint64_t canonical_leaf,uint64_t one_based_site,uint8_t&,error&) const noexcept;
  leaf_set_cursor begin_clade(uint64_t form) const noexcept;
  bool next_clade(leaf_set_cursor&,uint64_t& canonical_leaf) const noexcept;
};
} // namespace ogi_phylo
