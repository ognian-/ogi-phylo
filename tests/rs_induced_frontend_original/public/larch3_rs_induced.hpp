#pragma once
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/rs_local_induced.hpp>

namespace ogi_phylo::larch3 {
struct resident_rs_local_induced_report {
  resident_rs_local_domain_report common{};
  rs_local_induced_metrics induced{};
  rs_local_trial_accounting before_trials{},after_trials{};
  uint64_t expected_revision{},max_work{},max_classes{},tile_classes{},max_nodes{},max_edges{};
  bool before_trials_available{},after_trials_available{};
};
} // namespace ogi_phylo::larch3
