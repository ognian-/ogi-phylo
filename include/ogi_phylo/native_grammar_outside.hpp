#pragma once
#include <ogi_phylo/dag_fitch_chart.hpp>

namespace ogi_phylo {
struct native_grammar_port {uint64_t parent{},clade{};};
enum class native_grammar_outside_stop : uint8_t {
  none,work_limit,product_limit,row_limit,context_limit,memory_limit,cancelled,invalid,unsupported,stale
};
struct native_grammar_outside_limits {
  uint64_t max_nodes{1000000},max_edges{4000000},max_patterns{1000000};
  uint64_t max_work{100000000},max_products{1000000},max_rows{100000};
  // Rows include every ancestor/target frontier; context slots accumulate even
  // when a cheaper duplicate supersedes an earlier supporting context.
  uint64_t max_context_edges{10000000};
  bool retain_context_edges{true};
};
struct native_grammar_outside_report {
  native_grammar_outside_stop stop{native_grammar_outside_stop::none};
  native_grammar_port port{};
  uint64_t nodes{},edges{},patterns{},original_columns{},ancestor_nodes{};
  uint64_t work{},products{},rows{},target_rows{},deduplicated{},context_edges{},mask_cells{};
  uint64_t queries{},query_work{},copy_bytes{},owner_current_bytes{},owner_peak_bytes{};
  uint64_t scratch_current_bytes{},scratch_peak_bytes{},total_ns{};
  bool attempted{},initialized{},completed{},cancelled{};
  bool context_edges_retained{};
};
struct native_grammar_outside_row {uint64_t ordinal{},baseline{},context_edges{};};
struct native_grammar_outside_query {
  native_grammar_outside_stop stop{native_grammar_outside_stop::none};
  uint64_t lower_bound{},upper_bound{},row{__UINT64_MAX__},work{},rows_evaluated{};
  bool lower_available{},upper_available{},complete{},exact{},cancelled{};
};

// One actual proper Source (parent, child-clade group) port. Source, original
// observations and its completed ordinary reference-UA chart are immutable
// borrows, outliving this owner. Providers are mutually distinct except that
// Source/observations may alias. The complete original chart pattern basis is
// copied, including invariant columns. All finite numerical caps are captured
// once; initialization and queries share MAX_WORK, without refill.
//
// Ancestor-cone reverse DP enumerates coherent exterior topology profiles. For
// equal complete masks only the cheapest aggregate baseline/context is retained.
// By default, supporting contexts are owned lists of actual Source edge IDs,
// excluding the entire target group/descendants. Each is one coherent physical
// context. Disabling RETAIN_CONTEXT_EDGES skips provenance, preserving numeric
// rows and prices. CONTEXT_EDGES is zero and edge copies are unsupported.
// Exactness requires completed enumeration. Work/product/row/context caps return
// true with explicit incomplete status; cancellation, allocation and invalid/
// stale inputs return false. Partial rows support attained UB; partial LB is 0.
// No topology-count, future-edit, quotient or scalable-width guarantee follows.
// COPY_BYTES counts construction descriptor/profile API payloads, option masks,
// scratch/retained context-edge payloads, retained masks and provider growth
// copies. Scalar metadata writes and pure accessor copies are excluded; the
// UINT64_MAX sentinel means copy accounting saturated. WORK counts inspected
// records, state-bit visits, products and support-edge copies; allocation/zero
// fill is bounded by the distinct providers rather than counted as mask work.
class native_grammar_outside {
  struct state;state* state_{};memory_budget* memory_{};
 public:
  native_grammar_outside() noexcept=default;
  ~native_grammar_outside();
  native_grammar_outside(const native_grammar_outside&)=delete;
  native_grammar_outside& operator=(const native_grammar_outside&)=delete;
  bool initialize(const graph& source,const graph& original_observations,
      const dag_fitch_chart& inside,native_grammar_port,memory_budget& owner,
      memory_budget& scratch,native_grammar_outside_limits,
      native_grammar_outside_report&,error&,ogi::stop_token={}) noexcept;
  bool inspect(native_grammar_outside_report&,error&) const noexcept;
  bool inspect_row(uint64_t row,native_grammar_outside_row&,error&) const noexcept;
  // Pure bounded copies; failure preserves cells/copied. first==end is valid.
  // Target row ordinals are local to this owner, not inside-chart state IDs.
  bool copy_profile(uint64_t row,uint64_t first_pattern,dag_fitch_chart_profile_cell*,
      size_t capacity,size_t& copied,error&) const noexcept;
  bool copy_context_edges(uint64_t row,uint64_t first_edge,uint64_t*,size_t capacity,
      size_t& copied,error&) const noexcept;
  // Proper regional B excludes closure/UA. Masks use this exact pattern order,
  // each1..15; B is0..UINT64_MAX-1. Caller establishes the fixed named-leaf type
  // and scientific provenance. Computes B+C+sum(weight*[M intersects S empty]).
  // Identity arguments must be the original live objects; cloned graphs,
  // reset/rebound/nonordinary/incomplete charts refuse. Upper bounds concern
  // parses containing this port; caller also compares the old whole incumbent.
  bool query(const graph& source,const graph& original_observations,
      const dag_fitch_chart& inside,uint64_t baseline,const uint8_t* masks,
      size_t mask_count,native_grammar_outside_query&,error&,ogi::stop_token={},
      uint64_t max_call_work=__UINT64_MAX__) noexcept;
  void reset() noexcept;
};
} // namespace ogi_phylo
