#pragma once
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/rs_local_refinement.hpp>
#include <ogi_phylo/rs_local_prepared_refinement.hpp>
namespace ogi_phylo::larch3 {
struct resident_rs_local_refinement_report {
  resident_rs_local_domain_report common{};rs_local_refinement_metrics refinement{};
};
struct resident_rs_local_fork_report {
  resident_rs_local_persistence_report common{};rs_local_fork_metrics fork{};
};
struct resident_rs_local_prepared_report {
  resident_rs_local_domain_report common{};rs_local_prepared_metrics prepared{};
};
struct resident_rs_local_continuation_report {
  resident_rs_local_domain_report common{};rs_local_continuation_metrics continuation{};
};
} // namespace ogi_phylo::larch3
