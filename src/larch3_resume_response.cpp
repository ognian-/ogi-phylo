#include "larch3_resume_response.hpp"
#include "larch3_automatic_response.hpp"
#include "larch3_fanout_response.hpp"
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi/io/stdio_row.hpp>

namespace ogi_phylo::larch3 {
namespace {
struct number { const char* name; uint64_t value; };
struct all_fields {
  bool include_max{}, include_last{};
  uint64_t profitable{}, selected{}, attempted{}, verified{}, completed{}, ordinal{};
};
bool valid_moves(const automatic_round_options& operation) noexcept {
  if (operation.move_policy==automatic_move_policy::weighted_best ||
      operation.move_policy==automatic_move_policy::exhaustive_weighted ||
      operation.move_policy==automatic_move_policy::automatic_default ||
      operation.move_policy==automatic_move_policy::productive_endpoint) return true;
  const auto& scoring=operation.radii.scoring;
  if (operation.move_policy==automatic_move_policy::reference_weighted_best)
    return scoring.cost_policy==weighted_cost_policy::reference_nodes &&
      scoring.parsimony_coefficient>=0 && scoring.novelty_coefficient>=0 &&
      !scoring.all_scored && scoring.delta_ceiling==(scoring.novelty_coefficient ? 0 : -1) &&
      !operation.selection.novelty.novelty_penalty;
  return operation.move_policy==automatic_move_policy::all_profitable &&
    !operation.selection.novelty.novelty_penalty && scoring.parsimony_coefficient==1 &&
    !scoring.novelty_coefficient && scoring.delta_ceiling==-1 && !scoring.all_scored && !scoring.max_moves;
}
bool valid_drift_mode(const automatic_drift_options& policy) noexcept {
  if (!policy.enabled) return true;
  return (policy.mode==automatic_drift_mode::walk_fanout || policy.mode==automatic_drift_mode::walk_only) &&
    (policy.mode==automatic_drift_mode::walk_only||!policy.materialization.packet_pairs||
      policy.walk.selection==radius_spr_walk_selection::random_uniform)&&
    policy.walk.max_steps && policy.walk.max_steps<=(policy.every_step ? 4 : final_walk_step_capacity) &&
    (policy.mode==automatic_drift_mode::walk_only ||
      validate_fanout_materialization_options(policy.materialization,1));
}
bool materialization_active(const automatic_drift_options& p) noexcept {
  return p.enabled&&p.mode==automatic_drift_mode::walk_fanout&&p.materialization.lanes>1;
}
bool materialization_count(const automatic_drift_options& p,uint64_t count) noexcept {
  return !p.enabled||p.mode==automatic_drift_mode::walk_only||
    validate_fanout_materialization_options(p.materialization,count);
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
  const uint64_t* sampling_minimum{};
};
bool write_ua_fields(FILE* output,const ua_fields& fields) noexcept {
  if (fprintf(output," root_policy=%u",unsigned(mutation_record_root_policy::exclude_ua))<0) return false;
  const auto full=[&](const char* prefix,const minimum_mutation_report* p) noexcept {
    return !p || !p->prepared || fprintf(output," %sminimum_mutations_including_ua=%llu",prefix,
      static_cast<unsigned long long>(p->minimum_mutations_including_ua))>=0;
  };
  return full("last_initial_",fields.initial) && full("last_refresh_",fields.refresh) &&
    (!fields.sampling_minimum || fprintf(output," sampling_minimum_mutations=%llu",
      static_cast<unsigned long long>(*fields.sampling_minimum))>=0);
}
struct weight_fields {
  bool observed{};
  double actual{}, best{};
  const minimum_edge_weight_report* initial{};
  const minimum_edge_weight_report* refresh{};
  const uint64_t* observed_sample_id{};
};
struct rf_fields {
  bool observed{};
  int64_t actual{}, best{};
  const rf_sampling_report* initial{};
  const rf_sampling_report* refresh{};
  const uint64_t* observed_sample_id{};
  const resident_radius_refresh_row* initial_rows{};
  const resident_radius_refresh_row* refresh_rows{};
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
bool rf_sample_fields(FILE* output,const char* prefix,const resident_radius_refresh_row* rows) noexcept {
  if (!rows) return true;
  for (unsigned i=0;i<4;++i) if (rows[i].active && rows[i].sample_status==sampling_job_status::succeeded)
    if (fprintf(output," %srow%u_sampled_rf_sum=%lld",prefix,i,static_cast<long long>(rows[i].sampling.selected_rf_sum))<0) return false;
  return true;
}
bool write_rf_fields(FILE* output,const rf_fields& fields) noexcept {
  if (fields.observed && fprintf(output," observed_sampled_rf_sum=%lld best_sampled_rf_sum=%lld",
      static_cast<long long>(fields.actual),static_cast<long long>(fields.best))<0) return false;
  if (fields.observed && fields.observed_sample_id && fprintf(output," observed_rf_sample_id=%llu",
      static_cast<unsigned long long>(*fields.observed_sample_id))<0) return false;
  return (!fields.initial || rf_preparation_fields(output,"last_initial_",*fields.initial)) &&
    (!fields.refresh || rf_preparation_fields(output,"last_refresh_",*fields.refresh)) &&
    rf_sample_fields(output,"last_initial_",fields.initial_rows) && rf_sample_fields(output,"last_refresh_",fields.refresh_rows);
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
  return (!fields.initial || weight_preparation_fields(output,"last_initial_",*fields.initial)) &&
    (!fields.refresh || weight_preparation_fields(output,"last_refresh_",*fields.refresh));
}
bool valid_label(const char* label) noexcept {
  if (!label) return false;
  for (size_t i=0;i<64;++i) {
    const unsigned char c=label[i];
    if (!c) return i!=0;
    const bool letter=(c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_';
    if (!letter && (!i || c<'0' || c>'9')) return false;
  }
  return false;
}
bool row(FILE* output,const char* tag,const char* builder,const number* fields,size_t count,
         const resident_merger_auto_best_report* last=nullptr,
         const resident_merger_auto_chunk_report* drift=nullptr,
         const weight_fields* weight=nullptr,const rf_fields* rf=nullptr,const ua_fields* ua=nullptr,
         const all_fields* all=nullptr,const automatic_round_options* execution=nullptr,
         bool include_scan=true,const automatic_drift_options* drift_policy=nullptr,
         const resident_productive_loop_report* productive=nullptr,uint64_t productive_count=0) noexcept {
  ogi::io::stdio_row writer{output};
  if (!writer.begin(tag,builder)) return false;
  for (size_t i=0;i<count;++i)
    if (!writer.u64(fields[i].name,fields[i].value)) return false;
  if(last&&!write_radius_scoring_last_fields(output,*last))return false;
  if(drift){
    if(drift->count>4)return false;
    static const char* prefixes[]{"last_drift_row0_","last_drift_row1_","last_drift_row2_","last_drift_row3_"};
    // Compact drift rows retain LAST scan work only, with no budget-history
    // copy. Do not manufacture a budget or sum aliases across attempts.
    for(size_t i=0;i<drift->count;++i)
      if(!write_walk_scoring_fields(output,prefixes[i],&drift->work.last[i].last.scan.index,nullptr))return false;
    const auto& p=drift->operation.drift;
    if(materialization_active(p)&&!write_fanout_materialization_fields(output,p.materialization,
        drift->work.fanout_materialization_waves))return false;
    if(materialization_active(p)&&!write_fanout_parallel_scan_fields(output,p.materialization,
        drift->work.fanout_parallel_scan))return false;
    if(materialization_active(p)&&!p.every_step&&!write_parallel_walk_fields(output,p.materialization,
        drift->work.walk_parallel))return false;
    if(materialization_active(p)&&p.every_step&&!write_parallel_checkpoint_fields(output,p.materialization,
        drift->work.checkpoint_parallel))return false;
  }
  return (!weight||write_weight_fields(output,*weight)) && (!rf||write_rf_fields(output,*rf)) &&
    (!ua||write_ua_fields(output,*ua)) && (!all||write_all_fields(output,*all)) &&
    (!execution||write_optimizer_execution_fields(output,*execution,include_scan)) &&
    (!execution||!last||write_candidate_wave_fields(output,*execution,*last)) &&
    (!drift_policy||!materialization_active(*drift_policy)||
      write_fanout_materialization_options(output,drift_policy->materialization)) &&
    (!productive||write_productive_loop_fields(output,*productive,productive_count)) && writer.finish();
}
bool progress(FILE* output,const char* builder,const automatic_run_options& operation,
              const automatic_run_progress& p) noexcept {
  if (!valid_moves(operation.rounds) || !valid_drift_mode(operation.drift)) return false;
  const all_fields all{true};
  const number fields[]{
    {"initialized",p.initialized},{"next_iteration",p.next_iteration},
    {"total_iterations",operation.total_iterations},{"terminal",p.terminal},{"failed",p.failed},
    {"objective_observed",p.objective_observed},{"best_objective",p.best_observed_objective},
    {"idle_iterations",p.idle_iterations},{"patience",operation.rounds.patience},
    {"patience_triggered",p.patience_triggered},{"iteration_limit_reached",p.iteration_limit_reached},
    {"pending_resume",p.pending_resume},{"attempted_iterations",p.attempted_iterations},
    {"completed_iterations",p.completed_iterations},{"public_add_attempts",p.public_add_attempts},
    {"scan_lanes",operation.rounds.radii.scoring.scan_lanes},
    {"productive_commits",p.productive.commits},{"productive_strict_improvements",p.productive.strict_improvements},
    {"productive_neutral_commits",p.productive.neutral_commits},{"productive_source_visits",p.productive.source_visits},
    {"productive_pairs",p.productive.pairs},{"productive_publication_work",p.productive.publication_work},
    {"productive_neutral_pulses_started",p.productive.neutral_pulses},
    {"productive_neutral_pairs",p.productive.neutral_pairs},{"productive_numeric_work",p.productive.numeric_work},
    {"productive_optimizer_ns",p.productive.optimizer_ns},
    {"productive_grammar_trials",p.productive.grammar_trials},
    {"productive_grammar_commits",p.productive.grammar_commits},
    {"productive_grammar_neutral_commits",p.productive.grammar_neutral_commits}
  };
  const weight_fields weight{p.objective_observed,p.observed_sampled_edge_weight,p.best_sampled_edge_weight};
  const rf_fields rf{p.objective_observed,p.observed_sampled_rf_sum,p.best_sampled_rf_sum};
  const ua_fields ua{};
  const bool grammar=operation.rounds.productive.edit_mode==radius_spr_edit_mode::grammar;
  const auto count=sizeof(fields)/sizeof(*fields)-(grammar?0:3);
  return row(output,"optimizer_progress",builder,fields,count,nullptr,nullptr,
    operation.rounds.sampling_domain==tree_sampling_domain::minimum_edge_weight?&weight:nullptr,
    rf_mode(operation.rounds.sampling_domain)?&rf:nullptr,
    operation.rounds.root_policy==mutation_record_root_policy::exclude_ua?&ua:nullptr,
    operation.rounds.move_policy==automatic_move_policy::all_profitable?&all:nullptr,&operation.rounds,false,&operation.drift);
}
struct drift_totals {
  uint64_t attempted{},completed{},escapes{},resumed{};
  uint64_t public_add_attempts{},baseline_added{},endpoint_added{},checkpoint_added{},alternatives_added{};
};
bool add(uint64_t& total,uint64_t value) noexcept { return checked_add(total,value,total); }
bool inspect_drift(const resident_merger_auto_chunk_report& r,drift_totals& totals) noexcept {
  const auto& work=r.work;
  const auto& operation=r.operation.drift;
  const bool walk_only=operation.mode==automatic_drift_mode::walk_only;
  if (!r.count||r.count>4||!valid_drift_mode(operation)||!materialization_count(operation,r.count)) return false;
  uint64_t selected[4]{};for(size_t row=0;row<r.count;++row)selected[row]=work.last[row].fanout_ranked;
  if(!walk_only&&!validate_fanout_materialization_report(operation.materialization,operation.fanout,
      work.fanout_materialization_waves,nullptr,r.count,selected))return false;
  if(!walk_only&&!validate_fanout_parallel_scan(operation.materialization,operation.fanout,
      work.fanout_parallel_scan,nullptr,r.count))return false;
  if(!walk_only&&!operation.every_step&&!validate_parallel_walk_report(operation.materialization,operation.walk,
      work.walk_parallel,work.last[0].id,nullptr,r.count))return false;
  if(!walk_only&&operation.every_step&&!validate_parallel_checkpoint_report(operation.materialization,operation.walk,
      work.checkpoint_parallel,work.last[0].id,r.count))return false;
  if(!walk_only&&operation.materialization.lanes>1){
    for(size_t row=0;row<r.count;++row)if(work.last[row].last.attempted){
      const auto& last=work.last[row].last;
      if(last.main_history!=radius_spr_walk_main_history::commits_only||last.history_attempted||
         last.history_completed||last.history_ns||last.history_complete)return false;
      bool attempted=work.walk_parallel.rows[row].attempted;
      if(operation.every_step){attempted=false;
        for(const auto& level:work.checkpoint_parallel.level)attempted=attempted||level.rows[row].attempted;}
      if(!attempted)return false;
    }
    if(work.fanout_parallel_scan.attempted&&
       work.fanout_parallel_scan.source_id!=work.last[work.fanout_parallel_scan.last_row].id)return false;
    for(size_t lane=0;lane<work.fanout_materialization_waves.last_count;++lane){const auto& l=work.fanout_materialization_waves.last[lane];
      if(l.source_id!=work.last[l.row].id)return false;}
  }
  if (walk_only) for (size_t i=0;i<r.count;++i) {
    const auto& row=work.last[i];
    if (row.fanout_ranked || row.fanout_added || row.fanout_status!=sampling_job_status::pending ||
        row.fanout_problem!=errc::none || row.fanout_problem_offset || row.fanout_depth_known ||
        row.fanout_endpoint_depth || row.fanout_effective_radius) return false;
  }
  for (size_t i=0;i<4;++i) {
    const auto attempts=work.attempted_per_trigger[i];
    if (attempts>4 || attempts>r.operation.drift.max_attempts || work.completed_per_trigger[i]>attempts ||
        (i>=work.rounds.attempted_iterations && (attempts || work.completed_per_trigger[i] || work.attempt_limit_reached[i]))) return false;
    uint64_t completed{};
    for (uint64_t j=0;j<attempts;++j) {
      const auto& t=work.attempts[i][j];
      if (!t.attempted || t.iteration!=r.first_iteration+i || t.attempt!=j || t.count!=r.count ||
          (walk_only && (t.baseline_added || t.alternatives_added ||
            (operation.every_step ? t.endpoint_added : t.checkpoint_added))) ||
          t.root_policy!=r.operation.rounds.root_policy ||
          !add(totals.attempted,1) || !add(totals.completed,t.completed) ||
          !add(totals.escapes,t.escaped) || !add(totals.resumed,t.resumed) || !add(completed,t.completed) ||
          !add(totals.public_add_attempts,t.public_add_attempts) || !add(totals.baseline_added,t.baseline_added) ||
          !add(totals.endpoint_added,t.endpoint_added) || !add(totals.checkpoint_added,t.checkpoint_added) ||
          !add(totals.alternatives_added,t.alternatives_added)) return false;
    }
    if (completed!=work.completed_per_trigger[i]) return false;
  }
  uint64_t all_adds=work.rounds.public_add_attempts;
  return totals.attempted==work.attempted_drifts && totals.completed==work.completed_drifts &&
    totals.escapes==work.escapes && totals.resumed==work.resumed_iterations &&
    add(all_adds,totals.public_add_attempts) && all_adds==work.public_add_attempts;
}
bool policy(FILE* output,const char* builder,const automatic_drift_options& p) noexcept {
  if (!valid_drift_mode(p)) return false;
  const bool walk_only=p.mode==automatic_drift_mode::walk_only;
  const number fields[]{
    {"enabled",p.enabled},{"every_step",p.every_step},{"selection",uint64_t(p.walk.selection)},
    {"sample_seed",p.sample_seed},{"move_seed",p.walk.move_seed},{"radius",p.walk.radius},
    {"pair_cap",p.walk.pair_cap},{"max_steps",p.walk.max_steps},{"accept_threshold",p.walk.accept_threshold},
    {"worsening_budget",p.walk.worsening_budget},{"max_attempts",p.max_attempts},
    {"objective_source_bytes",p.objective_source_bytes},{"fanout_radius_policy",uint64_t(p.fanout_radius)},
    {"fanout_radius",p.fanout.radius},{"fanout_pair_cap",p.fanout.pair_cap},{"fanout_max_moves",p.fanout.max_moves},
    {"fanout_acceptance",uint64_t(p.fanout.acceptance)},{"fanout_mode",uint64_t(p.fanout.mode)}
  };
  if (fprintf(output,"optimizer_drift_policy %s",builder)<0) return false;
  const size_t count=walk_only ? 12 : sizeof(fields)/sizeof(*fields);
  for (size_t i=0;i<count;++i)
    if (fprintf(output," %s=%llu",fields[i].name,static_cast<unsigned long long>(fields[i].value))<0) return false;
  if (walk_only && fprintf(output," drift_mode=%u baseline_emitted=0 fanout_enabled=0",
      unsigned(automatic_drift_mode::walk_only))<0) return false;
  return fprintf(output," initial_temperature=%.17g cooling_rate=%.17g",
    p.walk.initial_temperature,p.walk.cooling_rate)>=0 &&
    (!materialization_active(p)||write_fanout_materialization_options(output,p.materialization))&&fputc('\n',output)!=EOF;
}
bool drift_summary(FILE* output,const char* builder,const resident_merger_auto_chunk_report& r,
                   const drift_totals& totals) noexcept {
  const auto& work=r.work;
  const number fields[]{
    {"attempted_drifts",work.attempted_drifts},{"completed_drifts",work.completed_drifts},
    {"escapes",work.escapes},{"resumed_iterations",work.resumed_iterations},
    {"pending_resume",r.after.pending_resume},{"resumed_previous",r.resumed_previous},
    {"normal_public_add_attempts",work.rounds.public_add_attempts},
    {"drift_public_add_attempts",totals.public_add_attempts},{"public_add_attempts",work.public_add_attempts},
    {"normal_baseline_added",work.rounds.baseline_added},{"normal_alternatives_added",work.rounds.alternatives_added},
    {"drift_baseline_added",totals.baseline_added},{"drift_endpoint_added",totals.endpoint_added},
    {"drift_checkpoint_added",totals.checkpoint_added},{"drift_alternatives_added",totals.alternatives_added},
    {"reserved_bytes",work.reserved_bytes},{"temporary_allocations",work.temporary_allocations},
    {"temporary_tracked_copy_bytes",work.temporary_tracked_copy_bytes},{"total_ns",work.total_ns}
  };
  return row(output,"optimizer_drift_summary",builder,fields,sizeof(fields)/sizeof(*fields),nullptr,&r);
}
bool drift_attempts(FILE* output,const char* builder,const resident_merger_auto_chunk_report& r) noexcept {
  for (size_t i=0;i<4;++i) for (uint64_t j=0;j<r.work.attempted_per_trigger[i];++j) {
    const auto& t=r.work.attempts[i][j];
    const number fields[]{
      {"iteration",t.iteration},{"attempt",t.attempt},{"start",t.start},{"count",t.count},
      {"attempted",t.attempted},{"walk_completed",t.walk_completed},{"completed",t.completed},
      {"entry_observed",t.entry_observed},{"post_observed",t.post_observed},
      {"entry_objective",t.entry_objective},{"post_objective",t.post_objective},
      {"best_objective",t.best_observed_objective},{"idle_before",t.idle_before},{"idle_after",t.idle_after},
      {"escaped",t.escaped},{"resumed",t.resumed},{"cancelled",t.cancelled},
      {"problem",uint64_t(t.problem)},{"problem_offset",t.problem_offset},
      {"public_add_attempts",t.public_add_attempts},{"baseline_added",t.baseline_added},
      {"endpoint_added",t.endpoint_added},{"checkpoint_added",t.checkpoint_added},
      {"alternatives_added",t.alternatives_added},{"source_nodes",t.source_nodes},
      {"source_edges",t.source_edges},{"source_mutations",t.source_mutations},
      {"post_nodes",t.post_nodes},{"post_edges",t.post_edges},{"post_mutations",t.post_mutations},
      {"reserved_bytes",t.reserved_bytes},{"total_ns",t.total_ns},
      {"trigger_attempted",r.work.attempted_per_trigger[i]},{"trigger_completed",r.work.completed_per_trigger[i]},
      {"trigger_limit_reached",r.work.attempt_limit_reached[i]},{"sampling_policy",uint64_t(t.sampling_policy)},
      {"minimum_trees",t.minimum_trees},{"count_payload_bytes",t.count_payload_bytes},
      {"count_nodes",t.count_nodes},{"count_edges",t.count_edges}
    };
    const ua_fields ua{nullptr,nullptr,t.entry_observed?&t.sampling_minimum_mutations:nullptr};
    if (!row(output,"optimizer_drift_attempt",builder,fields,sizeof(fields)/sizeof(*fields),nullptr,nullptr,
             nullptr,nullptr,t.root_policy==mutation_record_root_policy::exclude_ua?&ua:nullptr)) return false;
  }
  return true;
}
}
bool write_merger_optimize_chunk_response(FILE* output,const char* builder,bool begin,
    const resident_merger_auto_chunk_report& r) noexcept {
  const auto& work=r.work.rounds;
  const auto total=r.operation.total_iterations,cap=r.operation.rounds.max_iterations;
  if (!output || ferror(output) || !valid_label(builder) || !r.count || r.count>4 ||
      !total || !cap || cap>4 || work.attempted_iterations>cap ||
      work.completed_iterations>work.attempted_iterations || r.first_iteration>total ||
      work.attempted_iterations>total-r.first_iteration || r.before.next_iteration>total ||
      r.after.next_iteration>total) return false;
  for (uint64_t i=0;i<work.attempted_iterations;++i)
    if (!work.iterations[i].attempted || work.iterations[i].iteration!=r.first_iteration+i) return false;
  const bool drift_enabled=r.operation.drift.enabled;
  const bool all_moves=r.operation.rounds.move_policy==automatic_move_policy::all_profitable;
  all_fields summary_all{}, policy_all{};
  if (!valid_moves(r.operation.rounds) || !valid_drift_mode(r.operation.drift) ||
      !materialization_count(r.operation.drift,r.count) ||
      !validate_optimizer_execution(r.operation.rounds,r.count,&work.last.last) ||
      (all_moves && !prepare_all_fields(work.last.last.common,size_t(r.count),true,summary_all))) return false;
  const bool weight_mode=r.operation.rounds.sampling_domain==tree_sampling_domain::minimum_edge_weight;
  const bool rf_enabled=rf_mode(r.operation.rounds.sampling_domain);
  const bool ua_mode=r.operation.rounds.root_policy==mutation_record_root_policy::exclude_ua;
  if ((r.operation.rounds.root_policy!=mutation_record_root_policy::include_ua && !ua_mode) ||
      (ua_mode && r.operation.rounds.sampling_domain!=tree_sampling_domain::minimum_records)) return false;
  const ua_fields policy_ua{};
  drift_totals totals{};
  uint64_t baseline=work.baseline_added,alternatives=work.alternatives_added;
  if (drift_enabled && (!inspect_drift(r,totals) || !add(baseline,totals.baseline_added) ||
                        !add(alternatives,totals.alternatives_added))) return false;
  const auto& selection=work.last.last.common.rows[0];
  const number summary[]{
    {"builder_generation",work.status.handle.generation},{"admitted",r.admitted},
    {"completed",r.completed},{"cancelled",r.cancelled},{"problem",uint64_t(r.problem)},
    {"problem_offset",r.problem_offset},{"first_iteration",r.first_iteration},
    {"chunk_max_iterations",cap},{"chunk_limit_reached",r.chunk_limit_reached},
    {"run_completed",r.run_completed},{"resumed_previous",r.resumed_previous},
    {"attempted_iterations",work.attempted_iterations},{"completed_iterations",work.completed_iterations},
    {"baseline_added",baseline},{"alternatives_added",alternatives},
    {"public_add_attempts",drift_enabled?r.work.public_add_attempts:work.public_add_attempts},
    {drift_enabled?"normal_last_whole":"last_whole",selection.whole},
    {drift_enabled?"normal_last_proper":"last_proper",selection.proper},
    {drift_enabled?"normal_last_no_eligible":"last_no_eligible",selection.no_eligible},
    {drift_enabled?"normal_last_selected_leaves":"last_selected_leaves",selection.selection.selected_leaves},
    {"total_ns",drift_enabled?r.work.total_ns:work.total_ns}
  };
  const auto tag=begin?(drift_enabled?"merger_optimize_drift_begin":"merger_optimize_begin"):"merger_optimize_step";
  const weight_fields summary_weight{work.objective_observed,work.observed_sampled_edge_weight,work.best_sampled_edge_weight,
    &work.initial.weight_preparation,&work.last.last_refresh.weight_preparation};
  const rf_fields summary_rf{work.objective_observed,work.observed_sampled_rf_sum,work.best_sampled_rf_sum,
    &work.initial.rf_preparation,&work.last.last_refresh.rf_preparation,nullptr,work.initial.rows,work.last.last_refresh.rows};
  const ua_fields summary_ua{&work.initial.preparation,&work.last.last_refresh.preparation};
  if (!row(output,tag,builder,
           summary,sizeof(summary)/sizeof(*summary),&work.last.last,nullptr,weight_mode?&summary_weight:nullptr,
           rf_enabled?&summary_rf:nullptr,ua_mode?&summary_ua:nullptr,all_moves?&summary_all:nullptr,&r.operation.rounds,
           true,nullptr,&work.productive,r.count) ||
      !progress(output,builder,r.operation,r.after)) return false;
  for (uint64_t i=0;i<work.attempted_iterations;++i) {
    const auto& t=work.iterations[i];
    const number fields[]{
      {"iteration",t.iteration},{"start",t.start},{"selection_iteration",t.selection_iteration},
      {"completed",t.completed},{"objective_observed",t.objective_observed},
      {"pre_objective",t.observed_pre_iteration_objective},{"best_objective",t.best_observed_objective},
      {"idle_iterations",t.idle_iterations},{"baseline_added",t.baseline_added},
      {"alternatives_added",t.alternatives_added},{"public_add_attempts",t.public_add_attempts},
      {"problem",uint64_t(t.problem)},{"total_ns",t.total_ns}
    };
    const weight_fields iteration_weight{t.objective_observed,t.observed_sampled_edge_weight,t.best_sampled_edge_weight,
      nullptr,nullptr,&t.observed_weight_sample_id};
    const rf_fields iteration_rf{t.objective_observed,t.observed_sampled_rf_sum,t.best_sampled_rf_sum,
      nullptr,nullptr,&t.observed_rf_sample_id};
    if (!row(output,"optimizer_iteration",builder,fields,sizeof(fields)/sizeof(*fields),nullptr,nullptr,
             weight_mode?&iteration_weight:nullptr,rf_enabled?&iteration_rf:nullptr,ua_mode?&policy_ua:nullptr,
             all_moves?&policy_all:nullptr)) return false;
  }
  if (drift_enabled && (!policy(output,builder,r.operation.drift) ||
      !drift_summary(output,builder,r,totals) || !drift_attempts(output,builder,r))) return false;
  return !ferror(output);
}
bool write_merger_optimize_status_response(FILE* output,const char* builder,
    const resident_merger_optimize_status_report& r) noexcept {
  if (!output || ferror(output) || !valid_label(builder) || !r.handle.owner ||
      r.initialized!=r.state.progress.initialized ||
      (r.initialized && (!r.state.operation.total_iterations || !r.state.count ||
                        r.state.count>4 || r.state.progress.next_iteration>r.state.operation.total_iterations))) return false;
  const number fields[]{
    {"builder_generation",r.handle.generation},{"initialized",r.initialized},
    {"stale",r.stale},{"ready",r.ready},{"usable",r.usable},
    {"start",r.state.start},{"count",r.state.count}
  };
  const bool ua_mode=r.initialized && r.state.operation.rounds.root_policy==mutation_record_root_policy::exclude_ua;
  if (r.initialized && (!validate_optimizer_execution(r.state.operation.rounds,r.state.count) ||
                       !valid_moves(r.state.operation.rounds) ||
                       !valid_drift_mode(r.state.operation.drift)||
                       !materialization_count(r.state.operation.drift,r.state.count))) return false;
  if (r.initialized && ((r.state.operation.rounds.root_policy!=mutation_record_root_policy::include_ua && !ua_mode) ||
      (ua_mode && r.state.operation.rounds.sampling_domain!=tree_sampling_domain::minimum_records))) return false;
  const ua_fields ua{};
  if (!row(output,"merger_optimize_status",builder,fields,sizeof(fields)/sizeof(*fields),nullptr,nullptr,
           nullptr,nullptr,ua_mode?&ua:nullptr,nullptr,r.initialized?&r.state.operation.rounds:nullptr,
           true,r.initialized?&r.state.operation.drift:nullptr)) return false;
  if (r.initialized && !progress(output,builder,r.state.operation,r.state.progress)) return false;
  if (r.initialized && r.state.operation.drift.enabled && !policy(output,builder,r.state.operation.drift)) return false;
  return !ferror(output);
}
}
