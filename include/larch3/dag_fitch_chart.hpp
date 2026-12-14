#pragma once
#include <larch3/graph.hpp>
#include <larch3/dag_fitch_chart_boundary.hpp>
namespace matsen {
struct dag_fitch_chart_extension_limits;
struct dag_fitch_chart_extension_view;
// Synchronous read-only observation after successful adoption only. The map
// expires on return. Do not retain it or reenter the chart. The observer
// owns its separate resource accounting and cannot reject the handoff.
struct dag_fitch_chart_extension_observer {
  void* context{};
  void (*adopted)(void*,const graph&,const dag_fitch_chart_extension_view&) noexcept {};
};
enum class dag_fitch_chart_status : uint8_t {unavailable,ready,optimal,incomplete,invalid,unsupported};
enum class dag_fitch_chart_stop : uint8_t {none,work_limit,combination_limit,state_limit,pattern_limit,memory_limit,cancelled,invalid,unsupported};
enum class dag_fitch_chart_phase : uint8_t {unavailable,seed,seed_root,relaxation,frontier,root,complete,stopped};
struct dag_fitch_chart_limits {
  // ALL SIX numeric limits require 1..UINT64_MAX-1. Zero (or UINT64_MAX)
  // is an unsupported bound configuration, NOT exhausted search: initialize
  // returns false, errc::invalid_graph, status/stop=invalid, initialized=false.
  uint64_t max_work{600000000000ULL},max_combinations{1000000},max_states{1000000},max_patterns{1000000};
  uint64_t max_nodes{1000000},max_edges{4000000};ogi::stop_token cancellation{};
  // First-parse and singleton reuse apply only to ordinary reference-UA charts;
  // fixed-exterior/profile objectives keep the all-node seed/frontier path.
  // All Source alternatives remain in relaxation/full-frontier enumeration.
  // All controls off retains the general arithmetic and all-node reference.
  bool first_parse_seed{true},singleton_reuse{true},unit_reductions{true};
  // Skip only optional relaxed DP; coherent solve/witness APIs stay supported.
  bool relaxation{true};
  // Optional borrowed stop check. The context outlives this chart; a true
  // result interrupts a charged operation without withdrawing a closed seed.
  void* interruption_context{};
  bool (*interrupted)(void*) noexcept {};
  // Opt in to reference-relative rows. Dense storage remains available per
  // row when packed exceptions would be larger than a full mask vector.
  bool sparse_profiles{};
  // Select once at preparation from compressed terminal support and setup
  // costs. Explicit sparse_profiles takes precedence. Both false forces dense.
  bool adaptive_profiles{};
};
struct dag_fitch_chart_extension_metrics {
  // Lifetime counters share the originally captured chart limits.
  uint64_t attempts{},applied{},generation{1},mapping_work{},metadata_work{},remap_work{},repair_work{};
  // Current/last admitted generation observations, never extra allowances.
  uint64_t previous_nodes{},previous_edges{},previous_value{},affected_nodes{},reused_nodes{},folded_nodes{};
  // New rows are current frontier records (fold rebuilds included), not novel
  // biology. SKIPPED_PRODUCTS counts old-only tuples omitted directly; its
  // UINT64_MAX sentinel means this diagnostic count overflowed.
  uint64_t repaired_nodes{},unchanged_nodes{},new_rows{},cheaper_rows{},evaluated_products{},skipped_products{};
  bool adopted{},pending{},previous_value_available{},observations_rebound{},relaxed_invalidated{};
};
struct dag_fitch_chart_metrics {
  dag_fitch_chart_status status{dag_fitch_chart_status::unavailable};dag_fitch_chart_stop stop{dag_fitch_chart_stop::none};
  uint64_t nodes{},edges{},leaves{},sites{},patterns{},observation_entries{};
  uint64_t work{},preparation_work{},search_work{},materialization_work{},combinations{},states{},deduplicated{};
  uint64_t profile_bytes{},backpointer_bytes{},copy_bytes{},validation_ns{},owner_current_bytes{},owner_peak_bytes{};
  // CLOSURE_GAP is the nonnegative root-response penalty, excluding the fixed
  // outside constant. It is diagnostic and never the materialized TREE's UA.
  uint64_t best_score{},closure_gap{};
  bool attempted{},initialized{},completed{},optimal{},witness_available{},cancelled{};
  dag_fitch_chart_phase phase{dag_fitch_chart_phase::unavailable};
  uint64_t advances{},events{},seed_work{},bound_work{},frontier_work{},bound_patterns_completed{};
  uint64_t seeded_nodes{},completed_nodes{},current_node{__UINT64_MAX__},current_pattern{__UINT64_MAX__};
  // Planned/seeded/skipped exclude UA. Selection/deterministic WORK are subsets
  // of preparation_work. Deterministic nodes include terminals; singleton
  // frontiers count reused INNER rows only. Binary patterns count complete
  // two-child mask joins; unit-edge reductions count relaxed edge/class calls.
  uint64_t seed_planned_nodes{},seed_skipped_nodes{},seed_selection_work{},deterministic_nodes{},deterministic_work{},singleton_frontiers{};
  uint64_t binary_join_patterns{},unit_edge_reductions{};
  // Historical first-parse UA value survives later full-frontier improvement.
  // Available only after that selected parse's successful root closure.
  uint64_t first_parse_value{};
  // Mode flags describe an admitted owner; seed_plan_ready separately grants a
  // complete planned walk. No mode flag grants a score/bound or completion.
  bool first_parse_value_available{},seed_plan_ready{},first_parse_seed{},singleton_reuse{},unit_reductions{};
  bool relaxation{true};dag_fitch_chart_extension_metrics extension{};
  uint64_t lower_bound{},relaxed_lower_bound{};
  bool paused{},terminal{},quota_reached{},lower_bound_available{},relaxation_complete{};
  // Preparation observations, available before seed/frontier enumeration.
  // Structural counts include UA. Payload sizes exclude allocation capacity,
  // growth overlap, indexes and backpointers; they are not memory admission.
  uint64_t source_child_groups{},source_alternative_groups{},max_group_alternatives{},max_node_child_groups{};
  uint64_t pattern_payload_bytes{},sparse_pattern_payload_bytes{},seed_mask_payload_upper{},relaxed_plane_payload_bytes{};
  bool pattern_descriptors_ready{},structural_metadata_ready{},seed_mask_payload_upper_available{},relaxed_plane_payload_available{};
  // Scope of BEST_SCORE/LOWER_BOUND/RELAXED_LOWER_BOUND. Fixed-exterior values
  // include OUTSIDE_CONSTANT once and belong only to this graft grammar with
  // its frozen exterior, never the whole original Source span or tree space.
  dag_fitch_chart_objective objective{dag_fitch_chart_objective::reference_ua};
  uint64_t outside_constant{},boundary_columns{},boundary_payload_bytes{};
  bool boundary_ready{};
  // Typed profile model: root values include profile_offset once; proper-node
  // inside values exclude it. Scientific provenance is established by caller.
  uint64_t profile_offset{},active_source_nodes{},active_source_edges{},profile_terminals{},profile_columns{},terminal_mask_payload_bytes{};
  bool profile_basis{},profile_basis_ready{};
  // Explicit independent profile-emission calls do not debit kernel WORK.
  // Cumulative independent work saturates at UINT64_MAX (unknown on overflow).
  uint64_t independent_materialization_work{};
  // Sparse profiles encode (pattern, mask) in 32 bits. PROFILE_BYTES includes
  // packed rows, including compressed terminal copies. Sparse join counters
  // cover products and distinct visited classes, excluding root closure.
  uint64_t sparse_profile_bytes{},sparse_join_products{},sparse_join_patterns{};
  uint64_t sparse_to_dense{},dense_to_sparse{},dense_join_products{};
  // Effective row policy and whether automatic selection was used. Additive
  // repair keeps both fixed for the lifetime of the prepared observation basis.
  bool sparse_profiles{},adaptive_profiles{};
};
struct dag_fitch_chart_node_metrics {
  // Same SOURCE-qualified subtree domain. Proper-node INSIDE values are local
  // upper/lower bounds. UA reports closure in the captured objective instead,
  // including the frozen outside constant in fixed-exterior mode. Seed-only
  // upper values remain valid; no whole-Source/tree-space bound is implied.
  uint64_t source_node{},child_groups{},frontier_rows{},seed_state{__UINT64_MAX__},combinations{},deduplicated{};
  uint64_t coherent_inside{},relaxed_inside{};
  bool is_ua{},seed_available{},frontier_started{},frontier_complete{};
  bool coherent_inside_available{},relaxed_inside_available{};
  bool source_active{},profile_terminal{};
};
struct dag_fitch_chart_frontier_row {uint64_t source_node{},ordinal{},state_id{},baseline{},child_choices{};};
// First ORIGINAL one-based representative site; all reference columns count,
// including constant/all-reference sites. Reference A/C/G/T=0/1/2/3; mask bits
// A/C/G/T=1/2/4/8. No per-pattern baseline is implied.
struct dag_fitch_chart_profile_cell {uint64_t pattern{},representative_site{},weight{};uint8_t reference{},mask{};};
// ORIGINAL observation descriptor, independent of any coherent frontier row.
// Ordinary initialization covers every original column, including invariants.
// Typed profile mode covers supplied active columns only. No state mask or
// per-pattern fixed cost is implied.
struct dag_fitch_chart_pattern_descriptor {uint64_t pattern{},representative_site{},weight{};uint8_t reference{};};
// Call-only profile input on REAL SOURCE IDs. ACTIVE_NODES is the exact
// root-reachable Source topological subsequence when traversal stops at
// TERMINAL_NODES (active terminals only). UA is active, never terminal. Active
// real leaves are terminal; leaves below an inner capsule are inactive;
// inner terminals contract literal fixed Source TREEs. Their proper descendants
// are inactive, cannot overlap, and expand through real Source edges on emission.
// MASKS is pattern-major, masks[p*terminal_count+t], exactly MASK_COUNT cells,
// each1..15. PATTERNS have sequential IDs, original representative coordinates/
// reference and positive weights covering at most all original columns.
// FIXED_OFFSET is0..UINT64_MAX-1, a topology-independent constant added
// ONCE to root UB/LB. Unit child edges supply mask-disagreement penalties once.
// Arrays are consumed/copied in initialize; no later borrow survives. Zero
// patterns permits null pattern/mask pointers and yields constant-offset model.
// Caller establishes scientific provenance; kernel validates domain/shape and
// solves this supplied numerical model, without inventing scientific leaves.
struct dag_fitch_chart_profile_basis {
 const uint64_t* active_nodes{};size_t active_count{};
 const uint64_t* terminal_nodes{};size_t terminal_count{};
 const uint8_t* masks{};uint64_t mask_count{};
 const dag_fitch_chart_pattern_descriptor* patterns{};size_t pattern_count{};
 uint64_t fixed_offset{};
};
struct dag_fitch_chart_choice_row {uint64_t ordinal{},source_edge{},child_source_node{},child_state{};};
// COPY_BYTES is UINT64_MAX when provider-counter saturation makes it unknown.
struct dag_fitch_chart_witness_metrics {
  dag_fitch_chart_stop stop{dag_fitch_chart_stop::none};
  uint64_t nodes{},edges{},mutations{},alleles{},work{},copy_bytes{},finalization_ns{},validation_ns{};bool attempted{},completed{};
};
// SOURCE and original observations are immutable borrows (may alias); both
// graphs/providers outlive this owner. Internal SOURCE states are free in the
// objective. Ordinary observation initialization requires concrete reference/
// singleton records, uncondensed,
// unique singly named leaves and ordinary reference UA/one child-group only.
// Direct unary/n-ary joins retain source-qualified child-group correlations.
// Complete mask-profile + lowest aggregate-baseline dedup preserves objective,
// not every parse/tie or per-pattern/tension authority. closure_gap is NOT UA.
// OWNER/SCRATCH and source graph providers are distinct; source/observations
// may share a provider. All providers outlive their retained owners. Output
// provider is also distinct. Reference-UA zero-site graphs have objective zero;
// fixed-exterior zero-site graphs retain their declared outside constant.
// WORK, combinations and states are GLOBAL CUMULATIVE owner counters across
// initialize/advance/solve/captured materialize, never per-node/call refills.
// The explicit profile-only independent materializer has its own call allowance.
// WORK includes all three phases; combinations/states grow during advance/solve.
// Combinations include seed candidates, full products and UA closures. States
// include immutable seed records and full-frontier records (not just winners).
// Patterns are the one retained initialization domain; budget counters never
// reset. States include immutable historical repair versions. Positive-cap exhaustion is incomplete, unlike
// the zero/sentinel invalid-configuration refusal above. Tokens are call borrows.
// WORK counts inspected text/records, ordered genome-cursor calls, sparse-key
// comparisons/probes, coherent combinations, mask/state operations and emitted
// bytes. Allocation/zero-fill, bounded trie traversal inside a genome cursor,
// validate_semantics and graph finalization are outside WORK; the latter two
// are timed separately and bounded by graph/provider caps. WORK/combination/
// state/pattern exhaustion returns true/incomplete. Node/edge caps instead
// reject oversized INPUT graphs before owner creation: false/resource_limit,
// status/stop=unsupported. actual allocation/cancel/invalid errors return false. A real
// seed may remain available. Only completed+optimal certifies the whole family.
// A capped initialize may return true/incomplete with initialized=false; do not
// positively advance/solve then. A later emission failure does not withdraw an exact solve.
// advance quota bounds CLOSED EVENTS: one seed/full candidate or UA closure,
// OR one full relaxed-pattern DP. Actual combination counts exclude relaxed
// patterns: their two deltas sum to at most quota. Setup/control is paid WORK.
// Repair enumerates affected tuples directly. An empty affected cursor may
// close as one control event; reused-node skips otherwise spend only WORK.
// Seed precedes the independent-per-pattern relaxation, then full frontiers.
// LB is unavailable until ALL relaxed patterns complete. Certified lower_bound
// is relaxed_lower_bound until exact completion, then equals coherent best_score;
// the original relaxed value remains separate. UB requires witness_available;
// independent materialization/Fitch verification is a separate TREE receipt.
// Quota yields resume; captured caps, cancellation and admitted failures in
// advance/solve enumeration stop it terminally. No completed tuple/pattern or node setup is replayed/refilled.
class dag_fitch_chart {
  struct state;state* state_{};memory_budget* memory_{};
  uint64_t incarnation_{1};
  bool initialize_impl(const graph&,const graph&,memory_budget&,memory_budget&,
      dag_fitch_chart_limits,const dag_fitch_chart_boundary*,dag_fitch_chart_metrics&,error&,uint64_t=__UINT64_MAX__) noexcept;
  bool materialize_impl(graph&,const load_options&,memory_budget&,dag_fitch_chart_witness_metrics&,error&,
      buffer<uint64_t>*,buffer<uint64_t>*,ogi::stop_token,uint64_t,bool) noexcept;
 public:
  dag_fitch_chart() noexcept=default;~dag_fitch_chart();
  dag_fitch_chart(const dag_fitch_chart&)=delete;dag_fitch_chart& operator=(const dag_fitch_chart&)=delete;
  // Call WORK narrows this preparation without changing captured LIMITS.
  // Capped preparation stays terminal/uninitialized, never refilled by advance.
  // Semantic validation stays separately timed outside numerical WORK.
  bool initialize(const graph& source,const graph& original_observations,memory_budget& owner,
      memory_budget& scratch,dag_fitch_chart_limits,dag_fitch_chart_metrics&,error&,uint64_t max_call_work=__UINT64_MAX__) noexcept;
  // Same ordinary local Source-CG/observations domain, with the synthetic UA
  // edge replaced ONLY in the objective by the exact frozen exterior response.
  // Existing reference-UA initialization is unchanged. Boundary bytes are read
  // only during this call; no later boundary/provider borrow survives it.
  // Coherent closure sums every original column's outside response, even when
  // identical inside-pattern columns have different outside masks. Relaxation
  // independently minimizes each outside-mask subpopulation before summing;
  // both include the frozen outside constant once. Zero sites score that
  // constant. Partial preparation exposes no boundary-ready or bound authority.
  // Captured finite caps/cancellation/partial semantics match ordinary init.
  // OBJECTIVE/OUTSIDE_CONSTANT/BOUNDARY_COLUMNS tag even refused/partial output
  // metrics; only BOUNDARY_READY grants a complete consumed response.
  // BEST_SCORE is a fixed-exterior graft objective; whole materialization and
  // independent original-observation verification remain the caller's job.
  bool initialize(const graph& source,const graph& original_observations,memory_budget& owner,
      memory_budget& scratch,dag_fitch_chart_limits,dag_fitch_chart_boundary,
      dag_fitch_chart_metrics&,error&) noexcept;
  // Typed projected model on real Source IDs, with ordinary reference-UA
  // closure and fixed_offset already included in root values. Source remains
  // immutable/borrowed; copied input arrays can retire after this call. Graph
  // caps/validation stay finite; ordinary leaf-observation pattern preparation
  // is bypassed entirely. Mask/frontier rows and traversal use only the
  // active plan. Never grants an ordinary whole-observation/tension basis.
  bool initialize_profiles(const graph& source,memory_budget& owner,memory_budget& scratch,
      dag_fitch_chart_limits,dag_fitch_chart_profile_basis,
      dag_fitch_chart_metrics&,error&) noexcept;
  bool solve(memory_budget& scratch,dag_fitch_chart_metrics&,error&,ogi::stop_token={},uint64_t max_call_work=__UINT64_MAX__) noexcept;
  // Advance only remaining PLANNED seed events, stopping at the first coherent
  // SOURCE parse before relaxed DP/frontier enumeration. An existing witness
  // is a pure observation. Shares captured caps/counters and may return true
  // incomplete without a witness. A seed is an upper bound, never a span optimum.
  // First means the first stored Source UA edge, then the first stored outgoing
  // edge of each child group recursively. Its named terminals are checked
  // complete. Off-parse INNER seed availability remains false; later phases
  // retain every Source node/alternative. Quota includes one UA closure event.
  bool seed_witness(memory_budget& scratch,dag_fitch_chart_metrics&,error&,ogi::stop_token={}) noexcept;
  // Zero is pure observation. Positive quota is finite; solve drains this SAME
  // retained machine. No mid-pattern/candidate continuation is claimed.
  bool advance(uint64_t quota,memory_budget& scratch,dag_fitch_chart_metrics&,error&,ogi::stop_token={},uint64_t max_call_work=__UINT64_MAX__) noexcept;
  // Extend a COMPLETED ordinary reference-UA coherent chart by an actually
  // checked additive node/edge/child-group embedding. Original named observations,
  // reference and full pattern basis stay identical. Fixed/profile/nonadditive
  // changes refuse; caller may choose an explicitly separate cold solve.
  // New rows, cheaper same-profile rows and previously losing products repair
  // through actual parent dependencies. Many-to-one folds admit cross-products;
  // unchanged complete profile-to-cost semantics, not row counts, stop repair.
  //
  // EXTENSION.ADOPTED identifies this call's binding on EVERY return. False
  // preserves old Source/rows (paid lifetime counters may grow). True atomically
  // adopts NEW_SOURCE after checked staging and returns with repair pending.
  // Current optimum/UB/LB/relaxed flags clear; materialization refuses pending
  // repair. Later bounded solve/advance restores current-generation authority.
  // Independently checked owned incumbents remain the caller's responsibility.
  //
  // Old Source stays alive/immutable through the call and may retire after
  // adoption: all retained choices are owned/translated. If observations aliased
  // old Source they also rebind to NEW_SOURCE; otherwise that distinct original
  // observation borrow remains pinned. Current graph-basis identities follow
  // those actual pointers. New Source/provider stay alive until next adoption
  // or reset. Scratch differs from owner and every held graph/provider.
  //
  // Original WORK/state/combination caps remain cumulative lifetime limits.
  // Trailing MAX_CALL_WORK only narrows this call (sentinel=remaining lifetime),
  // never refills/raises a cap. solve/advance use that same rule; a cap within
  // an event stops terminally, not at a resumable numerical partial.
  // Zero extension WORK refuses before adoption; positive-quota solve/advance
  // with zero allowance stops at its first charged step. Quota zero is observation.
  // Exact root LB can be ready with optional relaxation unavailable. Fresh bounded tension
  // may use copied original descriptors, never an invented relaxed receipt.
  bool extend_source(const graph& new_source,memory_budget& scratch,dag_fitch_chart_extension_limits,
      dag_fitch_chart_metrics&,error&,ogi::stop_token={},uint64_t max_call_work=__UINT64_MAX__,
      dag_fitch_chart_extension_observer={}) noexcept;
  bool inspect(dag_fitch_chart_metrics&,error&) const noexcept;
  // Identity within this live chart object's lifetime. Every reset invalidates
  // captured values, including an identical reinitialization at the same graph
  // addresses. The object must still outlive consumers; this is not ownership
  // or score authority. Zero permanently refuses initialization on exhaustion.
  uint64_t incarnation() const noexcept {return incarnation_;}
  // Allocation-provider identity only; no lifetime/readiness/score authority.
  bool is_owner_provider(const memory_budget& provider) const noexcept {return memory_==&provider;}
  // Reference-objective pattern basis for ordinary tension consumers; false
  // for fixed-exterior charts. Exact graph identities, not generation checks.
  // Callers keep both borrowed graphs immutable until reset/destruction.
  bool is_pattern_basis_for(const graph& source,const graph& original_observations) const noexcept;
  // Pure captured graph-object identity for both objectives, even after a
  // partial initialization. Grants no descriptor/readiness/score authority.
  // Summary/materialization consumers separately inspect their needed flags.
  bool is_graph_basis_for(const graph& source,const graph& original_observations) const noexcept;
  // Available iff pattern_descriptors_ready, even with zero sites/patterns or
  // after later enumeration stops.
  // A later seed-plan refusal preserves complete descriptors; incomplete
  // observation/pattern preparation does not make them ready.
  // Profile mode describes only supplied active columns; elided columns reside
  // in profile_offset and are never fabricated as observation descriptors.
  // Pure bounded copy; first==end is valid, failure preserves cells/count.
  bool copy_patterns(uint64_t first_pattern,dag_fitch_chart_pattern_descriptor*,size_t capacity,size_t& copied,error&) const noexcept;
  // Pure bounded copies: no allocation, WORK/copy debit, source refresh or
  // borrowed buffer. Failure preserves cells/count. Partial-node rows can have
  // baseline/backpointer improvements after advance; IDs are owner-local.
  // Profiles expose masks+aggregate baseline, NOT per-pattern baseline costs.
  // Success copies min(capacity,remaining); first==end is valid/empty. Bad
  // node/row/first>end or null with positive capacity preserves cells/count.
  // Zero capacity is pure but still validates the coordinates.
  // UA has no free-state frontier rows; inspect_node provides its whole bounds.
  bool inspect_node(uint64_t source_node,dag_fitch_chart_node_metrics&,error&) const noexcept;
  bool inspect_frontier(uint64_t source_node,uint64_t row,dag_fitch_chart_frontier_row&,error&) const noexcept;
  bool copy_frontier(uint64_t source_node,uint64_t first,dag_fitch_chart_frontier_row*,size_t capacity,size_t& copied,error&) const noexcept;
  bool copy_profile(uint64_t source_node,uint64_t row,uint64_t first_pattern,dag_fitch_chart_profile_cell*,size_t capacity,size_t& copied,error&) const noexcept;
  bool copy_choices(uint64_t source_node,uint64_t row,uint64_t first_choice,dag_fitch_chart_choice_row*,size_t capacity,size_t& copied,error&) const noexcept;
  // Follow the exact immutable derivation named by a returned CHILD_STATE,
  // including retained seeds/history absent from the current child frontier.
  // IDs belong only to this chart incarnation/current Source generation. Same
  // pure-copy/failure-preservation contract as copy_choices; no score authority.
  bool copy_state_choices(uint64_t state_id,uint64_t first_choice,dag_fitch_chart_choice_row*,size_t capacity,size_t& copied,error&) const noexcept;
  // Return the chosen Source edge ordinals in breadth-first order. The UA
  // edge comes first. This view grants derivation identity, not a score.
  // The caller supplies independent work and storage for the selection walk.
  bool select_source_witness(const graph&,memory_budget&,uint64_t max_work,
      buffer<uint64_t>& edges,uint64_t& work,error&,ogi::stop_token={}) const noexcept;
  // Fresh owned SOURCE-CG parse, sampler-compatible runtime source IDs. Its
  // stored cost can exceed best_score: consumer freshly Fitch-reassigns/verifies.
  // Fixed-exterior mode still emits ONLY this local Source-CG parse, with its
  // ordinary container UA. It does not emit a whole fixed-exterior witness,
  // and its local reference-UA reassigned score need not equal BEST_SCORE.
  // In profile mode, literal inner-terminal Source TREEs expand completely;
  // emitted records remain Source-CG and grant no canonical score/UA receipt.
  // Optional runtime->SOURCE maps bind output.memory. Failed output is partial,
  // maps clear; caller destroys it. Shares captured WORK; all paid prefixes stay.
  // Optional MAX_WORK narrows this emission call cumulatively (default keeps
  // the captured remaining allowance); it never refills the owner budget.
  // This separate emission receipt preserves the enumeration cursor/solve
  // status on failure; later advances may use remaining WORK and a fresh token.
  bool materialize_source_witness(graph&,const load_options&,memory_budget& scratch,
      dag_fitch_chart_witness_metrics&,error&,buffer<uint64_t>* source_nodes=nullptr,
      buffer<uint64_t>* source_edges=nullptr,ogi::stop_token={},uint64_t max_work=__UINT64_MAX__) noexcept;
  // PROFILE mode only: same real-Source expansion/ownership receipt, with a
  // positive finite independently metered MAX_WORK. Kernel captured WORK,
  // solve/cursor/status and limits remain unchanged. No refill/limit raise.
  // Reported call work debits the caller's separate expansion allowance.
  bool materialize_profile_witness(graph&,const load_options&,memory_budget& scratch,uint64_t max_work,
      dag_fitch_chart_witness_metrics&,error&,buffer<uint64_t>* source_nodes=nullptr,
      buffer<uint64_t>* source_edges=nullptr,ogi::stop_token={}) noexcept;
  void reset() noexcept;
};
}
