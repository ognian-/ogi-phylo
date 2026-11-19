#pragma once
#include <ogi_phylo/rs_induced_grammar.hpp>
namespace ogi_phylo::rs_local_contributor_detail {
struct codec;
struct values;
// Owned numeric snapshots; enclosing values/carrier binds observations. Exact
// products have disjoint members, choices equal members; no edge at epsilon.
// Children precede parents; products binary/canonical, unary choices collapse.
struct expression_bank {
 memory_budget& memory;
 buffer<rs_induced_node> nodes;
 buffer<uint64_t> edges;
 explicit expression_bank(memory_budget& m) noexcept:memory{m},nodes{m,true},edges{m,true}{}
 expression_bank(const expression_bank&)=delete;
 expression_bank& operator=(const expression_bank&)=delete;
 void clear() noexcept;
};
struct expression_metrics {
 uint64_t work{},copy_bytes{},nodes{},edges{},members{},set_operations{},classes{},compatibility_work{};
 bool completed{},cancelled{};
};
// Validation-local exact membership index. BANK is immutable and outlives this
// lexical owner. Prepare once, then reuse for all roots/required clades. Its
// private provider survives this owner; no observation/source pin is retained.
class expression_query {
 struct state;state* data_{};memory_budget& memory_;bool attempted_{};
 public:
 explicit expression_query(memory_budget& scratch) noexcept:memory_{scratch}{}
 ~expression_query();
 expression_query(const expression_query&)=delete;
 expression_query& operator=(const expression_query&)=delete;
 bool prepare(const expression_bank&,uint64_t global_leaves,rs_context_limits,expression_metrics&,error&) noexcept;
 bool members(uint64_t root,memory_budget& output,rs_context_limits,buffer<uint64_t>&,
  expression_metrics&,error&) noexcept;
 bool clade_all(uint64_t root,const uint64_t* members,size_t count,rs_context_limits,
  expression_metrics&,bool& all,error&) noexcept;
};
// Atomic logical append; failed capacity/copy prefixes remain paid. Banks differ,
// providers may coincide. Root remaps by base; UINT64_MAX stays absent.
bool append_expressions(const expression_bank&,expression_bank&,rs_induced_limits,
 expression_metrics&,uint64_t& node_base,error&) noexcept;
uint64_t remap_expression(uint64_t root,uint64_t node_base) noexcept;
bool append_induced_expression(const rs_induced_grammar&,const rs_fold& ambient,
 expression_bank&,memory_budget& scratch,rs_induced_limits,expression_metrics&,uint64_t& root,error&) noexcept;
bool validate_expressions(const expression_bank&,uint64_t global_leaves,
 memory_budget& scratch,rs_context_limits,expression_metrics&,error&) noexcept;
// Output rebinds to OUTPUT; canonical GLOBAL ranks. Scratch/output differ
// from bank provider; scratch and output may coincide. Failure clears OUT.
bool expression_members(const expression_bank&,uint64_t root,uint64_t global_leaves,
 memory_budget& scratch,memory_budget& output,rs_context_limits,buffer<uint64_t>& out,
 expression_metrics&,error&) noexcept;
// Nonempty sorted unique requested clade occurs in EVERY represented display.
bool expression_clade_all(const expression_bank&,uint64_t root,uint64_t global_leaves,
 const uint64_t* members,size_t count,memory_budget& scratch,rs_context_limits,
 expression_metrics&,bool& all,error&) noexcept;
// Nested payload1:3 header words,6/node,1/edge; no framing/complete callback.
// Fresh reader bank is validated before publication.
bool expression_payload(codec,expression_bank&,uint64_t global_leaves,
 memory_budget& scratch,rs_induced_limits,expression_metrics&,error&) noexcept;
bool append_expression_choice(expression_bank&,const uint64_t* roots,size_t count,
 memory_budget& scratch,rs_induced_limits,expression_metrics&,uint64_t& root,error&) noexcept;
// SOURCE expression bank is already copied at EXPRESSION_BASE, or MAX asks
// this call to copy it once. Freeze a complete port language, no enumeration.
// SOURCE is validated. Explicit base is its actual append base, not merely an
// equal-sized span. Only the requested PLAN subtree is expanded.
bool append_value_expression(const values&,uint64_t port,expression_bank&,
 memory_budget& scratch,rs_induced_limits,expression_metrics&,uint64_t& root,error&,
 uint64_t expression_base=__UINT64_MAX__) noexcept;
// Close one complete ordered annotation context against validated SOURCE.
// Borrowed nodes may be a fixed staged seed; selected refs use SOURCE ordinals.
// Explicit base denotes the actual already-copied SOURCE expression prefix.
// Optional lexical memo belongs to this immutable SOURCE and append-only bank;
// it is invalidated by compaction, cleared on failure, and retains no pointers.
bool append_context_expression(const values&,ogi::span<const rs_conditional_annotation>,
 expression_bank&,memory_budget& scratch,rs_induced_limits,expression_metrics&,
 uint64_t& root,error&,uint64_t expression_base=__UINT64_MAX__,
 buffer<uint64_t>* compiled_ports=nullptr) noexcept;
// Ordered structural equality, not arbitrary display-language equivalence.
bool expression_equal(const expression_bank&,uint64_t root_a,const expression_bank&,uint64_t root_b,
 memory_budget& scratch,rs_context_limits,expression_metrics&,bool& equal,error&) noexcept;
}
