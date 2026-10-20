#pragma once

#include <ogi_phylo/anchored.hpp>
#include <ogi_phylo/retained_spr.hpp>

namespace ogi_phylo {

enum class anchored_working_initialization { owned, borrowed };
// One bounded private clade pipeline. Atlas/merger-bound anchor/source and all
// caller owners/budgets/logs outlive the complete join and serial publication.
// Seed is fresh even for borrowed mode (it then remains empty). Projection uses
// working_options.memory; assigned output/scoring uses score_options.memory.
// No worker touches a merger. Failure leaves private partial owners destroy-only.
struct anchored_retained_job {
  uint64_t id{};
  const anchor_handle* anchor{};
  anchored_working_initialization initialization{anchored_working_initialization::borrowed};
  graph* seed{};
  working_tree* working{};
  graph* projection{};
  graph* output{};
  load_options seed_options{}, working_options{}, score_options{};
  fitch_options algorithm{};
  retained_spr_options operation{};
  working_fitch_leaf_access leaf_access{working_fitch_leaf_access::point};
  retained_spr_trial* trials{};
  size_t trial_capacity{};
  sampling_job_status status{sampling_job_status::pending};
  error problem{};
  anchored_extraction_metrics extraction{};
  retained_spr_job search{};
  working_fitch_job publication{};
  uint64_t original_score{}, original_ua_score{};
  genome_work original_genome_work{};
  uint64_t extraction_ns{}, initialization_ns{}, original_score_ns{}, trajectory_ns{}, publication_ns{}, total_ns{};
};

bool run_anchored_retained(anchored_retained_job&, ogi::stop_token = {}) noexcept;

namespace anchored_retained_detail {
// Shared by standalone kernel and prepared executor; rejects before any job,
// output or trial record mutation. Controller may be null for a standalone job.
bool check_jobs(const anchored_retained_job*, size_t, memory_budget* controller,
                uint64_t aggregate, uint64_t& admission, error&) noexcept;
}

} // namespace ogi_phylo
