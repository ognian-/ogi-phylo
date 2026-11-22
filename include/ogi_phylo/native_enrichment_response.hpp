#pragma once
#include <ogi_phylo/dag_fitch_chart.hpp>
#include <ogi_phylo/dag_fitch_chart_extension.hpp>
namespace ogi_phylo {
inline constexpr uint64_t native_enrichment_response_root_capacity=8;
inline constexpr uint64_t native_enrichment_response_slot_capacity=32;
inline constexpr uint64_t native_enrichment_response_observation_capacity=128;
inline constexpr uint64_t native_enrichment_response_preference_capacity=8;
struct native_enrichment_response_limits {
 bool enabled{},prime_baseline{true};
 uint64_t max_roots{8},max_slots{16},max_hops{2},max_branches{4},max_observations{64};
 uint64_t max_rows{512},max_patterns{100000},max_cells{2000000};
 uint64_t max_bytes{uint64_t{32}<<20},max_work{256000000},exploration_slots{1};
};
// MAX_ROWS bounds each normalized function; MAX_CELLS separately bounds total
// inspected cells and total stored cells across both banks. Hops/branches are
// declared coverage bounds. Their completed prefix may be available while
// unmeasured continuations are marked PATH_CAPPED; they are never assumed flat.
// Exhausted WORK/cells/bytes or interrupted capture is CAPPED and unavailable.
// Coordinates below belong to REQUEST.source, an immutable real Source graph.
// The comparison proves its mapping into both snapshots; counts/generation tags
// never grant binding. Missing slots expand actual incoming parent/clade ports.
struct native_enrichment_response_slot {uint64_t source_root{},parent{},clade{};};
// A path starts at the port parent (depth0) and follows actual incoming Source
// edges. MAX_HOPS counts edges above that parent; UA may be its final node.
struct native_enrichment_response_path {uint64_t slot{};const uint64_t* nodes{};uint64_t count{};};
struct native_enrichment_response_request {
 const graph* source{};const uint64_t* roots{};uint64_t count{};
 const native_enrichment_response_slot* slots{};uint64_t slot_count{};
 const native_enrichment_response_path* paths{};uint64_t path_count{};
};
struct native_enrichment_response_change {
 // UA observations are scalars: profile/row counters remain zero, while
 // CHANGED and MAXIMUM_DECREASE describe their exact scalar comparison.
 uint64_t before_rows{},after_rows{},new_profiles{},cheaper_profiles{},maximum_decrease{};
 bool available{},changed{},new_function{};
};
enum class native_enrichment_response_kind : uint8_t {port,node,ua};
struct native_enrichment_response_observation {
 native_enrichment_response_kind kind{native_enrichment_response_kind::node};
 uint64_t slot{},source_node{},clade{},depth{},previous{__UINT64_MAX__};
 native_enrichment_response_change function{};
};
struct native_enrichment_response_slot_delta {
 // Batch co-observations along actual paths; no causal per-proposal credit or
 // whole-gain claim is inferred from a changed ancestor.
 // REQUEST_ROOT_BITS ORs bit k for each REQUEST.roots[k] whose checked image
 // is this actual Source slot's root. Bits use request order (k<8), not Source
 // IDs; duplicate/folded selected roots share bits on a coalesced slot. This
 // joined request relation grants no causal credit or current Source authority
 // after the checked graph frame retires.
 uint64_t source_root{},parent{},clade{},request_root_bits{},hops{},paths{},observations{};
 native_enrichment_response_change slot{},parent_function{};
 uint64_t ancestor_changes{},ancestor_new_profiles{},ancestor_cheaper_profiles{},deepest_changed{};
 bool complete{},propagated{},path_capped{};
};
struct native_enrichment_response_preference {
 uint64_t source_root{},parent_changes{},ancestor_changes{},new_profiles{},cheaper_profiles{},maximum_decrease{};
};
struct native_enrichment_response_report {
 // Immediate exact graph identity loan, invalid after graph retirement/change.
 // Session inspect clears it; persistent coordinates need checked remapping.
 const graph* source_binding{};
 uint64_t owner_revision{},requested_roots{},slots{},observations{},visited_nodes{},paths{},maximum_hops{};
 uint64_t before_rows{},after_rows{},stored_cells{},inspected_cells{},work{},bytes{},preferences{};
 uint64_t new_profiles{},cheaper_profiles{},propagated_slots{},blocked_parents{};
 native_enrichment_response_slot_delta slot[native_enrichment_response_slot_capacity]{};
 native_enrichment_response_observation observation[native_enrichment_response_observation_capacity]{};
 native_enrichment_response_preference preference[native_enrichment_response_preference_capacity]{};
 error problem{};
 // COMPLETE/AVAILABLE concern only the declared measured prefix, not every
 // Source ancestor. CAPPED denotes resource failure, not intentional coverage.
 bool attempted{},baseline_available{},source_bound{},pattern_bound{},complete{},available{},capped{},cancelled{};
};
bool validate_native_enrichment_response_limits(const native_enrichment_response_limits&,error&) noexcept;
// Captures completed old functions before the existing chart is extended, then
// compares them with completed functions of its checked new Source binding.
// Both preparation and comparison debit the same finite limits. Resource
// refusal is an unavailable report; semantic contradictions return false.
class native_enrichment_response_comparison {
 struct state;state* state_{};memory_budget* memory_{};
public:
 native_enrichment_response_comparison() noexcept=default;
 ~native_enrichment_response_comparison() noexcept;
 native_enrichment_response_comparison(const native_enrichment_response_comparison&)=delete;
 native_enrichment_response_comparison& operator=(const native_enrichment_response_comparison&)=delete;
 // SOURCE is the actual candidate, OWNED its checked immutable snapshot. They
 // may be the same graph in a direct call. MEMORY outlives this comparison's
 // destruction; request arrays are borrowed only through prepare. QUERY keeps
 // no allocation/borrow after either call. The report binds SOURCE; observation
 // and preference runtime IDs are mapped SOURCE coordinates. Old/origin/
 // candidate/owned graphs and the comparison live through finish. Capturing an actual
 // port takes the mincost envelope over ALL alternatives in its child group.
 // Only complete coherent functions grant availability. Row identity, order,
 // backpointers, relaxed costs and dimensions do not establish equivalence.
 bool prepare(const graph& old_source,const dag_fitch_chart& old_chart,
              const graph& source,const graph& owned,
              const native_enrichment_response_request&,memory_budget& memory,
              memory_budget& query,native_enrichment_response_limits,
              dag_fitch_chart_extension_limits,uint64_t owner_revision,
              native_enrichment_response_report&,error&,ogi::stop_token={}) noexcept;
 // WORK_ALLOWANCE bounds newly paid finish work. It never replenishes the
 // captured prepare+finish MAX_WORK. An exhausted allowance is unavailable.
 bool finish(const graph& owned,const dag_fitch_chart&,memory_budget& query,
             native_enrichment_response_report&,error&,ogi::stop_token={},
             uint64_t work_allowance=__UINT64_MAX__) noexcept;
};
} // namespace ogi_phylo
