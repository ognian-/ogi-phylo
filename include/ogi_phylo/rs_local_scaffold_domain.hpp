#pragma once
#include <ogi_phylo/rs_local_contributors.hpp>
#include <ogi_phylo/rs_local_scaffold.hpp>

namespace ogi_phylo {
// One explicit fresh domain and one charged scaffold acquisition. Source and
// old-domain histories are never accepted as new search coverage or allowance.
struct rs_local_scaffold_metrics {
  rs_local_domain_metrics domain{};
  rs_scaffold_nni_metrics scaffold{};
  rs_score_metrics winner{},round{},final{};
  uint64_t work{},copy_bytes{},new_contexts{};
  bool attempted{},adopted{},published{},cancelled{};
};
} // namespace ogi_phylo
