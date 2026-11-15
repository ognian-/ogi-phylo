#pragma once

#include <ogi_phylo/graph.hpp>
#include <ogi/coro/stop_token.hpp>

namespace ogi_phylo {

namespace fitch_verify_detail { struct prepared; }
namespace fitch_generate_detail { struct prepared; }

enum class fitch_genome_access { point, stream, stream_events, stream_bulk };
enum class fitch_emission { two_pass, transition_journal };
// Ordinary indexed SPR only. Sparse propagates exact changed-coordinate
// support/messages; dense_control retains the independent all-site query.
enum class fitch_trial_scoring : uint8_t { sparse, dense_control };

// Concrete unit-cost A/C/G/T, with the existing reference projection. UA is
// fixed to reference by default, or the explicit initialization boundary;
// its outgoing changes are INCLUDED in score. Parent wins
// only inside the unconstrained subtree-optimum mask, else A<C<G<T wins.
inline constexpr uint64_t fitch_support_cache_capacity=16;
struct fitch_options {
  // Effective width is min(requested, discovered sites); huge requests on
  // small inputs are valid. The site/work caps may be zero for zero-site input.
  uint64_t tile_sites{16};
  uint64_t max_active_sites{1000000};
  // One-pass N * active_sites admission bound, NOT total query work.
  uint64_t max_node_site_work{1000000000};
  // Concrete source-leaf and verified-candidate projection, not reduced
  // validation. Default point preserves existing callers and allocations.
  // All stream modes use caller-private monotone sparse cursors, reset per
  // pass. Events changes only candidate verification: exact nonreference
  // sequence comparison plus EOF for every node, never reduced semantics.
  // Bulk additionally fills source leaf tiles from original-reference masks
  // then patches exact sparse events; it uses the same events verifier.
  fitch_genome_access genome_access{fitch_genome_access::point};
  // Two-pass is the allocation/work-compatible control. Serial journal reserves ONCE
  // min(actual source endpoint score INCLUDING UA, max_journal_entries), uses
  // one DP pass and stable per-edge scatter, with no implicit fallback/growth.
  // This cap is generation-only; verification never journals or applies it.
  // Parallel generation reserves each range separately and checks the GLOBAL
  // actual entry SUM before output initialization (see fitch_generate_lane).
  fitch_emission emission{fitch_emission::two_pass};
  uint64_t max_journal_entries{1000000};
  // Scan-index optimization only: select up to this many high-degree rows
  // (degree>=4), retaining four uint64 child-support counts per active site.
  // Valid0..16; default0 preserves allocation planning. Retained growth indices
  // maintain their selected counts through accepted moves, evicting suppressed
  // rows while retaining allocated capacity. Ordinary full Fitch is unchanged.
  // A supported finite prefix or initial retained all_nodes packet may supply
  // a checked query-aware row plan; other indices select by degree. This never
  // changes candidates, scoring or tie policy.
  uint64_t support_cache_rows{};
  // Full Fitch generation/verification is unaffected. The sparse index owns
  // complete nondefault child supports for every row; the legacy 0..16 dense
  // support planes above apply only to dense_control. A prepared cohort keeps
  // this mode across queries and promotions.
  fitch_trial_scoring trial_scoring{fitch_trial_scoring::sparse};
  // Ordinary sparse scans only. Reuse one exact source-removal preparation
  // across consecutive destinations; destination changes stay private.
  // False retains the uncached ancestor/adjacency qualification control.
  bool source_removal_reuse{true};
  // Build sparse support from bounded DP tiles without a full node/site mask
  // plane. False retains the dense-build/sparse-query qualification control.
  // Dense trial scoring always keeps its own complete mask plane.
  bool direct_sparse_build{true};
  // Opt-in exact numerical removal forest, ordinary indexed sparse SPR only.
  // No fallback on requested preparation refusal. Record/byte limits bound
  // one private forest (bytes include temporary/growth payload); SCORE also
  // charges allocation headers. Construction work is cumulative per lane,
  // including source changes and promotion/rebinding, never per-source refill.
  bool numeric_source_removal{};
  uint64_t numeric_source_records{1000000};
  uint64_t numeric_source_bytes{uint64_t{64}<<20};
  uint64_t numeric_source_work{1000000000};
};
struct fitch_projection_metrics {
  // Logical projected cells in every policy; actual point calls exclude UA
  // source-boundary reads. Candidate verification includes every node/UA.
  uint64_t cells{}, point_lookups{}, cursor_initializations{}, cursor_advances{}, cursor_entries{};
  // Maximum allocated record capacity/payload, not historical pass sums.
  // Zero in point policy and zero-site streams; headers are in budget peaks.
  uint64_t cursor_record_bytes{}, cursor_capacity{}, cursor_workspace_bytes{};
  genome_work genome{};
  // Actual expected nonreference event comparisons in candidate/events only,
  // including failed/missing expected entries; final EOF guards are excluded.
  // Zero in point/stream/source-leaf roles means UNUSED, not no verification.
  uint64_t event_comparisons{};
  // Bulk source-leaf roles only. Physical reference fills count completed
  // memcpy spans; logical cells count confirmed gaps/validated patches, which
  // can be smaller on failure. These synthesized fills are not copied source
  // payload or a claim about hardware traffic. Template is one effective tile.
  uint64_t reference_fill_cells{}, reference_fill_bytes{}, sparse_overrides{}, reference_template_bytes{};
  // Source stream/events/bulk helper time, coarse per tile (including failure),
  // contained in count/emit or verification policy time. Point/candidate0 is
  // an unused timer, not a promise of zero work. No per-cell clock reads.
  uint64_t tile_projection_ns{};
};
struct fitch_journal_metrics {
  // Configured limit and ACTUAL allocated record capacity/payload; headers are
  // in budget peaks. Record size remains observable for zero-cap journals.
  // All fields are zero in two-pass mode. Entries/scatters retain failed work.
  uint64_t limit{}, capacity{}, record_bytes{}, workspace_bytes{}, entries{}, scattered_records{};
};
struct fitch_metrics {
  uint64_t nodes{}, edges{}, leaves{}, active_sites{};
  // Actual work over two control passes or ONE journal pass, including failure.
  uint64_t tiles{}, dp_passes{}, node_site_cells{}, edge_site_cells{}, leaf_lookups{};
  uint64_t source_score{}, source_ua_score{}, score{}, ua_score{}, mutations{}, alleles{};
  // Maximum simultaneous explicit scratch payload; headers and other
  // finalizer/validator scratch are in budget peaks, not this payload metric.
  uint64_t workspace_bytes{}, payload_copied_bytes{};
  genome_work genome{};
  uint64_t discovery_ns{}, count_ns{}, emit_ns{}, finalize_ns{}, total_ns{};
  // Both control passes or the single journal pass; logical projected cells.
  // Private projection work is also included ONCE in genome, even on failure.
  fitch_projection_metrics leaf_projection{};
  fitch_journal_metrics journal{};
};
struct fitch_validation_metrics {
  uint64_t nodes{}, edges{}, leaves{}, active_sites{}, score{}, ua_score{};
  uint64_t tiles{}, node_site_cells{}, edge_site_cells{}, workspace_bytes{};
  genome_work genome{};
  uint64_t semantics_ns{}, policy_ns{}, total_ns{};
  fitch_projection_metrics leaf_projection{}, candidate_projection{};
};

// Borrows an exactly validated frozen TREE; source and owner outlive calls.
// Initialization checks an optional load_options boundary once; queries derive
// it from the frozen source UA, not the borrowed seed. Initialization is serial
// and may use the source budget. Queries require a different private budget;
// outputs/observations are caller-owned. No source
// query writes, persistent full ancestry matrix or shared query counters.
class tree_fitch {
  friend struct fitch_verify_detail::prepared;
  friend struct fitch_generate_detail::prepared;
  const graph* source_{};
  bool fixed_boundary_{};
 public:
  bool initialize(const graph&, const load_options&, error&) noexcept;
  bool usable() const noexcept { return source_ != nullptr; }
  const graph* source() const noexcept { return source_; }
  // Fresh independently owned output; keep its budget alive. Preserve runtime
  // order/provenance/geometry/payload/leaf genomes/weight bits; rebuild only
  // ancestors and canonical endpoint mutations. Destroy partial failed output.
  // All projection policies preserve exact science/payload. Stream cursor
  // payload is O(leaves), charged to the same private query budget, with no
  // full leaf/site matrix or persistent/source-owned index. Reset each pass.
  bool reassign(graph&, const load_options&, const fitch_options&,
                fitch_metrics&, error&) const noexcept;
  // Exact post-Fitch policy/leaf/payload/endpoint checks plus full semantics.
  // NOT the sampler's unchanged-source-ancestral-genome embedding predicate.
  // Stream additionally charges O(nodes) candidate cursors, including UA;
  // semantic, leaf equality and extra sparse-site rejection remain complete.
  // Events relies on that mandatory full-semantic check's canonical sparse
  // genomes, checks every expected nonreference state and requires per-node
  // EOF even for nodes with no expected events. Logical cells remain N*sites
  // on success and the actual processed prefix on failure, not bulk precharge.
  // All scratch is released on every return; inputs/counters remain immutable.
  bool verify(const graph&, const load_options&, const fitch_options&, error&,
              fitch_validation_metrics* = nullptr) const noexcept;
};

enum class fitch_job_status { pending, running, succeeded, failed, cancelled };
// Private range journals reserve min(range source endpoint score, global cap).
// Capacity SUM can exceed that logical cap, but not the source endpoint score.
struct fitch_generate_lane {
  memory_budget* memory{};
  uint64_t first_tile{}, tile_count{};
  fitch_job_status status{fitch_job_status::pending};
  error problem{};
  fitch_metrics generation{};
  uint64_t total_ns{};
};
// Executor-assigned tile ranges; private budgets outlive join/count checks.
// Validation geometry repeats per lane; active_sites is this range and other
// work is actual. Opt-in errors select tile/local failure before per-node and
// per-edge count equality; the serial verify API retains its existing order.
struct fitch_verify_lane {
  memory_budget* memory{};
  uint64_t first_tile{}, tile_count{};
  fitch_job_status status{fitch_job_status::pending};
  error problem{};
  fitch_validation_metrics validation{};
  uint64_t total_ns{};
};
struct fitch_job {
  uint64_t id{};
  const tree_fitch* owner{};
  graph* output{};
  load_options options{};
  fitch_options algorithm{};
  fitch_metrics reassignment{};
  fitch_validation_metrics validation{};
  error problem{};
  fitch_job_status status{fitch_job_status::pending};
};
struct fitch_batch_options {
  memory_budget* memory{};
  uint32_t workers{1};
  uint64_t aggregate_owned_bytes{uint64_t{4} << 30};
  uint64_t worker_stack_bytes{uint64_t{256} << 10};
  uint64_t maximum_frame_bytes{4096};
  ogi::stop_token cancellation{};
};
struct fitch_batch_metrics {
  uint32_t workers_requested{}, workers_used{};
  uint64_t submitted{}, succeeded{}, failed{}, cancelled{};
  // Observed overlapping job-body lifetimes after the first cancellation
  // check, through reassignment/verification. NOT CPU concurrency or parallel
  // work within a tree; no minimum overlap beyond one entered job is promised.
  uint64_t peak_active_job_lifetimes{};
  // Both queue fields are BYTES, not slots. Control includes aligned root
  // payloads/slack/headers. Queue contributes planned virtual span in both pools.
  uint64_t queue_capacity{}, queue_bytes{}, stack_bytes{}, frame_bytes{}, scope_bytes{}, control_bytes{};
  // Unique input/controller current charges + private LIMITS + control roots;
  // admission reservation is neither actual allocation nor retained live.
  uint64_t aggregate_reserved_bytes{}, owned_live_bytes{};
  // Conservative SUM of independent peaks, NOT observed simultaneous high-water.
  uint64_t owned_peak_upper_bound_bytes{}, scratch_peak_upper_bound_bytes{};
  uint64_t allocation_count{}, tracked_copy_bytes{};
  // Acquired graph+runtime backing, including transient released runtime roots.
  uint64_t planned_bytes{}, reserved_bytes{}, metadata_bytes{}, index_bytes{}, virtual_bytes{};
  uint64_t prepare_ns{}, batch_ns{};
};

// Caller records/owners/inputs/budgets are stable through full join+pool stop.
// Input graphs/budgets may repeat; private output budgets must be distinct from
// ALL inputs/controller/other outputs. Both reassignment and exact validation run
// in workers. Successful siblings survive logical failures; error is smallest
// failing logical ID then slot. Cancellation is at synchronous phase boundaries.
bool fitch_batch(fitch_job*, size_t count, const fitch_batch_options&,
                 fitch_batch_metrics&, error&) noexcept;

}  // namespace ogi_phylo
