#include "larch3_native_chart_portfolio_response.hpp"
#include "larch3_chart_seed_response.hpp"
#include <ogi_phylo/larch3_native_chart_portfolio.hpp>
#include <ogi/io/stdio_row.hpp>

namespace ogi_phylo::larch3 {
namespace {
struct field {const char* name;uint64_t value;};
bool fields(ogi::io::stdio_row& row,const field* values,size_t count) noexcept {
  for(size_t i=0;i<count;++i)if(!row.u64(values[i].name,values[i].value))return false;return row.finish();
}
const char* producer_name(native_context_chart_producer p) noexcept {
  switch(p){case native_context_chart_producer::none:return "none";
    case native_context_chart_producer::charted_graft:return "charted_graft";
    case native_context_chart_producer::context_checkpoint:return "context_checkpoint";
    case native_context_chart_producer::witness_checkpoint:return "witness_checkpoint";}
  return "invalid";
}
const char* start_name(native_context_start_kind kind) noexcept {
  switch(kind){case native_context_start_kind::identity:return "identity";
    case native_context_start_kind::warm:return "warm";case native_context_start_kind::random:return "random";}
  return "invalid";
}
const char* chart_stop_name(dag_fitch_chart_stop stop) noexcept {
  switch(stop){case dag_fitch_chart_stop::none:return "none";case dag_fitch_chart_stop::work_limit:return "work_limit";
    case dag_fitch_chart_stop::combination_limit:return "combination_limit";case dag_fitch_chart_stop::state_limit:return "state_limit";
    case dag_fitch_chart_stop::pattern_limit:return "pattern_limit";case dag_fitch_chart_stop::memory_limit:return "memory_limit";
    case dag_fitch_chart_stop::cancelled:return "cancelled";case dag_fitch_chart_stop::invalid:return "invalid";
    case dag_fitch_chart_stop::unsupported:return "unsupported";}
  return "invalid";
}
bool semantic_error(errc code) noexcept {return code==errc::invalid_graph||code==errc::malformed;}
}
bool write_native_chart_portfolio_response(FILE* output,const char* name,const resident_native_chart_portfolio_report& r,
    bool accepted,const error& problem) noexcept {
  const auto& p=r.portfolio;const auto& policy=r.policy;const auto& limits=policy.region;
  const bool consistent=accepted||!semantic_error(problem.code);
  const bool whole_available=consistent&&r.published&&p.published&&p.whole_verified;
  ogi::io::stdio_row row{output};
  if(!row.begin("chart_portfolio",name)||fprintf(output," scope=frozen_witness_portfolio preparation_scope=invocation")<0)return false;
  const field values[]{
    {"accepted",accepted},{"code",uint64_t(problem.code)},{"offset",problem.offset},{"request_attempted",r.attempted},
    {"attempted",p.attempted_call},{"published",r.published},{"native_published",p.published},{"completed",p.completed},{"cancelled",r.cancelled||p.cancelled},
    {"source_slot",r.source_slot},{"source_generation",r.source_generation},{"witness_slot",r.witness_slot},{"witness_generation",r.witness_generation},
    {"output_slot",r.output_slot},{"output_generation",r.output_generation},{"mode",r.mode},{"seed",limits.enrichment.seed},
    {"starts",limits.enrichment.starts},{"max_source_variants",limits.max_source_variants},{"warm_sample_limit",limits.warm_sample_limit},
    {"enrichment_enabled",limits.enrich},{"warm_enabled",limits.enrich&&limits.warm_starts},
    {"requested_roots",r.requested_root_count},{"regions_requested",p.requested},{"regions_attempted",p.attempted},{"regions_skipped",p.skipped},
    {"regions_completed",p.completed_regions},{"regions_capped",p.capped_regions},{"regions_published",p.published_regions},
    {"witness_verified",p.witness_verified},{"observations_verified",p.observations_verified},
    {"baseline_total",p.baseline_total},{"baseline_actual_ua",p.baseline_ua},
    {"baseline_assignment_total",p.witness_assignment.score},{"baseline_assignment_actual_ua",p.witness_assignment.ua_score},
    {"baseline_verification_total",p.witness_verification.score},{"baseline_verification_actual_ua",p.witness_verification.ua_score},
    {"baseline_assignment_nodes",p.witness_assignment.nodes},{"baseline_verification_nodes",p.witness_verification.nodes},
    {"baseline_assignment_ns",p.witness_assignment.total_ns},{"baseline_verification_ns",p.witness_verification.total_ns},
    {"whole_verified",consistent&&p.whole_verified},{"whole_total_available",whole_available},
    {"total",p.best_total},{"actual_ua",p.best_ua},{"best_total",p.best_total},{"best_actual_ua",p.best_ua},{"best_region",p.best_region},
    {"best_from_baseline",whole_available&&p.best_region==__UINT64_MAX__},{"improved",whole_available&&p.improved},
    {"shared_work",p.shared_work},{"shared_work_limit",policy.shared_work_limit},{"shared_prepare_ns",p.shared_prepare_ns},
    {"shared_peak_bytes",p.shared_peak_bytes},{"shared_copy_bytes",p.shared_copy_bytes},
    {"shared_witness_prepared",p.shared_witness.prepared},{"shared_witness_nodes",p.shared_witness.nodes},
    {"shared_witness_leaves",p.shared_witness.leaves},{"shared_witness_columns",p.shared_witness.columns},{"shared_witness_classes",p.shared_witness.classes},
    {"shared_observation_work",p.shared_witness.observation_work},{"shared_join_work",p.shared_witness.join_work},{"shared_index_work",p.shared_witness.index_work},
    {"boundary_batch_requested",p.boundary_batch.requested},{"boundary_batch_prepared",p.boundary_batch.prepared},
    {"boundary_batch_completed",p.boundary_batch.completed},{"boundary_batch_work",p.boundary_batch.work},
    {"boundary_shared_dp_work",p.boundary_batch.shared_dp_work},{"boundary_batch_prepare_ns",p.boundary_batch.prepare_ns},
    {"planning_work",p.planning_work},{"planning_extraction_work",p.planning_extraction_work},
    {"planning_validation_ns",p.planning_validation_ns},{"planning_ns",p.planning_ns},
    {"metered_work",p.metered_work},{"work_counter_saturated",p.work_counter_saturated},{"copy_counter_saturated",p.copy_counter_saturated},
    {"chart_max_work",limits.chart.max_work},{"chart_max_states",limits.chart.max_states},{"chart_max_combinations",limits.chart.max_combinations},
    {"max_matching_work",limits.matching_work},{"max_extraction_work",limits.extraction.max_work},{"max_graft_work",limits.graft_work},
    {"shared_limit_bytes",policy.shared_bytes},{"boundary_limit_bytes",policy.boundary_bytes},{"retained_limit_bytes",policy.retained_bytes},
    {"role_limit_bytes",limits.role_bytes},{"merge_limit_bytes",limits.merge_bytes},{"aggregate_limit_bytes",policy.aggregate_bytes},
    {"output_limit_bytes",r.output.limit_bytes},{"output_current_bytes",r.output.current_bytes},{"output_peak_bytes",r.output.peak_bytes},
    {"output_allowance",r.output_allowance},{"private_reserved_bytes",r.private_reserved_bytes},{"reserved_bytes",r.reserved_bytes},
    {"private_peak_bytes_upper",p.private_peak_bytes},{"private_copy_bytes",p.private_copy_bytes},
    {"deferred_code",uint64_t(p.deferred_error.code)},{"deferred_offset",p.deferred_error.offset},
    {"source_bound_available",0},{"portfolio_optimum_available",0},{"unrestricted_optimum_claim",0},
    {"native_ns",p.total_ns},{"operation_ns",r.total_ns}
  };
  if(!fields(row,values,sizeof(values)/sizeof(*values)))return false;
  if(r.root_count>native_context_portfolio_capacity)return false;
  for(size_t i=0;i<r.root_count;++i){const auto& g=p.regions[i];const auto& c=g.chart;const auto& e=g.enrichment;const auto& cause=p.region_errors[i];
    const bool valid=consistent&&!semantic_error(cause.code);
    const bool chart_valid=valid&&!semantic_error(g.deferred_error.code)&&g.boundary_ready&&c.boundary_ready&&
      c.objective==dag_fitch_chart_objective::fixed_exterior_graft&&c.status!=dag_fitch_chart_status::invalid&&c.status!=dag_fitch_chart_status::unsupported;
    const bool regional_whole=valid&&g.published&&g.whole_verified;
    ogi::io::stdio_row region{output};
    if(!region.begin("chart_portfolio_region",name)||fprintf(output," checkpoint_scope=historical_verified_region producer=%s chart_stop=%s",
        producer_name(g.producer),chart_stop_name(c.stop))<0||
        !detail::chart_seed_fields(region,limits.chart,c,"chart_",valid&&!semantic_error(g.deferred_error.code)))return false;
    const field cells[]{
      {"ordinal",i},{"source_slot",r.source_slot},{"source_generation",r.source_generation},{"witness_slot",r.witness_slot},{"witness_generation",r.witness_generation},
      {"source_root",r.roots[i]},{"witness_root",g.witness_carrier},{"part_leaves",g.part_leaves},
      {"attempted",g.attempted},{"completed",g.completed},{"cancelled",g.cancelled},{"code",uint64_t(cause.code)},{"offset",cause.offset},
      {"deferred_code",uint64_t(g.deferred_error.code)},{"native_published",g.published},{"whole_score_available",regional_whole},
      {"whole_verified",valid&&g.whole_verified},{"total",g.whole_total},{"actual_ua",g.whole_ua},
      {"retained_as_best",whole_available&&p.best_region==i},{"improved",regional_whole&&g.improved},
      {"clade_matched",g.clade_matched},{"boundary_ready",g.boundary_ready},{"local_union_complete",g.local_union_complete},
      {"witness_check_reused",g.witness_check_reused},{"boundary_preparation_reused",g.boundary_preparation_reused},
      {"source_variants_available",g.source_variants_available},{"source_variants_retained",g.source_variants_retained},{"variants_truncated",g.variants_truncated},
      {"local_inputs",g.local_inputs},{"context_inputs",g.context_inputs},{"matching_work",g.matching_work},{"extraction_work",g.extraction_work},
      {"boundary_work",g.boundary.work},{"boundary_new_work",g.boundary_preparation_reused?0:g.boundary.work},{"outside_constant",g.boundary.outside_constant},
      {"chart_initialized",c.initialized},{"chart_completed",c.completed},{"chart_optimal",c.optimal},{"chart_status",uint64_t(c.status)},
      {"chart_phase",uint64_t(c.phase)},{"chart_work",c.work},{"chart_states",c.states},{"chart_combinations",c.combinations},
      {"chart_patterns",c.patterns},{"chart_events",c.events},{"chart_deduplicated",c.deduplicated},
      {"chart_preparation_work",c.preparation_work},{"chart_seed_work",c.seed_work},{"chart_bound_work",c.bound_work},{"chart_frontier_work",c.frontier_work},
      {"chart_seeded_nodes",c.seeded_nodes},{"chart_completed_nodes",c.completed_nodes},
      {"chart_profile_bytes",c.profile_bytes},{"chart_backpointer_bytes",c.backpointer_bytes},{"chart_owner_peak_bytes",c.owner_peak_bytes},
      {"coupled_score_available",chart_valid&&(c.witness_available||c.optimal)},{"coupled_score",c.best_score},
      {"coupled_lower_bound_available",chart_valid&&c.lower_bound_available},{"coupled_lower_bound",c.lower_bound},
      {"graft_family_optimum_available",chart_valid&&g.graft_family_optimum_available},
      {"enrichment_whole_score_available",valid&&e.published&&e.whole_verified},{"enrichment_total",e.score},{"enrichment_actual_ua",e.ua_score},
      {"enrichment_engine",uint64_t(e.engine)},{"enrichment_stop",uint64_t(e.stop)},{"enrichment_completed",e.completed},
      {"enrichment_requested_starts",e.requested_starts},{"enrichment_started",e.started},{"enrichment_completed_starts",e.completed_starts},
      {"enrichment_trials",e.trials},{"enrichment_accepted",e.accepted},{"enrichment_work",e.work},{"enrichment_publication_work",e.publication_work},
      {"enrichment_prepare_ns",e.prepare_ns},{"enrichment_search_ns",e.search_ns},{"enrichment_publication_ns",e.publication_ns},
      {"retention_publication_ns",e.outcomes.publication_ns},{"retention_ns",e.outcomes.retention_ns},{"retention_sink_ns",e.outcomes.sink_ns},
      {"reused_whole_observations",e.reused_whole_observations},{"reused_outside",e.reused_outside},
      {"warm_candidates",g.warm_candidates},{"warm_scored",e.warm_scored},{"warm_duplicates",e.warm_duplicates},
      {"warm_regret_rejected",e.warm_regret_rejected},{"warm_admitted",e.warm_admitted},{"random_starts",e.random_starts},
      {"warm_sampling_failures",g.warm_sampling_failures},{"warm_sampling_code",uint64_t(g.warm_sampling_error.code)},
      {"warm_sampling_ns",g.warm_sampling_ns},{"warm_sampling_copy_bytes",g.warm_sampling_copy_bytes},
      {"graft_mapping_work",g.graft.mapping_work},{"graft_publication_work",g.graft.publication_work},
      {"graft_publication_ns",g.graft.publication_ns},{"extraction_validation_ns",g.extraction_validation_ns},
      {"private_peak_bytes_upper",g.private_peak_bytes},{"private_copy_bytes",g.private_copy_bytes},
      {"source_bound_available",0},{"native_ns",g.total_ns}
    };
    if(!fields(region,cells,sizeof(cells)/sizeof(*cells)))return false;
    if(e.warm_candidates>native_context_max_warm_candidates||g.source_variants_retained>native_context_chart_variant_capacity)return false;
    for(size_t j=0;j<e.warm_candidates;++j){const auto& w=e.warm[j];ogi::io::stdio_row warm{output};
      if(!warm.begin("chart_portfolio_warm",name))return false;
      const field details[]{{"region",i},{"candidate",j},{"mapped",w.mapped},{"scored",w.scored},{"duplicate",w.duplicate},
        {"regret_rejected",w.regret_rejected},{"admitted",w.admitted},{"score",w.score},{"start",w.start}};
      if(!fields(warm,details,sizeof(details)/sizeof(*details)))return false;
    }
    for(size_t j=0;j<native_context_max_starts;++j){const auto& s=e.starts[j];if(!s.started&&!s.duplicate)continue;
      ogi::io::stdio_row start{output};if(!start.begin("chart_portfolio_start",name)||fprintf(output," kind=%s",start_name(s.kind))<0)return false;
      const field details[]{{"region",i},{"ordinal",j},{"input",s.input},{"seed",s.seed},{"started",s.started},{"duplicate",s.duplicate},
        {"initial_score",s.initial_score},{"final_score",s.final_score},{"stop",uint64_t(s.stop)},{"completed",s.completed},
        {"complete_neighborhood",s.complete_neighborhood},{"sampled_no_gain",s.sampled_no_gain},{"trials",s.trials},{"accepted",s.accepted}};
      if(!fields(start,details,sizeof(details)/sizeof(*details)))return false;
    }
    for(size_t j=0;j<g.source_variants_retained;++j){ogi::io::stdio_row variant{output};if(!variant.begin("chart_portfolio_variant",name))return false;
      const field details[]{{"region",i},{"ordinal",j},{"source_root",g.source_variant_roots[j]}};
      if(!fields(variant,details,sizeof(details)/sizeof(*details)))return false;
    }
  }
  return accepted||fflush(output)==0;
}
} // namespace ogi_phylo::larch3
