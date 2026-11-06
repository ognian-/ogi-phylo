#pragma once

#include <ogi_phylo/rs_fold.hpp>
#include <ogi_phylo/rs_spr_execution.hpp>
#include <ogi/coro/stop_token.hpp>

namespace ogi_phylo {
// One exhaustive neighborhood of a FIXED rooted binary carrier. A move prunes
// a proper nonroot subtree, suppresses its parent with a unit bridge, and
// subdivides any residual edge except that identity bridge (including UA).
struct rs_spr_limits {
  rs_limits work{100000000000ULL};
  uint64_t max_classes{1000000},tile_classes{16},max_cuts{100000},max_moves{100000000};
  // Opt-in bounded cut-batch reuse. OFF keeps the direct engine unchanged.
  // ON requires 1..64; actual scalar storage clips to positive-target cuts.
  bool reuse_inside{false};uint64_t cut_batch{64};
  ogi::stop_token cancellation{};
};
struct rs_spr_metrics {
  rs_status status{rs_status::unavailable};
  uint64_t nodes{},classes{},sites{},logical_leaves{},cuts{},moves{};
  // Counts are move pairs, not distinct resulting topologies. A cut with no
  // nonidentity target completes without a class replay. Partial cell counters
  // remain admitted work prefixes; only completed cuts add moves_scored.
  // classes_completed is the largest successful tile prefix of any cut,
  // not a sum across replays. tiles counts attempted per-cut tile evaluations.
  // Reuse may finish zero-target cuts while admitting a batch: these are
  // actual cut counts, not necessarily a contiguous source-order prefix.
  uint64_t cuts_started{},cuts_completed{},moves_scored{},classes_completed{};
  uint64_t tiles{},max_tile_classes{},inside_node_class_cells{},outside_node_class_cells{},target_class_cells{};
  // ON only: actual whole-carrier and ancestor cells sum to inside cells.
  // tiles remains cut/tile attempts; frozen_tiles counts shared kernel calls.
  uint64_t reuse_batch_capacity{},reuse_batches{},reuse_positive_cuts{},reuse_scalar_cells{},reuse_scalar_bytes{},reuse_buffer_bytes{};
  uint64_t frozen_tiles{},frozen_node_class_cells{},patched_node_class_cells{},reused_message_reads{},patched_message_reads{};
  // Optional compact full-pattern storage belongs to this sweep. Its charge
  // includes the header; padded initialization and actual-cell encode gates
  // are separate from DP. Hits read immutable compact rows at the existing
  // checked/trusted cell gates; ready grants no witness authority.
  uint64_t frozen_cache_bytes{},frozen_cache_hits{},frozen_cache_init_work{};
  uint64_t frozen_cache_encode_work{};
  // Optional outside words use two bytes for unit trees with N<=4095, eight
  // otherwise. Allocated word bytes are 0/2/8, independently of readiness.
  // Encode work counts admitted actual-cell packing separately
  // from padded initialization and full-width baseline construction.
  // Baseline cells are included in outside_node_class_cells. Reuse cells
  // count exact two-input numerical matches after current checked reads;
  // neither a partial build prefix nor ready authorizes a search result.
  uint64_t frozen_outside_cache_bytes{},frozen_outside_cache_init_work{},frozen_outside_cache_encode_work{};
  uint64_t frozen_outside_cache_word_bytes{};
  uint64_t frozen_outside_node_class_cells{},frozen_outside_reuse_cells{};
  // Buffer charges include headers, not a phase peak. Copy bytes count ID
  // snapshots and residual topology records, excluding derived DP/table stores
  // (including cache result stores) and backend growth copies.
  uint64_t reuse_plan_replays{},reuse_plan_work{},reuse_patch_work{},reuse_copy_bytes{},reuse_work{};
  uint64_t work{},prepare_work{},search_work{},seed_work{};
  // Seed totals are valid only when seed_verified; that flag survives a later
  // censored sweep, distinguishing a verified zero from an unscored seed.
  uint64_t seed_score{},seed_ua_score{};
  uint64_t selected_cut{__UINT64_MAX__},selected_target{__UINT64_MAX__};
  // Exhaustive provisional ranks are never pruning bounds. Only the terminal
  // strict winner is temporarily emitted/full-scored before final publication;
  // its output retires to the exact preexisting output-budget baseline.
  uint64_t winner_attempts{},winner_verified{},winner_work{},winner_score_work{};
  uint64_t winner_materialized_nodes{},winner_topology_copy_bytes{};
  uint64_t materialized_nodes{},materialized_clade_members{},topology_copy_bytes{};
  uint64_t score{},ua_score{};
  rs_score_metrics verification{};
  // prepared means the complete fixed-binary neighborhood was admitted; it
  // does not imply a seed score, completed sweep or available output.
  bool prepared{},seed_verified{},completed{},verified{},improved{},plateau{},no_eligible{},cancelled{},reuse_enabled{},frozen_cache_ready{},frozen_outside_cache_ready{};
};
enum class rs_spr_descent_outcome : uint8_t { unavailable,retained_incomplete,plateau,no_eligible };
enum class rs_spr_descent_stop : uint8_t { none,sweep_limit,resource_limit,cancelled,invalid };
struct rs_spr_descent_limits {
  // sweep.work is ONE cumulative cap, including controller preparation, seed
  // verification, every completed/failed sweep prefix and owner handoff.
  // Other sweep limits apply to each fresh full neighborhood.
  rs_spr_limits sweep{};uint64_t max_sweeps{1};
};
struct rs_spr_descent_metrics {
  rs_status status{rs_status::unavailable};
  rs_spr_descent_outcome outcome{rs_spr_descent_outcome::unavailable};
  rs_spr_descent_stop stop{rs_spr_descent_stop::none};
  // Retained incomplete is a usable verified checkpoint, not a completed
  // search. Its resource/cancel cause is copied here and cleared from err.
  error stop_error{};
  uint64_t nodes{},classes{},sites{},logical_leaves{};
  uint64_t work{},prepare_work{},seed_work{},controller_work{},sweep_work{};
  uint64_t sweeps_attempted{},sweeps_completed{},improvements{};
  uint64_t cuts_completed{},moves_scored{},target_class_cells{};
  uint64_t frozen_node_class_cells{},patched_node_class_cells{},reuse_plan_work{},reuse_work{},reuse_copy_bytes{};
  uint64_t seed_score{},seed_ua_score{},score{},ua_score{};
  //0 retains the initial source backing,1 primary output,2 alternate output.
  // Both output budgets outlive the call. Afterwards only the reported live
  // output budget (if1/2), and the original pinned observation/source budget,
  // outlive the returned backing/aliases; an empty losing budget may retire.
  uint64_t retained_budget{};
  rs_spr_metrics last_sweep{};
  // prepared is fixed-binary carrier admission only. seed_verified authorizes
  // seed totals, including zero; retained authorizes current totals/ownership.
  bool prepared{},seed_verified{},retained{},retained_is_seed{},completed{},plateau{},no_eligible{},cancelled{};
};
enum class rs_spr_session_phase : uint8_t {unavailable,paused,scanned,stopped,finished};
enum class rs_spr_session_stop : uint8_t {none,early_finish,resource_limit,cancelled,invalid};
struct rs_spr_session_metrics {
  rs_spr_session_phase phase{rs_spr_session_phase::unavailable};
  rs_spr_session_stop stop{rs_spr_session_stop::none};
  rs_spr_metrics sweep{};
  error stop_error{};
  // Actual source-admission cursor, NOT a contiguous completed-cut count.
  uint64_t next_source{},advances{},completed_batches{},retained_score{},retained_ua_score{};
  bool neighborhood_complete{},retained{},retained_is_seed{};
};
struct rs_spr_persistence_limits {
  // Separate from the frozen search allowance: bytes, explicit field/cell
  // validation and dead-scratch reconstruction. It never replays a prefix.
  rs_limits work{100000000};
  uint64_t max_bytes{uint64_t{1}<<30},max_record_bytes{uint64_t{64}<<20};
  ogi::stop_token cancellation{};
};
struct rs_spr_persistence_metrics {
  rs_spr_session_metrics session{};
  rs_spr_limits search_limits{}; // Copied frozen values; cancellation is empty.
  uint64_t work{},identity_work{},structure_work{},cache_work{},io_work{},rebuild_work{};
  // bytes is encoded output extent on save, full mapped extent on restore;
  // io_work includes integrity and decode inspections separately. Restore
  // alone establishes integrity_checked/carrier_matched (save does not reread).
  uint64_t bytes{},mapped_bytes{},copy_bytes{},io_peak_bytes{},query_peak_bytes{},saved_query_limit_bytes{};
  bool attempted{},completed{},published{},restored{},cancelled{},integrity_checked{},carrier_matched{};
  // Observed publisher state before its final fallback destructor cleanup;
  // false temporary_cleaned does not assert a surviving temporary file.
  bool temporary_created{},temporary_cleaned{};
};
// One fixed full-pattern neighborhood, continued only at completed cut batches.
// QUERY and every backing budget outlive this owner; the named carrier may
// retire after begin shares it. Numerical limits and cumulative WORK freeze at
// begin. Cancellation/diagnostics/checked numerical views never escape a call.
// Requires reuse_inside and cut_batch1..64. Process continuation uses only the
// validated paused checkpoint below; no mid-cut resume is supported.
class rs_spr_session {
  friend class rs_spr_descent_session;
  struct state;
  state* state_{};memory_budget* memory_{};
  bool advance_impl(uint64_t,rs_spr_session_metrics&,error&,ogi::stop_token,
      rs_spr_execution_detail::context*) noexcept;
 public:
  rs_spr_session() noexcept=default;
  ~rs_spr_session();
  rs_spr_session(const rs_spr_session&)=delete;
  rs_spr_session& operator=(const rs_spr_session&)=delete;
  bool begin(const rs_fold&,memory_budget& query,rs_spr_limits,rs_spr_session_metrics&,error&) noexcept;
  // Zero/inspect are pure in every initialized phase. A positive advance on
  // scanned is also observation; stopped/finished reject it without mutation.
  // Resource/cancel stops return true with phase stopped and a copied cause;
  // invalid admitted work returns false/terminal. Neither path refuels WORK.
  bool advance(uint64_t max_batches,rs_spr_session_metrics&,error&,ogi::stop_token={}) noexcept;
  // Same batch/cursor/strict-rank semantics. Lanes own private numerical
  // scratch; runtime and all views retire before return. max_lanes1 accepts
  // an unprepared executor and preserves serial WORK. Positive nonterminal
  // work at >1 requires a ready executor with capacity >=max_lanes. Passive
  // zero/scanned observations need no executor even at >1. Complete-unit
  // admission reserves a conservative bound but absorbs only executed WORK.
  bool advance_parallel(uint64_t max_batches,sampling_executor&,rs_spr_execution_limits,
      rs_spr_session_metrics&,rs_spr_execution_metrics&,error&,ogi::stop_token={}) noexcept;
  bool inspect(rs_spr_session_metrics&,error&) const noexcept;
  // Complete scans publish a freshly whole-verified owned result. Early/hard
  // stops publish only the verified seed, honestly incomplete. Rank is never
  // an incumbent/bound before full verification. A successful finish consumes
  // the session. Pre-admission output/alias errors leave it unchanged; admitted
  // failures are terminal (resource/cancel can still publish verified seed).
  // Resource/cancel during materialization or verification still returns true
  // with the verified seed unless sharing itself fails (terminal invalid).
  // Begin cannot replace even a finished session: reset first. Its stop token
  // is call-scoped; later requests on it do not affect a fresh advance token.
  // Inspection/pre-admission failures hold report/output; admitted failures
  // report their actual prefix. Begin resets report even on failed admission.
  bool finish(rs_fold&,const load_options&,rs_spr_session_metrics&,error&,ogi::stop_token={}) noexcept;
  // Version1 saves only an unfinished paused boundary after a completed
  // positive-cut batch. Explicit fields include exact carrier identity,
  // compact caches, cursor/rank and frozen WORK. Integrity validates ordinary
  // saver output, not forged computational history or scientific optimality.
  // Checkpoint is observational, including on failure; publication is an
  // exclusive owned temporary. No fsync/crash-durability guarantee is made.
  bool checkpoint(const char*,memory_budget& io,rs_spr_persistence_limits,
      rs_spr_persistence_metrics&,error&) const noexcept;
  // Restore stages into an empty owner. CARRIER is an independently loaded
  // exact ordered topology/name/reference/class/mask/site-map match. QUERY's
  // limit must equal its saved limit; IO is distinct from QUERY/backings.
  // Saved computation is trusted after strict integrity/shape checks; cached
  // DP and past prefixes are not recomputed. Finish still freshly verifies
  // the witness; completion covers that saved prefix plus executed suffix.
  // Any failure/cancel leaves this owner empty. Persistence metrics reset on
  // entry and describe actual admitted work; search WORK is never refueled.
  // The plain regular archive remains unchanged throughout the synchronous
  // read. Mapped file pages are reported separately from IO heap ownership.
  bool restore(const rs_fold&,const char*,memory_budget& query,memory_budget& io,
      rs_spr_persistence_limits,rs_spr_persistence_metrics&,error&) noexcept;
  void reset() noexcept;
};
} // namespace ogi_phylo
