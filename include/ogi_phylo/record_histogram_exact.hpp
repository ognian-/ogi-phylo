#pragma once

#include <ogi_phylo/sampling.hpp>
#include <ogi/owned_natural.hpp>

namespace ogi_phylo {

// Borrowed normalized natural number, least-significant base-2^32 word first.
// Zero has size0. Nonzero values have a nonzero last word. This is an in-memory
// count representation, not a serialization or sampling/ranking interface.
struct record_exact_count_view { const uint32_t* data{};size_t size{}; };
struct record_exact_score_count { uint64_t score{};record_exact_count_view multiplicity{}; };
struct record_exact_histogram_limits { uint64_t max_support{},max_work{},max_count_limbs{}; };
struct record_exact_histogram_report {
  bool attempted{},complete{},cancelled{};
  mutation_record_root_policy root_policy{mutation_record_root_policy::include_ua};
  uint64_t max_support{},max_work{},max_count_limbs{},source_nodes{},source_edges{};
  uint64_t minimum_score{},maximum_score{},support{},total_count_limbs{};
  uint64_t dp_nodes{},dp_clades{},edge_visits{},coefficient_visits{},coefficient_products{};
  uint64_t key_comparisons{},row_moves{},count_limb_work{},work_units{};
  // These are subsets of count_limb_work, never extra additive work phases.
  uint64_t count_limb_products{},count_limb_copies{},count_limb_zeroes{},count_limb_normalizations{};
  // copied_bytes includes explicit row/limb copies and successful buffer-growth
  // copies, charged exactly once to QUERY. Zero initialization is not a copy.
  uint64_t copied_bytes{},growth_copied_bytes{},stored_terms{},stored_limbs{};
  uint64_t payload_bytes{},workspace_bytes{},budget_current_bytes{},budget_peak_bytes{},total_ns{};
  errc problem{errc::none};uint64_t problem_offset{};
};
namespace record_histogram_detail {
struct row { uint64_t score{};size_t begin{},count{}; };
}

// Fresh output is default constructed. On success, sorted rows and TOTAL own
// all their limbs under QUERY; QUERY must outlive this object. SOURCE/PREP may
// retire. Views expire on move/destruction and have no mutable ownership.
// Any failed query leaves the supplied fresh output fresh. Capacity bounds
// apply to each exact normalized count, including TOTAL, not polynomial SUPPORT.
class record_exact_histogram {
  buffer<record_histogram_detail::row> rows_{};
  ogi::owned_natural_words limbs_{};
  size_t total_begin_{},total_count_{};
  bool ready_{};
  friend class mutation_record_plan;
 public:
  record_exact_histogram() noexcept = default;
  record_exact_histogram(const record_exact_histogram&) = delete;
  record_exact_histogram& operator=(const record_exact_histogram&) = delete;
  record_exact_histogram(record_exact_histogram&& other) noexcept { *this=static_cast<record_exact_histogram&&>(other); }
  record_exact_histogram& operator=(record_exact_histogram&& other) noexcept {
    if(this!=&other){
      rows_=static_cast<buffer<record_histogram_detail::row>&&>(other.rows_);
      limbs_=static_cast<ogi::owned_natural_words&&>(other.limbs_);
      total_begin_=other.total_begin_;total_count_=other.total_count_;ready_=other.ready_;
      other.total_begin_=other.total_count_=0;other.ready_=false;
    }
    return *this;
  }
  bool fresh() const noexcept { return !ready_&&!rows_.capacity()&&!limbs_.capacity(); }
  bool ready() const noexcept { return ready_; }
  size_t size() const noexcept { return rows_.size(); }
  // Requires index<size(), as for the underlying storage wrapper.
  record_exact_score_count operator[](size_t index) const noexcept {
    const auto& row=rows_[index];return {row.score,{limbs_.data()+row.begin,row.count}};
  }
  record_exact_count_view total() const noexcept {
    return ready_?record_exact_count_view{limbs_.data()+total_begin_,total_count_}:record_exact_count_view{};
  }
};

// All physical completions, inherited UA policy, independently of min/max plan
// objective. Prepare wide families with local_edges/none, not legacy u64 counts.
// WORK = graph/key/coefficient/descriptor steps + count_limb_work. Each limb
// loop step (copy/zero/normalize/add/multiply) costs one unit; products/copies
// above are diagnostic subsets. Successful growth copies cost one unit per
// copied row/limb. QUERY covers private intermediates and old/new growth overlap.
// Cancellation/capacity/work/allocation errors preserve fresh output and frozen
// SOURCE/PREP; report retains the actual admitted prefix. Arithmetic scratch may
// change, but never partially publishes an updated coefficient or final result.
// Libogi owns limb storage and arithmetic workspace; decimal formatting, wide
// score keys and a sampler/ranking extension are not provided by this API.

} // namespace ogi_phylo
