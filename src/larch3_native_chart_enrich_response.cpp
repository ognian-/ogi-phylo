#include "larch3_native_chart_enrich_response.hpp"
#include <ogi_phylo/larch3_native_chart_enrich.hpp>
#include <ogi/io/stdio_row.hpp>

namespace ogi_phylo::larch3 {
namespace {
struct field {const char* name;uint64_t value;};
bool fields(ogi::io::stdio_row& row,const field* values,size_t count) noexcept {
  for(size_t i=0;i<count;++i)if(!row.u64(values[i].name,values[i].value))return false;return row.finish();
}
bool semantic_error(errc code) noexcept {return code==errc::invalid_graph||code==errc::malformed;}
const char* compose_stop(native_context_compose_stop stop) noexcept {
  switch(stop){case native_context_compose_stop::none:return "none";case native_context_compose_stop::work_limit:return "work_limit";
    case native_context_compose_stop::memory_limit:return "memory_limit";case native_context_compose_stop::cancelled:return "cancelled";
    case native_context_compose_stop::invalid:return "invalid";case native_context_compose_stop::unsupported:return "unsupported";}
  return "invalid";
}
const char* start_name(native_context_start_kind kind) noexcept {
  switch(kind){case native_context_start_kind::identity:return "identity";case native_context_start_kind::warm:return "warm";
    case native_context_start_kind::random:return "random";}
  return "invalid";
}
const char* preparation_name(native_context_preparation_mode mode) noexcept {
  switch(mode){case native_context_preparation_mode::active:return "active";
    case native_context_preparation_mode::full_reference:return "full";}
  return "invalid";
}
}
bool write_native_chart_enrich_response(FILE* output,const char* name,const resident_native_chart_enrich_report& r,
    bool accepted,const error& problem) noexcept {
  const auto& h=r.enrichment;const auto& p=h.preparation;const auto& c=h.composition;
  const auto& policy=r.policy;const auto& batch=policy.portfolio;const auto& limits=batch.region;
  const bool consistent=accepted||!semantic_error(problem.code);
  const bool family_available=consistent&&r.published&&h.family_published&&c.completed&&c.validated;
  uint64_t whole_publications{};
  for(size_t i=0;i<r.root_count&&i<native_context_portfolio_capacity;++i){const auto& s=h.local[i].search;
    uint64_t next{};
    if(!checked_add(whole_publications,uint64_t(s.published),next)||!checked_add(next,s.outcomes.published,whole_publications)){
      whole_publications=__UINT64_MAX__;break;}
  }
  ogi::io::stdio_row row{output};
  if(!row.begin("chart_enrich",name)||fprintf(output,
      " output_kind=ordinary_fixed_scaffold_family scope=fixed_witness_scaffold_grammar internal_labels=reference composition_stop=%s outside_preparation=%s",
      compose_stop(c.stop),preparation_name(policy.preparation_mode))<0)return false;
  const field values[]{
    {"accepted",accepted},{"code",uint64_t(problem.code)},{"offset",problem.offset},{"request_attempted",r.attempted},
    {"attempted",h.attempted},{"published",r.published},{"family_published",h.family_published},{"family_available",family_available},
    {"family_validated",c.validated},{"completed",h.completed},{"cancelled",r.cancelled||h.cancelled},
    {"source_slot",r.source_slot},{"source_generation",r.source_generation},{"witness_slot",r.witness_slot},{"witness_generation",r.witness_generation},
    {"output_slot",r.output_slot},{"output_generation",r.output_generation},{"mode",r.mode},{"seed",limits.enrichment.seed},
    {"starts",limits.enrichment.starts},{"max_source_variants",limits.max_source_variants},{"warm_sample_limit",limits.warm_sample_limit},
    {"search_enabled",limits.enrich},{"warm_enabled",limits.enrich&&limits.warm_starts},{"requested_roots",r.requested_root_count},
    {"outside_preparation_mode",uint64_t(policy.preparation_mode)},
    {"regions_requested",p.requested},{"regions_attempted",p.attempted},{"regions_completed",p.completed_regions},{"regions_capped",p.capped_regions},
    {"witness_verified",p.witness_verified},{"observations_verified",p.observations_verified},
    {"baseline_total_available",consistent&&p.witness_verified&&p.observations_verified},{"baseline_total",p.baseline_total},{"baseline_actual_ua",p.baseline_ua},
    {"baseline_assignment_total",p.witness_assignment.score},{"baseline_assignment_actual_ua",p.witness_assignment.ua_score},
    {"baseline_verification_total",p.witness_verification.score},{"baseline_verification_actual_ua",p.witness_verification.ua_score},
    {"baseline_assignment_ns",p.witness_assignment.total_ns},{"baseline_verification_ns",p.witness_verification.total_ns},
    {"contains_checked_witness",family_available&&h.contains_checked_witness},{"local_families",h.local_families},
    {"local_outcomes",h.local_outcomes},{"neutral_outcomes",h.neutral_outcomes},
    {"output_nodes",r.output_nodes},{"output_edges",r.output_edges},{"family_mutation_records",c.output_mutations},{"family_allele_records",c.output_alleles},
    {"shared_work",p.shared_work},{"shared_work_limit",batch.shared_work_limit},{"shared_prepare_ns",p.shared_prepare_ns},
    {"shared_peak_bytes",p.shared_peak_bytes},{"shared_copy_bytes",p.shared_copy_bytes},{"shared_witness_prepared",p.shared_witness.prepared},
    {"shared_observation_work",p.shared_witness.observation_work},{"shared_join_work",p.shared_witness.join_work},{"shared_index_work",p.shared_witness.index_work},
    {"boundary_batch_requested",p.boundary_batch.requested},{"boundary_batch_prepared",p.boundary_batch.prepared},
    {"boundary_batch_work",p.boundary_batch.work},{"boundary_shared_dp_work",p.boundary_batch.shared_dp_work},{"boundary_batch_prepare_ns",p.boundary_batch.prepare_ns},
    {"boundary_projected",p.boundary_batch.projected},{"boundary_active_statistics_available",p.boundary_batch.active_statistics_available},
    {"boundary_original_classes",p.boundary_batch.original_classes},{"boundary_original_sites",p.boundary_batch.original_sites},
    {"boundary_active_classes",p.boundary_batch.active_classes},{"boundary_active_sites",p.boundary_batch.active_sites},
    {"boundary_inactive_classes",p.boundary_batch.inactive_classes},{"boundary_inactive_sites",p.boundary_batch.inactive_sites},
    {"boundary_inactive_total",p.boundary_batch.inactive_total},{"boundary_active_identity_total",p.boundary_batch.active_identity_total},
    {"boundary_admission_work",p.boundary_batch.admission_work},{"boundary_classification_work",p.boundary_batch.classification_work},
    {"boundary_profile_work",p.boundary_batch.profile_work},{"boundary_processed_classes",p.boundary_batch.processed_classes},
    {"boundary_full_fallback",p.boundary_batch.full_fallback},{"boundary_profile_ready",p.boundary_batch.profile_ready},
    {"boundary_profile_code",uint64_t(p.boundary_batch.profile_error.code)},
    {"planning_work",p.planning_work},{"planning_extraction_work",p.planning_extraction_work},{"planning_validation_ns",p.planning_validation_ns},{"planning_ns",p.planning_ns},
    {"local_emission_work",h.local_emission_work},{"local_emission_ns",h.local_emission_ns},{"local_emission_copy_bytes",h.local_emission_copy_bytes},
    {"local_family_peak_bytes",h.local_family_peak_bytes},{"local_family_copy_bytes",h.local_family_copy_bytes},
    {"composition_requested",c.requested},{"composition_matched",c.matched},{"composition_preflight_complete",c.preflight_complete},
    {"composition_completed",c.completed},{"composition_work",c.work},{"composition_preflight_work",c.preflight_work},{"composition_emission_work",c.emission_work},
    {"composition_copy_bytes",c.copy_bytes},{"composition_validation_ns",c.validation_ns},{"composition_finalization_ns",c.finalization_ns},{"composition_ns",c.total_ns},
    {"scaffold_nodes",c.scaffold_nodes},{"scaffold_edges",c.scaffold_edges},{"local_nodes",c.local_nodes},{"local_edges",c.local_edges},
    {"max_local_emission_work",policy.local_emission_work},{"max_composition_work",policy.composition.max_work},
    {"max_output_nodes",policy.composition.max_nodes},{"max_output_edges",policy.composition.max_edges},
    {"max_search_work",limits.enrichment.max_work},{"max_extraction_work",limits.extraction.max_work},{"max_matching_work",limits.matching_work},
    {"capture_max_candidates",policy.capture.max_candidates},{"capture_max_work",policy.capture.max_work},{"capture_max_regret",policy.capture.max_regret},
    {"local_family_limit_bytes",policy.local_family_bytes},{"role_limit_bytes",limits.role_bytes},{"merge_limit_bytes",limits.merge_bytes},
    {"shared_limit_bytes",batch.shared_bytes},{"boundary_limit_bytes",batch.boundary_bytes},{"aggregate_limit_bytes",batch.aggregate_bytes},
    {"output_allowance",r.output_allowance},{"output_limit_bytes",r.output.limit_bytes},{"output_current_bytes",r.output.current_bytes},{"output_peak_bytes",r.output.peak_bytes},
    {"private_reserved_bytes",r.private_reserved_bytes},{"reserved_bytes",r.reserved_bytes},{"private_peak_bytes_upper",h.private_peak_bytes},
    {"private_copy_bytes",h.private_copy_bytes},{"copy_counter_saturated",h.copy_counter_saturated},
    {"deferred_code",uint64_t(p.deferred_error.code)},{"deferred_offset",p.deferred_error.offset},
    {"whole_score_available",0},{"whole_total_available",0},{"whole_verified",0},{"whole_publications",whole_publications},
    {"family_optimum_available",0},{"source_bound_available",0},{"original_source_membership_available",0},{"unrestricted_optimum_claim",0},
    {"native_ns",h.total_ns},{"operation_ns",r.total_ns}
  };
  if(!fields(row,values,sizeof(values)/sizeof(*values)))return false;
  if(r.root_count>native_context_portfolio_capacity)return false;
  for(size_t i=0;i<r.root_count;++i){const auto& g=p.regions[i];const auto& l=h.local[i];const auto& e=l.search;
    const auto& capture=l.capture;const auto& part=c.parts[i];const auto& cause=p.region_errors[i];
    const bool valid=consistent&&!semantic_error(cause.code)&&!semantic_error(l.sink_error.code);
    ogi::io::stdio_row region{output};
    const char* outside_scope=!g.boundary.prepared?"unavailable":g.boundary.projected?"projected_fixed_total":"full_reference_outside_minimum";
    if(!region.begin("chart_enrich_region",name)||fprintf(output,
        " q_scope=historical_single_carrier_endpoint outside_constant_scope=%s",outside_scope)<0)return false;
    const field cells[]{
      {"ordinal",i},{"source_slot",r.source_slot},{"source_generation",r.source_generation},{"witness_slot",r.witness_slot},{"witness_generation",r.witness_generation},
      {"source_root",r.roots[i]},{"witness_root",g.witness_carrier},{"part_leaves",g.part_leaves},
      {"attempted",g.attempted},{"completed",g.completed},{"cancelled",g.cancelled||l.cancelled},{"code",uint64_t(cause.code)},{"offset",cause.offset},
      {"deferred_code",uint64_t(g.deferred_error.code)},{"sink_code",uint64_t(l.sink_error.code)},
      {"clade_matched",g.clade_matched},{"witness_check_reused",g.witness_check_reused},{"boundary_preparation_reused",g.boundary_preparation_reused},
      {"local_union_complete",g.local_union_complete},{"local_family_contains_witness",g.local_family_contains_witness},
      {"family_observations_matched",part.matched},{"family_nodes",part.local_nodes},{"family_edges",part.local_edges},
      {"family_roots",part.local_roots},{"family_leaves",part.local_leaves},{"removed_nodes",part.removed_nodes},
      {"source_variants_available",g.source_variants_available},{"source_variants_retained",g.source_variants_retained},{"variants_truncated",g.variants_truncated},
      {"local_inputs",g.local_inputs},{"context_inputs",g.context_inputs},{"local_q_available",valid&&h.local_q_available[i]},{"local_q",h.local_q[i]},
      {"local_ready",l.local_ready},{"local_offered",l.offered},{"local_delivered",l.delivered},{"local_sink_called",l.sink_called},{"local_sink_succeeded",l.sink_succeeded},
      {"local_delivery_ns",l.delivery_ns},{"matching_work",g.matching_work},{"extraction_work",g.extraction_work},{"extraction_validation_ns",g.extraction_validation_ns},
      {"boundary_work",g.boundary.work},{"boundary_new_work",g.boundary_preparation_reused?0:g.boundary.work},{"outside_constant",g.boundary.outside_constant},
      {"boundary_projected",g.boundary.projected},{"boundary_response_available",g.boundary.prepared&&!g.boundary.projected},
      {"boundary_active_statistics_available",g.boundary.active_statistics_available},
      {"boundary_active_classes",g.boundary.active_classes},{"boundary_active_sites",g.boundary.active_sites},
      {"boundary_inactive_classes",g.boundary.inactive_classes},{"boundary_inactive_sites",g.boundary.inactive_sites},{"boundary_inactive_total",g.boundary.inactive_total},
      {"search_engine",uint64_t(e.engine)},{"search_stop",uint64_t(e.stop)},{"search_completed",e.completed},
      {"requested_starts",e.requested_starts},{"started",e.started},{"completed_starts",e.completed_starts},{"trials",e.trials},{"accepted_moves",e.accepted},
      {"search_work",e.work},{"search_prepare_ns",e.prepare_ns},{"search_ns",e.search_ns},
      {"retention_work",e.outcomes.work},{"retention_ns",e.outcomes.retention_ns},
      {"reused_whole_observations",e.reused_whole_observations},{"reused_outside",e.reused_outside},
      {"warm_candidates",g.warm_candidates},{"warm_scored",e.warm_scored},{"warm_duplicates",e.warm_duplicates},
      {"warm_regret_rejected",e.warm_regret_rejected},{"warm_admitted",e.warm_admitted},{"random_starts",e.random_starts},
      {"warm_sampling_failures",g.warm_sampling_failures},{"warm_sampling_code",uint64_t(g.warm_sampling_error.code)},
      {"warm_sampling_ns",g.warm_sampling_ns},{"warm_sampling_copy_bytes",g.warm_sampling_copy_bytes},
      {"capture_enabled",capture.enabled},{"capture_examined",capture.examined},{"capture_neutral",capture.neutral},
      {"capture_regret_rejected",capture.regret_rejected},{"capture_attempted",capture.attempted},{"capture_admitted",capture.admitted},
      {"capture_work",capture.work},{"capture_count_limited",capture.count_limited},{"capture_work_limited",capture.work_limited},
      {"capture_refused",capture.refused},{"capture_code",uint64_t(capture.problem.code)},
      {"whole_publications",uint64_t(e.published)+e.outcomes.published},{"whole_total_available",0},{"whole_verified",0},
      {"family_optimum_available",0},{"source_bound_available",0},{"native_ns",g.total_ns}
    };
    if(!fields(region,cells,sizeof(cells)/sizeof(*cells)))return false;
    if(e.warm_candidates>native_context_max_warm_candidates||g.source_variants_retained>native_context_chart_variant_capacity)return false;
    for(size_t j=0;j<e.warm_candidates;++j){const auto& w=e.warm[j];ogi::io::stdio_row warm{output};
      if(!warm.begin("chart_enrich_warm",name))return false;
      const field details[]{{"region",i},{"candidate",j},{"mapped",w.mapped},{"scored",w.scored},{"duplicate",w.duplicate},
        {"regret_rejected",w.regret_rejected},{"admitted",w.admitted},{"scoped_q",w.score},{"start",w.start}};
      if(!fields(warm,details,sizeof(details)/sizeof(*details)))return false;
    }
    for(size_t j=0;j<native_context_max_starts;++j){const auto& s=e.starts[j];if(!s.started&&!s.duplicate)continue;
      ogi::io::stdio_row start{output};if(!start.begin("chart_enrich_start",name)||fprintf(output," kind=%s",start_name(s.kind))<0)return false;
      const field details[]{{"region",i},{"ordinal",j},{"input",s.input},{"seed",s.seed},{"started",s.started},{"duplicate",s.duplicate},
        {"initial_q",s.initial_score},{"final_q",s.final_score},{"stop",uint64_t(s.stop)},{"completed",s.completed},
        {"complete_neighborhood",s.complete_neighborhood},{"sampled_no_gain",s.sampled_no_gain},{"trials",s.trials},{"accepted_moves",s.accepted}};
      if(!fields(start,details,sizeof(details)/sizeof(*details)))return false;
    }
    for(size_t j=0;j<g.source_variants_retained;++j){ogi::io::stdio_row variant{output};if(!variant.begin("chart_enrich_variant",name))return false;
      const field details[]{{"region",i},{"ordinal",j},{"source_root",g.source_variant_roots[j]}};
      if(!fields(variant,details,sizeof(details)/sizeof(*details)))return false;
    }
  }
  return accepted||fflush(output)==0;
}
} // namespace ogi_phylo::larch3
