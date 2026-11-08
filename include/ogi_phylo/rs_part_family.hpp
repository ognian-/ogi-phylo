#pragma once
#include <ogi_phylo/rs_part_types.hpp>

namespace ogi_phylo {
namespace rs_scaffold_detail {struct domain;}
namespace rs_chart_session_detail {struct core;struct batch;}
namespace rs_chart_builder_detail {struct version;}
// Query-owned LEFT attached responses only: no outside D, UA, TOTAL or UB.
struct rs_part_left_cache_metrics {
  uint64_t entries{},rows{},payload_bytes{},charge_bytes{},work{},binding_work{};
  uint64_t tiles{},node_class_cells{},topologies_prepared{},entries_prepared{},hits{},lookups{};
  // DAG source occurrences include each compiled root separately; unique
  // nodes/edges retain ordered identity. Compile work is a subset of work.
  uint64_t dag_source_nodes{},dag_unique_nodes{},dag_unique_edges{},dag_intern_probes{},dag_compile_work{},dag_batches_prepared{};
  bool failed{},cancelled{};
};
class rs_part_family;
// Budget and pinned original backing budgets outlive this serial query owner.
// Failure is terminal until destruction; incomplete entries are never readable.
class rs_part_left_cache {
  struct state;state* data_{};memory_budget* memory_{};rs_part_left_cache_metrics metrics_{};
  friend class rs_part_family;
 public:
  explicit rs_part_left_cache(memory_budget& query) noexcept:memory_{&query}{}
  ~rs_part_left_cache();
  rs_part_left_cache(const rs_part_left_cache&)=delete;
  rs_part_left_cache& operator=(const rs_part_left_cache&)=delete;
  void inspect(rs_part_left_cache_metrics&) const noexcept;
};
struct rs_part_option_view {
  const rs_fold* source{};uint64_t node{__UINT64_MAX__};
};
// Owned numbers only, published together after a complete search. Verification
// refers to the independent whole seed or strict-incumbent witness; selection
// neither emits an owned display nor performs a fresh final-display score.
struct rs_part_joint_selection {
  uint64_t partition{__UINT64_MAX__},choices[2]{},partition_derivation{},derivation{__UINT64_MAX__};
  uint64_t score{},ua_score{};
  bool completed{},verified{};
};
// Value-only phases of one immediate construction/correspondence/search.
// Preparation constructs the domain/context without a separate whole seed;
// search performs that fresh whole check before any UB. No family escapes.
struct rs_part_prepare_select_metrics {
  rs_part_family_metrics preparation{};rs_part_joint_metrics search{};
  rs_context_inside_reuse_metrics inside_reuse{};
  uint64_t work{},correspondence_work{};
  bool correspondence_completed{},completed{},cancelled{};
};
// Value-only phases of one privately owned nonidentity A prefix and B query.
// Prefix totals are contextual diagnostics, not a separate whole witness.
struct rs_part_prefix_select_metrics {
  rs_part_prepare_select_metrics selection{};
  uint64_t work{},prefix_work{},selector_work{},cut{__UINT64_MAX__};
  uint64_t prefix_contextual_total{},materialized_nodes{},materialized_clade_members{},topology_copy_bytes{};
  bool prefix_emitted{},selection_attempted{},completed{},cancelled{};
};
// Structural fixed2 emission and one immediate current-C numeric search.
// prefix carries no accepted TOTAL/UA or whole-verification flag. The NEW
// SELECT whole check verifies that same private carrier before any local UB.
struct rs_part_pair_prefix_select_metrics {
  rs_part_pair_display_metrics prefix{};
  rs_part_prepare_select_metrics selection{};
  uint64_t work{},selector_work{},cut{__UINT64_MAX__};
  bool selection_attempted{},completed{},cancelled{};
};
// A bound consumes every class or stops at an admissible proper tile prefix.
enum class rs_part_bound_policy : uint8_t { complete,tile_prefix };
// One proper-clade language with alternative ordered binary root partitions,
// each having two fixed child slots, bound to ONE whole carrier's frozen
// outside D and full original observation domain.
// This is not a partial rs_fold. Anchor choices are first; exact ordered fixed
// topology duplicates keep their first option. Native cut IDs are live form
// indices, never checkpoint wire IDs. Family and pinned source/observation
// budgets outlive this owner; source wrappers may retire. Mutation is serial.
// Failed initialization may retain private partial allocations/pins until
// destruction, while remaining unusable and publishing no family/display.
// Each native operation has its own supplied work cap; materialize includes
// its tuple DP and full verification. The authored command passes remaining
// limits across selector, initialization and materialization cumulatively.
class rs_part_family {
  friend struct rs_chart_builder_detail::version;
  friend class rs_chart_session;
  friend struct rs_chart_session_detail::core;
  friend struct rs_chart_session_detail::batch;
  struct state;
  struct state_policy {
    static bool try_retain(state*) noexcept;
    static void release(state*) noexcept;
  };
  ogi::intrusive_owner<state,state_policy> data_{};bool attempted_{};
  // Current roster length for append admission/classification, separate from
  // the immutable preparation-origin sources_checked snapshot.
  uint64_t source_count_{};
  using pair_display=rs_part_pair_display_metrics;
  enum class finish_policy : uint8_t {owned_display,numeric_selection,prepared_numeric_selection};
  enum class seed_policy : uint8_t {verify_preparation,immediate_search,topology_only};
  enum class display_finish : uint8_t {owned_verified,immediate_selection};
  enum class prefix_check : uint8_t {current_carrier,emitted_context};
  enum class global_origins : uint8_t {verified_families,owned_pending};
  using active_profile=rs_context::active_profile;
  using profile_binding=rs_context::profile_binding;
  using profile_role=rs_context::profile_role;
  bool materialize_selected(display_finish,uint64_t,uint64_t,uint64_t,rs_fold&,const load_options&,
      memory_budget&,rs_context_limits,rs_part_display_metrics&,error&) const noexcept;
  static bool prepare_and_select_selected(prefix_check,uint64_t,const rs_fold&,uint64_t,const rs_fold* const*,size_t,
      const rs_part_family&,bool,bool,memory_budget&,memory_budget&,const load_options&,rs_part_family_limits,
      rs_part_joint_selection&,rs_part_prepare_select_metrics&,error&,rs_part_left_cache* =nullptr,
      rs_part_bound_policy =rs_part_bound_policy::complete) noexcept;
  static bool prepare_corresponding(rs_part_family&,prefix_check,uint64_t,const rs_fold&,uint64_t,
      const rs_fold* const*,size_t,const rs_part_family&,bool,memory_budget&,memory_budget&,const load_options&,
      rs_part_family_limits,rs_part_prepare_select_metrics&,error&,const rs_context* =nullptr,
      active_profile* =nullptr,const profile_binding* =nullptr,profile_role =profile_role::none) noexcept;
  bool score_display_selected(bool,uint64_t,uint64_t,uint64_t,memory_budget&,rs_context_limits,
      rs_part_display_metrics&,error&) const noexcept;
  bool bound_selected(uint64_t,uint64_t,const rs_fold&,memory_budget&,rs_context_limits,
      rs_part_joint_metrics&,uint64_t&,error&) const noexcept;
  bool optimize_disjoint_global_selected(global_origins,const rs_part_family&,const rs_part_family&,
      const rs_fold* const*,size_t,uint64_t,byte_view,bool,rs_fold&,const load_options&,const load_options&,
      memory_budget&,memory_budget&,rs_part_family_limits,rs_part_triple_metrics&,rs_part_triple_global_metrics&,error&) const noexcept;
  bool optimize_selected(finish_policy,rs_fold*,rs_part_joint_selection*,const load_options&,
      memory_budget&,rs_part_joint_limits,rs_part_joint_metrics&,error&,rs_part_left_cache* =nullptr,
      const rs_part_family* =nullptr) const noexcept;
  bool select_disjoint_prefix_selected(rs_part_left_cache*,const rs_part_pair_choice&,const rs_part_family&,
      const rs_fold* const*,size_t,uint64_t,byte_view,bool,bool,rs_part_bound_policy,const load_options&,memory_budget&,memory_budget&,
      const load_options&,rs_part_family_limits,rs_part_joint_selection&,rs_part_prefix_select_metrics&,error&) const noexcept;
  bool initialize_selected(const rs_fold&,uint64_t,const rs_fold* const*,size_t,
      memory_budget&,memory_budget&,rs_part_family_limits,rs_part_family_metrics&,bool,seed_policy,error&,
      const rs_context* =nullptr,rs_context_inside_reuse_metrics* =nullptr,const rs_context* =nullptr,
      rs_context* =nullptr,active_profile* =nullptr,const profile_binding* =nullptr,
      profile_role =profile_role::none) noexcept;
  bool materialize_disjoint(display_finish,const rs_part_family&,const rs_part_pair_choice (&)[2],rs_fold&,
      const load_options&,memory_budget&,rs_context_limits,pair_display&,error&) const noexcept;
  bool materialize_disjoint_selected(display_finish,const rs_part_family&,const rs_part_pair_choice (&)[2],
      rs_fold&,const load_options&,memory_budget&,rs_context_limits,pair_display&,error&) const noexcept;
  // Only the fixed two-/three-clade entry points instantiate these cores.
  template<unsigned Count>
  bool materialize_disjoint_product(display_finish,const rs_part_family* const (&)[Count],const rs_part_pair_choice*,
      rs_fold&,const load_options&,memory_budget&,rs_context_limits,pair_display&,error&) const noexcept;
  template<unsigned Count,class Report>
  bool optimize_disjoint_product(const rs_part_family* const (&)[Count],rs_fold&,const load_options&,
      memory_budget&,rs_context_limits,uint64_t,Report&,error&) const noexcept;
  static bool bind_scaffold(const rs_fold&,const rs_fold* const*,size_t,const rs_scaffold_part*,size_t,
      memory_budget&,memory_budget&,rs_part_family_limits,rs_scaffold_detail::domain&,
      rs_scaffold_metrics&,error&,rs_scaffold_trace*) noexcept;
  static bool bind_closed_parts(const rs_fold&,const rs_fold* const*,size_t,const rs_scaffold_part*,size_t,
      memory_budget&,memory_budget&,rs_part_family_limits,rs_scaffold_detail::domain&,
      rs_scaffold_metrics&,error&,rs_scaffold_trace*,bool disjoint) noexcept;
  struct chart_prefix_request;
  struct chart_fanout_request;
  struct chart_search_request;
  static rs_scaffold_outcome chart_selected(const rs_fold&,const rs_fold* const*,size_t,
      const rs_scaffold_part*,size_t,const rs_chart_band*,rs_fold&,const load_options&,
      memory_budget&,memory_budget&,rs_part_family_limits,rs_chart_metrics&,error&,rs_chart_trace*,chart_prefix_request*,chart_search_request* =nullptr) noexcept;
  static rs_scaffold_outcome chart_optimize_selected(const rs_fold&,const rs_fold* const*,size_t,
      const rs_scaffold_part*,size_t,const rs_chart_band*,rs_fold&,const load_options&,memory_budget&,memory_budget&,
      rs_part_family_limits,uint64_t,uint64_t,rs_chart_optimize_metrics&,error&,rs_chart_optimize_trace*) noexcept;
  static rs_scaffold_outcome chart_prefix_selected(const rs_fold&,const rs_fold* const*,size_t,
      const rs_scaffold_part*,size_t,const rs_chart_band*,uint64_t,uint64_t,rs_fold&,const load_options&,
      memory_budget&,memory_budget&,rs_part_family_limits,rs_chart_prefix_metrics&,error&,rs_chart_prefix_trace*,
      chart_fanout_request* =nullptr) noexcept;
  static rs_scaffold_outcome chart_fanout_selected(const rs_fold&,const rs_fold* const*,size_t,
      const rs_scaffold_part*,size_t,const rs_chart_band*,uint64_t,uint64_t,uint64_t,rs_fold&,const load_options&,
      memory_budget&,memory_budget&,rs_part_family_limits,rs_chart_fanout_metrics&,error&,rs_chart_fanout_trace*) noexcept;
  static rs_scaffold_outcome scaffold_selected(const rs_fold&,const rs_fold* const*,size_t,
      const rs_scaffold_part*,size_t,rs_fold&,const load_options&,memory_budget&,memory_budget&,
      rs_part_family_limits,rs_scaffold_metrics&,error&,rs_scaffold_trace*,rs_scaffold_optimize_metrics*,rs_scaffold_search_mode) noexcept;
 public:
  rs_part_family() noexcept=default;
  ~rs_part_family();
  rs_part_family(const rs_part_family&)=delete;
  rs_part_family& operator=(const rs_part_family&)=delete;
  // One exact compatible donor on the predecessor's unchanged carrier/cut and
  // original family budget. Ready immutable states only: duplicate projected
  // topology shares the family; changed topology clones bounded metadata and
  // shares its fixed context/verified preparation seed. Fresh counters are in
  // append, never inferred from retained preparation-origin work. The family,
  // source/observation and release-provider budgets outlive both wrappers.
  bool append_from(const rs_part_family& previous,const rs_fold& incoming,
      memory_budget& family,memory_budget& query,rs_part_family_limits,
      rs_part_family_metrics& preparation,rs_part_family_append_metrics& append,error&) noexcept;
  // Output owns current carrier IDs in carrier preorder under the query owner.
  // Success includes an empty complete list; no numeric/context authority is
  // produced. Failure clears the list while retaining actual partial metrics.
  static bool collect_chart_common_clades(const rs_fold& carrier,const rs_fold* const* ordered_sources,size_t count,
      rs_chart_band,memory_budget& query,rs_part_family_limits,buffer<uint64_t>& carrier_cuts,
      rs_chart_common_metrics&,error&) noexcept;
  // Same-carrier/same-band continuation preflight. Require every current
  // BEFORE common proper clade in incoming, after complete observation/policy
  // compatibility. Whole equality only grants source deduplication. A true
  // return may be completed-negative; admissible is never a score certificate.
  static bool inspect_chart_source(const rs_fold& carrier,const rs_fold* const* old_sources,size_t old_source_count,
      const rs_fold& incoming,rs_chart_band,memory_budget& query,rs_part_family_limits,rs_chart_source_metrics&,error&) noexcept;
  // Actual-count proper disjoint ports on one immutable fixed scaffold. The
  // complete part grammars yield a per-class relaxation LB, never a coherent
  // tuple optimum. An independently scored simultaneous identity supplies U
  // before numerical passes. A requested nonidentity tuple replaces it only
  // after fixed-row/whole equality; late resource stops retain actual identity.
  // Domain/query/output/source budgets differ. Optional trace owns only values.
  static rs_scaffold_outcome scaffold_bounds(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
      const rs_scaffold_part* parts,size_t part_count,rs_fold& destination,const load_options&,
      memory_budget& domain,memory_budget& query,rs_part_family_limits,rs_scaffold_metrics&,error&,
      rs_scaffold_trace* =nullptr) noexcept;
  static rs_scaffold_outcome chart_bounds(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
      const rs_scaffold_part* parts,size_t part_count,rs_fold& destination,const load_options&,
      memory_budget& domain,memory_budget& query,rs_part_family_limits,rs_chart_metrics&,error&,
      rs_chart_trace* =nullptr) noexcept;
  static rs_scaffold_outcome chart_bounds(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
      rs_chart_band,rs_fold& destination,const load_options&,memory_budget& domain,memory_budget& query,
      rs_part_family_limits,rs_chart_metrics&,error&,rs_chart_trace* =nullptr) noexcept;
  static rs_scaffold_outcome chart_prefix_bounds(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
      const rs_scaffold_part* parts,size_t part_count,uint64_t prefix_count,rs_fold& destination,const load_options&,
      memory_budget& domain,memory_budget& query,rs_part_family_limits,rs_chart_prefix_metrics&,error&,
      rs_chart_prefix_trace* =nullptr) noexcept;
  static rs_scaffold_outcome chart_prefix_bounds(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
      rs_chart_band,uint64_t prefix_count,uint64_t prefix_ordinal,rs_fold& destination,const load_options&,
      memory_budget& domain,memory_budget& query,rs_part_family_limits,rs_chart_prefix_metrics&,error&,
      rs_chart_prefix_trace* =nullptr) noexcept;
  // Complete the ordinary parent proof, then bound immediate raw siblings on
  // that same compiled chart. The cap counts started child transactions, not
  // DP completions. No candidate emission, adoption or branch UB is produced.
  static rs_scaffold_outcome chart_prefix_fanout(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
      const rs_scaffold_part* parts,size_t part_count,uint64_t parent_count,uint64_t max_children,
      rs_fold& destination,const load_options&,memory_budget& domain,memory_budget& query,rs_part_family_limits,
      rs_chart_fanout_metrics&,error&,rs_chart_fanout_trace* =nullptr) noexcept;
  static rs_scaffold_outcome chart_prefix_fanout(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
      rs_chart_band,uint64_t parent_count,uint64_t parent_ordinal,uint64_t max_children,
      rs_fold& destination,const load_options&,memory_budget& domain,memory_budget& query,rs_part_family_limits,
      rs_chart_fanout_metrics&,error&,rs_chart_fanout_trace* =nullptr) noexcept;
  // One compiled laminar chart and tiled plane, with complete prefix bounds
  // and fresh whole verification of strict coherent leaf gains. Input selectors
  // are zero. Limits count nonroot prefix transactions and extra witness
  // transactions separately; mandatory owned identity is outside both.
  static rs_scaffold_outcome chart_optimize(const rs_fold&,const rs_fold* const*,size_t,
      const rs_scaffold_part*,size_t,rs_fold&,const load_options&,memory_budget&,memory_budget&,rs_part_family_limits,
      uint64_t max_prefixes,uint64_t max_extra_witnesses,rs_chart_optimize_metrics&,error&,rs_chart_optimize_trace* =nullptr) noexcept;
  static rs_scaffold_outcome chart_optimize(const rs_fold&,const rs_fold* const*,size_t,
      rs_chart_band,rs_fold&,const load_options&,memory_budget&,memory_budget&,rs_part_family_limits,
      uint64_t max_prefixes,uint64_t max_extra_witnesses,rs_chart_optimize_metrics&,error&,rs_chart_optimize_trace* =nullptr) noexcept;
  // Optimize the same complete disjoint-port language, preserving the first
  // TOTAL winner. Input selectors must be zero. The identity is independently
  // verified before root bounds; only strict gains emit/freshly verify another
  // witness. The extra-witness cap counts started transactions, seed excluded.
  // Resource stops retain the actual owned incumbent; sources stay immutable.
  static rs_scaffold_outcome scaffold_optimize(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
      const rs_scaffold_part* parts,size_t part_count,rs_fold& destination,const load_options&,
      memory_budget& domain,memory_budget& query,rs_part_family_limits,uint64_t max_extra_witnesses,
      rs_scaffold_optimize_metrics&,error&,rs_scaffold_trace* =nullptr) noexcept;
  // Opt-in whole-port prefix relaxation and query-local original fixed-root
  // response reuse. Exhaustive remains the default signature above.
  static rs_scaffold_outcome scaffold_optimize(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
      const rs_scaffold_part* parts,size_t part_count,rs_fold& destination,const load_options&,
      memory_budget& domain,memory_budget& query,rs_part_family_limits,uint64_t max_extra_witnesses,
      rs_scaffold_search_mode,rs_scaffold_optimize_metrics&,error&,rs_scaffold_trace* =nullptr) noexcept;
  bool initialize(const rs_fold& anchor,uint64_t anchor_cut,const rs_fold* const* sources,size_t source_count,
      memory_budget& family,memory_budget& query,rs_part_family_limits,rs_part_family_metrics&,error&) noexcept;
  // Opt-in domain: at most64 external donors under the supplied source cap.
  // Exact ordered child-member
  // matches union slot options; different partitions remain alternatives.
  // initialize() retains its strict original ordered-child membership fence.
  bool initialize_partitioned(const rs_fold& anchor,uint64_t anchor_cut,const rs_fold* const* sources,size_t source_count,
      memory_budget& family,memory_budget& query,rs_part_family_limits,rs_part_family_metrics&,error&) noexcept;
  bool inspect(rs_part_family_metrics&,error&) const noexcept;
  bool inspect_partition(uint64_t,rs_part_partition_metrics&,error&) const noexcept;
  // Borrowed fixed source/node, valid only while this family remains alive.
  // Existing fixed accessors expose the exact canonical member identities.
  bool inspect_option(uint64_t partition,uint64_t slot,uint64_t choice,rs_part_option_view&,error&) const noexcept;
  bool usable() const noexcept;
  // RAW I_part=M_left+M_right joins frozen D once over ALL weighted classes.
  // No extra edge/reference closure; contextual_total makes no UA claim.
  bool score_display(uint64_t left,uint64_t right,memory_budget& query,rs_context_limits,
      rs_part_display_metrics&,error&) const noexcept;
  bool score_display(uint64_t partition,uint64_t left,uint64_t right,memory_budget& query,rs_context_limits,
      rs_part_display_metrics&,error&) const noexcept;
  // Splice into the WHOLE scaffold, emit an owned fixed tree and independently
  // verify TOTAL/obtain UA. Result pins observations, not family/option history.
  bool materialize_display(uint64_t left,uint64_t right,rs_fold& destination,const load_options&,
      memory_budget& query,rs_context_limits,rs_part_display_metrics&,error&) const noexcept;
  bool materialize_display(uint64_t partition,uint64_t left,uint64_t right,rs_fold& destination,const load_options&,
      memory_budget& query,rs_context_limits,rs_part_display_metrics&,error&) const noexcept;
  // Exact sum of row-major partition products in first-contributor order.
  // Only p0(0,0) is identity. Legacy display overloads select partition0.
  // Seed and each strict TOTAL gain are fully verified before updating UB/UA.
  // BnB joins a tiled all-right relaxation with frozen D once at each left prefix;
  // OFF visits the identical domain/order without bound pruning. First TOTAL
  // ties persist. All repeated operations share this supplied work cap and
  // existing byte budgets; every censor withdraws destination and totals.
  // Optional RIGHT minima cover all classes in O(C) query storage, prepared
  // once across each partition's right options, never across partitions;
  // uncached ON and OFF retain their old behavior.
  // Explicit early mode may stop a proper class-tile prefix once its weighted
  // LB reaches verified UB; remaining classes stay in scope with tail LB0.
  bool optimize(rs_fold& destination,const load_options&,memory_budget& query,rs_part_joint_limits,
      rs_part_joint_metrics&,error&) const noexcept;
  // Same search/independent seed and strict-incumbent whole verification,
  // finishing with staged numbers instead of a discarded owned display.
  // The output budget is still required for temporary incumbent witnesses.
  // Failure leaves selection untouched. Metrics describe completed search;
  // metrics.verified and final_display remain false without an owned finish.
  bool select(rs_part_joint_selection& selection,const load_options& incumbent_output,
      memory_budget& query,rs_part_joint_limits,rs_part_joint_metrics&,error&) const noexcept;
  // Original-domain entry for one query-owned cache; still freshly scores the
  // whole seed. BnB/RIGHT cache required; early mode truncates joins only.
  bool select_with_left_cache(rs_part_left_cache&,rs_part_joint_selection&,const load_options&,
      memory_budget&,rs_part_joint_limits,rs_part_joint_metrics&,error&) const noexcept;
  // Immediate conditioned BnB: own a private ephemeral family, check its
  // ordered domain against expected, and obtain a fresh whole search seed.
  // Current and expected carriers must delegate the SAME observation backing.
  // One limits.kernel cap covers construction, correspondence and search.
  // Failure leaves selection untouched; no usable/unverified family escapes.
  static bool prepare_and_select(const rs_fold& current,uint64_t cut,const rs_fold* const* sources,size_t source_count,
      const rs_part_family& expected,bool partitioned,bool cache_right,memory_budget& family,memory_budget& query,
      const load_options& incumbent_output,rs_part_family_limits,rs_part_joint_selection&,
      rs_part_prepare_select_metrics&,error&) noexcept;
  // Own one NONIDENTITY A prefix until its immediate B selection retires.
  // Contextual A and fresh B context TOTAL must agree, then SELECT obtains a
  // new whole TOTAL/UA witness before UB. No pending prefix/family escapes.
  // Working, family, query and incumbent budgets remain distinct; one cap
  // covers every phase. Failure leaves the numeric selection untouched.
  bool select_disjoint_prefix(const rs_part_pair_choice& a,const rs_part_family& expected_b,
      const rs_fold* const* sources,size_t source_count,uint64_t b_leaves,byte_view b_descendant,
      bool partitioned,bool cache_right,const load_options& working,memory_budget& family,memory_budget& query,
      const load_options& incumbent_output,rs_part_family_limits,rs_part_joint_selection&,
      rs_part_prefix_select_metrics&,error&) const noexcept;
  // Own a NONIDENTITY original A/B prefix until current C preparation and
  // NEW SELECT whole verification complete. No prefix or unverified family
  // escapes, and no score/seed/UB is accepted from the caller. Fixed2 public
  // displays retain their independent whole finish. Failure holds selection.
  bool select_disjoint_pair_prefix(const rs_part_family& second,const rs_part_pair_choice (&)[2],
      const rs_part_family& expected_c,const rs_fold* const* sources,size_t source_count,
      uint64_t c_leaves,byte_view c_descendant,bool partitioned,const load_options& working,
      memory_budget& family,memory_budget& query,const load_options& incumbent_output,rs_part_family_limits,
      rs_part_joint_selection&,rs_part_pair_prefix_select_metrics&,error&) const noexcept;
  bool select_disjoint_prefix_with_left_cache(rs_part_left_cache&,const rs_part_pair_choice&,
      const rs_part_family&,const rs_fold* const*,size_t,uint64_t,byte_view,bool,bool,const load_options&,
      memory_budget&,memory_budget&,const load_options&,rs_part_family_limits,rs_part_joint_selection&,
      rs_part_prefix_select_metrics&,error&) const noexcept;
  // Explicit cached bound policy; the preceding overload keeps complete sweep.
  bool select_disjoint_prefix_with_left_cache(rs_part_left_cache&,const rs_part_pair_choice&,
      const rs_part_family&,const rs_fold* const*,size_t,uint64_t,byte_view,bool,bool,rs_part_bound_policy,
      const load_options&,memory_budget&,memory_budget&,const load_options&,rs_part_family_limits,
      rs_part_joint_selection&,rs_part_prefix_select_metrics&,error&) const noexcept;
  // Exhaustive A-major/B-minor product on the SAME immutable carrier and two
  // disjoint proper clades. Simultaneously splice both selections and fully
  // score every whole tuple; contextual whole scores are never added. The
  // identity is fully scored once, strict TOTAL gains alone update the tuple,
  // and final owned emission is independently scored again. No BnB/cache.
  bool optimize_disjoint(const rs_part_family& second,rs_fold& destination,const load_options&,
      memory_budget& query,rs_context_limits,uint64_t max_derivations,rs_part_pair_metrics&,error&) const noexcept;
  // A-major/B-middle/C-minor exhaustive product, with one fresh whole seed,
  // every simultaneous whole tuple and an independently owned final witness.
  bool optimize_disjoint(const rs_part_family& second,const rs_part_family& third,rs_fold& destination,
      const load_options&,memory_budget& query,rs_context_limits,uint64_t max_derivations,
      rs_part_triple_metrics&,error&) const noexcept;
  // Distinct global-UB query. Owns all temporary prefixes and the incumbent;
  // only a NEW original whole score or strict ORIGINAL triple whole witness
  // can establish/update UB. Current C contexts never become ready families.
  bool optimize_disjoint_global_bnb(const rs_part_family& second,const rs_part_family& third,
      const rs_fold* const* sources,size_t source_count,uint64_t c_leaves,byte_view c_descendant,bool partitioned,
      rs_fold& destination,const load_options& output,const load_options& working,memory_budget& family,
      memory_budget& query,rs_part_family_limits,rs_part_triple_metrics&,rs_part_triple_global_metrics&,error&) const noexcept;
  // Own original B/C preparation and the global query together. The NEW
  // original whole must match BOTH complete contexts before private activation
  // and UB. Construction snapshots have no separate whole witness; hidden
  // originals never escape. One work cap covers preparation and optimization.
  bool prepare_and_optimize_disjoint_global_bnb(uint64_t b_cut,uint64_t c_cut,
      const rs_fold* const* sources,size_t source_count,uint64_t c_leaves,byte_view c_descendant,bool partitioned,
      rs_fold& destination,const load_options& output,const load_options& working,memory_budget& family,
      memory_budget& query,rs_part_family_limits,rs_part_family_metrics& b_preparation,
      rs_part_family_metrics& c_preparation,rs_part_triple_metrics&,rs_part_triple_global_metrics&,error&) const noexcept;
  // One checked ORIGINAL tuple, emitted through the same simultaneous splicer.
  // Full verification grants a display, never a claim that it is an optimum.
  bool materialize_disjoint_display(const rs_part_family& second,const rs_part_pair_choice (&)[2],
      rs_fold& destination,const load_options&,memory_budget& query,rs_context_limits,
      rs_part_pair_display_metrics&,error&) const noexcept;
  bool materialize_disjoint_display(const rs_part_family& second,const rs_part_family& third,
      const rs_part_pair_choice (&)[3],rs_fold& destination,const load_options&,memory_budget& query,
      rs_context_limits,rs_part_pair_display_metrics&,error&) const noexcept;
};
} // namespace ogi_phylo
