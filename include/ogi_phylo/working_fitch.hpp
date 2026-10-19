#pragma once

#include <ogi_phylo/fitch.hpp>
#include <ogi_phylo/spr.hpp>

namespace ogi_phylo {

struct working_fitch_metrics {
  uint64_t nodes{}, edges{}, leaves{}, node_slots{}, edge_slots{}, active_sites{};
  // One bottom-up DP pass. Each active (node,site)/(edge,site) is counted once;
  // leaf lookups exclude fixed-UA lookups. Partial work survives failure.
  uint64_t tiles{}, dp_passes{}, node_site_cells{}, edge_site_cells{}, leaf_lookups{};
  uint64_t score{}, ua_score{};
  // Maximum simultaneous explicit scratch payload, excluding allocation
  // headers. The query budget records complete owned/scratch peaks.
  uint64_t workspace_bytes{};
  genome_work genome{};
  uint64_t topology_ns{}, discovery_ns{}, score_ns{}, total_ns{};
};

// Borrow a usable private topology and its frozen source for this call. The
// scratch budget must differ from BOTH input owners; input records, metrics and
// budgets are unchanged, even on failure. Scratch is fully released on return.
// The inherited source UA is fixed (including explicit nonreference boundaries),
// and UA outgoing changes contribute to both score and ua_score. The UA
// component uses existing Fitch's subtree-optimum-mask tie policy, not the least
// boundary changes among every globally tied assignment. Leaf genomes and
// original reference coordinates determine the active site set; obsolete
// ancestral-only changes need not be visited. This is concrete A/C/G/T unit-cost
// Fitch, not weighted scoring. No snapshot, ancestral genomes or output graph
// are constructed. The one-pass work cap includes the UA node.
bool score_working_tree(const working_tree&, memory_budget&, const fitch_options&,
                        working_fitch_metrics&, error&) noexcept;

}  // namespace ogi_phylo
