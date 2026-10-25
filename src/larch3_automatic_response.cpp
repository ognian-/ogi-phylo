#include "larch3_automatic_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/sampling.hpp>

namespace ogi_phylo::larch3 {
namespace {
struct number { const char* name; uint64_t value; };
struct all_fields {
  bool include_max{}, include_last{};
  uint64_t profitable{}, selected{}, attempted{}, verified{}, completed{}, ordinal{};
};
bool valid_moves(const automatic_round_options& operation,bool drift=false) noexcept {
  if (operation.move_policy==automatic_move_policy::weighted_best) return true;
  const auto& scoring=operation.radii.scoring;
  return operation.move_policy==automatic_move_policy::all_profitable && !drift &&
    !operation.selection.novelty.novelty_penalty && scoring.parsimony_coefficient==1 &&
    !scoring.novelty_coefficient && scoring.delta_ceiling==-1 && !scoring.all_scored && !scoring.max_moves;
}
bool prepare_all_fields(const resident_merger_auto_all_report& report,size_t count,
                        bool include_max,all_fields& fields) noexcept {
  if (count>4) return false;
  fields={}; fields.include_max=include_max; fields.include_last=true;
  for (size_t i=0;i<count;++i) {
    const auto& scan=report.phase.jobs[i].search;
    if (!checked_add(fields.profitable,scan.profitable_pairs,fields.profitable) ||
        !checked_add(fields.selected,scan.ranked_moves,fields.selected)) return false;
  }
  fields.attempted=report.replay_batches_attempted; fields.verified=report.replay_batches_verified;
  fields.completed=report.replay_batches_completed; fields.ordinal=report.last.rank;
  return fields.completed<=fields.verified && fields.verified<=fields.attempted;
}
bool write_all_fields(FILE* output,const all_fields& fields) noexcept {
  if (fprintf(output," move_policy=%u",unsigned(automatic_move_policy::all_profitable))<0 ||
      (fields.include_max && fprintf(output," max_moves=0")<0)) return false;
  if (!fields.include_last) return true;
  const number counts[]{
    {"last_all_profitable_pairs",fields.profitable},{"last_all_selected_records",fields.selected},
    {"last_all_replay_batches_attempted",fields.attempted},{"last_all_replay_batches_verified",fields.verified},
    {"last_all_replay_batches_completed",fields.completed}
  };
  for (const auto& field:counts)
    if (fprintf(output," %s=%llu",field.name,static_cast<unsigned long long>(field.value))<0) return false;
  return !fields.attempted || fprintf(output," last_all_replay_ordinal=%llu",
    static_cast<unsigned long long>(fields.ordinal))>=0;
}
struct ua_fields {
  const minimum_mutation_report* initial{};
  const minimum_mutation_report* refresh{};
  const minimum_mutation_report* preparation{};
};
bool write_ua_fields(FILE* output,const ua_fields& fields) noexcept {
  if (fprintf(output," root_policy=%u",unsigned(mutation_record_root_policy::exclude_ua))<0) return false;
  const auto full=[&](const char* prefix,const minimum_mutation_report* p) noexcept {
    return !p || !p->prepared || fprintf(output," %sminimum_mutations_including_ua=%llu",prefix,
      static_cast<unsigned long long>(p->minimum_mutations_including_ua))>=0;
  };
  return full("last_initial_",fields.initial) && full("last_refresh_",fields.refresh) && full("",fields.preparation);
}
struct weight_fields {
  bool observed{};
  double actual{}, best{};
  const sampling_metrics* sample{};
  const minimum_edge_weight_report* initial{};
  const minimum_edge_weight_report* refresh{};
  const uint64_t* observed_sample_id{};
};
struct rf_fields {
  bool observed{};
  int64_t actual{}, best{};
  const sampling_metrics* sample{};
  const rf_sampling_report* initial{};
  const rf_sampling_report* refresh{};
  const uint64_t* observed_sample_id{};
};
bool rf_mode(tree_sampling_domain domain) noexcept {
  return domain==tree_sampling_domain::minimum_rf_sum || domain==tree_sampling_domain::maximum_rf_sum;
}
bool rf_preparation_fields(FILE* output,const char* prefix,const rf_sampling_report& p) noexcept {
  if (fprintf(output," %srf_preparation_attempted=%u %srf_prepared=%u",
              prefix,unsigned(p.attempted),prefix,unsigned(p.prepared))<0) return false;
  if (!p.attempted) return true;
  const number fields[]{
    {"rf_objective",uint64_t(p.objective)},{"rf_sampling_policy",uint64_t(p.policy)},
    {"rf_represented_trees",p.represented_trees},{"rf_optimal_trees",p.optimal_trees},
    {"rf_count_payload_bytes",p.count_payload_bytes},{"rf_count_nodes",p.count_nodes},{"rf_count_edges",p.count_edges}
  };
  for (const auto& field:fields)
    if (fprintf(output," %s%s=%llu",prefix,field.name,static_cast<unsigned long long>(field.value))<0) return false;
  return !p.prepared || fprintf(output," %sstrict_optimal_rf_sum=%lld %srf_shift_sum=%lld %srf_optimal_unshifted_sum=%lld",
    prefix,static_cast<long long>(p.optimal_sum),prefix,static_cast<long long>(p.shift_sum),
    prefix,static_cast<long long>(p.optimal_unshifted_sum))>=0;
}
bool write_rf_fields(FILE* output,const rf_fields& fields) noexcept {
  if (fields.observed && fprintf(output," observed_sampled_rf_sum=%lld best_sampled_rf_sum=%lld",
      static_cast<long long>(fields.actual),static_cast<long long>(fields.best))<0) return false;
  if (fields.observed && fields.observed_sample_id && fprintf(output," observed_rf_sample_id=%llu",
      static_cast<unsigned long long>(*fields.observed_sample_id))<0) return false;
  if (fields.sample && fprintf(output," sampled_rf_sum=%lld",static_cast<long long>(fields.sample->selected_rf_sum))<0) return false;
  return (!fields.initial || rf_preparation_fields(output,"last_initial_",*fields.initial)) &&
    (!fields.refresh || rf_preparation_fields(output,"last_refresh_",*fields.refresh));
}
bool weight_preparation_fields(FILE* output,const char* prefix,
                               const minimum_edge_weight_report& p) noexcept {
  if (fprintf(output," %sweight_preparation_attempted=%u %sweight_prepared=%u",
              prefix,unsigned(p.attempted),prefix,unsigned(p.prepared))<0) return false;
  if (!p.attempted) return true;
  const number fields[]{
    {"weight_sampling_policy",uint64_t(p.policy)},{"weight_minimum_trees",p.minimum_trees},
    {"weight_count_payload_bytes",p.count_payload_bytes},{"weight_count_nodes",p.count_nodes},
    {"weight_count_edges",p.count_edges}
  };
  for (const auto& field:fields)
    if (fprintf(output," %s%s=%llu",prefix,field.name,static_cast<unsigned long long>(field.value))<0) return false;
  return !p.prepared || fprintf(output," %sstrict_minimum_edge_weight=%.17g",prefix,p.minimum_weight)>=0;
}
bool write_weight_fields(FILE* output,const weight_fields& fields) noexcept {
  if (fields.observed && fprintf(output," observed_sampled_edge_weight=%.17g best_sampled_edge_weight=%.17g",
                                fields.actual,fields.best)<0) return false;
  if (fields.observed && fields.observed_sample_id && fprintf(output," observed_weight_sample_id=%llu",
      static_cast<unsigned long long>(*fields.observed_sample_id))<0) return false;
  if (fields.sample && fprintf(output," sampled_edge_weight=%.17g",fields.sample->selected_edge_weight)<0) return false;
  return (!fields.initial || weight_preparation_fields(output,"last_initial_",*fields.initial)) &&
    (!fields.refresh || weight_preparation_fields(output,"last_refresh_",*fields.refresh));
}
bool valid_label(const char* name) noexcept {
  if (!name || !*name) return false;
  const auto letter=[](unsigned char c) { return (c>='a'&&c<='z') || (c>='A'&&c<='Z') || c=='_'; };
  if (!letter(static_cast<unsigned char>(*name))) return false;
  for (size_t i=0;name[i];++i)
    if (i>=63 || (!letter(static_cast<unsigned char>(name[i])) && !(name[i]>='0'&&name[i]<='9'))) return false;
  return true;
}
bool row(FILE* output,const char* tag,const char* builder,const number* fields,size_t count,
         const resident_merger_auto_best_report* last=nullptr,
         const weight_fields* weight=nullptr,const rf_fields* rf=nullptr,const ua_fields* ua=nullptr,
         const all_fields* all=nullptr) noexcept {
  if (fprintf(output,"%s %s",tag,builder)<0) return false;
  for (size_t i=0;i<count;++i)
    if (fprintf(output," %s=%llu",fields[i].name,static_cast<unsigned long long>(fields[i].value))<0) return false;
  return (!last||write_radius_scoring_last_fields(output,*last)) &&
    (!weight||write_weight_fields(output,*weight)) && (!rf||write_rf_fields(output,*rf)) &&
    (!ua||write_ua_fields(output,*ua)) && (!all||write_all_fields(output,*all)) && fputc('\n',output)!=EOF;
}
}
namespace {
bool radius_scoring_fields(FILE* output,const char* prefix,
    const working_fitch_index_metrics& index,const resident_spr_budget& budget,bool include_budget) noexcept {
  if(!output||ferror(output)||!prefix)return false;
  for(size_t i=0;;++i){
    if(i>31)return false;
    const unsigned char c=prefix[i];if(!c)break;
    if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'))return false;
  }
  const number fields[]{
    {"index_prepared",index.prepared},{"index_active_nodes",index.active_nodes},{"index_active_sites",index.active_sites},
    {"index_mask_cells",index.mask_cells},{"index_mask_bytes",index.mask_bytes},
    {"index_baseline_node_site_cells",index.baseline_node_site_cells},{"index_baseline_edge_site_cells",index.baseline_edge_site_cells},
    {"index_query_attempts",index.query_attempts},{"index_queries",index.queries},{"index_affected_nodes",index.affected_nodes},
    {"index_node_site_cells",index.node_site_cells},{"index_edge_site_cells",index.edge_site_cells},
    {"index_workspace_upper_bound_bytes",index.workspace_bytes},
    {"index_query_workspace_upper_bound_bytes",index.query_workspace_bytes},
    {"index_prepare_ns",index.prepare_ns},{"index_query_ns",index.query_ns},
    {"serial_scoring_limit_bytes",budget.limit_bytes},{"serial_scoring_current_bytes",budget.current_bytes},
    {"serial_scoring_peak_bytes",budget.peak_bytes},{"serial_scoring_scratch_peak_bytes",budget.scratch_peak_bytes},
    {"serial_scoring_allocations",budget.allocations},{"serial_scoring_tracked_copy_bytes",budget.tracked_copy_bytes}
  };
  const size_t count=include_budget?22:16;
  bool observed{};for(size_t i=0;i<count;++i)observed=observed||fields[i].value;
  if(!observed)return true;
  for(size_t i=0;i<count;++i)
    if(fprintf(output," %s%s=%llu",prefix,fields[i].name,static_cast<unsigned long long>(fields[i].value))<0)return false;
  return true;
}
}
bool write_radius_scoring_fields(FILE* output,const char* prefix,
    const working_fitch_index_metrics& index,const resident_spr_budget& budget) noexcept {
  return radius_scoring_fields(output,prefix,index,budget,true);
}
bool write_walk_scoring_fields(FILE* output,const char* prefix,
    const working_fitch_index_metrics* index,const resident_spr_budget* budget) noexcept {
  if(!output||ferror(output))return false;
  if(index&&!radius_scoring_fields(output,prefix,*index,{},false))return false;
  if(!budget)return true;
  const number fields[]{
    {"serial_scoring_limit_bytes",budget->limit_bytes},{"serial_scoring_current_bytes",budget->current_bytes},
    {"serial_scoring_peak_bytes",budget->peak_bytes},{"serial_scoring_scratch_peak_bytes",budget->scratch_peak_bytes},
    {"serial_scoring_allocations",budget->allocations},{"serial_scoring_tracked_copy_bytes",budget->tracked_copy_bytes}
  };
  bool observed{};for(const auto& field:fields)observed=observed||field.value;
  if(observed)for(const auto& field:fields)
    if(fprintf(output," %s=%llu",field.name,static_cast<unsigned long long>(field.value))<0)return false;
  return true;
}
bool write_radius_scoring_last_fields(FILE* output,const resident_merger_auto_best_report& report) noexcept {
  const auto& phase=report.common.phase;
  if(!output||ferror(output)||phase.count>4)return false;
  static const char* prefixes[]{"last_row0_","last_row1_","last_row2_","last_row3_"};
  bool observed{};
  for(size_t i=0;i<phase.count;++i){
    const auto& row=phase.jobs[i];const auto& index=row.search.index;
    const uint64_t work[]{index.prepared,index.active_nodes,index.active_sites,index.mask_cells,index.mask_bytes,
      index.baseline_node_site_cells,index.baseline_edge_site_cells,index.query_attempts,index.queries,index.affected_nodes,
      index.node_site_cells,index.edge_site_cells,index.workspace_bytes,index.query_workspace_bytes,index.prepare_ns,index.query_ns,
      row.scoring_budget.limit_bytes};
    bool present{};for(const auto value:work)present=present||value;
    if(!present)continue;
    observed=true;
    if(fprintf(output," %sid=%llu",prefixes[i],static_cast<unsigned long long>(row.id))<0 ||
       !write_radius_scoring_fields(output,prefixes[i],index,row.scoring_budget))return false;
  }
  const auto& parallel=report.parallel;const auto& budget=parallel.scoring;
  if(!observed||!parallel.lanes)return true;
  const number fields[]{
    {"last_factory_parallel_lanes",parallel.lanes},{"last_factory_parallel_attempted_scans",parallel.attempted_scans},
    {"last_factory_parallel_completed_scans",parallel.completed_scans},
    {"last_parallel_row",parallel.last_row},{"last_parallel_stage",parallel.last_stage},{"last_parallel_generation",parallel.last_generation},
    {"last_factory_parallel_scoring_owners",budget.owners},{"last_factory_parallel_scoring_limit_bytes",budget.limit_bytes},
    {"last_factory_parallel_scoring_current_bytes",budget.current_bytes},
    {"last_factory_parallel_scoring_peak_upper_bound_bytes",budget.peak_upper_bound_bytes},
    {"last_factory_parallel_scoring_scratch_peak_upper_bound_bytes",budget.scratch_peak_upper_bound_bytes},
    {"last_factory_parallel_scoring_allocations",budget.allocations},
    {"last_factory_parallel_scoring_tracked_copy_bytes",budget.tracked_copy_bytes}
  };
  for(const auto& field:fields)
    if(fprintf(output," %s=%llu",field.name,static_cast<unsigned long long>(field.value))<0)return false;
  return true;
}
bool write_merger_optimize_response(FILE* output,const char* builder,
                                    const resident_merger_auto_rounds_report& r) noexcept {
  const auto& o=r.operation; const auto& ladder=r.last; const auto& refresh=ladder.last_refresh;
  const bool weight_mode=o.sampling_domain==tree_sampling_domain::minimum_edge_weight;
  const bool ua_mode=o.root_policy==mutation_record_root_policy::exclude_ua;
  const bool all_moves=o.move_policy==automatic_move_policy::all_profitable;
  all_fields summary_all{}, policy_all{};
  // LAST native factory counts, never whole-run sums or weighted recipes.
  if (!valid_moves(o) || (all_moves && !prepare_all_fields(ladder.last.common,size_t(r.count),false,summary_all))) return false;
  const ua_fields policy_ua{};
  const bool rf_enabled=rf_mode(o.sampling_domain);
  if (!output || !valid_label(builder) || !r.count || r.count>4 || !o.max_iterations || o.max_iterations>4 ||
      !o.radii.max_stages || o.radii.max_stages>64 || r.attempted_iterations>o.max_iterations ||
      r.completed_iterations>r.attempted_iterations || ladder.attempted_stages>o.radii.max_stages ||
      (o.root_policy!=mutation_record_root_policy::include_ua && !ua_mode) ||
      (ua_mode && o.sampling_domain!=tree_sampling_domain::minimum_records) ||
      ladder.completed_stages>ladder.attempted_stages || r.initial.count>r.count || refresh.count>r.count) return false;
  const number summary[]{
    {"builder_generation",r.status.handle.generation},{"phase",uint64_t(r.status.phase)},
    {"sample_seed",o.sample_seed},{"start",r.start},{"count",r.count},
    {"max_iterations",o.max_iterations},{"patience",o.patience},{"max_stages",o.radii.max_stages},
    {"pair_cap",o.selection.pair_cap},{"max_moves",o.radii.scoring.max_moves},
    {"sampling_domain",uint64_t(o.sampling_domain)},{"sampling_policy",uint64_t(o.sampling_policy)},
    {"initial_source_limit_bytes",o.source_bytes},{"initial_tree_limit_bytes",o.initial_tree_bytes},
    {"refresh_enabled",o.radii.refresh_whole},{"refresh_source_limit_bytes",o.radii.refresh_source_bytes},
    {"attempted",r.attempted},{"completed",r.completed},{"cancelled",r.cancelled},
    {"problem",uint64_t(r.problem)},{"problem_offset",r.problem_offset},
    {"attempted_iterations",r.attempted_iterations},{"completed_iterations",r.completed_iterations},
    {"objective_observed",r.objective_observed},{"observed_pre_iteration_objective",r.observed_pre_iteration_objective},
    {"best_observed_objective",r.best_observed_objective},{"idle_iterations",r.idle_iterations},
    {"patience_triggered",r.patience_triggered},{"iteration_limit_reached",r.iteration_limit_reached},
    {"public_add_attempts",r.public_add_attempts},{"baseline_added",r.baseline_added},
    {"alternatives_added",r.alternatives_added},{"completed_stages",r.completed_stages},{"refresh_completed",r.refresh_completed},
    {"reserved_bytes",r.reserved_bytes},{"temporary_allocations",r.temporary_allocations},
    {"temporary_tracked_copy_bytes",r.temporary_tracked_copy_bytes},{"caller_report_bytes",r.caller_report_bytes},
    {"initial_source_current_bytes",r.initial_source.current_bytes},{"refresh_source_current_bytes",ladder.refresh_source.current_bytes},
    {"merger_current_bytes",r.status.merger.current_bytes},{"merger_peak_bytes",r.status.merger.peak_bytes},
    {"cumulative_graphs_added",r.merge.graphs_added},{"cumulative_source_nodes",r.merge.source_nodes},
    {"cumulative_source_edges",r.merge.source_edges},{"cumulative_duplicate_nodes",r.merge.duplicate_nodes},
    {"cumulative_duplicate_edges",r.merge.duplicate_edges},
    {"last_initial_prepared",r.initial.preparation.prepared},
    {"last_initial_minimum_mutations",r.initial.preparation.minimum_mutations},
    {"last_initial_count_scope",uint64_t(r.initial.preparation.count_scope)},
    {"last_initial_minimum_trees",r.initial.preparation.minimum_trees},{"last_initial_all_trees",r.initial.preparation.all_trees},
    {"last_initial_source_nodes",r.initial.snapshot.nodes},{"last_initial_source_edges",r.initial.snapshot.edges},
    {"last_initial_source_mutations",r.initial.snapshot.mutations},{"total_ns",r.total_ns}
  };
  const weight_fields summary_weight{r.objective_observed,r.observed_sampled_edge_weight,r.best_sampled_edge_weight,
    nullptr,&r.initial.weight_preparation,&refresh.weight_preparation};
  const rf_fields summary_rf{r.objective_observed,r.observed_sampled_rf_sum,r.best_sampled_rf_sum,
    nullptr,&r.initial.rf_preparation,&refresh.rf_preparation};
  const ua_fields summary_ua{&r.initial.preparation,&refresh.preparation};
  if (!row(output,"merger_optimize",builder,summary,sizeof(summary)/sizeof(*summary),&ladder.last,
           weight_mode?&summary_weight:nullptr,rf_enabled?&summary_rf:nullptr,ua_mode?&summary_ua:nullptr,
           all_moves?&summary_all:nullptr)) return false;
  for (size_t i=0;i<r.attempted_iterations;++i) {
    const auto& t=r.iterations[i];
    const number fields[]{
      {"index",i},{"iteration",t.iteration},{"start",t.start},{"attempted",t.attempted},{"prepared",t.prepared},
      {"collector_entered",t.collector_entered},{"completed",t.completed},{"cancelled",t.cancelled},
      {"problem",uint64_t(t.problem)},{"problem_offset",t.problem_offset},{"objective_observed",t.objective_observed},
      {"observed_pre_iteration_objective",t.observed_pre_iteration_objective},{"best_observed_objective",t.best_observed_objective},
      {"idle_iterations",t.idle_iterations},{"count_scope",uint64_t(t.initial_count_scope)},
      {"minimum_trees",t.initial_minimum_trees},{"all_trees",t.initial_all_trees},
      {"count_payload_bytes",t.initial_count_payload_bytes},{"count_nodes",t.initial_count_nodes},{"count_edges",t.initial_count_edges},
      {"sampled_mutations_0",t.initial_sampled_mutations[0]},{"sampled_mutations_1",t.initial_sampled_mutations[1]},
      {"sampled_mutations_2",t.initial_sampled_mutations[2]},{"sampled_mutations_3",t.initial_sampled_mutations[3]},
      {"fitch_score_0",t.initial_score[0]},{"fitch_score_1",t.initial_score[1]},
      {"fitch_score_2",t.initial_score[2]},{"fitch_score_3",t.initial_score[3]},
      {"fitch_ua_score_0",t.initial_ua_score[0]},{"fitch_ua_score_1",t.initial_ua_score[1]},
      {"fitch_ua_score_2",t.initial_ua_score[2]},{"fitch_ua_score_3",t.initial_ua_score[3]},
      {"public_add_attempts",t.public_add_attempts},{"baseline_added",t.baseline_added},{"alternatives_added",t.alternatives_added},
      {"completed_stages",t.completed_stages},{"refresh_completed",t.refresh_completed},
      {"reserved_bytes",t.reserved_bytes},{"total_ns",t.total_ns}
    };
    const weight_fields iteration_weight{t.objective_observed,t.observed_sampled_edge_weight,t.best_sampled_edge_weight,
      nullptr,nullptr,nullptr,&t.observed_weight_sample_id};
    const rf_fields iteration_rf{t.objective_observed,t.observed_sampled_rf_sum,t.best_sampled_rf_sum,
      nullptr,nullptr,nullptr,&t.observed_rf_sample_id};
    if (!row(output,"merger_optimize_iteration",builder,fields,sizeof(fields)/sizeof(*fields),nullptr,
             weight_mode?&iteration_weight:nullptr,rf_enabled?&iteration_rf:nullptr,ua_mode?&policy_ua:nullptr,
             all_moves?&policy_all:nullptr)) return false;
  }
  for (size_t i=0;i<r.count;++i) if (r.initial.rows[i].active) {
    const auto& a=r.initial.rows[i]; const auto& memory=r.initial_trees[i];
    const number fields[]{
      {"index",i},{"active",a.active},{"id",a.id},{"generation",a.generation},{"sample_status",uint64_t(a.sample_status)},
      {"temporary_initialized",a.temporary_initialized},{"assigned",a.assigned},
      {"sampled_mutations",a.sampling.selected_mutations},{"sampled_nodes",a.sampling.selected_nodes},
      {"sampled_edges",a.sampling.selected_edges},{"sample_rng_draws",a.sampling.rng_draws},
      {"sample_selection_signature",a.sampling.selection_signature},{"fitch_score",a.score},{"fitch_ua_score",a.ua_score},
      {"problem",uint64_t(a.problem)},{"problem_offset",a.problem_offset},
      {"tree_current_bytes",memory.current_bytes},{"tree_peak_bytes",memory.peak_bytes}
    };
    const weight_fields sample_weight{false,0,0,&a.sampling};
    const rf_fields sample_rf{false,0,0,&a.sampling};
    if (!row(output,"merger_optimize_initial",builder,fields,sizeof(fields)/sizeof(*fields),nullptr,
             weight_mode && a.sample_status==sampling_job_status::succeeded?&sample_weight:nullptr,
             rf_enabled && a.sample_status==sampling_job_status::succeeded?&sample_rf:nullptr,ua_mode?&policy_ua:nullptr)) return false;
  }
  const number refreshed[]{
    {"attempted",refresh.attempted},{"complete",refresh.complete},{"cancelled",refresh.cancelled},
    {"problem",uint64_t(refresh.problem)},{"problem_offset",refresh.problem_offset},
    {"trigger_stage",refresh.trigger_stage},{"next_radius",refresh.next_radius},{"generation",refresh.generation},{"count",refresh.count},
    {"source_nodes",refresh.snapshot.nodes},{"source_edges",refresh.snapshot.edges},{"source_mutations",refresh.snapshot.mutations},
    {"preparation_attempted",refresh.preparation.attempted},{"prepared",refresh.preparation.prepared},
    {"minimum_mutations",refresh.preparation.minimum_mutations},{"count_scope",uint64_t(refresh.preparation.count_scope)},
    {"minimum_trees",refresh.preparation.minimum_trees},{"all_trees",refresh.preparation.all_trees},
    {"count_payload_bytes",refresh.preparation.count_payload_bytes},{"count_nodes",refresh.preparation.count_nodes},
    {"count_edges",refresh.preparation.count_edges},{"total_ns",refresh.total_ns}
  };
  const ua_fields refresh_ua{nullptr,nullptr,&refresh.preparation};
  if (!row(output,"merger_optimize_refresh",builder,refreshed,sizeof(refreshed)/sizeof(*refreshed),nullptr,
           nullptr,nullptr,ua_mode?&refresh_ua:nullptr)) return false;
  for (size_t i=0;i<r.count;++i) if (refresh.rows[i].active) {
    const auto& a=refresh.rows[i];
    const number fields[]{
      {"index",i},{"active",a.active},{"id",a.id},{"generation",a.generation},
      {"sample_status",uint64_t(a.sample_status)},{"temporary_initialized",a.temporary_initialized},
      {"assigned",a.assigned},{"initialized",a.initialized},{"controlled",a.controlled},
      {"sampled_mutations",a.sampling.selected_mutations},{"sample_rng_draws",a.sampling.rng_draws},
      {"sample_selection_signature",a.sampling.selection_signature},{"fitch_score",a.score},{"fitch_ua_score",a.ua_score},
      {"old_depth",a.old_depth},{"new_depth",a.new_depth},{"old_bound",a.old_bound},{"new_bound",a.new_bound},
      {"problem",uint64_t(a.problem)},{"problem_offset",a.problem_offset}
    };
    const weight_fields sample_weight{false,0,0,&a.sampling};
    const rf_fields sample_rf{false,0,0,&a.sampling};
    if (!row(output,"merger_optimize_refresh_input",builder,fields,sizeof(fields)/sizeof(*fields),nullptr,
             weight_mode && a.sample_status==sampling_job_status::succeeded?&sample_weight:nullptr,
             rf_enabled && a.sample_status==sampling_job_status::succeeded?&sample_rf:nullptr,ua_mode?&policy_ua:nullptr)) return false;
  }
  if (ladder.attempted_stages) {
    const auto& t=ladder.stages[ladder.attempted_stages-1];
    const number fields[]{
      {"index",t.index},{"radius",t.radius},{"active_count",t.active_count},{"attempted",t.attempted},
      {"completed",t.completed},{"cancelled",t.cancelled},{"problem",uint64_t(t.problem)},{"problem_offset",t.problem_offset},
      {"partition_prefix",t.partition_prefix},{"baseline_added",t.baseline_added},{"alternatives_added",t.alternatives_added},
      {"public_add_attempts",t.public_add_attempts},{"pairs",t.pairs},{"scored_pairs",t.scored_pairs},{"scan_queries",t.scan_queries},
      {"evaluated",t.evaluated},{"negative",t.negative},{"selected",t.selected},
      {"evaluation_batches",t.evaluation_batches},{"import_batches",t.import_batches},{"total_ns",t.total_ns}
    };
    if (!row(output,"merger_optimize_stage",builder,fields,sizeof(fields)/sizeof(*fields),nullptr,
             nullptr,nullptr,nullptr,all_moves?&summary_all:nullptr)) return false;
  }
  return true;
}
}
