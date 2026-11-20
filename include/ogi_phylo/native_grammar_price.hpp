#pragma once
#include <ogi_phylo/graph.hpp>

namespace ogi_phylo {
inline constexpr size_t native_grammar_price_heavy_capacity=16;
enum class native_grammar_price_stop : uint8_t {none,source_limit,work_limit,memory_limit,cancelled,invalid};
struct native_grammar_price_limits {
  uint64_t max_nodes{1000000},max_edges{4000000},max_work{100000000},multiplicity_cap{1000000};
};
// CAPPED means the exact positive structural count EXCEEDS MULTIPLICITY_CAP;
// VALUE is then that cap. Equality at the cap remains exact. No wrap occurs.
struct native_grammar_price_count {uint64_t value{};bool capped{};};
struct native_grammar_price_heavy {
  uint64_t source_node{},child_groups{},outgoing_edges{};
  native_grammar_price_count direct_combinations{},derivations{};
};
struct native_grammar_price_report {
  native_grammar_price_stop stop{native_grammar_price_stop::none};
  // ALTERNATIVE_EDGES is sum(group edge count - 1), not all edges belonging
  // to a group with alternatives. ALTERNATIVE_GROUPS counts groups wider than1.
  uint64_t nodes{},edges{},leaves{},child_groups{},alternative_groups{},alternative_edges{};
  uint64_t max_group_alternatives{},max_node_child_groups{},max_node_outgoing{};
  // Bin b covers [2^b,2^(b+1)-1]. All source child groups contribute to the
  // first histogram. Only UNCAPPED node direct products contribute to the
  // second; capped nodes are counted separately, never placed in an exact bin.
  uint64_t group_alternatives_histogram[64]{},direct_combinations_histogram[64]{};
  uint64_t direct_nodes_capped{},derivation_nodes_capped{},heavy_count{};
  native_grammar_price_count direct_combinations_sum{},derivations_sum{},root_derivations{};
  native_grammar_price_heavy heavy[native_grammar_price_heavy_capacity]{};
  // COPY_BYTES counts copied heavy-row payload; scratch initialization and
  // reduction writes are separately metered WORK, not claimed buffer copies.
  uint64_t work{},validation_work{},structure_work{},derivation_work{},copy_bytes{};
  uint64_t scratch_payload_bytes{},scratch_owned_bytes{},query_limit_bytes{},query_entry_bytes{},query_exit_bytes{};
  uint64_t source_provider_current_bytes{},source_provider_peak_bytes{},total_ns{};
  bool attempted{},completed{},cancelled{};
  // This probe never runs a chart, inspects sites or supplies score authority.
  bool frontier_width_prediction_available{},whole_peak_prediction_available{},score_bound_available{};
};

// Descriptor-free O(nodes+edges) structural walk with O(nodes+edges) scratch.
// SOURCE is one immutable finalized native-grammar generation. The probe checks
// table ranges, reciprocal adjacency permutations, grouped ordering, complete
// root-first topological order and root reachability; it does NOT reprove
// disjoint leaf sets, reference/genome consistency, names or score semantics.
// Those remain the caller's ordinary source/observation validation contract.
// No leaf/site observations are read; no pattern preparation, chart or whole
// tree materialization runs here. No source pointer/view is retained afterward.
//
// For each node, DIRECT_COMBINATIONS is product(group edge counts), with empty
// leaf product one. DERIVATIONS uses leaf=1 and
//   D(node)=product_groups(sum_edges_in_group D(child)).
// The root count is source-qualified AND/OR derivation multiplicity, NOT a
// distinct topology count, future frontier width, scientific bound or work/peak
// guarantee. Sharing/dedup can make actual chart work much smaller. All source
// nodes must be root-reachable; malformed/disconnected tables are refused.
// Heavy nodes rank DIRECT_COMBINATIONS.capped first, then direct product
// descending, child groups then
// outgoing edges descending, runtime node ascending; at most sixteen copied
// rows are returned. Histograms and all completed counts include UA/leaves.
//
// Numeric caps and QUERY.limit() are positive finite (UINT64_MAX is invalid).
// QUERY is distinct from the source provider and is used only by this joined
// call. Its hard provider cap includes allocation headers; all new scratch
// retires before return. SCRATCH_OWNED_BYTES is this call's peak direct charge,
// not a whole-chart/provider/RSS prediction. Source provider measurements can
// include other objects sharing that provider. Caller report/error storage is
// disjoint from inputs and query-owned storage, and there is no concurrent use.
// WORK counts every initialized/validated node/adjacency/edge, group operation,
// capped arithmetic and bounded heavy-row comparison/copy; allocation and
// zero-fill are covered by the admitted initialization count and byte cap.
// Invalid configuration/provider alias preserves REPORT. Once admitted REPORT
// is reset; success is true+COMPLETED only. Oversize input, work/memory refusal,
// cancellation or malformed storage returns false with an explicit STOP and
// diagnostic partial counters; incomplete counts/histograms are not authority.
bool price_native_grammar(const graph& source,memory_budget& query,native_grammar_price_limits,
    native_grammar_price_report&,error&,ogi::stop_token={}) noexcept;
} // namespace ogi_phylo
