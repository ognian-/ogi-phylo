#pragma once
#include <larch3/larch3_workspace.hpp>
#include <larch3/rs_local_induced.hpp>

namespace matsen::larch3 {
struct resident_rs_local_induced_report {
  resident_rs_local_domain_report common{};
  rs_local_induced_metrics induced{};
  rs_local_trial_accounting before_trials{},after_trials{};
  uint64_t expected_revision{},max_work{},max_classes{},tile_classes{},max_nodes{},max_edges{};
  bool before_trials_available{},after_trials_available{};
};
} // namespace matsen::larch3
