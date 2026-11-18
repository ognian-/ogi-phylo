#pragma once
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/rs_local_induced_optimize.hpp>

namespace ogi_phylo::larch3 {
struct resident_rs_local_induced_optimize_report {
  resident_rs_local_domain_report common{};
  rs_local_induced_optimize_metrics optimization{};
  rs_local_trial_accounting before_trials{},after_trials{};
  uint64_t expected_revision{},port{},max_work{},max_classes{},tile_classes{};
  uint64_t max_nodes{},max_edges{},max_prefixes{},max_objectives{};
  bool before_trials_available{},after_trials_available{},domain_inspected{};
};
} // namespace ogi_phylo::larch3
