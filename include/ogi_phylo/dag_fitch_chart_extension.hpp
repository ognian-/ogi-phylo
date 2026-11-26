#pragma once
#include <ogi_phylo/graph.hpp>
namespace ogi_phylo {
enum class dag_fitch_chart_extension_stop : uint8_t {none,source_limit,work_limit,memory_limit,cancelled,unsupported,invalid};
// WORK counts checked scans/comparisons, genome cursor calls and persistent-set
// union operands. Store radix traversal/allocation is bounded by Source caps and
// providers; full semantic validation is separately timed. It is not CPU/RSS.
struct dag_fitch_chart_extension_limits {uint64_t max_nodes{1000000},max_edges{4000000},max_work{200000000};};
struct dag_fitch_chart_extension_report {
 dag_fitch_chart_extension_stop stop{dag_fitch_chart_extension_stop::none};
 uint64_t old_nodes{},old_edges{},old_groups{},new_nodes{},new_edges{},new_groups{};
 uint64_t work{},mapped_nodes{},mapped_edges{},mapped_groups{},folded_nodes{},changed_nodes{},changed_groups{};
 // Budget snapshots are provider-lifetime observations; OWNER may already hold
 // a chart. COPY_BYTES is this check's checked provider-counter delta, or MAX
 // when saturation makes it unknown. FOLDED_NODES counts old preimages beyond
 // the first; changed flags conservatively include every folded destination.
 uint64_t validation_ns{},total_ns{},owner_current_bytes{},owner_peak_bytes{},query_peak_bytes{},copy_bytes{};
 bool attempted{},completed{},cancelled{},observations_preserved{},productions_preserved{},many_to_one{},cross_products_possible{};
 bool reference_id_projected{}; // Only the private ordinary-merge provenance path may set this.
};
// Read-only owner-local arrays. GROUPS maps each flattened OLD node/group to a
// flattened NEW node/group; offsets have node_count+1 cells. NODES and EDGES
// contain actual runtime Source IDs. Changed flags include newly added groups/
// productions and canonical folding, never a claim that a frontier changed.
struct dag_fitch_chart_extension_view {
 const uint64_t* nodes{};const uint64_t* edges{};
 const uint64_t* old_group_offsets{};const uint64_t* groups{};const uint64_t* new_group_offsets{};
 const uint64_t* new_node_preimages{};const uint8_t* new_node_changed{};const uint8_t* new_group_changed{};
 uint64_t old_nodes{},old_edges{},old_groups{},new_nodes{},new_edges{},new_groups{};
};
// One-shot checked embedding of complete ordinary reference-UA grammars.
// Both finalized graphs/providers remain immutable and alive through checking
// and every use of this map. OWNER and QUERY differ from both Source providers
// and each other; all limits are positive finite. OWNER owns the arrays, QUERY
// retains nothing after initialize. No graph or numerical chart rows are copied.
//
// Exact reference ID/sequence and unique singly named concrete leaf observations
// must agree. Node candidates use exact kind, absolute genome and complete
// child-clade partition (leaves use their exact name/observation). Every old
// child group and edge must survive under the mapping. Child clades are compared
// by their actual named-leaf sets, never payload IDs, counts or hashes alone.
// A unique NEW key is required; ambiguous new duplicate keys and nonadditive
// edits refuse with unsupported. Multiple OLD nodes may fold to one NEW node:
// their preserved productions remain sound and new cross-products are marked
// for repair. Neither folding nor unchanged counts establishes exactness.
// Edge/group maps may also repeat: this preserves numerical productions and
// topology/observation span, not occurrence multiplicity, weights or metadata.
//
// Config/alias refusal preserves report and leaves this object fresh. Admitted
// failed checking is destroy-only and grants no map authority; no implicit retry
// or cold fallback. Successful arrays are borrows from this owner, not retained
// views of QUERY. is_for binds exact graph objects, not a portable receipt or a
// guarantee after either graph changes. The kernel must copy/remap surviving
// choices before retiring old Source; this map itself never retires a Source.
class dag_fitch_chart_extension {
 friend class grammar_union_provenance;
 struct state;state* state_{};memory_budget* memory_{};bool attempted_{};
 enum class reference_id_policy : uint8_t {exact,merge_projection};
 bool initialize_impl(const graph&,const graph&,memory_budget&,memory_budget&,
  dag_fitch_chart_extension_limits,dag_fitch_chart_extension_report&,error&,ogi::stop_token,reference_id_policy) noexcept;
 public:
 dag_fitch_chart_extension() noexcept=default;
 ~dag_fitch_chart_extension();
 dag_fitch_chart_extension(const dag_fitch_chart_extension&)=delete;
 dag_fitch_chart_extension& operator=(const dag_fitch_chart_extension&)=delete;
 bool initialize(const graph& old_source,const graph& new_source,memory_budget& owner,memory_budget& query,
  dag_fitch_chart_extension_limits,dag_fitch_chart_extension_report&,error&,ogi::stop_token={}) noexcept;
 bool fresh() const noexcept {return !attempted_;}
 bool usable() const noexcept;
 bool is_for(const graph& old_source,const graph& new_source) const noexcept;
 memory_budget* memory() const noexcept {return memory_;}
 dag_fitch_chart_extension_view view() const noexcept;
};
} // namespace ogi_phylo
