#include "larch3_native_chart_context_response.hpp"
#include "larch3_chart_seed_response.hpp"
#include <ogi_phylo/larch3_native_chart_context.hpp>
#include <ogi/io/stdio_row.hpp>

namespace ogi_phylo::larch3 {
namespace {
struct field {const char* name;uint64_t value;};
bool fields(ogi::io::stdio_row& row,const field* values,size_t count) noexcept {
  for(size_t i=0;i<count;++i)if(!row.u64(values[i].name,values[i].value))return false;return row.finish();
}
const char* stage_name(native_context_chart_stage stage) noexcept {
  switch(stage){case native_context_chart_stage::none:return "none";case native_context_chart_stage::witness:return "witness";
    case native_context_chart_stage::extract:return "extract";case native_context_chart_stage::match:return "match";
    case native_context_chart_stage::variants:return "variants";case native_context_chart_stage::enrichment:return "enrichment";
    case native_context_chart_stage::local_union:return "local_union";case native_context_chart_stage::boundary:return "boundary";
    case native_context_chart_stage::chart:return "chart";case native_context_chart_stage::materialization:return "materialization";
    case native_context_chart_stage::graft:return "graft";case native_context_chart_stage::checkpoint_sink:return "checkpoint_sink";
    case native_context_chart_stage::complete:return "complete";}
  return "invalid";
}
const char* producer_name(native_context_chart_producer producer) noexcept {
  switch(producer){case native_context_chart_producer::none:return "none";
    case native_context_chart_producer::charted_graft:return "charted_graft";
    case native_context_chart_producer::context_checkpoint:return "context_checkpoint";
    case native_context_chart_producer::witness_checkpoint:return "witness_checkpoint";}
  return "invalid";
}
const char* stop_name(dag_fitch_chart_stop stop) noexcept {
  switch(stop){case dag_fitch_chart_stop::none:return "none";case dag_fitch_chart_stop::work_limit:return "work_limit";
    case dag_fitch_chart_stop::combination_limit:return "combination_limit";case dag_fitch_chart_stop::state_limit:return "state_limit";
    case dag_fitch_chart_stop::pattern_limit:return "pattern_limit";case dag_fitch_chart_stop::memory_limit:return "memory_limit";
    case dag_fitch_chart_stop::cancelled:return "cancelled";case dag_fitch_chart_stop::invalid:return "invalid";
    case dag_fitch_chart_stop::unsupported:return "unsupported";}
  return "invalid";
}
}
bool write_native_chart_context_response(FILE* output,const char* name,const resident_native_chart_context_report& r,
    bool accepted,const error& problem) noexcept {
  const auto& p=r.context;const auto& c=p.chart;const auto& policy=r.policy;
  const bool consistent=accepted||(problem.code!=errc::invalid_graph&&problem.code!=errc::malformed);
  const bool chart_consistent=consistent&&p.deferred_error.code!=errc::invalid_graph&&p.deferred_error.code!=errc::malformed;
  const bool chart_valid=chart_consistent&&p.boundary_ready&&c.boundary_ready&&c.objective==dag_fitch_chart_objective::fixed_exterior_graft&&
    c.status!=dag_fitch_chart_status::invalid&&c.status!=dag_fitch_chart_status::unsupported;
  const bool score_available=chart_valid&&(c.witness_available||c.optimal);
  const bool whole_available=consistent&&r.published&&p.published&&p.whole_verified;
  ogi::io::stdio_row row{output};
  if(!row.begin("chart_context",name)||fprintf(output,
      " objective=fixed_exterior_graft bound_scope=frozen_exterior_graft_family stage=%s producer=%s chart_stop=%s",
      stage_name(p.stage),producer_name(p.producer),stop_name(c.stop))<0||
      !detail::chart_seed_fields(row,policy.chart,c,"chart_",chart_consistent))return false;
  const field values[]{
    {"accepted",accepted},{"code",uint64_t(problem.code)},{"offset",problem.offset},{"request_attempted",r.attempted},
    {"attempted",p.attempted},{"published",r.published},{"native_published",p.published},{"completed",p.completed},{"cancelled",r.cancelled||p.cancelled},
    {"source_slot",r.source_slot},{"source_generation",r.source_generation},{"source_root",r.source_root},
    {"witness_slot",r.witness_slot},{"witness_generation",r.witness_generation},{"witness_root",p.witness_carrier},
    {"output_slot",r.output_slot},{"output_generation",r.output_generation},{"part_leaves",p.part_leaves},
    {"witness_verified",p.witness_verified},{"observations_verified",p.observations_verified},{"clade_matched",p.clade_matched},
    {"baseline_total",p.baseline_total},{"baseline_actual_ua",p.baseline_ua},{"improved",whole_available&&p.improved},
    {"baseline_assignment_total",p.witness_assignment.score},{"baseline_assignment_actual_ua",p.witness_assignment.ua_score},
    {"baseline_verification_total",p.witness_verification.score},{"baseline_verification_actual_ua",p.witness_verification.ua_score},
    {"baseline_assignment_nodes",p.witness_assignment.nodes},{"baseline_verification_nodes",p.witness_verification.nodes},
    {"baseline_assignment_node_site_cells",p.witness_assignment.node_site_cells},
    {"baseline_verification_node_site_cells",p.witness_verification.node_site_cells},
    {"baseline_assignment_workspace_bytes",p.witness_assignment.workspace_bytes},
    {"baseline_verification_workspace_bytes",p.witness_verification.workspace_bytes},
    {"baseline_assignment_ns",p.witness_assignment.total_ns},{"baseline_verification_ns",p.witness_verification.total_ns},
    {"whole_verified",consistent&&p.whole_verified},{"whole_total_available",whole_available},
    {"total",p.whole_total},{"actual_ua",p.whole_ua},
    {"source_variants_available",p.source_variants_available},{"source_variants_retained",p.source_variants_retained},{"variants_truncated",p.variants_truncated},
    {"local_inputs",p.local_inputs},{"context_inputs",p.context_inputs},{"local_union_complete",p.local_union_complete},
    {"local_family_contains_witness",p.local_family_contains_witness},{"boundary_ready",p.boundary_ready},{"materialized",p.materialized},
    {"boundary_target_nodes",p.boundary.target_nodes},{"boundary_target_leaves",p.boundary.target_leaves},
    {"boundary_columns",p.boundary.columns},{"boundary_classes",p.boundary.classes},{"outside_constant",p.boundary.outside_constant},
    {"boundary_identity_total",p.boundary.identity_total},{"boundary_work",p.boundary.work},{"boundary_copy_bytes",p.boundary.copy_bytes},
    {"chart_initialized",c.initialized},{"chart_completed",c.completed},{"chart_optimal",c.optimal},{"chart_cancelled",c.cancelled},
    {"chart_status",uint64_t(c.status)},{"chart_phase",uint64_t(c.phase)},{"chart_terminal",c.terminal},{"chart_paused",c.paused},
    {"chart_nodes",c.nodes},{"chart_edges",c.edges},{"chart_leaves",c.leaves},{"chart_sites",c.sites},{"chart_patterns",c.patterns},
    {"chart_boundary_ready",c.boundary_ready},{"chart_boundary_columns",c.boundary_columns},{"chart_boundary_payload_bytes",c.boundary_payload_bytes},
    {"chart_outside_constant",c.outside_constant},{"chart_work",c.work},{"chart_preparation_work",c.preparation_work},
    {"chart_seed_work",c.seed_work},{"chart_bound_work",c.bound_work},{"chart_frontier_work",c.frontier_work},
    {"chart_seeded_nodes",c.seeded_nodes},{"chart_completed_nodes",c.completed_nodes},
    {"chart_search_work",c.search_work},{"chart_materialization_work",c.materialization_work},
    {"chart_events",c.events},{"chart_combinations",c.combinations},{"chart_states",c.states},{"chart_deduplicated",c.deduplicated},
    {"chart_profile_bytes",c.profile_bytes},{"chart_backpointer_bytes",c.backpointer_bytes},{"chart_copy_bytes",c.copy_bytes},
    {"chart_owner_current_bytes",c.owner_current_bytes},{"chart_owner_peak_bytes",c.owner_peak_bytes},
    {"chart_child_groups",c.source_child_groups},{"chart_alternative_groups",c.source_alternative_groups},
    {"chart_max_group_alternatives",c.max_group_alternatives},{"chart_max_node_child_groups",c.max_node_child_groups},
    {"coupled_score_available",score_available},{"coupled_score",c.best_score},
    {"coupled_lower_bound_available",chart_valid&&c.lower_bound_available},{"coupled_lower_bound",c.lower_bound},
    {"graft_family_optimum_available",chart_consistent&&p.graft_family_optimum_available},
    {"enrichment_enabled",policy.enrich},{"enrichment_engine",uint64_t(p.enrichment.engine)},{"enrichment_stop",uint64_t(p.enrichment.stop)},
    {"enrichment_whole_score_available",consistent&&p.enrichment.published&&p.enrichment.whole_verified},
    {"enrichment_total",p.enrichment.score},{"enrichment_actual_ua",p.enrichment.ua_score},
    {"enrichment_completed",p.enrichment.completed},{"enrichment_cancelled",p.enrichment.cancelled},
    {"enrichment_requested_starts",p.enrichment.requested_starts},{"enrichment_started",p.enrichment.started},
    {"enrichment_completed_starts",p.enrichment.completed_starts},{"enrichment_trials",p.enrichment.trials},
    {"enrichment_accepted",p.enrichment.accepted},{"enrichment_work",p.enrichment.work},{"enrichment_publication_work",p.enrichment.publication_work},
    {"retention_work",p.enrichment.outcomes.work},{"retention_refused",p.enrichment.outcomes.refused},{"retention_published",p.enrichment.outcomes.published},
    {"matching_work",p.matching_work},{"extraction_work",p.extraction_work},{"graft_mapping_work",p.graft.mapping_work},
    {"graft_publication_work",p.graft.publication_work},{"graft_copy_bytes",p.graft.copy_bytes},
    {"max_source_nodes",policy.extraction.max_source_nodes},{"max_source_edges",policy.extraction.max_source_edges},
    {"max_part_nodes",policy.extraction.max_part_nodes},{"max_part_edges",policy.extraction.max_part_edges},{"max_part_leaves",policy.extraction.max_part_leaves},
    {"max_source_variants",policy.max_source_variants},{"max_extraction_work",policy.extraction.max_work},
    {"max_matching_work",policy.matching_work},{"max_boundary_work",policy.boundary.max_work},{"max_graft_work",policy.graft_work},
    {"max_enrichment_work",policy.enrichment.max_work},{"max_enrichment_publication_work",policy.enrichment.max_publication_work},
    {"chart_max_work",policy.chart.max_work},{"chart_max_combinations",policy.chart.max_combinations},{"chart_max_states",policy.chart.max_states},
    {"chart_max_patterns",policy.chart.max_patterns},{"chart_max_nodes",policy.chart.max_nodes},{"chart_max_edges",policy.chart.max_edges},
    {"output_allowance",r.output_allowance},{"role_limit_bytes",policy.role_bytes},{"merge_limit_bytes",policy.merge_bytes},{"aggregate_limit_bytes",policy.aggregate_bytes},
    {"output_limit_bytes",r.output.limit_bytes},{"output_current_bytes",r.output.current_bytes},{"output_peak_bytes",r.output.peak_bytes},
    {"output_copy_bytes",r.output.tracked_copy_bytes},{"private_reserved_bytes",r.private_reserved_bytes},{"reserved_bytes",r.reserved_bytes},
    {"private_peak_bytes_upper",p.private_peak_bytes},{"private_copy_bytes",p.private_copy_bytes},{"copy_counter_saturated",p.copy_counter_saturated},
    {"deferred_code",uint64_t(p.deferred_error.code)},{"deferred_offset",p.deferred_error.offset},
    {"checkpoint_sink_called",p.checkpoint_sink_called},{"checkpoint_sink_succeeded",p.checkpoint_sink_succeeded},{"checkpoint_sink_code",uint64_t(p.sink_error.code)},
    {"source_bound_available",p.source_bound_available},{"original_source_membership_available",p.original_source_membership_available},{"unrestricted_optimum_claim",0},
    {"extraction_validation_ns",p.extraction_validation_ns},{"boundary_prepare_ns",p.boundary.prepare_ns},
    {"enrichment_prepare_ns",p.enrichment.prepare_ns},{"enrichment_search_ns",p.enrichment.search_ns},{"enrichment_publication_ns",p.enrichment.publication_ns},
    {"graft_publication_ns",p.graft.publication_ns},{"native_ns",p.total_ns},{"operation_ns",r.total_ns}
  };
  if(!fields(row,values,sizeof(values)/sizeof(*values)))return false;
  if(!accepted)return fflush(output)==0;
  if(p.source_variants_retained>native_context_chart_variant_capacity)return false;
  for(size_t i=0;i<p.source_variants_retained;++i){ogi::io::stdio_row variant{output};
    if(!variant.begin("chart_context_variant",name))return false;
    const field cells[]{{"ordinal",i},{"source_slot",r.source_slot},{"source_generation",r.source_generation},{"source_root",p.source_variant_roots[i]}};
    if(!fields(variant,cells,sizeof(cells)/sizeof(*cells)))return false;
  }
  return true;
}
} // namespace ogi_phylo::larch3
