#pragma once
#include <ogi_phylo/rs_conditional_chart.hpp>
namespace ogi_phylo {
namespace rs_induced_search_detail {struct access;}
enum class rs_induced_node_kind : uint8_t {empty,leaf,product,choice};
struct rs_induced_node {rs_induced_node_kind kind{};uint64_t logical_leaf{__UINT64_MAX__},children_begin{},child_count{},members{},minimum_rank{__UINT64_MAX__};};
struct rs_induced_budgets {memory_budget* owner{};memory_budget* scratch{};};
// Positive finite structure ceilings apply before reachability compaction.
struct rs_induced_limits {rs_context_limits kernel{};uint64_t max_nodes{1000000},max_edges{4000000};};
struct rs_induced_metrics {
 uint64_t source_ports{},source_partitions{},source_contexts{},source_annotations{},source_leaves{},members{},sites{},classes{};
 uint64_t built_nodes{},built_edges{},nodes{},edges{},empty_products{},unary_products{},collapsed_choices{},work{},copy_bytes{};
 bool attempted{},completed{},cancelled{},empty{};
};
struct rs_induced_row {uint64_t class_id{},representative_site{},weight{};uint8_t reference{};uint64_t inside[4]{},message[4]{};};
struct rs_induced_response_metrics {
 uint64_t members{},classes{},classes_completed{},work{},mask_lookups{},node_class_cells{},copy_bytes{},inside_relaxation{},reference_relaxation{};
 bool completed{},cancelled{},rows_retained{},empty{};
};
struct rs_induced_display_metrics {
 uint64_t members{},nodes{},word_count{},classes{},classes_completed{},work{},mask_lookups{},score{},ua_score{},copy_bytes{};
 bool completed{},scored{},cancelled{},empty{};
};
// Public observer/failure contract: invalid node is nullptr; invalid child/root
// is UINT64_MAX; unavailable members is nullptr/count0; invalid-node cursor is
// empty. name/mask use ambient GLOBAL ranks, including outside S; sites are
// original one-based coordinates. Invalid mask preserves its output.
// PRODUCT children sort by induced minimum rank; CHOICE keeps source row/context
// order. Duplicate derivations may remain. initialize consumes one attempt even
// on failure; failed first construction is unavailable. Envelope/display failure
// clears output and aggregate/objective totals, preserving paid prefix metrics.
// Inside infinity is UINT64_MAX; valid nonempty incoming messages are finite.
// Epsilon has four zero inside/messages and no physical attachment edge.
// Exact rooted R_S(L): prune non-S leaves and suppress free unaries, including
// root. S uses sorted unique GLOBAL canonical ranks, without a 64-rank ceiling.
// Empty S is epsilon (one empty display). Complete correlated OR rows survive.
// Source additive/context expression snapshots are restricted exactly too;
// their internal choices are not synthetic PLAN ports.
// Original full observations/classes/weights/reference remain pinned; source
// wrappers may retire, original providers and OWNER outlive this owner.
// OWNER/SCRATCH are distinct private providers; SCRATCH survives its call.
// Construction requires positive WORK/max_classes and tile_classes1..64.
// Allocation/zero-fill and bounded internal radix probes are outside WORK.
// No subset rs_fold, graft/lift, exterior product or original-whole UB claim.
class rs_induced_grammar {
 friend struct rs_induced_search_detail::access;
 struct state;state* data_{};memory_budget* memory_{};bool attempted_{};
 public:
 rs_induced_grammar() noexcept=default;~rs_induced_grammar();
 rs_induced_grammar(const rs_induced_grammar&)=delete;rs_induced_grammar& operator=(const rs_induced_grammar&)=delete;
 bool initialize(const rs_conditional_chart_builder&,const uint64_t*,size_t,rs_induced_budgets,rs_induced_limits,rs_induced_metrics&,error&) noexcept;
 bool usable() const noexcept{return data_!=nullptr;}
 uint64_t root() const noexcept;uint64_t node_count() const noexcept;uint64_t edge_count() const noexcept;
 const rs_induced_node* node(uint64_t) const noexcept;uint64_t child(uint64_t) const noexcept;
 const uint64_t* members() const noexcept;size_t member_count() const noexcept;
 leaf_set_cursor begin_members(uint64_t) const noexcept;bool next_member(leaf_set_cursor&,uint64_t&) const noexcept;
 byte_view name(uint64_t global_rank) const noexcept;bool mask(uint64_t global_rank,uint64_t one_based_site,uint8_t&,error&) const noexcept;
 // Ambient site map: invalid class -> UINT64_MAX; invalid reference preserves
 // output. Original reference states A,C,G,T are0,1,2,3.
 byte_view reference_identity() const noexcept;
 uint64_t site_class(uint64_t one_based_site) const noexcept;
 bool site_reference(uint64_t one_based_site,uint8_t& out,error&) const noexcept;
 bool inspect(rs_induced_metrics&,error&) const noexcept;
 // OUT is rebound to QUERY for the short overload, OUTPUT for the explicit overload.
 // Owner/query/output differ from pinned source providers; owner differs from
 // query/output (query and output may coincide). Evaluations are serial; only
 // WORK, max_classes and cancellation govern evaluation, not tile_classes.
 // Unweighted inside-root four costs and separate one-edge messages. Aggregate
 // sums are weighted classwise relaxations, not coherent optimum/witness/UA.
 bool envelopes(memory_budget&,rs_context_limits,buffer<rs_induced_row>&,rs_induced_response_metrics&,error&) const noexcept;
 bool envelopes(memory_budget& query,memory_budget& output,rs_context_limits,buffer<rs_induced_row>&,rs_induced_response_metrics&,error&) const noexcept;
 // Display OUT is rebound to QUERY, distinct from owner/source providers.
 // First coherent display, canonical (0,GLOBAL rank)/(1,0) preorder key. Fresh
 // full-pattern fixed-display TOTAL/UA with one reference-UA closure; not J or
 // original-whole authority. Empty selection returns empty key and zero score.
 bool first_display(memory_budget&,rs_context_limits,buffer<uint64_t>&,rs_induced_display_metrics&,error&) const noexcept;
};
}
