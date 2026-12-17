#pragma once

#include "topology_certify_attribution.hpp"

namespace matsen::larch3::topology_receipt_detail {

// The CLI accepts a directory. Only its proof file is exposed to the
// projection generator. No state or asserted bound is imported.
enum class branch_bank_policy : uint8_t { adaptive, full, compact };
enum class composition_policy : uint8_t { off, unions, anchor };

struct campaign_options {
  const char* donor{};
  branch_bank_policy branch_bank{branch_bank_policy::adaptive};
  bool targeted{}, attribute{}, revalidate{}, guards{};
  composition_policy composition{composition_policy::off};
  // Legacy transfer joins the first round. Zero requests adaptive batches.
  uint64_t donor_batch{UINT64_MAX};
};

struct composition_stats {
  uint64_t work{}, scanned{}, refined{}, triples{}, sixes{}, negative{}, offered{}, added{}, limited{};
};

struct campaign_report {
  uint64_t donor_work{}, donor_supports{}, donor_proposed{}, donor_violated{}, donor_added{};
  const char* donor_status{"unused"};
  uint64_t donor_batch{}, donor_batches{}, donor_refits{}, donor_paid{}, donor_refit_work{};
  uint64_t donor_first_work{}, donor_first_lower{}, donor_last_lower{}, donor_cached{};
  uint64_t first_round_work{}, first_round_lower{};
  composition_stats composed{}, anchor{};
  uint64_t guard_work{}, guard_splits{}, guard_cores{}, guard_hits{}, guard_offered{}, guard_added{};
  uint64_t guard_states{}, guard_truncated{}, guard_points{}, guard_anchors{}, guard_pairs{};
  uint64_t revalidated_leaves{}, discarded_leaves{};
  uint64_t focus_work{}, focus_checked{}, focus_probed{}, focus_offered{}, focus_added{};
  uint64_t panel_work{}, panel_added{};
  uint64_t branch_rows{}, branch_neighbors{}, branch_dependencies{}, branch_violations{}, branch_repairs{};
  uint64_t branch_recalled{};
  uint64_t log_nodes{}, log_leaves{}, log_bytes{}, log_advanced{};
  bool log_saturated{}, log_truncated{}, adaptive_switch{}, compact_branch{};
  bool diagnostic{};
  attribution_report attribution{};
};

} // namespace matsen::larch3::topology_receipt_detail
