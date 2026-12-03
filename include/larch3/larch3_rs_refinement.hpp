#pragma once
#include <larch3/larch3_workspace.hpp>
#include <larch3/rs_local_refinement.hpp>
#include <larch3/rs_local_prepared_refinement.hpp>
#include <larch3/rs_local_ordinary_enrichment.hpp>
namespace matsen::larch3 {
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
struct resident_rs_local_enrichment_report {
  resident_rs_local_domain_report common{};rs_local_enrichment_metrics enrichment{};
};
} // namespace matsen::larch3
