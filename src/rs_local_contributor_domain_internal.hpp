#pragma once
#include <ogi_phylo/rs_local_contributors.hpp>
#include "rs_local_contributor_epoch.hpp"
#include "rs_local_contributor_query_internal.hpp"
#include "rs_local_refinement_internal.hpp"
#include "rs_local_prepared_internal.hpp"
#include "rs_locus_trajectory_internal.hpp"

namespace ogi_phylo {
namespace rs_local_contributor_detail {struct contribution_stage;struct refinement_call_budget;class collection;}
namespace rs_local_ordinary_detail {struct preparation;void destroy(preparation*&) noexcept;}
struct rs_local_domain::state {
  rs_local_domain_budgets budgets{};load_options output{};
  rs_local_contributor_detail::values model;
  rs_local_contributor_detail::epoch cursor;
  rs_fold carriers[2];uint64_t active{};
  rs_conditional_chart_builder language;
  rs_score_metrics verification{};
  rs_local_domain_metrics progress{};
  rs_local_locus_metrics details[16]{};
  rs_local_contributor_detail::query_state queries{};
  rs_local_contributor_detail::refinement_state refinement;
  rs_local_prepared_detail::state* prepared{};
  rs_local_ordinary_detail::preparation* ordinary{};
  // The first public persistence attempt binds its explicit transient roles
  // and wire guards. Restore applies saved/current minima permanently; later
  // calls cannot regain a wider role through a fresh argument.
  uint64_t persistence_ceilings[5]{},persistence_max_bytes{},persistence_max_record_bytes{},persistence_work_limit{};
  bool persistence_bound{};
  uint64_t imported_archive_bytes{},imported_archive_checksum{};
  explicit state(rs_local_domain_budgets b,const load_options& o) noexcept
    :budgets{b},output{o},model{*b.domain},cursor{*b.controller},refinement{*b.controller}{
    output.native_clade_cancellation={};
  }
  ~state(){rs_local_ordinary_detail::destroy(ordinary);rs_local_prepared_detail::destroy(prepared);}
  const rs_fold& carrier() const noexcept{return carriers[active];}
  rs_fold& carrier() noexcept{return carriers[active];}
};
struct rs_local_domain_access {
// Workspace preparation and native bootstrap share one operation WORK cap.
static bool initialize_experiment(rs_local_domain&,const rs_fold&,const rs_conditional_port_spec*,size_t,
    rs_chart_band,uint64_t,const uint64_t*,size_t,uint64_t,rs_locus_trajectory_limits,
    rs_local_domain_allowances,rs_local_domain_budgets,const load_options&,rs_local_domain_metrics&,
    error&,uint64_t operation_entry,uint64_t operation_limit) noexcept;
static bool prepare_contributions(rs_local_domain::state&,rs_local_spr&,uint64_t,
    const rs_local_contributor_detail::collection&,uint64_t,uint64_t,
    const rs_local_contributor_detail::refinement_call_budget*,rs_local_contributor_detail::contribution_stage&,
    error&,ogi::stop_token) noexcept;
static bool verify_boundary(rs_local_domain::state&,uint64_t,uint64_t,
    const rs_local_contributor_detail::refinement_call_budget*,rs_local_contributor_detail::contribution_stage&,
    error&,ogi::stop_token) noexcept;
static bool line_round(rs_local_domain::state&,uint64_t key,uint64_t port,uint64_t cut,
    rs_context_limits,uint64_t trial_quota,buffer<rs_conditional_chart_choice>& winner,
    rs_local_line_round_metrics&,error&) noexcept;
static bool valid_budgets(rs_local_domain_budgets,const load_options&,error&) noexcept;
static void destroy(rs_local_domain::state*&,memory_budget&) noexcept;
static bool generation_available(const rs_local_domain&,error&) noexcept;
static void installed(rs_local_domain&) noexcept;
// Read-only refresh of scalar observations. No alias acquisition or allocator
// operation occurs; callers hold the immutable current language/carrier.
static void refresh(rs_local_domain::state&) noexcept;
// The bounded workspace backing inventory is a persistence diagnostic. Its
// literal failed/successful prefix is charged to the same live epoch P.
static bool charge_persistence(rs_local_domain&,uint64_t,error&) noexcept;
static void exchange_values(rs_local_contributor_detail::values&,rs_local_contributor_detail::values&) noexcept;
static void exchange_epoch(rs_local_contributor_detail::epoch&,rs_local_contributor_detail::epoch&) noexcept;
};
} // namespace ogi_phylo
