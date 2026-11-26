#include "larch3_automatic_response.hpp"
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
         const all_fields* all=nullptr,const automatic_round_options* execution=nullptr,
         const resident_productive_loop_report* productive=nullptr,uint64_t productive_count=0) noexcept {
  ogi::io::stdio_row writer{output};
  if (!writer.begin(tag,builder)) return false;
  for (size_t i=0;i<count;++i)
    if (!writer.u64(fields[i].name,fields[i].value)) return false;
  return (!last||write_radius_scoring_last_fields(output,*last)) &&
    (!weight||write_weight_fields(output,*weight)) && (!rf||write_rf_fields(output,*rf)) &&
    (!ua||write_ua_fields(output,*ua)) && (!all||write_all_fields(output,*all)) &&
    (!execution||write_optimizer_execution_fields(output,*execution)) &&
    (!execution||!last||write_candidate_wave_fields(output,*execution,*last)) &&
    (!productive||write_productive_loop_fields(output,*productive,productive_count)) && writer.finish();
}
}
namespace {
bool execution_visible(const automatic_round_options& o) noexcept {
  return o.explicit_scan_lanes || o.radii.scoring.evaluation_lanes>1;
}
bool wave_budget_valid(const resident_parallel_budget_totals& b,uint64_t lanes,uint64_t cap) noexcept {
  uint64_t limit{};
  return (b.owners==0 || b.owners==lanes) && checked_mul(b.owners,cap,limit) &&
    b.limit_bytes==limit && !b.current_bytes && b.peak_upper_bound_bytes<=limit &&
    b.scratch_peak_upper_bound_bytes<=limit &&
    (b.owners || (!b.allocations && !b.tracked_copy_bytes));
}
bool preparation_batch_empty(const merge_preparation_batch_metrics& b) noexcept {
  return !b.workers_requested && !b.workers_used && !b.submitted && !b.succeeded && !b.failed &&
    !b.cancelled && !b.aggregate_reserved_bytes && !b.total_ns && !b.started;
}
bool preparation_lane_empty(const resident_evaluation_lane_report& lane) noexcept {
  const auto& p=lane.preparation; const auto& a=lane.prepared_add; const auto& f=lane.prepared_fragment;
  return lane.preparation_status==merge_preparation_status::pending && !p.attempted && !p.prepared && !p.cancelled &&
    !p.source_nodes && !p.source_edges && !p.total_ns && !p.payload_bytes && !p.budget_current_bytes && !p.budget_peak_bytes &&
    p.scope==merge_preparation_scope::genomes_only && p.kind==merge_preparation_kind::complete &&
    !p.structural_nodes && !p.structural_partition_entries && !p.boundary_entries && p.problem==errc::none &&
    !a.attempted && !a.added && !a.source_nodes && !a.source_edges && !a.structural && !a.total_ns && a.problem==errc::none &&
    !f.attempted && !f.local_staged && !f.attached && !f.source_nodes && !f.source_edges && !f.boundary_entries &&
    !f.total_ns && f.problem==errc::none;
}
bool empty_native_query(const merge_partition_novelty_report& q) noexcept {
  return !q.attempted && !q.complete && !q.partition_prefix && !q.leaves && !q.unknown_leaves && !q.inner_nodes &&
    !q.existing_partitions && !q.novel_partitions && !q.query_branches && !q.memo_bytes && !q.lookup_roots &&
    !q.lookup_branches && !q.lookup_memo_hits && !q.lookup_index_probes && !q.lookup_missing_branches &&
    !q.total_ns && q.problem==errc::none && !q.problem_offset;
}
bool empty_native_cost(const resident_native_cost_last& n) noexcept {
  const auto& r=n.recipe; const auto& t=n.term;
  return !n.row && !n.source_id && !n.stage && !n.generation && !n.rank && !n.native_pairs &&
    !n.baseline_score && !n.baseline_ua_score && r.candidate_index==spr_no_id && r.src==spr_no_id &&
    r.dst==spr_no_id && r.lca==spr_no_id && !r.score && !r.ua_score && !t.attempted && !t.complete &&
    !t.negative && !t.parsimony_delta && !t.cost && empty_native_query(t.query) && n.problem==errc::none && !n.problem_offset;
}
bool validate_native_cost(const automatic_round_options& o,uint64_t count,
    const resident_merger_auto_best_report& report) noexcept {
  const auto& s=o.radii.scoring; const auto& n=report.native_cost_last; const auto& t=n.term; const auto& r=n.recipe;
  const auto attempted=report.native_cost_attempted,completed=report.native_cost_completed;
  const bool native=(o.move_policy==automatic_move_policy::weighted_best ||
    o.move_policy==automatic_move_policy::reference_weighted_best) && !s.novelty_coefficient;
  if (!native) return !attempted && !completed && empty_native_cost(n);
  const auto& w=report.evaluation_waves;
  if (completed>attempted || attempted-completed>1 || report.queries || report.captured || report.partition_prefix ||
      report.evaluation_batches_attempted || report.evaluation_batches_verified || report.evaluation_batches_completed ||
      report.evaluation_last.eligible || report.evaluation_last.added || report.evaluation_last.rank ||
      w.attempted || w.verified || w.completed || w.initialized_lanes || w.submitted || w.succeeded || w.failed || w.cancelled ||
      w.generated || w.queries || w.evaluated || w.last_count) return false;
  uint64_t stage_completed{};
  for (size_t i=0;i<4;++i) {
    const auto& last=report.evaluation_last.jobs[i]; const auto& q=report.query[i]; const auto& term=report.cost_last[i];
    if (last.eligible || last.begun || last.rolled_back || last.assignment.attempted || last.assignment.verified ||
        last.assignment.add_attempted || last.assignment.added || q.limit_bytes || q.current_bytes || q.peak_bytes ||
        q.scratch_peak_bytes || q.allocations || q.tracked_copy_bytes || !empty_native_query(term.query) ||
        (term.complete && (!term.attempted || term.negative!=(term.cost<0))) ||
        !checked_add(stage_completed,report.evaluated[i],stage_completed)) return false;
  }
  if (stage_completed>completed) return false;
  if (!attempted) return !completed && empty_native_cost(n);
  uint64_t capacity{},source_id{};
  if (!count || count>4 || !checked_mul(count,o.selection.pair_cap,capacity) ||
      !checked_mul(capacity,o.radii.max_stages,capacity) || attempted>capacity || !t.attempted ||
      n.row>=count || !checked_add(report.common.start,n.row,source_id) || n.source_id!=source_id ||
      n.stage>=o.radii.max_stages || n.generation>n.stage || !n.native_pairs || n.native_pairs>o.selection.pair_cap ||
      n.rank>=n.native_pairs || r.candidate_index>=n.native_pairs || r.src==spr_no_id || r.dst==spr_no_id || r.lca==spr_no_id ||
      n.baseline_ua_score>n.baseline_score || r.ua_score>r.score || !empty_native_query(t.query)) return false;
  int64_t delta{},cost{}; error problem{};
  const bool calculated=weighted_collect_detail::cost(n.baseline_score,r.score,0,s.parsimony_coefficient,0,delta,cost,problem);
  if (t.complete) return calculated && attempted==completed && n.problem==errc::none && !n.problem_offset &&
    t.parsimony_delta==delta && t.cost==cost && t.negative==(cost<0);
  return !calculated && attempted-completed==1 && n.problem==problem.code && !t.negative && !t.parsimony_delta && !t.cost;
}
bool validate_candidate_wave(const automatic_round_options& o,uint64_t count,
    const resident_merger_auto_best_report& report,const resident_parallel_evaluation_report& w,
    uint64_t reserved,bool selected) noexcept {
  const auto& s=o.radii.scoring;
  const bool reference=o.move_policy==automatic_move_policy::reference_weighted_best;
  if (reference ? !valid_moves(o) : s.cost_policy!=weighted_cost_policy::explicit_coefficients) return false;
  const bool all=o.move_policy==automatic_move_policy::all_profitable,importing=all || selected;
  const auto& physical=selected ? report.evaluation_waves : w;
  const auto& batch=w.last_batch;
  const auto& preparation=w.last_preparation_batch;
  if (!importing || s.evaluation_lanes==1) {
    if (w.preparation_attempted || w.preparation_completed || w.preparation_submitted || w.preparation_succeeded ||
        w.preparation_failed || w.preparation_cancelled || w.preparation_ns || !preparation_batch_empty(preparation)) return false;
    for (const auto& lane:w.last) if (!preparation_lane_empty(lane)) return false;
  }
  const auto& logical_last=importing ? report.common.last : report.evaluation_last;
  if (s.evaluation_lanes==1 || !w.lanes || (selected && all)) {
    if (w.lanes || w.lane_reserved_bytes || w.attempted || w.verified || w.completed || w.initialized_lanes ||
        w.submitted || w.succeeded || w.failed || w.cancelled || w.generated || w.queries || w.evaluated ||
        w.total_ns || w.last_source_id || w.last_stage || w.last_generation || w.last_count || w.last_row ||
        batch.started || batch.workers_requested || batch.workers_used || batch.submitted || batch.succeeded ||
        batch.failed || batch.cancelled || batch.aggregate_reserved_bytes || batch.total_ns) return false;
  } else if (w.lanes!=s.evaluation_lanes || w.lane_reserved_bytes!=(selected ? 0 : reserved)) return false;
  if (!wave_budget_valid(w.working,selected ? 0 : w.lanes,selected ? 0 : s.evaluation_work_bytes) ||
      !wave_budget_valid(w.assigned,selected ? 0 : w.lanes,selected ? 0 : s.evaluation_output_bytes) || w.working.owners!=w.assigned.owners ||
      w.completed>w.verified || w.verified>w.attempted || w.last_count>w.lanes ||
      bool(w.last_count)!=bool(w.attempted) || (w.last_count &&
        (w.last_row>=count || w.last_stage>=o.radii.max_stages || w.last_generation>w.last_stage)) ||
      (!w.last_count && w.last_row)) return false;
  if ((count>1 || selected) && w.last_count) {
    uint64_t source_id{};
    if (report.common.count!=count || !checked_add(report.common.start,w.last_row,source_id) || w.last_source_id!=source_id) return false;
    if (!importing) for (size_t i=0;i<4;++i)
      if (i!=w.last_row && logical_last.jobs[i].eligible) return false;
  }
  uint64_t capacity{},finished{},last_finished{},successful{};
  if (!checked_mul(w.attempted,w.lanes,capacity) || w.initialized_lanes>capacity ||
      w.submitted>w.initialized_lanes || !checked_add(w.succeeded,w.failed,successful) || successful>w.submitted ||
      !checked_add(successful,w.cancelled,finished) || finished>w.initialized_lanes ||
      w.generated>w.succeeded || w.queries>w.generated || w.evaluated>w.queries ||
      batch.workers_requested>64 || batch.workers_used>batch.workers_requested || batch.workers_used>w.last_count ||
      batch.submitted>w.last_count || !checked_add(batch.succeeded,batch.failed,last_finished) ||
      last_finished>batch.submitted || !checked_add(last_finished,batch.cancelled,last_finished) ||
      last_finished>w.last_count || (batch.started && (!batch.workers_used || last_finished!=w.last_count)) ||
      (!batch.started && (batch.submitted || last_finished)) || batch.submitted>w.submitted ||
      batch.succeeded>w.succeeded || batch.failed>w.failed || batch.cancelled>w.cancelled) return false;
  uint64_t preparation_capacity{},preparation_successful{},preparation_finished{},last_preparation_finished{};
  if (!checked_mul(w.preparation_attempted,w.lanes,preparation_capacity) ||
      w.preparation_attempted>w.verified || w.preparation_completed>w.preparation_attempted ||
      w.preparation_submitted>w.generated || w.preparation_submitted>preparation_capacity ||
      !checked_add(w.preparation_succeeded,w.preparation_failed,preparation_successful) ||
      preparation_successful>w.preparation_submitted ||
      !checked_add(preparation_successful,w.preparation_cancelled,preparation_finished) || preparation_finished>preparation_capacity ||
      (importing && w.completed>w.preparation_completed) || preparation.workers_requested>64 ||
      preparation.workers_used>preparation.workers_requested || preparation.workers_used>w.last_count ||
      preparation.submitted>w.last_count || !checked_add(preparation.succeeded,preparation.failed,last_preparation_finished) ||
      last_preparation_finished>preparation.submitted || !checked_add(last_preparation_finished,preparation.cancelled,last_preparation_finished) ||
      last_preparation_finished>w.last_count || (preparation.started && (!preparation.workers_used || last_preparation_finished!=w.last_count)) ||
      (!preparation.started && (preparation.submitted || last_preparation_finished)) ||
      preparation.submitted>w.preparation_submitted || preparation.succeeded>w.preparation_succeeded ||
      preparation.failed>w.preparation_failed || preparation.cancelled>w.preparation_cancelled ||
      (!w.preparation_attempted && (w.preparation_ns || !preparation_batch_empty(preparation)))) return false;
  if ((importing && (w.queries || w.evaluated)) || (all && (report.queries || report.evaluation_batches_attempted ||
      report.evaluation_batches_verified || report.evaluation_batches_completed))) return false;
  bool context_matched{}, logical_matched{}, logical_rows_matched[4]{};
  for (size_t i=0;i<4;++i) {
    const auto& lane=w.last[i]; const auto& r=lane.replay; const auto& a=r.assignment; const auto& t=lane.term;
    if (all && (report.evaluated[i] || report.negative[i] || report.selected_count[i])) return false;
    if (i>=w.last_count) {
      if (lane.initialized || lane.row || lane.source_id || lane.generation || lane.rank || lane.native_pairs || lane.selected_count ||
          r.eligible || r.begun || r.rolled_back || a.attempted || a.verified ||
          a.add_attempted || a.added || t.attempted || t.complete || t.negative || !preparation_lane_empty(lane)) return false;
      continue;
    }
    if ((!selected && lane.selected_count) || (selected && (!lane.selected_count ||
        lane.selected_count>s.max_moves || lane.rank>=lane.selected_count))) return false;
    if (count>1 || selected) {
      uint64_t source_id{};
      if (lane.row>=count || !checked_add(report.common.start,lane.row,source_id) || lane.source_id!=source_id ||
          lane.generation>w.last_stage || lane.native_pairs>o.selection.pair_cap ||
          lane.rank>=lane.native_pairs || r.selected.candidate_index>=lane.native_pairs ||
          (!selected && report.shortlist_applied && lane.rank>=report.shortlist_limit)) return false;
      if (i) {
        const auto& prior=w.last[i-1];
        if (importing ? (lane.rank<prior.rank || (lane.rank==prior.rank && lane.row<=prior.row))
                : (lane.row<prior.row || (lane.row==prior.row && lane.rank<=prior.rank))) return false;
      }
      if (!selected && report.shortlist_applied && lane.rank &&
          ((!i && w.attempted==1) || (i && lane.row>w.last[i-1].row))) return false;
      if (lane.row==w.last_row && lane.source_id==w.last_source_id && lane.generation==w.last_generation) context_matched=true;
      const auto& logical=logical_last.jobs[size_t(lane.row)];
      const auto& selected_recipe=logical.selected;
      if (importing && logical_last.eligible && lane.rank==logical_last.rank && a.add_attempted && !logical.eligible) return false;
      if (logical.eligible && logical_last.rank==lane.rank &&
          selected_recipe.candidate_index==r.selected.candidate_index && selected_recipe.src==r.selected.src &&
          selected_recipe.dst==r.selected.dst && selected_recipe.lca==r.selected.lca &&
          selected_recipe.score==r.selected.score && selected_recipe.ua_score==r.selected.ua_score) {
        if (importing && (logical.begun!=r.begun || logical.rolled_back!=r.rolled_back ||
            logical.problem!=r.problem || logical.problem_offset!=r.problem_offset ||
            logical.assignment.add_attempted!=a.add_attempted || logical.assignment.added!=a.added)) return false;
        logical_rows_matched[size_t(lane.row)]=true;
        if (lane.row==w.last_row) logical_matched=true;
      }
    }
    if (!r.eligible || unsigned(a.status)>unsigned(sampling_job_status::cancelled) ||
        (lane.initialized && !physical.working.owners) || (r.begun && !lane.initialized) ||
        (r.rolled_back && !r.begun) || (a.attempted && !r.begun) ||
        (a.verified && (!a.attempted || a.status!=sampling_job_status::succeeded ||
          a.score!=r.selected.score || a.ua_score!=r.selected.ua_score)) ||
        (a.add_attempted && (!importing || !a.verified || !r.rolled_back)) || (a.added && !a.add_attempted) ||
        (t.attempted && (!a.verified || !r.rolled_back)) || (t.complete && !t.attempted) ||
        (t.negative && !t.complete) || (t.complete && t.negative!=(t.cost<0)) ||
        (importing && (t.attempted || t.complete || t.negative || t.parsimony_delta || t.cost || t.query.novel_partitions))) return false;
    if (importing) {
      const auto& p=lane.preparation; const auto& complete=lane.prepared_add; const auto& fragment=lane.prepared_fragment;
      if (unsigned(lane.preparation_status)>unsigned(merge_preparation_status::cancelled) ||
          lane.preparation_status==merge_preparation_status::running ||
          p.prepared!=(lane.preparation_status==merge_preparation_status::succeeded) ||
          p.cancelled!=(lane.preparation_status==merge_preparation_status::cancelled) ||
          (preparation.started && (!a.verified || !r.rolled_back)) ||
          (!p.attempted && (p.source_nodes || p.source_edges || p.scope!=merge_preparation_scope::genomes_only ||
            p.kind!=merge_preparation_kind::complete)) ||
          (p.attempted && (!a.verified || !r.rolled_back || !preparation.started ||
            lane.preparation_status==merge_preparation_status::pending ||
            p.scope!=merge_preparation_scope::structural || p.source_nodes!=a.nodes || p.source_edges!=a.edges ||
            (p.kind!=merge_preparation_kind::complete && p.kind!=merge_preparation_kind::anchored_tree))) ||
          (p.prepared && (!p.attempted || p.problem!=errc::none)) ||
          p.budget_current_bytes>p.budget_peak_bytes || p.budget_peak_bytes>s.evaluation_work_bytes ||
          (a.add_attempted && !p.prepared) || (complete.attempted && fragment.attempted) ||
          (complete.attempted && (!a.add_attempted || p.kind!=merge_preparation_kind::complete || !complete.structural)) ||
          (fragment.attempted && (!a.add_attempted || p.kind!=merge_preparation_kind::anchored_tree)) ||
          (complete.attempted && (complete.source_nodes!=p.source_nodes || complete.source_edges!=p.source_edges)) ||
          (fragment.attempted && (fragment.source_nodes!=p.source_nodes || fragment.source_edges!=p.source_edges ||
            fragment.boundary_entries!=p.boundary_entries)) ||
          (complete.added && !complete.attempted) || (fragment.attached && (!fragment.attempted || !fragment.local_staged)) ||
          (a.added!=(complete.added || fragment.attached)) ||
          (a.add_attempted && !complete.attempted && !fragment.attempted &&
            complete.problem==errc::none && fragment.problem==errc::none) ||
          (!preparation.started && !preparation_lane_empty(lane))) return false;
    }
  }
  if ((count>1 || selected) && w.last_count) {
    if (!context_matched || (logical_last.jobs[size_t(w.last_row)].eligible && !logical_matched)) return false;
    if (importing) {
      uint64_t eligible{},added{};
      for (size_t row=0;row<4;++row) {
        const auto& logical=logical_last.jobs[row];
        if (!logical.eligible) {
          if (logical.begun || logical.rolled_back || logical.assignment.add_attempted || logical.assignment.added) return false;
          continue;
        }
        ++eligible; added+=logical.assignment.added;
        if (row>=count || row>w.last_row) return false;
        const auto& assignment=logical.assignment;
        if (unsigned(assignment.status)>unsigned(sampling_job_status::cancelled) ||
            (logical.rolled_back && !logical.begun) || (assignment.attempted && !logical.begun) ||
            (assignment.verified && (!assignment.attempted || assignment.status!=sampling_job_status::succeeded ||
              assignment.score!=logical.selected.score || assignment.ua_score!=logical.selected.ua_score)) ||
            (assignment.add_attempted && (!assignment.verified || !logical.rolled_back)) ||
            (assignment.added && !assignment.add_attempted)) return false;
        // An ordinal can span packets. Its already-imported earlier rows
        // remain logical LAST even though their physical owners have retired.
        if (!logical_rows_matched[row] && (logical_last.rank!=w.last[0].rank ||
            row>=w.last[0].row || !logical.assignment.added)) return false;
      }
      if (logical_last.eligible!=eligible || logical_last.added!=added || (eligible && !logical_matched)) return false;
    }
  }
  return true;
}

}
bool validate_optimizer_execution(const automatic_round_options& o,uint64_t count,
    const resident_merger_auto_best_report* report) noexcept {
  // These requests may use either concrete productive work or the preserved
  // weighted representation. Validate the old copied LAST without selecting
  // the scientific route; actual productive observations are reported apart.
  if(o.move_policy==automatic_move_policy::automatic_default ||
     o.move_policy==automatic_move_policy::productive_endpoint){
    auto legacy=o;legacy.move_policy=automatic_move_policy::weighted_best;
    return validate_optimizer_execution(legacy,count,report);
  }
  const auto& s=o.radii.scoring;
  const bool reference=o.move_policy==automatic_move_policy::reference_weighted_best;
  if (reference ? !valid_moves(o) : s.cost_policy!=weighted_cost_policy::explicit_coefficients) return false;
  if (o.move_policy==automatic_move_policy::exhaustive_weighted &&
      (!s.novelty_coefficient || !s.query_bytes || o.selection.novelty.novelty_penalty)) return false;
  if (o.move_policy==automatic_move_policy::weighted_best || o.move_policy==automatic_move_policy::exhaustive_weighted || reference) {
    if (!s.max_moves || s.max_moves>weighted_move_capacity) return false;
    if (report) for (size_t i=0;i<4;++i)
      if (report->selected_count[i]>s.max_moves) return false;
  }
  if (report) {
    uint64_t limit{};
    if (report->shortlist_applied && ((o.move_policy!=automatic_move_policy::weighted_best && !reference) || !count || count>4 ||
        !checked_mul(s.max_moves,s.novelty_coefficient ? 3 : 1,limit) || report->shortlist_limit!=limit)) return false;
    if (!report->shortlist_applied && report->shortlist_limit) return false;
    for (size_t i=0;i<4;++i) {
      const auto eligible=report->eligible_candidates[i],kept=report->shortlisted_candidates[i];
      if (!report->shortlist_applied) { if (eligible || kept) return false; continue; }
      const auto& native=report->common.phase.jobs[i].search;
      if ((i>=count && (eligible || kept)) || eligible>native.scored_pairs ||
          kept!=(eligible<limit ? eligible : limit) || report->evaluated[i]>kept ||
          report->negative[i]>report->evaluated[i] ||
          report->selected_count[i]>(reference ? report->evaluated[i] : report->negative[i]) ||
          (report->evaluation_complete && report->evaluated[i]!=kept)) return false;
      const auto& last=report->evaluation_last.jobs[i];
      if (last.eligible && (report->evaluation_last.rank>=kept || last.selected.candidate_index>=native.pairs)) return false;
      for (size_t k=0;k<report->selected_count[i];++k)
        if (report->selected[i][k].move.candidate_index>=native.pairs) return false;
    }
  }
  if (o.explicit_scoring && (s.parsimony_coefficient<0 || s.novelty_coefficient<0 ||
      s.delta_ceiling!=(reference && s.novelty_coefficient ? 0 : -1) || s.all_scored ||
      (s.novelty_coefficient && !s.query_bytes))) return false;
  if (report && !validate_native_cost(o,count,*report)) return false;
  if (!execution_visible(o)) return true;
  if (!count || count>4 || !s.scan_lanes || s.scan_lanes>64 ||
      !s.evaluation_lanes || s.evaluation_lanes>4) return false;
  uint64_t per_lane{},reserved{};
  if (s.evaluation_lanes>1 && (!s.evaluation_work_bytes || !s.evaluation_output_bytes ||
      !checked_add(s.evaluation_work_bytes,s.evaluation_output_bytes,per_lane) ||
      !checked_mul(s.evaluation_lanes,per_lane,reserved))) return false;
  if (!report) return true;
  return validate_candidate_wave(o,count,*report,report->evaluation_waves,reserved,false) &&
    validate_candidate_wave(o,count,*report,report->selected_waves,reserved,true);
}

bool write_optimizer_execution_fields(FILE* output,const automatic_round_options& o,bool include_scan) noexcept {
  const auto& s=o.radii.scoring;
  if(o.move_policy==automatic_move_policy::automatic_default ||
     o.move_policy==automatic_move_policy::productive_endpoint){
    if(fprintf(output," move_policy=%u productive_explicit=%u",unsigned(o.move_policy),unsigned(o.explicit_productive))<0)return false;
    const auto& p=o.productive;
    if(p.edit_mode==radius_spr_edit_mode::grammar&&fprintf(output," productive_engine=grammar")<0)return false;
    const number fields[]{
      {"productive_max_passes",p.max_passes},{"productive_max_commits",p.max_commits},
      {"productive_source_batch",p.source_batch},{"productive_max_source_visits",p.max_source_visits},
      {"productive_max_pairs",p.max_pairs},{"productive_max_publication_work",p.max_publication_work},
      {"productive_max_scan_ns",p.max_scan_ns},{"productive_max_radius",p.max_radius},
      {"productive_neutral_pulses",p.neutral_pulses},{"productive_neutral_steps",p.neutral_steps},
      {"productive_neutral_pairs",p.neutral_pairs},{"productive_neutral_seed",p.neutral_seed},
      {"productive_wide_regions",p.wide_regions},{"productive_neutral_cohort_reuse",p.neutral_cohort_reuse}
    };
    for(const auto& field:fields)
      if(fprintf(output," %s=%llu",field.name,static_cast<unsigned long long>(field.value))<0)return false;
  }
  if(fprintf(output," switch_after=%llu min_leaves=%llu max_leaves=%llu refresh_enabled=%u refresh_source_limit_bytes=%llu",
      static_cast<unsigned long long>(o.selection.switch_after),static_cast<unsigned long long>(o.selection.min_leaves),
      static_cast<unsigned long long>(o.selection.max_leaves),unsigned(o.radii.refresh_whole),
      static_cast<unsigned long long>(o.radii.refresh_source_bytes))<0)return false;
  if (o.move_policy==automatic_move_policy::exhaustive_weighted &&
      fprintf(output," move_policy=2")<0) return false;
  if (o.move_policy==automatic_move_policy::reference_weighted_best &&
      fprintf(output," move_policy=3 cost_policy=reference_nodes combined_inclusive=1")<0) return false;
  if (execution_visible(o) && !(fprintf(output," explicit_scan_lanes=%u",unsigned(o.explicit_scan_lanes))>=0 &&
    (!include_scan || fprintf(output," scan_lanes=%llu",static_cast<unsigned long long>(s.scan_lanes))>=0) &&
    fprintf(output," evaluation_lanes=%llu evaluation_work_limit_bytes=%llu evaluation_output_limit_bytes=%llu",
      static_cast<unsigned long long>(s.evaluation_lanes),static_cast<unsigned long long>(s.evaluation_work_bytes),
      static_cast<unsigned long long>(s.evaluation_output_bytes))>=0)) return false;
  return !o.explicit_scoring || fprintf(output,
    " explicit_scoring=1 parsimony_coefficient=%d novelty_coefficient=%d delta_ceiling=%lld query_limit_bytes=%llu",
    int(s.parsimony_coefficient),int(s.novelty_coefficient),static_cast<long long>(s.delta_ceiling),
    static_cast<unsigned long long>(s.query_bytes))>=0;
}
bool write_productive_loop_fields(FILE* output,const resident_productive_loop_report& p,uint64_t count) noexcept {
  if(!output||ferror(output)||!count||count>4||p.score_count>64||p.stages_completed>p.stages_started)return false;
  if(!p.attempted)return fprintf(output," productive_attempted=0")>=0;
  const auto& u=p.spent;
  const bool grammar=p.operation.edit_mode==radius_spr_edit_mode::grammar;
  const number summary[]{
    {"productive_attempted",p.attempted},{"productive_completed",p.completed},
    {"productive_cancelled",p.cancelled},{"productive_stop",uint64_t(p.stop)},
    {"productive_stages_started",p.stages_started},{"productive_stages_completed",p.stages_completed},
    {"productive_commits",u.commits},{"productive_strict_improvements",u.strict_improvements},
    {"productive_neutral_commits",u.neutral_commits},{"productive_source_visits",u.source_visits},
    {"productive_pairs",u.pairs},{"productive_publication_work",u.publication_work},
    {"productive_neutral_pulses_started",u.neutral_pulses},{"productive_neutral_pairs",u.neutral_pairs},
    {"productive_numeric_work",u.numeric_work},{"productive_optimizer_ns",u.optimizer_ns}
  };
  for(const auto& field:summary)
    if(fprintf(output," %s=%llu",field.name,static_cast<unsigned long long>(field.value))<0)return false;
  if(grammar&&fprintf(output,
      " productive_grammar_trials=%llu productive_grammar_commits=%llu productive_grammar_neutral_commits=%llu",
      static_cast<unsigned long long>(u.grammar_trials),static_cast<unsigned long long>(u.grammar_commits),
      static_cast<unsigned long long>(u.grammar_neutral_commits))<0)return false;
  const number effective[]{
    {"last_productive_radius",p.operation.radius},{"last_productive_max_radius",p.operation.max_radius},
    {"last_productive_max_passes",p.operation.max_passes},{"last_productive_max_commits",p.operation.max_commits},
    {"last_productive_max_pairs",p.operation.max_pairs},{"last_productive_max_scan_ns",p.operation.max_scan_ns},
    {"last_productive_neutral_pulses",p.operation.neutral_pulses},{"last_productive_neutral_steps",p.operation.neutral_steps},
    {"last_productive_neutral_pairs",p.operation.neutral_pairs},
    {"last_productive_wide_regions",p.operation.wide_regions},
    {"last_productive_neutral_cohort_reuse",p.operation.neutral_cohort_reuse}
  };
  if(p.attempted)for(const auto& field:effective)
    if(fprintf(output," %s=%llu",field.name,static_cast<unsigned long long>(field.value))<0)return false;
  uint64_t owners{},limit{},current{},peak{},scratch{},allocations{},copies{};
  for(uint64_t i=0;i<p.score_count;++i){
    const auto& b=p.score[i];
    owners+=b.limit_bytes!=0;
    if(!checked_add(limit,b.limit_bytes,limit)||!checked_add(current,b.current_bytes,current)||
       !checked_add(peak,b.peak_bytes,peak)||!checked_add(scratch,b.scratch_peak_bytes,scratch)||
       !checked_add(allocations,b.allocations,allocations)||!checked_add(copies,b.tracked_copy_bytes,copies))return false;
  }
  const number score[]{
    {"last_productive_score_slots",p.score_count},{"last_productive_score_owners",owners},{"last_productive_score_limit_bytes",limit},
    {"last_productive_score_current_bytes",current},{"last_productive_score_peak_upper_bound_bytes",peak},
    {"last_productive_score_scratch_peak_upper_bound_bytes",scratch},
    {"last_productive_score_allocations",allocations},{"last_productive_score_tracked_copy_bytes",copies}
  };
  for(const auto& field:score)
    if(fprintf(output," %s=%llu",field.name,static_cast<unsigned long long>(field.value))<0)return false;
  for(uint64_t i=0;i<count;++i){
    const auto& r=p.rows[i];uint64_t commits{},work{};
    if(!checked_add(r.strict_improvements,r.neutral_commits,commits)||commits!=r.accepted_moves||
       !checked_add(r.normalization_work,r.materialization_work,work))return false;
    const number fields[]{
      {"sample_id",p.sample_ids[i]},{"neutral_seed",p.neutral_seeds[i]},
      {"attempted",r.attempted},{"score_known",r.score_known},{"completed",r.completed},{"converged",r.converged},
      {"cancelled",r.cancelled},{"published",r.published},{"improved",r.improved},{"stop",uint64_t(r.stop)},
      {"initial_score",r.initial_score},{"initial_ua_score",r.initial_ua_score},{"score",r.score},{"ua_score",r.ua_score},
      {"commits",r.accepted_moves},{"strict_improvements",r.strict_improvements},{"neutral_commits",r.neutral_commits},
      {"topology_changed",r.accepted_moves!=0||r.normalization_contractions!=0},
      {"normalization_contractions",r.normalization_contractions},
      {"strict_plateaus",r.strict_plateaus},{"effective_radius",r.effective_radius},{"radius_growths",r.radius_growths},
      {"neutral_pulses_started",r.neutral_pulses_started},{"neutral_pulses_completed",r.neutral_pulses_completed},
      {"neutral_escapes",r.neutral_escapes},{"neutral_rng_state",r.neutral_rng_state},{"neutral_rng_draws",r.neutral_rng_draws},
      {"neutral_cohort_reuse_attempts",r.neutral_cohort_reuse_attempts},
      {"neutral_cohort_reuse_commits",r.neutral_cohort_reuse_commits},
      {"passes_started",r.passes_started},{"passes_completed",r.passes_completed},
      {"sources_visited",r.sources_visited},{"pairs_considered",r.pairs_considered},
      {"pairs_exact",r.pairs_exact},{"pairs_pruned",r.pairs_pruned},{"publication_work",work},
      {"assignment_score",r.assignment.score},{"assignment_ua_score",r.assignment.ua_score},
      {"verification_score",r.verification.score},{"verification_ua_score",r.verification.ua_score},{"total_ns",r.total_ns}
    };
    for(const auto& field:fields)
      if(fprintf(output," last_productive_row%llu_%s=%llu",static_cast<unsigned long long>(i),field.name,
                 static_cast<unsigned long long>(field.value))<0)return false;
    if(grammar){
      const number edits[]{{"grammar_trials",r.grammar_trials},{"grammar_commits",r.grammar_commits},
        {"grammar_neutral_commits",r.grammar_neutral_commits}};
      for(const auto& field:edits)
        if(fprintf(output," last_productive_row%llu_%s=%llu",static_cast<unsigned long long>(i),field.name,
                   static_cast<unsigned long long>(field.value))<0)return false;
    }
  }
  return true;
}
bool write_candidate_wave_fields(FILE* output,const automatic_round_options& o,
    const resident_merger_auto_best_report& report) noexcept {
  if(o.move_policy==automatic_move_policy::automatic_default ||
     o.move_policy==automatic_move_policy::productive_endpoint){
    auto legacy=o;legacy.move_policy=automatic_move_policy::weighted_best;
    return write_candidate_wave_fields(output,legacy,report);
  }
  if ((o.move_policy==automatic_move_policy::weighted_best ||
      o.move_policy==automatic_move_policy::reference_weighted_best) && !o.radii.scoring.novelty_coefficient) {
    if (fprintf(output," last_native_cost_attempted=%llu last_native_cost_completed=%llu",
          static_cast<unsigned long long>(report.native_cost_attempted),static_cast<unsigned long long>(report.native_cost_completed))<0) return false;
    const auto& n=report.native_cost_last; const auto& t=n.term; const auto& r=n.recipe;
    if (t.attempted) {
      const number fields[]{{"row",n.row},{"source_id",n.source_id},{"stage",n.stage},{"generation",n.generation},
        {"rank",n.rank},{"native_pairs",n.native_pairs},{"baseline_score",n.baseline_score},{"baseline_ua_score",n.baseline_ua_score},
        {"candidate_index",r.candidate_index},{"src",r.src},{"dst",r.dst},{"lca",r.lca},{"score",r.score},{"ua_score",r.ua_score},
        {"complete",t.complete},{"negative",t.negative},{"query_attempted",t.query.attempted},{"novel_partitions",t.query.novel_partitions},
        {"problem",uint64_t(n.problem)},{"problem_offset",n.problem_offset}};
      for (const auto& field:fields)
        if (fprintf(output," last_native_cost_%s=%llu",field.name,static_cast<unsigned long long>(field.value))<0) return false;
      if (fprintf(output," last_native_cost_parsimony_delta=%lld last_native_cost_cost=%lld",
            static_cast<long long>(t.parsimony_delta),static_cast<long long>(t.cost))<0) return false;
    }
  }
  if (!execution_visible(o) || o.radii.scoring.evaluation_lanes==1) return true;
  const auto& w=report.evaluation_waves; const auto& b=w.last_batch;
  if (report.common.count>1 && fprintf(output," last_candidate_wave_row=%llu",
      static_cast<unsigned long long>(w.last_row))<0) return false;
  const number fields[]{
    {"lanes",w.lanes},{"reserved_bytes",w.lane_reserved_bytes},{"attempted",w.attempted},{"verified",w.verified},
    {"completed",w.completed},{"initialized_lanes",w.initialized_lanes},{"submitted",w.submitted},
    {"succeeded",w.succeeded},{"failed",w.failed},{"cancelled",w.cancelled},{"generated",w.generated},
    {"queries",w.queries},{"evaluated",w.evaluated},{"total_ns",w.total_ns},{"source_id",w.last_source_id},
    {"stage",w.last_stage},{"generation",w.last_generation},{"count",w.last_count},
    {"batch_started",b.started},{"batch_workers_requested",b.workers_requested},{"batch_workers_used",b.workers_used},
    {"batch_submitted",b.submitted},{"batch_succeeded",b.succeeded},{"batch_failed",b.failed},{"batch_cancelled",b.cancelled},
    {"batch_reserved_bytes",b.aggregate_reserved_bytes},{"batch_total_ns",b.total_ns}
  };
  for (const auto& field:fields)
    if (fprintf(output," last_candidate_wave_%s=%llu",field.name,static_cast<unsigned long long>(field.value))<0) return false;
  const bool prepared_all=o.move_policy==automatic_move_policy::all_profitable;
  if (prepared_all) {
    const auto& p=w.last_preparation_batch;
    const number fields[]{
      {"preparation_attempted",w.preparation_attempted},{"preparation_completed",w.preparation_completed},
      {"preparation_submitted",w.preparation_submitted},{"preparation_succeeded",w.preparation_succeeded},
      {"preparation_failed",w.preparation_failed},{"preparation_cancelled",w.preparation_cancelled},{"preparation_ns",w.preparation_ns},
      {"preparation_batch_started",p.started},{"preparation_batch_workers_used",p.workers_used},
      {"preparation_batch_submitted",p.submitted},{"preparation_batch_succeeded",p.succeeded},
      {"preparation_batch_failed",p.failed},{"preparation_batch_cancelled",p.cancelled},
      {"preparation_batch_reserved_bytes",p.aggregate_reserved_bytes},{"preparation_batch_total_ns",p.total_ns}
    };
    for (const auto& field:fields)
      if (fprintf(output," last_candidate_wave_%s=%llu",field.name,static_cast<unsigned long long>(field.value))<0) return false;
  }
  const auto budget=[&](const char* name,const resident_parallel_budget_totals& p) noexcept {
    const number fields[]{{"owners",p.owners},{"limit_bytes",p.limit_bytes},{"current_bytes",p.current_bytes},
      {"peak_upper_bound_bytes",p.peak_upper_bound_bytes},{"scratch_peak_upper_bound_bytes",p.scratch_peak_upper_bound_bytes},
      {"allocations",p.allocations},{"tracked_copy_bytes",p.tracked_copy_bytes}};
    for (const auto& field:fields)
      if (fprintf(output," last_candidate_wave_%s_%s=%llu",name,field.name,static_cast<unsigned long long>(field.value))<0) return false;
    return true;
  };
  if (!budget("working",w.working) || !budget("output",w.assigned)) return false;
  for (size_t i=0;i<w.last_count;++i) {
    const auto& l=w.last[i]; const auto& r=l.replay; const auto& a=r.assignment; const auto& t=l.term;
    if (report.common.count>1 && fprintf(output,
        " last_candidate_wave_lane%zu_row=%llu last_candidate_wave_lane%zu_source_id=%llu last_candidate_wave_lane%zu_generation=%llu last_candidate_wave_lane%zu_rank=%llu last_candidate_wave_lane%zu_native_pairs=%llu",
        i,static_cast<unsigned long long>(l.row),i,static_cast<unsigned long long>(l.source_id),
        i,static_cast<unsigned long long>(l.generation),i,static_cast<unsigned long long>(l.rank),
        i,static_cast<unsigned long long>(l.native_pairs))<0) return false;
    const number fields[]{{"initialized",l.initialized},{"eligible",r.eligible},{"candidate_index",r.selected.candidate_index},
      {"src",r.selected.src},{"dst",r.selected.dst},{"lca",r.selected.lca},{"score",r.selected.score},{"ua_score",r.selected.ua_score},
      {"begun",r.begun},{"rolled_back",r.rolled_back},{"status",uint64_t(a.status)},{"attempted",a.attempted},
      {"verified",a.verified},{"assigned_score",a.score},{"assigned_ua_score",a.ua_score},
      {"add_attempted",a.add_attempted},{"added",a.added},{"problem",uint64_t(r.problem)},{"problem_offset",r.problem_offset},
      {"assignment_problem",uint64_t(a.problem)},{"assignment_problem_offset",a.problem_offset},
      {"term_attempted",t.attempted},{"term_complete",t.complete},{"term_negative",t.negative},
      {"novel_partitions",t.query.novel_partitions}};
    for (const auto& field:fields)
      if (fprintf(output," last_candidate_wave_lane%zu_%s=%llu",i,field.name,static_cast<unsigned long long>(field.value))<0) return false;
    if (prepared_all) {
      const auto& p=l.preparation;
      const number fields[]{{"preparation_status",uint64_t(l.preparation_status)},{"prepared",p.prepared},
        {"preparation_kind",uint64_t(p.kind)},{"preparation_problem",uint64_t(p.problem)},{"boundary_entries",p.boundary_entries}};
      for (const auto& field:fields)
        if (fprintf(output," last_candidate_wave_lane%zu_%s=%llu",i,field.name,static_cast<unsigned long long>(field.value))<0) return false;
    }
    if (fprintf(output," last_candidate_wave_lane%zu_parsimony_delta=%lld last_candidate_wave_lane%zu_cost=%lld",i,
      static_cast<long long>(t.parsimony_delta),i,static_cast<long long>(t.cost))<0) return false;
  }
  if (o.move_policy!=automatic_move_policy::all_profitable) {
    // The evaluation fields above and their one physical budget history stay
    // intact. Selected materialization borrows that bank and has no quota row.
    const auto& w=report.selected_waves; const auto& b=w.last_batch; const auto& p=w.last_preparation_batch;
    const number fields[]{
      {"lanes",w.lanes},{"reserved_bytes",w.lane_reserved_bytes},{"attempted",w.attempted},{"verified",w.verified},{"completed",w.completed},
      {"initialized_lanes",w.initialized_lanes},{"submitted",w.submitted},{"succeeded",w.succeeded},{"failed",w.failed},{"cancelled",w.cancelled},
      {"generated",w.generated},{"queries",w.queries},{"evaluated",w.evaluated},{"total_ns",w.total_ns},
      {"source_id",w.last_source_id},{"stage",w.last_stage},{"generation",w.last_generation},{"count",w.last_count},{"row",w.last_row},
      {"batch_started",b.started},{"batch_workers_used",b.workers_used},{"batch_submitted",b.submitted},{"batch_succeeded",b.succeeded},
      {"batch_failed",b.failed},{"batch_cancelled",b.cancelled},{"batch_reserved_bytes",b.aggregate_reserved_bytes},{"batch_total_ns",b.total_ns},
      {"preparation_attempted",w.preparation_attempted},{"preparation_completed",w.preparation_completed},
      {"preparation_submitted",w.preparation_submitted},{"preparation_succeeded",w.preparation_succeeded},
      {"preparation_failed",w.preparation_failed},{"preparation_cancelled",w.preparation_cancelled},{"preparation_ns",w.preparation_ns},
      {"preparation_batch_started",p.started},{"preparation_batch_workers_used",p.workers_used},
      {"preparation_batch_submitted",p.submitted},{"preparation_batch_succeeded",p.succeeded},
      {"preparation_batch_failed",p.failed},{"preparation_batch_cancelled",p.cancelled},
      {"preparation_batch_reserved_bytes",p.aggregate_reserved_bytes},{"preparation_batch_total_ns",p.total_ns}
    };
    for (const auto& field:fields)
      if (fprintf(output," last_selected_wave_%s=%llu",field.name,static_cast<unsigned long long>(field.value))<0) return false;
    for (size_t i=0;i<w.last_count;++i) {
      const auto& l=w.last[i]; const auto& r=l.replay; const auto& a=r.assignment; const auto& p=l.preparation;
      const number fields[]{
        {"row",l.row},{"source_id",l.source_id},{"generation",l.generation},{"rank",l.rank},{"native_pairs",l.native_pairs},{"selected_count",l.selected_count},
        {"initialized",l.initialized},{"eligible",r.eligible},{"candidate_index",r.selected.candidate_index},
        {"src",r.selected.src},{"dst",r.selected.dst},{"lca",r.selected.lca},{"score",r.selected.score},{"ua_score",r.selected.ua_score},
        {"begun",r.begun},{"rolled_back",r.rolled_back},{"status",uint64_t(a.status)},{"attempted",a.attempted},{"verified",a.verified},
        {"assigned_score",a.score},{"assigned_ua_score",a.ua_score},{"add_attempted",a.add_attempted},{"added",a.added},
        {"problem",uint64_t(r.problem)},{"problem_offset",r.problem_offset},
        {"preparation_status",uint64_t(l.preparation_status)},{"prepared",p.prepared},{"preparation_kind",uint64_t(p.kind)},
        {"preparation_problem",uint64_t(p.problem)},{"boundary_entries",p.boundary_entries}
      };
      for (const auto& field:fields)
        if (fprintf(output," last_selected_wave_lane%zu_%s=%llu",i,field.name,static_cast<unsigned long long>(field.value))<0) return false;
    }
  }
  return true;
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
  const number sparse[]{
    {"index_sparse_prepared",index.sparse_prepared},{"index_query_cancelled",index.query_cancelled},
    {"index_baseline_mask_bytes",index.baseline_mask_bytes},{"index_sparse_records",index.sparse_records},{"index_sparse_bytes",index.sparse_bytes},
    {"index_baseline_topology_ns",index.baseline_topology_ns},{"index_baseline_discovery_ns",index.baseline_discovery_ns},
    {"index_baseline_dp_lane_ns",index.baseline_dp_lane_ns},{"index_ancestor_visits",index.ancestor_visits},
    {"index_topology_edge_visits",index.topology_edge_visits},
    {"index_sparse_capture_cells",index.sparse_capture_cells},{"index_sparse_capture_ns",index.sparse_capture_ns},
    {"index_sparse_seed_sites",index.sparse_seed_sites},{"index_sparse_row_sites",index.sparse_row_sites},
    {"index_sparse_changed_masks",index.sparse_changed_masks},{"index_sparse_unchanged_masks",index.sparse_unchanged_masks},
    {"index_sparse_support_lookups",index.sparse_support_lookups},{"index_sparse_default_lookups",index.sparse_default_lookups},
    {"index_sparse_edge_deltas",index.sparse_edge_deltas},{"index_sparse_queue_pops",index.sparse_queue_pops}};
  for(const auto& field:sparse)
    if(fprintf(output," %s%s=%llu",prefix,field.name,static_cast<unsigned long long>(field.value))<0)return false;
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
  if (report.shortlist_applied) {
    if (fprintf(output," last_shortlist_applied=1 last_shortlist_limit=%llu",
        static_cast<unsigned long long>(report.shortlist_limit))<0) return false;
    for (size_t i=0;i<phase.count;++i)
      if (fprintf(output," %seligible_candidates=%llu %sshortlisted_candidates=%llu",prefixes[i],
          static_cast<unsigned long long>(report.eligible_candidates[i]),prefixes[i],
          static_cast<unsigned long long>(report.shortlisted_candidates[i]))<0) return false;
  }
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
  if (!valid_moves(o) || !validate_optimizer_execution(o,r.count,&ladder.last) ||
      (all_moves && !prepare_all_fields(ladder.last.common,size_t(r.count),false,summary_all))) return false;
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
           all_moves?&summary_all:nullptr,&o,&r.productive,r.count)) return false;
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
namespace {
bool random_materialization_options_valid(const random_materialization_options& o) noexcept {
  uint64_t per{},total{};
  return o.lanes&&o.lanes<=4&&(o.lanes==1||(o.work_bytes&&o.output_bytes&&
    checked_add(o.work_bytes,o.output_bytes,per)&&checked_mul(o.lanes,per,total)));
}
bool random_proposal_empty(const resident_random_proposal& p) noexcept {
  return !p.attempt&&!p.src&&!p.dst&&!p.initial_rng_state&&!p.final_rng_state&&!p.rng_draws&&
    p.status==scored_spr_status::pending&&p.problem==errc::none&&!p.problem_offset;
}
bool random_materialization_lane_empty(const resident_random_materialization_lane& l) noexcept {
  const auto& p=l.proposal;const auto& q=l.preparation;const auto& a=l.prepared_add;
  return !p.attempt&&!p.src&&!p.dst&&!p.initial_rng_state&&!p.final_rng_state&&!p.rng_draws&&p.status==scored_spr_status::pending&&
    p.problem==errc::none&&!p.problem_offset&&!l.observed&&!l.generated&&!l.add_attempted&&!l.added&&l.id==spr_no_id&&l.ordinal==spr_no_id&&
    !l.score&&!l.ua_score&&!l.source_score&&!l.nodes&&!l.edges&&!l.mutations&&l.preparation_status==merge_preparation_status::pending&&
    !q.attempted&&!q.prepared&&!q.cancelled&&!q.source_nodes&&!q.source_edges&&!q.total_ns&&!q.payload_bytes&&!q.budget_current_bytes&&!q.budget_peak_bytes&&
    q.problem==errc::none&&!q.problem_offset&&q.scope==merge_preparation_scope::genomes_only&&q.kind==merge_preparation_kind::complete&&
    !q.structural_nodes&&!q.structural_partition_entries&&!q.boundary_entries&&
    !a.attempted&&!a.added&&!a.structural&&!a.source_nodes&&!a.source_edges&&!a.total_ns&&a.problem==errc::none&&!a.problem_offset;
}
bool random_materialization_valid(const random_round_options& o,const resident_random_iteration_report& last) noexcept {
  const auto& w=last.materialization_waves;const auto& g=w.last_generation_batch;const auto& p=w.last_preparation_batch;
  if(!random_materialization_options_valid(o.materialization))return false;
  if(!w.lanes) {
    if(o.materialization.lanes>1&&!last.source_too_small&&(last.completed||last.attempted_pairs||last.rng_draws))return false;
    if(!random_proposal_empty(w.pending_proposal)||w.lane_reserved_bytes||w.attempted||w.completed||w.physical_pairs||w.physical_rng_draws||w.initial_rng_state||w.final_rng_state||
       w.generated||w.exhausted||w.failed||w.cancelled||w.preparation_attempted||w.preparation_submitted||w.preparation_succeeded||
       w.preparation_failed||w.preparation_cancelled||w.last_count||w.total_ns||
       g.workers_requested||g.workers_used||g.submitted||g.succeeded||g.failed||g.cancelled||g.scored||g.exhausted||g.batch_ns||g.prepare_ns||
       g.peak_active_job_lifetimes||g.queue_capacity||g.queue_bytes||g.stack_bytes||g.frame_bytes||g.scope_bytes||g.control_bytes||g.aggregate_reserved_bytes||
       g.owned_live_bytes||g.owned_peak_upper_bound_bytes||g.scratch_peak_upper_bound_bytes||g.allocation_count||g.tracked_copy_bytes||
       g.planned_bytes||g.reserved_bytes||g.metadata_bytes||g.index_bytes||g.virtual_bytes||
       !preparation_batch_empty(p)||!wave_budget_valid(w.working,0,0)||!wave_budget_valid(w.assigned,0,0))return false;
    for(const auto& l:w.last)if(!random_materialization_lane_empty(l))return false;
    return true;
  }
  const auto& m=o.materialization;uint64_t per{},reserved{},finished{},classified{},before{};
  if(m.lanes==1||w.lanes!=m.lanes||!last.prepared||last.source_too_small||
     !checked_add(m.work_bytes,m.output_bytes,per)||!checked_mul(m.lanes,per,reserved)||w.lane_reserved_bytes!=reserved||
     !wave_budget_valid(w.working,m.lanes,m.work_bytes)||!wave_budget_valid(w.assigned,m.lanes,m.output_bytes)||
     w.working.owners!=m.lanes||w.assigned.owners!=m.lanes||
     w.completed>w.attempted||w.attempted>o.total_attempts||w.physical_pairs>o.total_attempts||w.physical_pairs<last.attempted_pairs||
     w.physical_pairs-last.attempted_pairs>=m.lanes||w.physical_rng_draws<last.rng_draws||w.initial_rng_state!=last.initial_rng_state||
     w.generated<last.generated||w.exhausted<last.rejected_pairs||
     !checked_add(w.generated,w.exhausted,classified)||!checked_add(classified,w.failed,classified)||
     !checked_add(classified,w.cancelled,classified)||classified>w.physical_pairs||
     w.preparation_attempted>w.attempted||w.preparation_submitted>w.generated||
     !checked_add(w.preparation_succeeded,w.preparation_failed,finished)||finished>w.preparation_submitted||
     !checked_add(finished,w.preparation_cancelled,finished)||finished>w.generated||w.last_count>m.lanes)return false;
  const auto& pending=w.pending_proposal;const bool partial=bool(pending.attempt);
  if(partial){
    if(pending.attempt!=w.physical_pairs+1||pending.attempt>o.total_attempts||pending.status!=scored_spr_status::pending||
       pending.problem==errc::none||pending.src>=last.baseline.nodes||pending.dst>=last.baseline.nodes||
       w.last_count>=m.lanes||w.final_rng_state!=pending.final_rng_state||pending.rng_draws>w.physical_rng_draws||
       (w.last_count&&pending.initial_rng_state!=w.last[w.last_count-1].proposal.final_rng_state))return false;
  }else if(!random_proposal_empty(pending)||(w.last_count&&w.final_rng_state!=w.last[w.last_count-1].proposal.final_rng_state))return false;
  if(!w.last_count){
    for(const auto& l:w.last)if(!random_materialization_lane_empty(l))return false;
    return partial ? last.final_rng_state==pending.final_rng_state : !w.attempted&&w.final_rng_state==w.initial_rng_state;
  }
  if(!w.attempted||!checked_mul(w.attempted-1,m.lanes,before)||before+w.last_count!=w.physical_pairs||
     g.workers_requested>64||g.workers_used>g.workers_requested||g.workers_used>w.last_count||g.submitted>w.last_count||
     g.scored+g.exhausted!=g.succeeded||g.succeeded+g.failed>g.submitted||g.succeeded+g.failed+g.cancelled>w.last_count)return false;
  uint64_t generated{},exhausted{},failed{},cancelled{},draws{},observed{},prepared{};
  for(size_t i=0;i<4;++i){const auto& l=w.last[i];const auto& r=l.proposal;const auto& q=l.preparation;const auto& a=l.prepared_add;
    if(i>=w.last_count){if(!random_materialization_lane_empty(l))return false;continue;}
    const bool scored=r.status==scored_spr_status::scored,seen=r.attempt<=last.attempted_pairs;
    if(r.attempt!=before+i+1||r.attempt>o.total_attempts||!r.src||r.src>=last.baseline.nodes||r.dst>=last.baseline.nodes||r.rng_draws<2||unsigned(r.status)>unsigned(scored_spr_status::cancelled)||
       r.status==scored_spr_status::running||l.generated!=scored||l.observed!=seen||
       (i&&r.initial_rng_state!=w.last[i-1].proposal.final_rng_state)||
       (l.added&&!l.add_attempted)||(l.add_attempted&&(!seen||!scored||l.preparation_status!=merge_preparation_status::succeeded)))return false;
    if(!checked_add(draws,r.rng_draws,draws))return false;
    observed+=seen;generated+=scored;exhausted+=r.status==scored_spr_status::exhausted;
    failed+=r.status==scored_spr_status::failed;cancelled+=r.status==scored_spr_status::cancelled;
    if(!seen||r.status==scored_spr_status::exhausted){if(l.id!=spr_no_id||l.ordinal!=spr_no_id||l.add_attempted||l.added)return false;}
    else{
      if(l.ordinal>=o.max_alternatives||l.ordinal>last.generated||l.id!=last.sample_id+1+l.ordinal)return false;
      const auto& logical=last.alternatives[l.ordinal];
      if(logical.id!=l.id||logical.ordinal!=l.ordinal||logical.attempt!=r.attempt||logical.src!=r.src||logical.dst!=r.dst||
         logical.generated!=scored||logical.add_attempted!=l.add_attempted||logical.added!=l.added||
         (scored&&(logical.score!=l.score||logical.ua_score!=l.ua_score)))return false;
    }
    if(!scored){
      if(l.score||l.ua_score||l.source_score||l.nodes||l.edges||l.mutations||
         l.preparation_status!=merge_preparation_status::pending||q.attempted||q.prepared||q.cancelled||
         q.problem!=errc::none||q.source_nodes||q.source_edges||a.attempted||a.added)return false;
      continue;
    }
    if(r.problem!=errc::none||r.problem_offset||l.ua_score>l.score||!l.nodes||l.edges!=l.nodes-1||
       unsigned(l.preparation_status)>unsigned(merge_preparation_status::cancelled)||l.preparation_status==merge_preparation_status::running||
       q.prepared!=(l.preparation_status==merge_preparation_status::succeeded)||
       (q.cancelled&&l.preparation_status!=merge_preparation_status::cancelled)||
       (q.attempted&&(!p.started||q.scope!=merge_preparation_scope::structural||q.kind!=merge_preparation_kind::complete||
         q.source_nodes!=l.nodes||q.source_edges!=l.edges))||
       (q.prepared&&(!q.attempted||q.problem!=errc::none))||q.budget_current_bytes>q.budget_peak_bytes||q.budget_peak_bytes>m.work_bytes||
       (a.attempted&&(!l.add_attempted||!a.structural||a.source_nodes!=l.nodes||a.source_edges!=l.edges))||
       a.added!=l.added||(a.added&&!a.attempted)||(l.add_attempted&&!a.attempted&&a.problem==errc::none)||
       (!l.add_attempted&&(a.attempted||a.added||a.problem!=errc::none)))return false;
    prepared+=q.prepared;
  }
  if(partial&&!checked_add(draws,pending.rng_draws,draws))return false;
  const bool partial_observed=partial&&last.last_proposal.attempt==pending.attempt;
  if(partial_observed&&(last.attempted_pairs+1!=pending.attempt||last.final_rng_state!=pending.final_rng_state))return false;
  return generated==g.scored&&exhausted==g.exhausted&&failed==g.failed&&cancelled==g.cancelled&&
    generated<=w.generated&&exhausted<=w.exhausted&&failed<=w.failed&&cancelled<=w.cancelled&&draws<=w.physical_rng_draws&&
    p.workers_requested<=64&&p.workers_used<=p.workers_requested&&p.workers_used<=generated&&p.submitted<=generated&&
    p.succeeded+p.failed<=p.submitted&&p.succeeded+p.failed+p.cancelled<=generated&&prepared==p.succeeded&&
    p.succeeded<=w.preparation_succeeded&&p.failed<=w.preparation_failed&&p.cancelled<=w.preparation_cancelled&&
    (partial_observed||!observed||last.final_rng_state==w.last[observed-1].proposal.final_rng_state);
}
bool random_materialization_policy_row(FILE* output,const char* builder,const random_materialization_options& o) noexcept {
  if(o.lanes==1)return true;
  const number fields[]{{"lanes",o.lanes},{"work_limit_bytes",o.work_bytes},{"output_limit_bytes",o.output_bytes}};
  return row(output,"merger_optimize_random_materialization_policy",builder,fields,sizeof(fields)/sizeof(*fields));
}
bool random_materialization_rows(FILE* output,const char* builder,const resident_random_iteration_report& last) noexcept {
  const auto& w=last.materialization_waves;if(!w.lanes)return true;
  const auto& g=w.last_generation_batch;const auto& p=w.last_preparation_batch;
  const number fields[]{{"lanes",w.lanes},{"lane_reserved_bytes",w.lane_reserved_bytes},{"attempted",w.attempted},{"completed",w.completed},
    {"physical_pairs",w.physical_pairs},{"physical_rng_draws",w.physical_rng_draws},{"physical_initial_rng_state",w.initial_rng_state},{"physical_final_rng_state",w.final_rng_state},
    {"generated",w.generated},{"exhausted",w.exhausted},{"failed",w.failed},{"cancelled",w.cancelled},{"preparation_attempted",w.preparation_attempted},
    {"preparation_submitted",w.preparation_submitted},{"preparation_succeeded",w.preparation_succeeded},{"preparation_failed",w.preparation_failed},{"preparation_cancelled",w.preparation_cancelled},
    {"last_count",w.last_count},{"pending_attempt",w.pending_proposal.attempt},{"pending_rng_draws",w.pending_proposal.rng_draws},
    {"pending_problem",uint64_t(w.pending_proposal.problem)},{"generation_workers_requested",g.workers_requested},{"generation_workers_used",g.workers_used},{"generation_submitted",g.submitted},
    {"generation_succeeded",g.succeeded},{"generation_failed",g.failed},{"generation_cancelled",g.cancelled},{"generation_scored",g.scored},{"generation_exhausted",g.exhausted},
    {"preparation_workers_requested",p.workers_requested},{"preparation_workers_used",p.workers_used},{"preparation_started",p.started},
    {"working_owners",w.working.owners},{"working_limit_bytes",w.working.limit_bytes},{"working_current_bytes",w.working.current_bytes},{"working_allocations",w.working.allocations},{"working_tracked_copy_bytes",w.working.tracked_copy_bytes},
    {"assigned_owners",w.assigned.owners},{"assigned_limit_bytes",w.assigned.limit_bytes},{"assigned_current_bytes",w.assigned.current_bytes},{"assigned_allocations",w.assigned.allocations},{"assigned_tracked_copy_bytes",w.assigned.tracked_copy_bytes},{"total_ns",w.total_ns}};
  if(!row(output,"merger_optimize_random_materialization",builder,fields,sizeof(fields)/sizeof(*fields)))return false;
  for(size_t i=0;i<w.last_count;++i){const auto& l=w.last[i];const auto& r=l.proposal;const auto& q=l.preparation;const auto& a=l.prepared_add;
    const number values[]{{"slot",i},{"native_id",r.attempt},{"attempt",r.attempt},{"src",r.src},{"dst",r.dst},{"initial_rng_state",r.initial_rng_state},{"final_rng_state",r.final_rng_state},{"rng_draws",r.rng_draws},
      {"status",uint64_t(r.status)},{"problem",uint64_t(r.problem)},{"problem_offset",r.problem_offset},{"observed",l.observed},{"generated",l.generated},{"id",l.id},{"ordinal",l.ordinal},
      {"score",l.score},{"ua_score",l.ua_score},{"source_score",l.source_score},{"nodes",l.nodes},{"edges",l.edges},{"mutations",l.mutations},{"preparation_status",uint64_t(l.preparation_status)},
      {"preparation_attempted",q.attempted},{"prepared",q.prepared},{"preparation_problem",uint64_t(q.problem)},{"preparation_problem_offset",q.problem_offset},
      {"preparation_scope",uint64_t(q.scope)},{"preparation_kind",uint64_t(q.kind)},{"add_attempted",l.add_attempted},{"added",l.added},{"prepared_add_attempted",a.attempted},{"prepared_add_problem",uint64_t(a.problem)}};
    if(!row(output,"merger_optimize_random_materialization_lane",builder,values,sizeof(values)/sizeof(*values)))return false;
  }
  return true;
}
template<class T> bool random_counts_valid(const T& r,const random_round_options& o) noexcept {
  uint64_t classified{},accounted{};
  return r.attempted_pairs<=o.total_attempts && r.generated<=o.max_alternatives &&
    r.alternatives_added<=r.generated && r.baseline_added<=1 &&
    checked_add(r.better,r.ties,classified) && checked_add(classified,r.worse,classified) && classified==r.generated &&
    checked_add(r.rejected_pairs,r.generated,accounted) && accounted<=r.attempted_pairs &&
    r.public_add_attempts<=r.generated+1 && r.public_add_attempts>=r.alternatives_added+r.baseline_added;
}
struct random_response_context { uint64_t first{},total{}; };
bool random_options_valid(const random_round_options& o,bool cursor) noexcept {
  const bool minimum=o.sampling_domain==tree_sampling_domain::minimum_records;
  const bool all=o.sampling_domain==tree_sampling_domain::all_local || o.sampling_domain==tree_sampling_domain::all_uniform;
  const bool weight=o.sampling_domain==tree_sampling_domain::minimum_edge_weight;
  return !(!o.max_iterations || o.max_iterations>4 || (!cursor && (!o.patience || o.patience>4)) ||
      !o.max_alternatives || o.max_alternatives>10 || !o.total_attempts || o.total_attempts>100 ||
      !o.source_bytes || !o.tree_bytes || (!minimum && !all && !weight && !rf_mode(o.sampling_domain)) ||
      (o.sampling_policy!=minimum_sampling_policy::local_edges && o.sampling_policy!=minimum_sampling_policy::full_minimum_trees) ||
      (all && o.sampling_policy!=minimum_sampling_policy::local_edges) ||
      (o.root_policy!=mutation_record_root_policy::include_ua && o.root_policy!=mutation_record_root_policy::exclude_ua) ||
      (!minimum && o.root_policy==mutation_record_root_policy::exclude_ua)) && random_materialization_options_valid(o.materialization);
}
bool random_report_valid(const resident_merger_random_rounds_report& r,size_t& alternatives,
    const random_response_context* context=nullptr) noexcept {
  const auto& o=r.operation; const auto& last=r.last;
  const bool weight=o.sampling_domain==tree_sampling_domain::minimum_edge_weight;
  const auto first=context ? context->first : uint64_t{0};
  const auto total=context ? context->total : o.max_iterations;
  if (r.count!=1 || !random_options_valid(o,bool(context)) || !random_materialization_valid(o,last) || !total || first>=total ||
      r.attempted_iterations>o.max_iterations || r.attempted_iterations>total-first ||
      r.completed_iterations>r.attempted_iterations) return false;
  uint64_t stride{},window{},last_id{},pairs{},generated{},added{},baseline{},public_attempts{},rejected{},draws{};
  uint64_t attempt_bound{};
  if (!checked_add(o.max_alternatives,1,stride) || !checked_mul(stride,total,window) ||
      !checked_add(r.start,window-1,last_id) || (context && !checked_mul(total,o.total_attempts,attempt_bound))) return false;
  for (size_t i=0;i<r.attempted_iterations;++i) {
    const auto& t=r.iterations[i];
    if (!t.attempted || t.iteration!=first+i || t.sample_id!=r.start+(first+i)*stride || !random_counts_valid(t,o) ||
        (context && t.initial_rng_state!=(i ? r.iterations[i-1].final_rng_state : r.initial_rng_state)) ||
        !checked_add(pairs,t.attempted_pairs,pairs) || !checked_add(rejected,t.rejected_pairs,rejected) ||
        !checked_add(generated,t.generated,generated) || !checked_add(added,t.alternatives_added,added) ||
        !checked_add(baseline,t.baseline_added,baseline) || !checked_add(public_attempts,t.public_add_attempts,public_attempts) ||
        !checked_add(draws,t.rng_draws,draws) ||
        (weight && t.objective_observed && (!__builtin_isfinite(t.observed_sampled_edge_weight) ||
          !__builtin_isfinite(t.best_sampled_edge_weight)))) return false;
  }
  if (pairs!=r.attempted_pairs || rejected!=r.rejected_pairs || generated!=r.generated || added!=r.alternatives_added ||
      baseline!=r.baseline_added || public_attempts!=r.public_add_attempts || draws!=r.rng_draws ||
      (context && r.final_rng_state!=(r.attempted_iterations ? r.iterations[r.attempted_iterations-1].final_rng_state : r.initial_rng_state)) ||
      (weight && r.objective_observed && (!__builtin_isfinite(r.observed_sampled_edge_weight) ||
        !__builtin_isfinite(r.best_sampled_edge_weight))) || last.initial.count>1 || !random_counts_valid(last,o) ||
      (weight && last.initial.weight_preparation.prepared &&
        !__builtin_isfinite(last.initial.weight_preparation.minimum_weight))) return false;
  for (size_t i=1;i<4;++i) if (last.initial.rows[i].active) return false;
  if (!r.attempted_iterations) {
    alternatives=0;
    return !last.attempted && !last.initial.count && !last.initial.rows[0].active &&
      !last.attempted_pairs && !last.generated && !last.public_add_attempts && !last.rng_draws &&
      !last.last_proposal.attempt && !last.baseline.attempted;
  }
  const auto& t=r.iterations[r.attempted_iterations-1];
  if (!last.attempted || last.sample_id!=t.sample_id || !random_counts_valid(last,o) ||
      last.attempted_pairs!=t.attempted_pairs || last.rejected_pairs!=t.rejected_pairs || last.generated!=t.generated ||
      last.alternatives_added!=t.alternatives_added || last.baseline_added!=t.baseline_added ||
      last.public_add_attempts!=t.public_add_attempts || last.rng_draws!=t.rng_draws ||
      (last.initial.rows[0].active && last.initial.rows[0].id!=last.sample_id) ||
      last.last_proposal.attempt>o.total_attempts || last.last_proposal.attempt>last.attempted_pairs+1 ||
      last.last_proposal.rng_draws>last.rng_draws || last.baseline.added!=bool(last.baseline_added) ||
      (last.baseline.added && !last.baseline.add_attempted) ||
      (weight && ((last.initial.weight_preparation.prepared && !__builtin_isfinite(last.initial.weight_preparation.minimum_weight)) ||
       (last.initial.rows[0].sample_status==sampling_job_status::succeeded &&
        !__builtin_isfinite(last.initial.rows[0].sampling.selected_edge_weight))))) return false;
  alternatives=size_t(last.generated);
  if (last.generated<o.max_alternatives && last.alternatives[last.generated].status!=scored_spr_status::pending) ++alternatives;
  uint64_t last_added{},last_attempts=last.baseline.add_attempted;
  for (size_t i=0;i<alternatives;++i) {
    const auto& a=last.alternatives[i]; const bool generated_row=i<last.generated;
    if (a.id!=last.sample_id+1+i || a.ordinal!=i || !a.attempt || a.attempt>last.attempted_pairs ||
        a.generated!=generated_row || (a.added && !a.add_attempted) ||
        (generated_row ? a.status!=scored_spr_status::scored || a.ua_score>a.score
          : a.add_attempted || (a.status!=scored_spr_status::failed && a.status!=scored_spr_status::cancelled))) return false;
    last_added+=a.added; last_attempts+=a.add_attempted;
  }
  return last_added==last.alternatives_added && last_attempts==last.public_add_attempts;
}
bool random_memory_row(FILE* output,const char* builder,const resident_random_iteration_report& last) noexcept {
  if (fprintf(output,"merger_optimize_random_memory %s",builder)<0) return false;
  struct budget { const char* prefix; const resident_spr_budget* value; };
  const budget budgets[]{{"source",&last.source},{"tree",&last.tree},{"working",&last.working},
    {"assigned",&last.assigned},{"controller",&last.controller}};
  for (const auto& b:budgets) {
    const number fields[]{{"limit_bytes",b.value->limit_bytes},{"current_bytes",b.value->current_bytes},
      {"peak_bytes",b.value->peak_bytes},{"scratch_peak_bytes",b.value->scratch_peak_bytes},
      {"allocations",b.value->allocations},{"tracked_copy_bytes",b.value->tracked_copy_bytes}};
    for (const auto& f:fields)
      if (fprintf(output," %s_%s=%llu",b.prefix,f.name,static_cast<unsigned long long>(f.value))<0) return false;
  }
  const number lanes[]{{"verification_lanes",last.verification.lanes},{"generation_lanes",last.generation.lanes},
    {"shared_lanes",last.generation.shared_lanes},{"verification_attempted",last.verification.attempted},
    {"verification_completed",last.verification.completed},{"generation_attempted",last.generation.attempted},
    {"generation_completed",last.generation.completed}};
  for (const auto& f:lanes)
    if (fprintf(output," %s=%llu",f.name,static_cast<unsigned long long>(f.value))<0) return false;
  struct group { const char* prefix; const resident_parallel_budget_totals* value; };
  const group groups[]{{"verification_scoring",&last.verification.scoring},{"generation_scoring",&last.generation.scoring}};
  for (const auto& g:groups) {
    const number fields[]{{"owners",g.value->owners},{"limit_bytes",g.value->limit_bytes},
      {"current_bytes",g.value->current_bytes},{"peak_upper_bound_bytes",g.value->peak_upper_bound_bytes},
      {"scratch_peak_upper_bound_bytes",g.value->scratch_peak_upper_bound_bytes},
      {"allocations",g.value->allocations},{"tracked_copy_bytes",g.value->tracked_copy_bytes}};
    for (const auto& f:fields)
      if (fprintf(output," %s_%s=%llu",g.prefix,f.name,static_cast<unsigned long long>(f.value))<0) return false;
  }
  return fputc('\n',output)!=EOF;
}
}
namespace {
bool same_random_progress(const random_run_progress& a,const random_run_progress& b) noexcept {
  return a.initialized==b.initialized && a.terminal==b.terminal && a.failed==b.failed &&
    a.objective_observed==b.objective_observed && a.patience_triggered==b.patience_triggered &&
    a.iteration_limit_reached==b.iteration_limit_reached && a.next_iteration==b.next_iteration &&
    a.attempted_iterations==b.attempted_iterations && a.completed_iterations==b.completed_iterations &&
    a.mutation_revision==b.mutation_revision && a.attempted_pairs==b.attempted_pairs && a.rejected_pairs==b.rejected_pairs &&
    a.generated==b.generated && a.alternatives_added==b.alternatives_added && a.baseline_added==b.baseline_added &&
    a.public_add_attempts==b.public_add_attempts && a.initial_rng_state==b.initial_rng_state &&
    a.final_rng_state==b.final_rng_state && a.rng_draws==b.rng_draws &&
    a.observed_pre_iteration_objective==b.observed_pre_iteration_objective && a.best_observed_objective==b.best_observed_objective &&
    a.idle_iterations==b.idle_iterations && a.observed_sampled_edge_weight==b.observed_sampled_edge_weight &&
    a.best_sampled_edge_weight==b.best_sampled_edge_weight && a.observed_sampled_rf_sum==b.observed_sampled_rf_sum &&
    a.best_sampled_rf_sum==b.best_sampled_rf_sum;
}
bool random_run_valid(const random_run_options& o,uint64_t start) noexcept {
  uint64_t stride{},window{},last{},attempts{};
  return random_options_valid(o.rounds,true) && o.total_iterations &&
    checked_add(o.rounds.max_alternatives,1,stride) && checked_mul(stride,o.total_iterations,window) &&
    checked_add(start,window-1,last) && checked_mul(o.total_iterations,o.rounds.total_attempts,attempts);
}
bool random_progress_valid(const random_run_progress& p,const random_run_options& o,uint64_t start) noexcept {
  if (!p.initialized) return same_random_progress(p,{});
  const auto& r=o.rounds;
  uint64_t pairs{},generated{},imports{},sum{},accepted{};
  if (p.completed_iterations!=p.next_iteration || p.completed_iterations>p.attempted_iterations ||
      p.attempted_iterations>o.total_iterations || p.terminal!=(p.failed || p.patience_triggered || p.iteration_limit_reached) ||
      p.objective_observed!=bool(p.completed_iterations) ||
      (p.objective_observed && p.idle_iterations>=p.completed_iterations) || (!p.objective_observed && p.idle_iterations) ||
      !checked_mul(p.attempted_iterations,r.total_attempts,pairs) || p.attempted_pairs>pairs ||
      !checked_mul(p.attempted_iterations,r.max_alternatives,generated) || p.generated>generated ||
      !checked_add(r.max_alternatives,1,imports) || !checked_mul(imports,p.attempted_iterations,imports) ||
      p.public_add_attempts>imports || p.alternatives_added>p.generated ||
      p.baseline_added<p.completed_iterations || p.baseline_added>p.attempted_iterations ||
      !checked_add(p.rejected_pairs,p.generated,sum) || sum>p.attempted_pairs ||
      !checked_add(p.alternatives_added,p.baseline_added,accepted) || accepted>p.public_add_attempts ||
      p.initial_rng_state!=scored_spr_seed(r.move_seed,start) || (!p.failed && p.attempted_pairs>p.rng_draws/2) ||
      (p.patience_triggered && (!r.patience || !p.objective_observed || p.idle_iterations<r.patience)) ||
      (p.iteration_limit_reached && (p.failed || p.patience_triggered || p.next_iteration!=o.total_iterations)) ||
      (!p.terminal && (p.next_iteration>=o.total_iterations || p.attempted_iterations!=p.completed_iterations ||
        !p.objective_observed || p.baseline_added!=p.completed_iterations || p.generated!=p.alternatives_added ||
        sum!=p.attempted_pairs || accepted!=p.public_add_attempts || (r.patience && p.idle_iterations>=r.patience))) ||
      (r.sampling_domain==tree_sampling_domain::minimum_edge_weight && p.objective_observed &&
        (!__builtin_isfinite(p.observed_sampled_edge_weight) || !__builtin_isfinite(p.best_sampled_edge_weight)))) return false;
  return true;
}
bool same_random_options(const random_round_options& a,const random_round_options& b) noexcept {
  return a.sample_seed==b.sample_seed && a.move_seed==b.move_seed && a.max_iterations==b.max_iterations &&
    a.patience==b.patience && a.max_alternatives==b.max_alternatives && a.total_attempts==b.total_attempts &&
    a.source_bytes==b.source_bytes && a.tree_bytes==b.tree_bytes && a.sampling_policy==b.sampling_policy &&
    a.sampling_domain==b.sampling_domain && a.root_policy==b.root_policy && a.materialization.lanes==b.materialization.lanes &&
    (a.materialization.lanes==1 || (a.materialization.work_bytes==b.materialization.work_bytes && a.materialization.output_bytes==b.materialization.output_bytes));
}
bool random_chunk_valid(const resident_merger_random_chunk_report& r,size_t& alternatives) noexcept {
  const auto& o=r.operation; const auto& w=r.work; const auto& a=r.before; const auto& b=r.after;
  if (!random_run_valid(o,r.start) || r.first_iteration>o.total_iterations ||
      !random_progress_valid(a,o,r.start) || !random_progress_valid(b,o,r.start) ||
      r.admitted!=w.admitted || r.cancelled!=w.cancelled) return false;
  if (!r.admitted) {
    alternatives=0;
    return !r.completed && !r.run_completed && !r.chunk_limit_reached && !r.resumed_previous &&
      !w.attempted && !w.completed && !w.attempted_iterations && !w.completed_iterations && !w.last.attempted &&
      !w.objective_observed && !w.patience_triggered && !w.iteration_limit_reached && !w.attempted_pairs &&
      !w.rejected_pairs && !w.generated && !w.alternatives_added && !w.baseline_added && !w.public_add_attempts &&
      !w.rng_draws && !w.initial_rng_state && !w.final_rng_state && same_random_progress(a,b);
  }
  const random_response_context context{r.first_iteration,o.total_iterations};
  if (!b.initialized || r.first_iteration!=(a.initialized ? a.next_iteration : 0) || w.start!=r.start ||
      !same_random_options(o.rounds,w.operation) || !random_report_valid(w,alternatives,&context) ||
      r.resumed_previous!=a.initialized || r.run_completed!=(r.completed && b.terminal) ||
      r.chunk_limit_reached!=(r.completed && !b.terminal) || b.failed==r.completed ||
      b.patience_triggered!=w.patience_triggered ||
      b.iteration_limit_reached!=(r.completed && !w.patience_triggered && b.next_iteration==o.total_iterations) ||
      b.objective_observed!=w.objective_observed || b.observed_pre_iteration_objective!=w.observed_pre_iteration_objective ||
      b.best_observed_objective!=w.best_observed_objective || b.idle_iterations!=w.idle_iterations ||
      b.observed_sampled_edge_weight!=w.observed_sampled_edge_weight || b.best_sampled_edge_weight!=w.best_sampled_edge_weight ||
      b.observed_sampled_rf_sum!=w.observed_sampled_rf_sum || b.best_sampled_rf_sum!=w.best_sampled_rf_sum ||
      b.initial_rng_state!=(a.initialized ? a.initial_rng_state : scored_spr_seed(o.rounds.move_seed,r.start)) ||
      w.initial_rng_state!=(a.initialized ? a.final_rng_state : scored_spr_seed(o.rounds.move_seed,r.start)) ||
      b.final_rng_state!=w.final_rng_state) return false;
  const auto sum_is=[](uint64_t x,uint64_t y,uint64_t expected) noexcept {
    uint64_t sum{}; return checked_add(x,y,sum) && sum==expected;
  };
  if (!sum_is(r.first_iteration,w.completed_iterations,b.next_iteration) ||
      !sum_is(a.attempted_iterations,w.attempted_iterations,b.attempted_iterations) ||
      !sum_is(a.completed_iterations,w.completed_iterations,b.completed_iterations) ||
      !sum_is(a.attempted_pairs,w.attempted_pairs,b.attempted_pairs) || !sum_is(a.rejected_pairs,w.rejected_pairs,b.rejected_pairs) ||
      !sum_is(a.generated,w.generated,b.generated) || !sum_is(a.alternatives_added,w.alternatives_added,b.alternatives_added) ||
      !sum_is(a.baseline_added,w.baseline_added,b.baseline_added) || !sum_is(a.public_add_attempts,w.public_add_attempts,b.public_add_attempts)) return false;
  uint64_t draws{};
  if (!checked_add(a.rng_draws,w.rng_draws,draws))
    return !r.completed && b.failed && b.terminal && b.rng_draws==__UINT64_MAX__ && r.problem==errc::overflow;
  return b.rng_draws==draws && r.completed==w.completed;
}
bool random_progress_row(FILE* output,const char* builder,uint64_t side,const random_run_progress& p,
    tree_sampling_domain domain) noexcept {
  const number fields[]{
    {"side",side},{"initialized",p.initialized},{"terminal",p.terminal},{"failed",p.failed},
    {"objective_observed",p.objective_observed},{"patience_triggered",p.patience_triggered},{"iteration_limit_reached",p.iteration_limit_reached},
    {"next_iteration",p.next_iteration},{"attempted_iterations",p.attempted_iterations},{"completed_iterations",p.completed_iterations},
    {"attempted_pairs",p.attempted_pairs},{"rejected_pairs",p.rejected_pairs},{"generated",p.generated},
    {"alternatives_added",p.alternatives_added},{"baseline_added",p.baseline_added},{"public_add_attempts",p.public_add_attempts},
    {"initial_rng_state",p.initial_rng_state},{"final_rng_state",p.final_rng_state},{"rng_draws",p.rng_draws},
    {"observed_pre_iteration_objective",p.observed_pre_iteration_objective},{"best_observed_objective",p.best_observed_objective},
    {"idle_iterations",p.idle_iterations},{"mutation_revision",p.mutation_revision}
  };
  const weight_fields weight{p.objective_observed,p.observed_sampled_edge_weight,p.best_sampled_edge_weight};
  const rf_fields rf{p.objective_observed,p.observed_sampled_rf_sum,p.best_sampled_rf_sum};
  return row(output,"merger_optimize_random_progress",builder,fields,sizeof(fields)/sizeof(*fields),nullptr,
    domain==tree_sampling_domain::minimum_edge_weight?&weight:nullptr,rf_mode(domain)?&rf:nullptr);
}
bool write_random_work_rows(FILE* output,const char* builder,
    const resident_merger_random_rounds_report& r,size_t alternatives) noexcept {
  const auto& last=r.last;
  const bool weight_mode=r.operation.sampling_domain==tree_sampling_domain::minimum_edge_weight;
  const bool rf_enabled=rf_mode(r.operation.sampling_domain);
  for (size_t i=0;i<r.attempted_iterations;++i) {
    const auto& t=r.iterations[i];
    const number fields[]{
      {"index",i},{"iteration",t.iteration},{"sample_id",t.sample_id},{"attempted",t.attempted},{"prepared",t.prepared},
      {"completed",t.completed},{"cancelled",t.cancelled},{"problem",uint64_t(t.problem)},{"problem_offset",t.problem_offset},
      {"initial_sampled_mutations",t.initial_sampled_mutations},{"initial_score",t.initial_score},{"initial_ua_score",t.initial_ua_score},
      {"objective_observed",t.objective_observed},{"observed_pre_iteration_objective",t.observed_pre_iteration_objective},
      {"best_observed_objective",t.best_observed_objective},{"idle_iterations",t.idle_iterations},
      {"attempted_pairs",t.attempted_pairs},{"rejected_pairs",t.rejected_pairs},{"generated",t.generated},
      {"better",t.better},{"ties",t.ties},{"worse",t.worse},{"alternatives_added",t.alternatives_added},
      {"baseline_added",t.baseline_added},{"public_add_attempts",t.public_add_attempts},
      {"initial_rng_state",t.initial_rng_state},{"final_rng_state",t.final_rng_state},{"rng_draws",t.rng_draws},{"total_ns",t.total_ns}
    };
    const weight_fields weight{t.objective_observed,t.observed_sampled_edge_weight,t.best_sampled_edge_weight};
    const rf_fields rf{t.objective_observed,t.observed_sampled_rf_sum,t.best_sampled_rf_sum};
    if (!row(output,"merger_optimize_random_iteration",builder,fields,sizeof(fields)/sizeof(*fields),nullptr,
        weight_mode?&weight:nullptr,rf_enabled?&rf:nullptr)) return false;
  }
  const auto& initial=last.initial; const auto& a=initial.rows[0];
  if (a.active) {
    const number fields[]{
      {"id",a.id},{"prepared",last.prepared},{"source_nodes",initial.snapshot.nodes},{"source_edges",initial.snapshot.edges},
      {"source_mutations",initial.snapshot.mutations},{"minimum_prepared",initial.preparation.prepared},
      {"minimum_mutations",initial.preparation.minimum_mutations},{"minimum_mutations_including_ua",initial.preparation.minimum_mutations_including_ua},
      {"count_scope",uint64_t(initial.preparation.count_scope)},{"minimum_trees",initial.preparation.minimum_trees},{"all_trees",initial.preparation.all_trees},
      {"sample_status",uint64_t(a.sample_status)},{"sampled_mutations",a.sampling.selected_mutations},
      {"sampled_nodes",a.sampling.selected_nodes},{"sampled_edges",a.sampling.selected_edges},
      {"sample_rng_draws",a.sampling.rng_draws},{"sample_selection_signature",a.sampling.selection_signature},
      {"assigned",a.assigned},{"fitch_score",a.score},{"fitch_ua_score",a.ua_score},
      {"problem",uint64_t(a.problem)},{"problem_offset",a.problem_offset}
    };
    const weight_fields weight{false,0,0,&a.sampling}; const rf_fields rf{false,0,0,&a.sampling};
    if (!row(output,"merger_optimize_random_initial",builder,fields,sizeof(fields)/sizeof(*fields),nullptr,
        weight_mode && a.sample_status==sampling_job_status::succeeded?&weight:nullptr,
        rf_enabled && a.sample_status==sampling_job_status::succeeded?&rf:nullptr)) return false;
  }
  const auto& p=last.last_proposal;
  if (p.attempt) {
    const number fields[]{{"attempt",p.attempt},{"src",p.src},{"dst",p.dst},{"initial_rng_state",p.initial_rng_state},
      {"final_rng_state",p.final_rng_state},{"rng_draws",p.rng_draws},{"status",uint64_t(p.status)},
      {"problem",uint64_t(p.problem)},{"problem_offset",p.problem_offset}};
    if (!row(output,"merger_optimize_random_proposal",builder,fields,sizeof(fields)/sizeof(*fields))) return false;
  }
  for (size_t i=0;i<alternatives;++i) {
    const auto& c=last.alternatives[i];
    const number fields[]{
      {"id",c.id},{"ordinal",c.ordinal},{"attempt",c.attempt},{"src",c.src},{"dst",c.dst},{"generated",c.generated},
      {"score",c.score},{"ua_score",c.ua_score},{"status",uint64_t(c.status)},{"problem",uint64_t(c.problem)},
      {"problem_offset",c.problem_offset},{"add_attempted",c.add_attempted},{"added",c.added},{"add_ns",c.add_ns},
      {"native_attempted",c.metrics.attempted},{"native_rejected",c.metrics.rejected},{"native_accepted",c.metrics.accepted},
      {"initialize_ns",c.metrics.initialize_ns},{"proposal_ns",c.metrics.proposal_ns},{"snapshot_ns",c.metrics.snapshot_ns},
      {"fitch_prepare_ns",c.metrics.fitch_prepare_ns},{"total_ns",c.metrics.total_ns}
    };
    if (!row(output,"merger_optimize_random_alternative",builder,fields,sizeof(fields)/sizeof(*fields))) return false;
  }
  if (last.baseline.attempted) {
    const auto& b=last.baseline;
    const number fields[]{{"attempted",b.attempted},{"verified",b.verified},{"status",uint64_t(b.status)},
      {"problem",uint64_t(b.problem)},{"problem_offset",b.problem_offset},{"score",b.score},{"ua_score",b.ua_score},
      {"nodes",b.nodes},{"edges",b.edges},{"mutations",b.mutations},{"compact_mutations",b.compact_mutations},
      {"add_attempted",b.add_attempted},{"added",b.added},{"add_ns",b.add_ns}};
    if (!row(output,"merger_optimize_random_baseline",builder,fields,sizeof(fields)/sizeof(*fields))) return false;
  }
  return (!last.attempted || random_memory_row(output,builder,last)) && random_materialization_rows(output,builder,last);
}
}
bool write_merger_optimize_random_response(FILE* output,const char* builder,
    const resident_merger_random_rounds_report& r) noexcept {
  size_t alternatives{};
  if (!output || ferror(output) || !valid_label(builder) || !random_report_valid(r,alternatives)) return false;
  const auto& o=r.operation; const auto& last=r.last;
  const bool weight_mode=o.sampling_domain==tree_sampling_domain::minimum_edge_weight;
  const bool rf_enabled=rf_mode(o.sampling_domain);
  const number summary[]{
    {"builder_generation",r.status.handle.generation},{"phase",uint64_t(r.status.phase)},
    {"sample_seed",o.sample_seed},{"move_seed",o.move_seed},{"start",r.start},{"count",r.count},
    {"max_iterations",o.max_iterations},{"patience",o.patience},{"max_alternatives",o.max_alternatives},{"total_attempts",o.total_attempts},
    {"sampling_domain",uint64_t(o.sampling_domain)},{"sampling_policy",uint64_t(o.sampling_policy)},{"root_policy",uint64_t(o.root_policy)},
    {"source_limit_bytes",o.source_bytes},{"tree_limit_bytes",o.tree_bytes},
    {"admitted",r.admitted},{"attempted",r.attempted},{"completed",r.completed},{"cancelled",r.cancelled},
    {"problem",uint64_t(r.problem)},{"problem_offset",r.problem_offset},
    {"attempted_iterations",r.attempted_iterations},{"completed_iterations",r.completed_iterations},
    {"objective_observed",r.objective_observed},{"observed_pre_iteration_objective",r.observed_pre_iteration_objective},
    {"best_observed_objective",r.best_observed_objective},{"idle_iterations",r.idle_iterations},
    {"patience_triggered",r.patience_triggered},{"iteration_limit_reached",r.iteration_limit_reached},
    {"attempted_pairs",r.attempted_pairs},{"rejected_pairs",r.rejected_pairs},{"generated",r.generated},
    {"alternatives_added",r.alternatives_added},{"baseline_added",r.baseline_added},{"public_add_attempts",r.public_add_attempts},
    {"initial_rng_state",r.initial_rng_state},{"final_rng_state",r.final_rng_state},{"rng_draws",r.rng_draws},
    {"reserved_bytes",r.reserved_bytes},{"caller_report_bytes",r.caller_report_bytes},
    {"cumulative_graphs_added",r.merge.graphs_added},{"cumulative_source_nodes",r.merge.source_nodes},
    {"cumulative_source_edges",r.merge.source_edges},{"total_ns",r.total_ns}
  };
  const weight_fields summary_weight{r.objective_observed,r.observed_sampled_edge_weight,r.best_sampled_edge_weight,
    nullptr,&last.initial.weight_preparation};
  const rf_fields summary_rf{r.objective_observed,r.observed_sampled_rf_sum,r.best_sampled_rf_sum,nullptr,&last.initial.rf_preparation};
  if (!random_materialization_policy_row(output,builder,o.materialization))return false;
  if (!row(output,"merger_optimize_random",builder,summary,sizeof(summary)/sizeof(*summary),nullptr,
      weight_mode?&summary_weight:nullptr,rf_enabled?&summary_rf:nullptr)) return false;
  return write_random_work_rows(output,builder,r,alternatives);
}
bool write_merger_random_chunk_response(FILE* output,const char* builder,bool begin,
    const resident_merger_random_chunk_report& r) noexcept {
  size_t alternatives{};
  if (!output || ferror(output) || !valid_label(builder) ||
      (begin && (r.first_iteration || r.before.initialized || r.resumed_previous)) || !random_chunk_valid(r,alternatives)) return false;
  const auto& o=r.operation.rounds; const auto& w=r.work;
  const number fields[]{
    {"builder_generation",w.status.handle.generation},{"phase",uint64_t(w.status.phase)},
    {"sample_seed",o.sample_seed},{"move_seed",o.move_seed},{"start",r.start},{"count",1},
    {"max_iterations",o.max_iterations},{"total_iterations",r.operation.total_iterations},{"first_iteration",r.first_iteration},
    {"patience",o.patience},{"max_alternatives",o.max_alternatives},{"total_attempts",o.total_attempts},
    {"sampling_domain",uint64_t(o.sampling_domain)},{"sampling_policy",uint64_t(o.sampling_policy)},{"root_policy",uint64_t(o.root_policy)},
    {"source_limit_bytes",o.source_bytes},{"tree_limit_bytes",o.tree_bytes},
    {"admitted",r.admitted},{"attempted",w.attempted},{"completed",r.completed},{"work_completed",w.completed},
    {"cancelled",r.cancelled},{"problem",uint64_t(r.problem)},{"problem_offset",r.problem_offset},
    {"chunk_limit_reached",r.chunk_limit_reached},{"run_completed",r.run_completed},{"resumed_previous",r.resumed_previous},
    {"attempted_iterations",w.attempted_iterations},{"completed_iterations",w.completed_iterations},
    {"objective_observed",w.objective_observed},{"observed_pre_iteration_objective",w.observed_pre_iteration_objective},
    {"best_observed_objective",w.best_observed_objective},{"idle_iterations",w.idle_iterations},
    {"attempted_pairs",w.attempted_pairs},{"rejected_pairs",w.rejected_pairs},{"generated",w.generated},
    {"alternatives_added",w.alternatives_added},{"baseline_added",w.baseline_added},{"public_add_attempts",w.public_add_attempts},
    {"initial_rng_state",w.initial_rng_state},{"final_rng_state",w.final_rng_state},{"rng_draws",w.rng_draws},
    {"reserved_bytes",w.reserved_bytes},{"caller_report_bytes",r.caller_report_bytes},
    {"cumulative_graphs_added",w.merge.graphs_added},{"cumulative_source_nodes",w.merge.source_nodes},
    {"cumulative_source_edges",w.merge.source_edges},{"total_ns",w.total_ns}
  };
  const weight_fields weight{w.objective_observed,w.observed_sampled_edge_weight,w.best_sampled_edge_weight,
    nullptr,r.admitted?&w.last.initial.weight_preparation:nullptr};
  const rf_fields rf{w.objective_observed,w.observed_sampled_rf_sum,w.best_sampled_rf_sum,
    nullptr,r.admitted?&w.last.initial.rf_preparation:nullptr};
  return random_materialization_policy_row(output,builder,o.materialization) && row(output,begin?"merger_optimize_random_begin":"merger_optimize_random_step",builder,fields,sizeof(fields)/sizeof(*fields),nullptr,
      o.sampling_domain==tree_sampling_domain::minimum_edge_weight?&weight:nullptr,rf_mode(o.sampling_domain)?&rf:nullptr) &&
    random_progress_row(output,builder,0,r.before,o.sampling_domain) && random_progress_row(output,builder,1,r.after,o.sampling_domain) &&
    (!r.admitted || write_random_work_rows(output,builder,w,alternatives));
}
bool write_merger_random_status_response(FILE* output,const char* builder,
    const resident_merger_random_status_report& r) noexcept {
  const auto& state=r.state; const auto& o=state.operation.rounds;
  if (!output || ferror(output) || !valid_label(builder) || r.initialized!=state.progress.initialized ||
      !random_run_valid(state.operation,state.start) || !random_progress_valid(state.progress,state.operation,state.start)) return false;
  const number fields[]{
    {"builder_generation",r.status.handle.generation},{"phase",uint64_t(r.status.phase)},
    {"initialized",r.initialized},{"stale",r.stale},{"ready",r.ready},{"usable",r.usable},{"current_revision",r.current_revision},
    {"start",state.start},{"total_iterations",state.operation.total_iterations},{"max_iterations",o.max_iterations},
    {"sample_seed",o.sample_seed},{"move_seed",o.move_seed},{"patience",o.patience},
    {"max_alternatives",o.max_alternatives},{"total_attempts",o.total_attempts},
    {"sampling_domain",uint64_t(o.sampling_domain)},{"sampling_policy",uint64_t(o.sampling_policy)},{"root_policy",uint64_t(o.root_policy)},
    {"source_limit_bytes",o.source_bytes},{"tree_limit_bytes",o.tree_bytes},{"caller_report_bytes",r.caller_report_bytes}
  };
  return random_materialization_policy_row(output,builder,o.materialization) && row(output,"merger_optimize_random_status",builder,fields,sizeof(fields)/sizeof(*fields)) &&
    random_progress_row(output,builder,1,state.progress,o.sampling_domain);
}
}
