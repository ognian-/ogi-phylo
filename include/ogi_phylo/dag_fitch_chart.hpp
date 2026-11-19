#pragma once
#include <ogi_phylo/graph.hpp>
namespace ogi_phylo {
enum class dag_fitch_chart_status : uint8_t {unavailable,ready,optimal,incomplete,invalid,unsupported};
enum class dag_fitch_chart_stop : uint8_t {none,work_limit,combination_limit,state_limit,pattern_limit,memory_limit,cancelled,invalid,unsupported};
struct dag_fitch_chart_limits {
  // ALL SIX numeric limits require 1..UINT64_MAX-1. Zero (or UINT64_MAX)
  // is an unsupported bound configuration, NOT exhausted search: initialize
  // returns false, errc::invalid_graph, status/stop=invalid, initialized=false.
  uint64_t max_work{600000000000ULL},max_combinations{1000000},max_states{1000000},max_patterns{1000000};
  uint64_t max_nodes{1000000},max_edges{4000000};ogi::stop_token cancellation{};
};
struct dag_fitch_chart_metrics {
  dag_fitch_chart_status status{dag_fitch_chart_status::unavailable};dag_fitch_chart_stop stop{dag_fitch_chart_stop::none};
  uint64_t nodes{},edges{},leaves{},sites{},patterns{},observation_entries{};
  uint64_t work{},preparation_work{},search_work{},materialization_work{},combinations{},states{},deduplicated{};
  uint64_t profile_bytes{},backpointer_bytes{},copy_bytes{},validation_ns{},owner_current_bytes{},owner_peak_bytes{};
  uint64_t best_score{},closure_gap{};
  bool attempted{},initialized{},completed{},optimal{},witness_available{},cancelled{};
};
struct dag_fitch_chart_witness_metrics {
  dag_fitch_chart_stop stop{dag_fitch_chart_stop::none};
  uint64_t nodes{},edges{},mutations{},alleles{},work{},copy_bytes{},finalization_ns{},validation_ns{};bool attempted{},completed{};
};
// SOURCE and original observations are immutable borrows (may alias); both
// graphs/providers outlive this owner. Internal SOURCE states are free in the
// objective. Initially concrete reference/singleton records, uncondensed,
// unique singly named leaves and ordinary reference UA/one child-group only.
// Direct unary/n-ary joins retain source-qualified child-group correlations.
// Complete mask-profile + lowest aggregate-baseline dedup preserves objective,
// not every parse/tie or per-pattern/tension authority. closure_gap is NOT UA.
// OWNER/SCRATCH and source graph providers are distinct; source/observations
// may share a provider. All providers outlive their retained owners. Output
// provider is also distinct. Valid zero-site graphs have exact objective zero.
// WORK, combinations and states are GLOBAL CUMULATIVE owner counters across
// initialize/solve/materialize, never per-node or per-call allowances/refills.
// WORK includes all three phases; combinations/states grow during solve only.
// Combinations include seed candidates, full products and UA closures. States
// include immutable seed records and full-frontier records (not just winners).
// Patterns are the one retained initialization domain; none of these counters
// reset on a later method call. Positive-cap exhaustion is incomplete, unlike
// the zero/sentinel invalid-configuration refusal above. Tokens are call borrows.
// WORK counts inspected text/records, ordered genome-cursor calls, sparse-key
// comparisons/probes, coherent combinations, mask/state operations and emitted
// bytes. Allocation/zero-fill, bounded trie traversal inside a genome cursor,
// validate_semantics and graph finalization are outside WORK; the latter two
// are timed separately and bounded by graph/provider caps. Numeric caps return
// true/incomplete; actual allocation/cancel/invalid errors return false. A real
// seed may remain available. Only completed+optimal certifies the whole family.
// A capped initialize may return true/incomplete with initialized=false; do not
// call solve then. A later emission failure does not withdraw an exact solve.
class dag_fitch_chart {
  struct state;state* state_{};memory_budget* memory_{};
 public:
  dag_fitch_chart() noexcept=default;~dag_fitch_chart();
  dag_fitch_chart(const dag_fitch_chart&)=delete;dag_fitch_chart& operator=(const dag_fitch_chart&)=delete;
  bool initialize(const graph& source,const graph& original_observations,memory_budget& owner,
      memory_budget& scratch,dag_fitch_chart_limits,dag_fitch_chart_metrics&,error&) noexcept;
  bool solve(memory_budget& scratch,dag_fitch_chart_metrics&,error&,ogi::stop_token={}) noexcept;
  bool inspect(dag_fitch_chart_metrics&,error&) const noexcept;
  // Fresh owned SOURCE-CG parse, sampler-compatible runtime source IDs. Its
  // stored cost can exceed best_score: consumer freshly Fitch-reassigns/verifies.
  // Optional runtime->SOURCE maps bind output.memory. Failed output is partial,
  // maps clear; caller destroys it. Shares captured WORK; all paid prefixes stay.
  bool materialize_source_witness(graph&,const load_options&,memory_budget& scratch,
      dag_fitch_chart_witness_metrics&,error&,buffer<uint64_t>* source_nodes=nullptr,
      buffer<uint64_t>* source_edges=nullptr,ogi::stop_token={}) noexcept;
  void reset() noexcept;
};
}
