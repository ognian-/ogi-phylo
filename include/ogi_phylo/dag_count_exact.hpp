#pragma once

#include <ogi_phylo/graph.hpp>
#include <ogi/owned_natural.hpp>
#include <ogi/coro/stop_token.hpp>

namespace ogi_phylo {

struct dag_exact_count_limits { uint64_t max_work{},max_count_limbs{}; };
struct dag_exact_count_report {
  bool attempted{},complete{},cancelled{};
  uint64_t max_work{},max_count_limbs{},source_nodes{},source_edges{};
  uint64_t index_work{},validation_nodes{},validation_edges{},mark_nodes{},mark_edges{};
  uint64_t count_nodes{},count_clades{},count_edges{},row_moves{},count_limb_work{},work_units{};
  // Limb counters below are diagnostic subsets of count_limb_work.
  uint64_t count_limb_products{},count_limb_zeroes{},count_limb_normalizations{},count_limb_copies{};
  uint64_t copied_bytes{},growth_copied_bytes{},stored_limbs{},result_limbs{};
  uint64_t payload_bytes{},workspace_bytes{},budget_current_bytes{},budget_peak_bytes{},total_ns{};
  errc problem{errc::none};uint64_t problem_offset{};
  // False for the ALL query. Cost is checked-u64 mutation-record objective,
  // not a biological parsimony score or a distinct-topology count.
  bool optimal_records{},maximum_records{},exclude_ua_cost{};
  uint64_t optimal_record_cost{};
};
namespace dag_count_detail { struct query; }
class dag_exact_count;
bool count_dag_completions_exact(const graph&,const load_options& query,dag_exact_count_limits,
    dag_exact_count& fresh,dag_exact_count_report&,error&,ogi::stop_token = {}) noexcept;

// Final root count alone is owned by QUERY; QUERY outlives all moved/moved-from
// result objects. SOURCE may retire after success. The value span borrows this
// object and expires on move/destruction. Fresh is default/moved-from empty.
class dag_exact_count {
  ogi::owned_natural_words limbs_{};
  bool ready_{};
  friend struct dag_count_detail::query;
 public:
  dag_exact_count() noexcept = default;
  dag_exact_count(const dag_exact_count&) = delete;
  dag_exact_count& operator=(const dag_exact_count&) = delete;
  dag_exact_count(dag_exact_count&& other) noexcept { *this=static_cast<dag_exact_count&&>(other); }
  dag_exact_count& operator=(dag_exact_count&& other) noexcept {
    if(this!=&other){limbs_=static_cast<ogi::owned_natural_words&&>(other.limbs_);ready_=other.ready_;other.ready_=false;}
    return *this;
  }
  bool fresh() const noexcept { return !ready_&&!limbs_.capacity(); }
  bool ready() const noexcept { return ready_; }
  ogi::span<const uint32_t> value() const noexcept { return {limbs_.data(),limbs_.size()}; }
};

// ALL physical root-reachable AND/OR expansions: sum alternatives per clade,
// multiply clades per node, leaf1. Shared nodes are memoized once but contribute
// at every physical occurrence. Physical UA choices count; mutation costs,
// histogram SUPPORT, minimum/MAX filters and score arithmetic are irrelevant.
// No unique topology, biological equivalence, ranking or sampler is inferred.
//
// Require finalized SOURCE and a distinct QUERY. Validate the indexed topology
// and topological schedule under WORK; genome/mutation scoring is not validated.
// Count only reachable nodes, including each reachable intermediate in the
// normalized COUNT_LIMBS cap. QUERY bounds actual index/pool/scratch/growth bytes.
// WORK is the sum of index/validation/mark/count/row_moves/count_limb_work fields;
// per-limb diagnostics are subsets. copied_bytes includes actual explicit and
// successful growth copies, charged once; zeroing is work, not copied bytes.
// workspace_bytes is the final/failure capacity observation excluding headers,
// not a peak. budget_peak_bytes includes headers and real overlap.
// Pre-admission errors preserve report/result. Any admitted failure retains the
// actual report prefix but leaves fresh output fresh and SOURCE unchanged.
// Only a complete root commits owned limbs, with no fallible publication step.
//
// mutation_record_plan::count_optimal_completions_exact uses this result and
// these limits for only exact prepared min/MAX ties, under inherited UA cost
// policy. It checks the stored cost recurrence against current SOURCE, then
// marks/counts only optimal-reachable branches. Validation/cost scans still
// visit ineligible topology; only their wide arithmetic/COUNT_LIMBS is skipped.
// Cost scans add actual validation_nodes/validation_edges work, not a second
// additive phase. One QUERY byte/edge eligibility table is charged. A frozen
// SOURCE and live SOURCE/PREP remain preconditions; no version/hash authority
// or genome-scoring validation is provided. Counts_ and sampling are unchanged.

} // namespace ogi_phylo
