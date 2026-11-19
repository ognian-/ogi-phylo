#pragma once
#include <ogi_phylo/radius_spr_optimizer.hpp>
#include "working_fitch_internal.hpp"

namespace ogi_phylo::radius_spr_optimizer_detail {
struct candidate {
  uint64_t src{spr_no_id},dst{spr_no_id},lca{spr_no_id},total{},epoch{};
  bool found{},complete{};
};
// Concrete source-range job on the existing sampling executor, not another
// pool or callback runtime. MAIN/index are immutable through the joined scope.
// Caller clears the ENTIRE candidate range before dispatch; a time-limited
// unvisited suffix therefore has no stale FOUND/completion authority.
struct source_job {
  const working_tree* working{};
  const working_fitch_detail::scan_index* index{};
  working_fitch_detail::scan_index::query_lane* query{};
  const uint64_t* sources{};candidate* candidates{};
  uint64_t begin{},end{},radius{},max_pairs{},strict_upper{},epoch{};
  uint64_t scan_started_ns{},max_scan_ns{}; // Same call origin/soft allowance.
  uint64_t inside_root{spr_no_id}; // Current regional carrier, excluded endpoint.
  fitch_options algorithm{};
  bool include_ancestors{},allow_equal{};uint64_t selection_seed{};
  working_fitch_index_metrics metrics{};
  uint64_t visited{},pruned{},pairs{},exact{},cutoffs{},invalid{};
  uint64_t regions_pruned{},pairs_region_skipped{};
  bool completed{},limited{},time_limited{},cancelled{},okay{};
  error problem{};
};
bool run_source_job(source_job&,ogi::stop_token) noexcept;
struct access {
  static bool dispatch(sampling_executor&,source_job*,size_t,sampling_spr_batch_metrics&,error&) noexcept;
};
bool run(sampling_executor&,memory_budget& controller,uint64_t aggregate,size_t capacity,ogi::stop_token,
         radius_spr_optimizer_job&,error&) noexcept;
} // namespace ogi_phylo::radius_spr_optimizer_detail
