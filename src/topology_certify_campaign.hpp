#pragma once

#include "topology_certify_attribution.hpp"

namespace matsen::larch3::topology_receipt_detail {

// The CLI accepts a directory. Only its proof file is exposed to the
// projection generator. No state or asserted bound is imported.
enum class branch_bank_policy : uint8_t { adaptive, full, compact };

struct campaign_options {
  const char* donor{};
  branch_bank_policy branch_bank{branch_bank_policy::adaptive};
  bool targeted{}, attribute{};
};

struct campaign_report {
  uint64_t donor_work{}, donor_supports{}, donor_proposed{}, donor_violated{}, donor_added{};
  const char* donor_status{"unused"};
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
