#include "larch3_native_enrichment_response.hpp"
#include "larch3_retained_enrichment_response.hpp"
#include "larch3_chart_seed_response.hpp"
#include <ogi_phylo/larch3_native_enrichment.hpp>
#include <ogi/io/stdio_row.hpp>

namespace ogi_phylo::larch3 {
namespace {
struct field {const char* name;uint64_t value;};
bool fields(ogi::io::stdio_row& row,const field* values,size_t count) noexcept {
  for(size_t i=0;i<count;++i)if(!row.u64(values[i].name,values[i].value))return false;return row.finish();
}
const char* stage_name(native_enrichment_stage stage) noexcept {
  switch(stage){
    case native_enrichment_stage::none:return "none";case native_enrichment_stage::initial_chart:return "initial_chart";
    case native_enrichment_stage::initial_witness:return "initial_witness";case native_enrichment_stage::initial_tension:return "initial_tension";
    case native_enrichment_stage::initial_plan:return "initial_plan";case native_enrichment_stage::contexts:return "contexts";
    case native_enrichment_stage::merge_snapshot:return "merge_snapshot";case native_enrichment_stage::final_chart:return "final_chart";
    case native_enrichment_stage::final_witness:return "final_witness";case native_enrichment_stage::next_tension:return "next_tension";
    case native_enrichment_stage::next_plan:return "next_plan";case native_enrichment_stage::publication:return "publication";
    case native_enrichment_stage::complete:return "complete";
    case native_enrichment_stage::retained_baseline:return "retained_baseline";
    case native_enrichment_stage::retained_selection:return "retained_selection";
    case native_enrichment_stage::retained_families:return "retained_families";
    case native_enrichment_stage::retained_joint:return "retained_joint";
    case native_enrichment_stage::retained_union:return "retained_union";
  }return "invalid";
}
const char* price_stop(native_grammar_price_stop stop) noexcept {
  switch(stop){case native_grammar_price_stop::none:return "none";case native_grammar_price_stop::source_limit:return "source_limit";
    case native_grammar_price_stop::work_limit:return "work_limit";case native_grammar_price_stop::memory_limit:return "memory_limit";
    case native_grammar_price_stop::cancelled:return "cancelled";case native_grammar_price_stop::invalid:return "invalid";}
  return "invalid";
}
bool semantic_error(errc code) noexcept {return code==errc::invalid_graph||code==errc::malformed;}
const char* selection_origin(native_context_selection_origin origin) noexcept {
  switch(origin){case native_context_selection_origin::coverage:return "coverage";
    case native_context_selection_origin::exploration:return "exploration";
    case native_context_selection_origin::semantic:return "semantic";
    case native_context_selection_origin::parent_context:return "parent_context";}return "invalid";
}
const char* part_kind(native_chart_part_kind kind) noexcept {
  switch(kind){case native_chart_part_kind::ordinary:return "ordinary";
    case native_chart_part_kind::parent_context:return "parent_context";}return "invalid";
}
const char* parent_eligibility(native_chart_part_parent_eligibility eligibility) noexcept {
  switch(eligibility){
    case native_chart_part_parent_eligibility::eligible:return "eligible";
    case native_chart_part_parent_eligibility::invalid_coordinate:return "invalid_coordinate";
    case native_chart_part_parent_eligibility::not_edge:return "not_edge";
    case native_chart_part_parent_eligibility::parent_kind:return "parent_kind";
    case native_chart_part_parent_eligibility::sibling_groups:return "sibling_groups";
    case native_chart_part_parent_eligibility::not_nested:return "not_nested";
    case native_chart_part_parent_eligibility::leaf_cap:return "leaf_cap";
    case native_chart_part_parent_eligibility::duplicate_parent:return "duplicate_parent";
    case native_chart_part_parent_eligibility::prefix_cap:return "prefix_cap";
    case native_chart_part_parent_eligibility::no_ordinary_prefix:return "no_ordinary_prefix";
  }return "invalid";
}
const char* selection_rejection(native_context_selection_rejection rejection) noexcept {
  switch(rejection){case native_context_selection_rejection::none:return "none";
    case native_context_selection_rejection::unmatched:return "unmatched";case native_context_selection_rejection::duplicate:return "duplicate";
    case native_context_selection_rejection::overlap:return "overlap";case native_context_selection_rejection::part_cap:return "part_cap";
    case native_context_selection_rejection::matching_cap:return "matching_cap";}return "invalid";
}
const char* start_kind(native_context_start_kind kind) noexcept {
  switch(kind){case native_context_start_kind::identity:return "identity";case native_context_start_kind::warm:return "warm";
    case native_context_start_kind::random:return "random";}return "invalid";
}
}
bool write_native_grammar_price_response(FILE* output,const char* name,const resident_native_grammar_price_report& r,
    bool accepted,const error& problem) noexcept {
  const auto& p=r.price;ogi::io::stdio_row row{output};
  if(!row.begin("grammar_price",name)||fprintf(output," stop=%s scope=source_structural_derivations",price_stop(p.stop))<0)return false;
  const field values[]{
    {"accepted",accepted},{"code",uint64_t(problem.code)},{"offset",problem.offset},
    {"source_slot",r.source_slot},{"source_generation",r.source_generation},{"request_attempted",r.attempted},
    {"attempted",p.attempted},{"completed",p.completed},{"cancelled",p.cancelled},
    {"nodes",p.nodes},{"edges",p.edges},{"leaves",p.leaves},{"child_groups",p.child_groups},
    {"alternative_groups",p.alternative_groups},{"alternative_edges",p.alternative_edges},
    {"max_group_alternatives",p.max_group_alternatives},{"max_node_child_groups",p.max_node_child_groups},{"max_node_outgoing",p.max_node_outgoing},
    {"direct_combinations_sum",p.direct_combinations_sum.value},{"direct_combinations_sum_capped",p.direct_combinations_sum.capped},
    {"derivations_sum",p.derivations_sum.value},{"derivations_sum_capped",p.derivations_sum.capped},
    {"root_derivations",p.root_derivations.value},{"root_derivations_capped",p.root_derivations.capped},
    {"direct_nodes_capped",p.direct_nodes_capped},{"derivation_nodes_capped",p.derivation_nodes_capped},{"heavy_count",p.heavy_count},
    {"work",p.work},{"validation_work",p.validation_work},{"structure_work",p.structure_work},{"derivation_work",p.derivation_work},{"copy_bytes",p.copy_bytes},
    {"scratch_payload_bytes",p.scratch_payload_bytes},{"scratch_owned_bytes",p.scratch_owned_bytes},
    {"query_limit_bytes",r.query.limit_bytes},{"query_current_bytes",r.query.current_bytes},{"query_peak_bytes",r.query.peak_bytes},
    {"query_entry_bytes",p.query_entry_bytes},{"query_exit_bytes",p.query_exit_bytes},
    {"source_provider_current_bytes",p.source_provider_current_bytes},{"source_provider_peak_bytes",p.source_provider_peak_bytes},
    {"max_nodes",r.policy.max_nodes},{"max_edges",r.policy.max_edges},{"max_work",r.policy.max_work},{"multiplicity_cap",r.policy.multiplicity_cap},
    {"frontier_width_prediction_available",p.frontier_width_prediction_available},
    {"whole_peak_prediction_available",p.whole_peak_prediction_available},{"score_bound_available",p.score_bound_available},
    {"reserved_bytes",r.reserved_bytes},{"native_ns",p.total_ns},{"operation_ns",r.total_ns}
  };
  if(!fields(row,values,sizeof(values)/sizeof(*values)))return false;
  if(!accepted)return true;
  if(p.heavy_count>native_grammar_price_heavy_capacity)return false;
  for(size_t i=0;i<64;++i){
    if(!p.group_alternatives_histogram[i]&&!p.direct_combinations_histogram[i])continue;
    ogi::io::stdio_row histogram{output};if(!histogram.begin("grammar_price_histogram",name))return false;
    const field cells[]{{"log2_bucket",i},{"source_groups",p.group_alternatives_histogram[i]},
      {"uncapped_direct_nodes",p.direct_combinations_histogram[i]}};
    if(!fields(histogram,cells,sizeof(cells)/sizeof(*cells)))return false;
  }
  for(size_t i=0;i<p.heavy_count;++i){const auto& h=p.heavy[i];ogi::io::stdio_row heavy{output};
    if(!heavy.begin("grammar_price_heavy",name))return false;
    const field cells[]{{"rank",i},{"source_node",h.source_node},{"child_groups",h.child_groups},{"outgoing_edges",h.outgoing_edges},
      {"direct_combinations",h.direct_combinations.value},{"direct_combinations_capped",h.direct_combinations.capped},
      {"derivations",h.derivations.value},{"derivations_capped",h.derivations.capped}};
    if(!fields(heavy,cells,sizeof(cells)/sizeof(*cells)))return false;
  }
  return true;
}
bool write_retained_enrichment_rows(FILE* output,const char* family_name,const native_enrichment_round_policy& policy,
    const native_enrichment_round_report& p,const retained_enrichment_response_names& names,bool consistent) noexcept {
  if(!p.retained_path)return true;
  const auto& s=p.selection;const auto& h=p.retained_enrichment;const auto& shared=h.preparation;const auto& j=p.retained_joint;
  const auto& limits=policy.selection;const auto& enrich=policy.retained_enrichment;const auto& joint=policy.retained_joint;
  if(s.attempted_candidates>native_chart_part_ranked_capacity||s.count>native_chart_part_capacity||
     s.ranking.parent_requested>native_chart_part_parent_capacity)return false;
  uint64_t parent_matched{},parent_searched{};
  for(uint64_t i=0;i<s.attempted_candidates;++i)
    if(s.attempts[i].kind==native_chart_part_kind::parent_context&&s.attempts[i].matched)++parent_matched;
  for(uint64_t i=0;i<s.count;++i){const auto& choice=s.selected[i];const auto& region=shared.regions[i];
    if(choice.structural.kind==native_chart_part_kind::parent_context&&region.attempted&&
       region.source_root==choice.source_root&&region.witness_carrier==choice.original_w_carrier&&region.enrichment.attempted)++parent_searched;
  }
  ogi::io::stdio_row summary{output};
  if(!summary.begin(names.summary,family_name)||fprintf(output," scope=%s rank_scope=structural_heuristic rf_scope=invocation_fixed_scaffold_family",names.scope)<0||
      !detail::chart_seed_fields(summary,joint.chart,j.chart,"rf_chart_",consistent))return false;
  const field values[]{
    {"retained_frame_available",p.retained_frame_available},{"retained_contains_baseline",p.retained_contains_baseline},
    {"retained_frame_nodes",p.retained_frame_nodes},{"retained_frame_edges",p.retained_frame_edges},{"retained_check_work",p.retained_check_work},
    {"retained_fresh_checks",p.retained_fresh_checks},{"baseline_check_reused",p.baseline_check_reused},
    {"selection_attempted",s.attempted},{"selection_completed",s.completed},{"selection_empty",s.empty},{"selection_truncated",s.truncated},
    {"source_observations_verified",s.source_observations_verified},{"source_observations_reused",s.source_observations_reused},
    {"source_validation_reused",s.source_validation_reused},{"observation_validation_ns",s.observation_validation_ns},
    {"selection_attempt_limited",s.attempt_limited},{"selection_work_limited",s.work_limited},{"selection_cancelled",s.cancelled},
    {"requested",s.requested},{"candidate_count",s.candidate_count},{"attempted_candidates",s.attempted_candidates},{"selected",s.count},{"unfilled",s.unfilled},
    {"unmatched",s.unmatched},{"duplicates",s.duplicates},{"overlaps",s.overlaps},{"part_caps",s.part_caps},{"matching_caps",s.matching_caps},
    {"coverage_selected",s.coverage_selected},{"exploration_selected",s.exploration_selected},
    {"semantic_requested",s.semantic_requested},{"semantic_in_prefix",s.semantic_in_prefix},
    {"semantic_attempted",s.semantic_attempted},{"semantic_selected",s.semantic_selected},
    {"semantic_outside_prefix",s.semantic_outside_prefix},{"preferences_source_bound",s.preferences_source_bound},
    {"parent_requested",s.parent_requested},{"parent_eligible",s.parent_eligible},{"parent_in_prefix",s.parent_in_prefix},
    {"parent_attempted",s.parent_attempted},{"parent_matched",parent_matched},{"parent_selected",s.parent_selected},{"parent_searched",parent_searched},
    {"parent_caps",s.parent_caps},{"parent_unmatched",s.parent_unmatched},{"parent_overlaps",s.parent_overlaps},{"parent_duplicates",s.parent_duplicates},
    {"parent_prefix_evictions",s.parent_prefix_evictions},{"parent_source_bound",s.parent_source_bound},
    {"parent_focus_active",s.parent_focus_active},{"parent_focus_inactive",s.parent_focus_inactive},{"parent_focus_bypassed",s.parent_focus_bypassed},
    {"ordinary_prefix_count",s.ranking.ordinary_count},{"parent_max_leaves",limits.preferences.max_parent_leaves},
    {"selection_work",s.work},{"ranking_work",s.ranking_work},{"ordering_work",s.ordering_work},{"selection_extraction_work",s.extraction_work},
    {"selection_matching_work",s.matching_work},{"selection_disjoint_work",s.disjoint_work},{"selection_validation_ns",s.extraction_validation_ns},{"selection_ns",s.total_ns},
    {"ranking_eligible",s.ranking.eligible},{"ranking_omitted",s.ranking.omitted},{"ranking_validation_ns",s.ranking.source_validation_ns},
    {"candidate_prefix",limits.candidates.max_parts},{"max_selected",limits.max_selected},{"max_attempts",limits.max_attempts},
    {"min_leaves",limits.candidates.min_leaves},{"max_leaves",limits.candidates.max_leaves},{"selection_seed",limits.seed},
    {"explore_first",limits.explore_first},{"selection_explore_first",s.explore_first},
    {"max_selection_work",limits.max_work},{"max_ranking_work",limits.candidates.max_work},{"max_matching_work",limits.max_matching_work},
    {"max_selection_extraction_work",limits.extraction.max_work},{"max_selection_part_nodes",limits.extraction.max_part_nodes},{"max_selection_part_edges",limits.extraction.max_part_edges},
    {"max_source_nodes",limits.candidates.max_source_nodes},{"max_source_edges",limits.candidates.max_source_edges},
    {"response_diversity",policy.response_diversity},{"local_families",h.local_families},{"local_outcomes",h.local_outcomes},{"neutral_outcomes",h.neutral_outcomes},
    {"endpoint_response_requested",h.response_capture_requested},{"endpoint_response_admitted",h.response_capture_admitted},{"endpoint_response_refused",h.response_capture_refused},
    {"endpoint_response_reserved_bytes",h.response_capture_reserved_bytes},{"endpoint_response_code",uint64_t(h.response_capture_error.code)},
    {"local_emission_work",h.local_emission_work},{"local_emission_ns",h.local_emission_ns},{"local_emission_copy_bytes",h.local_emission_copy_bytes},
    {"local_family_peak_bytes",h.local_family_peak_bytes},{"local_family_copy_bytes",h.local_family_copy_bytes},
    {"shared_work",shared.shared_work},{"shared_prepare_ns",shared.shared_prepare_ns},{"shared_peak_bytes",shared.shared_peak_bytes},{"shared_copy_bytes",shared.shared_copy_bytes},
    {"boundary_work",shared.boundary_batch.work},{"boundary_shared_dp_work",shared.boundary_batch.shared_dp_work},
    {"boundary_active_statistics_available",shared.boundary_batch.active_statistics_available},{"boundary_projected",shared.boundary_batch.projected},
    {"boundary_active_classes",shared.boundary_batch.active_classes},{"boundary_active_sites",shared.boundary_batch.active_sites},
    {"boundary_inactive_classes",shared.boundary_batch.inactive_classes},{"boundary_inactive_sites",shared.boundary_batch.inactive_sites},
    {"composition_work",h.composition.work},{"composition_validation_ns",h.composition.validation_ns},{"composition_ns",h.composition.total_ns},
    {"rf_fixed_offset",j.fixed_offset},{"rf_reduced_value_available",consistent&&j.reduced_family_value_available},{"rf_reduced_value",j.reduced_family_value},
    {"rf_lower_bound_available",consistent&&j.family_bound_available&&j.chart.lower_bound_available},{"rf_lower_bound",j.chart.lower_bound},
    {"rf_active_classes",j.active_classes},{"rf_active_columns",j.active_columns},{"rf_original_classes",j.original_classes},
    {"rf_chart_attempted",j.chart.attempted},{"rf_chart_completed",j.chart.completed},{"rf_chart_optimal",j.chart.optimal},
    {"rf_chart_work",j.chart.work},{"rf_chart_states",j.chart.states},{"rf_chart_combinations",j.chart.combinations},
    {"rf_chart_preparation_work",j.chart.preparation_work},{"rf_chart_search_work",j.chart.search_work},
    {"rf_chart_seed_work",j.chart.seed_work},{"rf_chart_bound_work",j.chart.bound_work},{"rf_chart_frontier_work",j.chart.frontier_work},
    {"rf_chart_seeded_nodes",j.chart.seeded_nodes},{"rf_chart_completed_nodes",j.chart.completed_nodes},
    {"rf_chart_patterns",j.chart.patterns},{"rf_chart_profile_bytes",j.chart.profile_bytes},{"rf_chart_backpointer_bytes",j.chart.backpointer_bytes},
    {"rf_chart_materialization_work",j.chart.materialization_work},{"rf_preparation_work",j.preparation_work},{"rf_profile_work",j.profile_work},{"rf_expansion_work",j.expansion_work},
    {"rf_independent_materialization_work",j.chart.independent_materialization_work},
    {"rf_winner_assignment_ns",j.winner_assignment.total_ns},{"rf_winner_verification_ns",j.winner_verification.total_ns},
    {"rf_join_completed",j.completed},{"rf_join_cancelled",j.cancelled},{"rf_join_baseline_kept",j.baseline_kept},
    {"rf_join_whole_verified",consistent&&j.published&&j.whole_verified},{"rf_output_family_member_verified",consistent&&j.output_family_member_verified},
    {"max_retained_check_work",policy.retained_check_work},{"retained_frame_limit_bytes",policy.retained_frame_bytes},
    {"max_shared_work",enrich.portfolio.shared_work_limit},{"max_local_emission_work",enrich.local_emission_work},{"max_composition_work",enrich.composition.max_work},
    {"max_local_family_nodes",enrich.portfolio.region.chart.max_nodes},{"max_local_family_edges",enrich.portfolio.region.chart.max_edges},
    {"max_composition_nodes",enrich.composition.max_nodes},{"max_composition_edges",enrich.composition.max_edges},
    {"max_local_search_work",enrich.portfolio.region.enrichment.max_work},
    {"max_local_outcomes",enrich.portfolio.region.enrichment.outcomes.max_count},
    {"local_outcome_regret",enrich.portfolio.region.enrichment.outcomes.max_regret},
    {"local_retention_limit_bytes",enrich.portfolio.region.enrichment.outcomes.max_bytes},
    {"max_local_retention_work",enrich.portfolio.region.enrichment.outcomes.max_work},
    {"max_neutral_capture_work",enrich.capture.max_work},{"max_neutral_candidates",enrich.capture.max_candidates},
    {"max_rf_chart_work",joint.chart.max_work},{"max_rf_preparation_work",joint.preparation_work},{"max_rf_profile_work",joint.profile_work},
    {"max_rf_expansion_work",joint.expansion_work},{"max_whole_assignment_work",policy.assignment.max_node_site_work},
    {"max_rf_chart_combinations",joint.chart.max_combinations},{"max_rf_chart_states",joint.chart.max_states},{"max_rf_chart_patterns",joint.chart.max_patterns},
    {"round_role_limit_bytes",policy.role_bytes},{"round_merge_limit_bytes",policy.merge_bytes},{"round_aggregate_limit_bytes",policy.aggregate_bytes},
    {"local_family_limit_bytes",enrich.local_family_bytes},{"shared_limit_bytes",enrich.portfolio.shared_bytes},{"boundary_limit_bytes",enrich.portfolio.boundary_bytes},
    {"local_role_limit_bytes",enrich.portfolio.region.role_bytes},{"local_merge_limit_bytes",enrich.portfolio.region.merge_bytes},
    {"rf_role_limit_bytes",joint.role_bytes},{"rf_retained_limit_bytes",joint.retained_bytes}
  };
  if(!fields(summary,values,sizeof(values)/sizeof(*values)))return false;
  for(uint64_t i=0;i<s.ranking.parent_requested;++i){const auto& r=s.ranking.parent[i];ogi::io::stdio_row request{output};
    if(!request.begin(names.parent_request,family_name)||fprintf(output," scope=%s eligibility=%s",names.scope,parent_eligibility(r.eligibility))<0)return false;
    const field cells[]{{"ordinal",i},{"trigger_child",r.request.child},{"source_parent",r.request.parent},{"trigger_clade",r.request.clade},
      {"trigger_slot",r.request.trigger_slot},{"leaves",r.leaves},{"eligible",r.eligible},{"in_prefix",r.in_prefix},{"child_band_bypassed",r.child_band_bypassed}};
    if(!fields(request,cells,sizeof(cells)/sizeof(*cells)))return false;
  }
  for(size_t i=0;i<s.attempted_candidates;++i){const auto& a=s.attempts[i];ogi::io::stdio_row candidate{output};
    if(!candidate.begin(names.candidate,family_name)||fprintf(output," scope=%s origin=%s kind=%s rejection=%s",names.scope,
        selection_origin(a.origin),part_kind(a.kind),selection_rejection(a.rejection))<0)return false;
    const field cells[]{
      {"ordinal",i},{"source_root",a.source_root},{"original_w_carrier",a.original_w_carrier},{"candidate_rank",a.candidate_rank},
      {"trigger_child",a.trigger_child},{"trigger_clade",a.trigger_clade},{"trigger_slot",a.trigger_slot},
      {"matched",a.matched},{"selected",a.selected},{"extraction_work",a.extraction_work},{"matching_work",a.matching_work},{"disjoint_work",a.disjoint_work},
      {"code",uint64_t(a.problem.code)},{"offset",a.problem.offset}
    };
    if(!fields(candidate,cells,sizeof(cells)/sizeof(*cells)))return false;
  }
  for(size_t i=0;i<s.count;++i){const auto& choice=s.selected[i];const auto& g=shared.regions[i];const auto& local=h.local[i];
    const auto& search=local.search;const auto& retention=search.outcomes;ogi::io::stdio_row region{output};
    if(!region.begin(names.region,family_name)||fprintf(output," scope=%s q_scope=historical_single_carrier_endpoint origin=%s kind=%s",
        names.scope,selection_origin(choice.origin),part_kind(choice.structural.kind))<0)return false;
    const bool valid=consistent&&!semantic_error(shared.region_errors[i].code)&&!semantic_error(local.sink_error.code);
    const bool matched_region=g.attempted&&g.source_root==choice.source_root&&g.witness_carrier==choice.original_w_carrier;
    const field cells[]{
      {"ordinal",i},{"source_root",choice.source_root},{"original_w_carrier",choice.original_w_carrier},{"candidate_rank",choice.candidate_rank},
      {"trigger_child",choice.structural.trigger_child},{"trigger_clade",choice.structural.trigger_clade},{"trigger_slot",choice.structural.trigger_slot},
      {"local_search_attempted",matched_region&&g.enrichment.attempted},{"local_search_prepared",matched_region&&g.enrichment.prepared},
      {"local_search_completed",matched_region&&g.enrichment.attempted&&g.enrichment.completed},
      {"leaves",choice.structural.leaves},{"attempted",g.attempted},{"completed",g.completed},{"cancelled",g.cancelled||local.cancelled},
      {"local_q_available",valid&&h.local_q_available[i]},{"local_q",h.local_q[i]},
      {"local_ready",local.local_ready},{"offered",local.offered},{"delivered",local.delivered},
      {"endpoint_response_enabled",local.response_capture.enabled},{"endpoint_response_completed",local.response_capture.completed},
      {"endpoint_response_refused",local.response_capture.refused},{"endpoint_response_captured",local.response_capture.captured},
      {"endpoint_response_work",local.response_capture.work},{"endpoint_response_copy_bytes",local.response_capture.copy_bytes},
      {"witness_check_reused",g.witness_check_reused},{"boundary_preparation_reused",g.boundary_preparation_reused},
      {"reused_whole_observations",search.reused_whole_observations},{"reused_outside",search.reused_outside},
      {"search_completed",search.completed},{"search_stop",uint64_t(search.stop)},{"started",search.started},{"completed_starts",search.completed_starts},
      {"search_work",search.work},{"search_prepare_ns",search.prepare_ns},{"search_ns",search.search_ns},{"local_delivery_ns",local.delivery_ns},
      {"boundary_projected",g.boundary.projected},{"boundary_active_statistics_available",g.boundary.active_statistics_available},
      {"boundary_active_sites",g.boundary.active_sites},{"boundary_inactive_sites",g.boundary.inactive_sites},
      {"capture_examined",local.capture.examined},{"capture_neutral",local.capture.neutral},{"capture_admitted",local.capture.admitted},
      {"capture_work",local.capture.work},{"capture_refused",local.capture.refused},
      {"retention_work",retention.work},{"retention_peak_bytes",retention.peak_bytes},{"retention_ns",retention.retention_ns},
      {"response_enabled",retention.response_enabled},{"response_refused",retention.response_refused},{"response_code",uint64_t(retention.response_error.code)},
      {"response_candidates",retention.response_candidates},{"response_distinct",retention.response_distinct},{"response_redundant",retention.response_redundant},
      {"response_selected_distinct_available",valid&&retention.response_enabled&&!retention.response_refused},
      {"response_selected_distinct",retention.response_selected_distinct},{"response_work",retention.response_work},{"response_copy_bytes",retention.response_copy_bytes},
      {"whole_publications",uint64_t(search.published)+retention.published},{"whole_total_available",0},{"family_optimum_available",0},
      {"code",uint64_t(shared.region_errors[i].code)},{"sink_code",uint64_t(local.sink_error.code)}
    };
    if(!fields(region,cells,sizeof(cells)/sizeof(*cells)))return false;
    for(size_t k=0;k<native_context_max_starts;++k){const auto& start=search.starts[k];if(!start.started&&!start.duplicate)continue;
      ogi::io::stdio_row detail{output};if(!detail.begin(names.start,family_name)||fprintf(output," scope=%s kind=%s",names.scope,start_kind(start.kind))<0)return false;
      const field entries[]{{"region",i},{"ordinal",k},{"seed",start.seed},{"started",start.started},{"duplicate",start.duplicate},
        {"initial_q",start.initial_score},{"final_q",start.final_score},{"completed",start.completed},{"stop",uint64_t(start.stop)},
        {"complete_neighborhood",start.complete_neighborhood},{"sampled_no_gain",start.sampled_no_gain},{"trials",start.trials},{"accepted_moves",start.accepted}};
      if(!fields(detail,entries,sizeof(entries)/sizeof(*entries)))return false;
    }
  }
  return true;
}
bool write_native_enrichment_response(FILE* output,const char* family_name,const char* best_name,
    const resident_native_enrichment_report& r,bool accepted,const error& problem) noexcept {
  const auto& p=r.round;ogi::io::stdio_row row{output};
  const auto& rf=p.retained_joint;
  const bool retained_union_fallback=accepted&&r.published&&p.retained_path&&p.checkpoint_available&&p.family_available&&
    p.source_family_fallback&&p.stage==native_enrichment_stage::retained_union&&!p.union_complete&&
    p.deferred_error.code==errc::invalid_graph;
  const bool consistent=!semantic_error(problem.code)&&(!semantic_error(p.deferred_error.code)||retained_union_fallback);
  const bool rf_consistent=consistent&&!semantic_error(rf.deferred_error.code)&&!semantic_error(p.retained_enrichment.preparation.deferred_error.code);
  const char* path=!p.attempted?"unattempted":p.retained_path?"retained":"eager";
  if(!row.begin("enrich_round",family_name)||fprintf(output,
      " best=%s stage=%s path=%s family_bound_scope=%s global_best_scope=checked_observations",best_name,stage_name(p.stage),path,
      p.retained_path?"ordinary_union_unknown_optimum":"current_native_grammar")<0)return false;
  const field values[]{
    {"accepted",accepted},{"code",uint64_t(problem.code)},{"offset",problem.offset},
    {"request_attempted",r.attempted},{"attempted",p.attempted},{"published",r.published},
    {"retained_path",p.retained_path},{"eager_reference",r.policy.eager_reference},{"response_diversity",r.policy.response_diversity},
    {"source_slot",r.source_slot},{"source_generation",r.source_generation},
    {"incumbent_supplied",r.incumbent_supplied},{"incumbent_slot",r.incumbent_slot},{"incumbent_generation",r.incumbent_generation},
    {"family_slot",r.family_slot},{"family_generation",r.family_generation},{"best_slot",r.best_slot},{"best_generation",r.best_generation},
    {"seed_basis",r.policy.seed_basis},{"selected",p.selected},{"attempted_targets",p.attempted_targets},
    {"baseline_verified",p.baseline_verified},{"baseline_total",p.baseline_total},{"baseline_actual_ua",p.baseline_ua},
    {"retained_fresh_checks",p.retained_fresh_checks},{"baseline_check_reused",p.baseline_check_reused},
    {"incumbent_verified",p.incumbent_verified},{"incumbent_union_added",p.incumbent_union_added},
    {"best_global_total",p.best_total},{"best_global_actual_ua",p.best_ua},{"best_individual_total",p.best_individual_total},
    {"whole_total_available",consistent&&r.published&&p.checkpoint_available},
    {"checkpoint_available",p.checkpoint_available},{"family_available",p.family_available},
    {"family_nodes",p.family_nodes},{"family_edges",p.family_edges},{"union_complete",p.union_complete},
    {"source_family_fallback",p.source_family_fallback},{"round_complete",p.round_complete},
    {"all_contexts_complete",p.all_contexts_complete},{"next_steering_ready",r.published&&p.next_steering_ready},{"next_selected",p.next_selected},
    {"final_family_witness_verified",p.final_family_witness_verified},{"final_family_witness_total",p.final_family_witness_total},
    {"final_family_witness_actual_ua",p.final_family_witness_ua},{"final_span_optimum_available",consistent&&!p.retained_path&&p.final_span_optimum_available},
    {"published_family_optimum_available",consistent&&r.published&&!p.retained_path&&p.final_span_optimum_available},
    {"chart_gain_available",consistent&&!p.retained_path&&p.chart_gain_available},{"additional_chart_gain",p.additional_chart_gain},
    {"rf_value_available",rf_consistent&&rf.family_value_available},{"rf_value_exact",rf_consistent&&rf.family_value_available&&rf.family_value_exact},
    {"rf_total",rf.lifted_family_value},{"rf_exact_nonwinner",rf_consistent&&rf.family_value_available&&rf.family_value_exact&&rf.exact_nonwinner},
    {"rf_strict_winner",rf_consistent&&rf.published&&rf.whole_verified&&rf.strict_winner},
    {"ingested_trees",p.ingested_trees},{"primary_ingested",p.primary_ingested},{"extra_ingested",p.extra_ingested},
    {"initial_chart_attempted",p.initial_chart.attempted},{"initial_chart_complete",p.initial_chart.completed},{"initial_chart_optimal",p.initial_chart.optimal},
    {"initial_source_optimum_available",consistent&&!p.retained_path&&p.baseline_verified&&p.initial_chart.completed&&p.initial_chart.optimal},
    {"initial_source_optimum_total",p.initial_chart.best_score},
    {"initial_chart_work",p.initial_chart.work},{"initial_chart_states",p.initial_chart.states},
    {"initial_tension_attempted",p.initial_tension.attempted},{"initial_tension_complete",p.initial_tension.completed},{"initial_tension_work",p.initial_tension.work},
    {"initial_tension_lower_bound",p.initial_tension.initial_lower_bound},{"initial_tau_sum",p.initial_tension.tau_sum},{"initial_plan_work",p.initial_plan.work},
    {"final_chart_attempted",p.final_chart.attempted},{"final_chart_complete",p.final_chart.completed},{"final_chart_optimal",p.final_chart.optimal},
    {"final_family_optimum_total",p.final_chart.best_score},
    {"final_chart_work",p.final_chart.work},{"final_chart_states",p.final_chart.states},
    {"next_tension_attempted",p.next_tension.attempted},{"next_tension_complete",p.next_tension.completed},{"next_tension_work",p.next_tension.work},
    {"next_tension_lower_bound",p.next_tension.initial_lower_bound},{"next_clamped_total",p.next_tension.final_clamped_total},
    {"next_tau_sum",p.next_tension.tau_sum},{"next_plan_work",p.next_plan.work},
    {"deferred_code",uint64_t(p.deferred_error.code)},{"deferred_offset",p.deferred_error.offset},{"cancelled",p.cancelled},
    {"private_reserved_bytes",r.private_reserved_bytes},{"reserved_bytes",r.reserved_bytes},{"private_peak_bytes_upper",p.private_peak_bytes},
    {"family_limit_bytes",r.family.limit_bytes},{"family_current_bytes",r.family.current_bytes},{"family_peak_bytes",r.family.peak_bytes},
    {"best_limit_bytes",r.best.limit_bytes},{"best_current_bytes",r.best.current_bytes},{"best_peak_bytes",r.best.peak_bytes},
    {"private_copy_bytes",p.private_copy_bytes},{"copy_counter_saturated",p.copy_counter_saturated},
    {"map_work",p.map_work},{"native_ns",p.total_ns},{"operation_ns",r.total_ns},
    {"baseline_assignment_ns",p.baseline_assignment.total_ns},{"baseline_verification_ns",p.baseline_verification.total_ns},
    {"unrestricted_optimum_claim",0}
  };
  if(!fields(row,values,sizeof(values)/sizeof(*values)))return false;
  if(p.selected>native_enrichment_max_targets||p.next_selected>native_enrichment_max_targets)return false;
  constexpr retained_enrichment_response_names retained_names{
    "enrich_retained","enrich_selection_attempt","enrich_retained_region","enrich_retained_start","round_original_inputs","enrich_parent_request"};
  if(!write_retained_enrichment_rows(output,family_name,r.policy,p,retained_names,rf_consistent))return false;
  if(!p.retained_path)for(size_t i=0;i<p.selected;++i){const auto& t=p.targets[i];const auto& s=t.search;ogi::io::stdio_row target{output};
    if(!target.begin("enrich_target",family_name))return false;
    const field cells[]{{"ordinal",i},{"witness_node",t.selected.witness_node},{"leaves",t.selected.subtree_leaves},
      {"own_tau",t.selected.own_tau},{"inherited_pressure",t.selected.inherited_pressure},
      {"attempted",t.attempted},{"whole_checkpoint_available",t.whole_checkpoint_available},
      {"engine",uint64_t(s.engine)},{"stop",uint64_t(s.stop)},{"completed",s.completed},{"cancelled",s.cancelled},
      {"requested_starts",s.requested_starts},{"started",s.started},{"completed_starts",s.completed_starts},
      {"total",s.score},{"actual_ua",s.ua_score},{"trials",s.trials},{"accepted",s.accepted},{"work",s.work},
      {"primary_ingested",t.primary_ingested},{"extra_ingested",t.extra_ingested},
      {"retention_refused",s.outcomes.refused},{"retention_work",s.outcomes.work},{"retention_peak_bytes",s.outcomes.peak_bytes},
      {"search_ns",s.search_ns},{"primary_publication_ns",s.publication_ns},{"retention_ns",s.outcomes.retention_ns},
      {"extra_publication_ns",s.outcomes.publication_ns},{"sink_ns",s.outcomes.sink_ns}};
    if(!fields(target,cells,sizeof(cells)/sizeof(*cells)))return false;
  }
  if(r.published&&p.next_steering_ready)for(size_t i=0;i<p.next_selected;++i){const auto& t=p.next_targets[i];ogi::io::stdio_row next{output};
    if(!next.begin("enrich_next_target",best_name))return false;
    const field cells[]{{"ordinal",i},{"witness_node",t.witness_node},{"best_slot",r.best_slot},{"best_generation",r.best_generation},
      {"family_slot",r.family_slot},{"family_generation",r.family_generation},{"leaves",t.subtree_leaves},{"own_tau",t.own_tau},
      {"inherited_pressure",t.inherited_pressure},{"carrier_witness",t.carrier_witness},{"descendant_distance",t.descendant_distance},
      {"origin",uint64_t(t.origin)},{"estimated_structural_work",t.estimated_structural_work},{"estimate_saturated",t.estimate_saturated}};
    if(!fields(next,cells,sizeof(cells)/sizeof(*cells)))return false;
  }
  return accepted||fflush(output)==0;
}
} // namespace ogi_phylo::larch3
