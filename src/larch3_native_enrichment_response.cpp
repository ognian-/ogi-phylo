#include "larch3_native_enrichment_response.hpp"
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
  }return "invalid";
}
const char* price_stop(native_grammar_price_stop stop) noexcept {
  switch(stop){case native_grammar_price_stop::none:return "none";case native_grammar_price_stop::source_limit:return "source_limit";
    case native_grammar_price_stop::work_limit:return "work_limit";case native_grammar_price_stop::memory_limit:return "memory_limit";
    case native_grammar_price_stop::cancelled:return "cancelled";case native_grammar_price_stop::invalid:return "invalid";}
  return "invalid";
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
bool write_native_enrichment_response(FILE* output,const char* family_name,const char* best_name,
    const resident_native_enrichment_report& r,bool accepted,const error& problem) noexcept {
  const auto& p=r.round;ogi::io::stdio_row row{output};
  if(!row.begin("enrich_round",family_name)||fprintf(output," best=%s stage=%s family_bound_scope=current_native_grammar global_best_scope=checked_observations",best_name,stage_name(p.stage))<0)return false;
  const field values[]{
    {"accepted",accepted},{"code",uint64_t(problem.code)},{"offset",problem.offset},
    {"request_attempted",r.attempted},{"attempted",p.attempted},{"published",r.published},
    {"source_slot",r.source_slot},{"source_generation",r.source_generation},
    {"incumbent_supplied",r.incumbent_supplied},{"incumbent_slot",r.incumbent_slot},{"incumbent_generation",r.incumbent_generation},
    {"family_slot",r.family_slot},{"family_generation",r.family_generation},{"best_slot",r.best_slot},{"best_generation",r.best_generation},
    {"seed_basis",r.policy.seed_basis},{"selected",p.selected},{"attempted_targets",p.attempted_targets},
    {"baseline_verified",p.baseline_verified},{"baseline_total",p.baseline_total},{"baseline_actual_ua",p.baseline_ua},
    {"incumbent_verified",p.incumbent_verified},{"incumbent_union_added",p.incumbent_union_added},
    {"best_global_total",p.best_total},{"best_global_actual_ua",p.best_ua},{"best_individual_total",p.best_individual_total},
    {"checkpoint_available",p.checkpoint_available},{"family_available",p.family_available},
    {"family_nodes",p.family_nodes},{"family_edges",p.family_edges},{"union_complete",p.union_complete},
    {"source_family_fallback",p.source_family_fallback},{"round_complete",p.round_complete},
    {"all_contexts_complete",p.all_contexts_complete},{"next_steering_ready",p.next_steering_ready},{"next_selected",p.next_selected},
    {"final_family_witness_verified",p.final_family_witness_verified},{"final_family_witness_total",p.final_family_witness_total},
    {"final_family_witness_actual_ua",p.final_family_witness_ua},{"final_span_optimum_available",p.final_span_optimum_available},
    {"chart_gain_available",p.chart_gain_available},{"additional_chart_gain",p.additional_chart_gain},
    {"ingested_trees",p.ingested_trees},{"primary_ingested",p.primary_ingested},{"extra_ingested",p.extra_ingested},
    {"initial_chart_complete",p.initial_chart.completed},{"initial_chart_optimal",p.initial_chart.optimal},
    {"initial_source_optimum_available",p.baseline_verified&&p.initial_chart.completed&&p.initial_chart.optimal},
    {"initial_source_optimum_total",p.initial_chart.best_score},
    {"initial_chart_work",p.initial_chart.work},{"initial_chart_states",p.initial_chart.states},
    {"initial_tension_complete",p.initial_tension.completed},{"initial_tension_work",p.initial_tension.work},
    {"initial_tension_lower_bound",p.initial_tension.initial_lower_bound},{"initial_tau_sum",p.initial_tension.tau_sum},{"initial_plan_work",p.initial_plan.work},
    {"final_chart_complete",p.final_chart.completed},{"final_chart_optimal",p.final_chart.optimal},
    {"final_family_optimum_total",p.final_chart.best_score},
    {"final_chart_work",p.final_chart.work},{"final_chart_states",p.final_chart.states},
    {"next_tension_complete",p.next_tension.completed},{"next_tension_work",p.next_tension.work},
    {"next_tension_lower_bound",p.next_tension.initial_lower_bound},{"next_clamped_total",p.next_tension.final_clamped_total},
    {"next_tau_sum",p.next_tension.tau_sum},{"next_plan_work",p.next_plan.work},
    {"deferred_code",uint64_t(p.deferred_error.code)},{"deferred_offset",p.deferred_error.offset},{"cancelled",p.cancelled},
    {"private_reserved_bytes",r.private_reserved_bytes},{"reserved_bytes",r.reserved_bytes},{"private_peak_bytes_upper",p.private_peak_bytes},
    {"family_limit_bytes",r.family.limit_bytes},{"family_current_bytes",r.family.current_bytes},{"family_peak_bytes",r.family.peak_bytes},
    {"best_limit_bytes",r.best.limit_bytes},{"best_current_bytes",r.best.current_bytes},{"best_peak_bytes",r.best.peak_bytes},
    {"private_copy_bytes",p.private_copy_bytes},{"copy_counter_saturated",p.copy_counter_saturated},
    {"map_work",p.map_work},{"native_ns",p.total_ns},{"operation_ns",r.total_ns},
    {"unrestricted_optimum_claim",0}
  };
  if(!fields(row,values,sizeof(values)/sizeof(*values)))return false;
  if(p.selected>native_enrichment_max_targets||p.next_selected>native_enrichment_max_targets)return false;
  for(size_t i=0;i<p.selected;++i){const auto& t=p.targets[i];const auto& s=t.search;ogi::io::stdio_row target{output};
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
  if(p.next_steering_ready)for(size_t i=0;i<p.next_selected;++i){const auto& t=p.next_targets[i];ogi::io::stdio_row next{output};
    if(!next.begin("enrich_next_target",best_name))return false;
    const field cells[]{{"ordinal",i},{"witness_node",t.witness_node},{"leaves",t.subtree_leaves},{"own_tau",t.own_tau},
      {"inherited_pressure",t.inherited_pressure},{"carrier_witness",t.carrier_witness},{"descendant_distance",t.descendant_distance},
      {"origin",uint64_t(t.origin)},{"estimated_structural_work",t.estimated_structural_work},{"estimate_saturated",t.estimate_saturated}};
    if(!fields(next,cells,sizeof(cells)/sizeof(*cells)))return false;
  }
  return true;
}
} // namespace ogi_phylo::larch3
