#include "larch3_fanout_response.hpp"
#include "larch3_automatic_response.hpp"
#include <ogi_phylo/larch3.hpp>

namespace ogi_phylo::larch3 {
namespace {
struct number { const char* name; uint64_t value; };
bool bounded_fanout(uint64_t count,const resident_walk_fanout_report& fanout) noexcept {
  const auto capacity=fanout.operation.max_moves;
  if (!count || count>4 || !capacity || capacity>radius_spr_rank_capacity) return false;
  uint64_t ranked{},added{};
  for (size_t i=0;i<4;++i) {
    const auto n=fanout.jobs[i].search.ranked_moves;
    if (n>capacity || (i>=count && n)) return false;
    ranked+=n;
  }
  for (size_t k=0;k<radius_spr_rank_capacity;++k) {
    const auto& rank=fanout.rank[k]; uint64_t eligible{},accepted{};
    for (size_t i=0;i<4;++i) {
      const auto& job=rank.jobs[i]; const auto& assignment=job.assignment;
      if ((i>=count || k>=capacity) && (job.eligible || assignment.add_attempted || assignment.added)) return false;
      eligible+=job.eligible; accepted+=assignment.added;
    }
    if (rank.eligible!=eligible || rank.added!=accepted || rank.added>rank.eligible) return false;
    added+=rank.added;
  }
  return ranked==fanout.ranked_moves && added==fanout.alternatives_added;
}
bool row(FILE* output, const char* tag, const char* builder,
         const number* fields, size_t count,const working_fitch_index_metrics* index=nullptr,
         const resident_spr_budget* scoring=nullptr,bool inner_walk=false) noexcept {
  if (fprintf(output, "%s %s", tag, builder) < 0) return false;
  for (size_t i = 0; i < count; ++i)
    if (fprintf(output, " %s=%llu", fields[i].name,
                static_cast<unsigned long long>(fields[i].value)) < 0) return false;
  const bool written=inner_walk ? write_walk_scoring_fields(output,"last_scan_",index,scoring)
    : (!index||(scoring&&write_radius_scoring_fields(output,"",*index,*scoring)));
  return written && fputc('\n', output) != EOF;
}
}

bool write_merger_walk_fanout_response(FILE* output, const char* builder,
                             const resident_merger_walk_fanout_report& report) noexcept {
  const auto& common = report.common; const auto& fanout = report.fanout;
  if (!output || !builder || !*builder || !common.count || common.count > 4 ||
      !common.operation.max_steps || common.operation.max_steps > final_walk_step_capacity ||
      !bounded_fanout(common.count,fanout)) return false;
  size_t name_size{};
  while (builder[name_size]) if (++name_size > 63) return false;
  const auto& before = common.before; const auto& after = common.status;
  const auto& merge = common.merge;
  const number summary[]{
    {"builder_generation",after.handle.generation},{"sample_seed",common.sample_seed},
    {"move_seed",common.operation.move_seed},{"start",common.start},{"count",common.count},
    {"walk_radius",common.operation.radius},{"walk_pair_cap",common.operation.pair_cap},
    {"max_steps",common.operation.max_steps},{"accept_threshold",common.operation.accept_threshold},
    {"worsening_budget",common.operation.worsening_budget},{"fanout_radius",fanout.operation.radius},
    {"fanout_pair_cap",fanout.operation.pair_cap},{"max_moves",fanout.operation.max_moves},
    {"selection_mode",uint64_t(fanout.operation.acceptance)},{"attempted",common.attempted},
    {"completed",common.completed},{"cancelled",common.cancelled},{"problem",uint64_t(common.problem)},
    {"problem_offset",common.problem_offset},{"total_ns",common.total_ns},{"reserved_bytes",common.reserved_bytes},
    {"caller_report_bytes",sizeof(report)},{"baseline_added",common.baseline_added},
    {"endpoint_eligible",common.endpoint_eligible},{"endpoint_added",common.endpoint_added},
    {"fanout_attempted",fanout.attempted},{"fanout_completed",fanout.completed},
    {"fanout_cancelled",fanout.cancelled},{"fanout_ranked_moves",fanout.ranked_moves},
    {"alternatives_added",fanout.alternatives_added},{"fanout_total_ns",fanout.total_ns},
    {"before_phase",uint64_t(before.phase)},{"before_nodes",before.nodes},{"before_edges",before.edges},
    {"after_phase",uint64_t(after.phase)},{"after_nodes",after.nodes},{"after_edges",after.edges},
    {"after_dirty",after.retained.dirty},{"after_intent_count",after.retained.intent_count},
    {"cumulative_graphs_added",merge.graphs_added},{"cumulative_source_nodes",merge.source_nodes},
    {"cumulative_source_edges",merge.source_edges},{"cumulative_duplicate_nodes",merge.duplicate_nodes},
    {"cumulative_duplicate_edges",merge.duplicate_edges},{"cumulative_add_calls",merge.add_calls},
    {"cumulative_add_failures",merge.add_failures},{"source_current_bytes",common.source_budget.current_bytes},
    {"controller_current_bytes",common.controller.current_bytes},
    {"cumulative_merge_current_bytes",after.merger.current_bytes},{"cumulative_merge_peak_bytes",after.merger.peak_bytes},
    {"initial_source_nodes",common.initial.nodes},{"initial_source_edges",common.initial.edges},
    {"initial_source_mutations",common.initial.mutations},{"minimum_mutations",common.phase.preparation.minimum_mutations}
  };
  static_assert(sizeof(summary) / sizeof(*summary) == 54);
  if (!row(output, "merger_walk_fanout", builder, summary, 54)) return false;
  for (size_t i = 0; i < common.count; ++i) {
    const auto& job = common.phase.jobs[i]; const auto& walk = job.search; const auto& last = walk.last;
    const auto& baseline = common.baseline[i]; const auto& endpoint = common.endpoint[i];
    const number fields[]{
      {"index",i},{"id",job.id},{"initialized",job.initialized},{"status",uint64_t(job.status)},
      {"search_status",uint64_t(job.search_status)},{"publication_status",uint64_t(job.publication_status)},
      {"problem",uint64_t(job.problem)},{"problem_offset",job.problem_offset},{"score_known",walk.score_known},
      {"no_eligible",walk.no_eligible},{"step_limit_reached",walk.step_limit_reached},
      {"worsening_budget_exhausted",walk.worsening_budget_exhausted},{"initial_score",walk.initial_score},
      {"initial_ua_score",walk.initial_ua_score},{"score",walk.score},{"ua_score",walk.ua_score},
      {"accepted_steps",walk.accepted_steps},{"profitable_commits",walk.profitable_commits},
      {"neutral_commits",walk.neutral_commits},{"worsening_commits",walk.worsening_commits},
      {"worsening_spent",walk.worsening_spent},{"trajectory_spent_before",walk.trajectory_spent_before},
      {"trajectory_spent_after",walk.trajectory_spent_after},{"blocked_worsening",walk.blocked_worsening},
      {"initial_rng_state",walk.initial_rng_state},{"final_rng_state",walk.final_rng_state},{"rng_draws",walk.rng_draws},
      {"last_selected",last.selected},{"last_committed",last.committed},{"last_budget_blocked",last.budget_blocked},
      {"chosen_index",last.chosen_index},{"src",last.src},{"dst",last.dst},{"chosen_score",last.chosen_score},
      {"chosen_ua_score",last.chosen_ua_score},{"scan_best_index",last.scan.best_index},{"scan_best_score",last.scan.best_score},
      {"baseline_attempted",baseline.attempted},{"baseline_verified",baseline.verified},
      {"baseline_add_attempted",baseline.add_attempted},{"baseline_added",baseline.added},
      {"baseline_score",baseline.score},{"baseline_ua_score",baseline.ua_score},
      {"endpoint_attempted",endpoint.attempted},{"endpoint_verified",endpoint.verified},
      {"endpoint_add_attempted",endpoint.add_attempted},{"endpoint_added",endpoint.added},
      {"endpoint_score",endpoint.score},{"endpoint_ua_score",endpoint.ua_score},
      {"endpoint_compact_mutations",endpoint.compact_mutations},{"whole_working_attempted",job.working.attempted},
      {"whole_working_trial_started",job.working.trial_started},{"whole_working_trial_committed",job.working.trial_committed},
      {"whole_working_trial_rolled_back",job.working.trial_rolled_back},{"whole_working_node_slots",job.working.node_slots},
      {"whole_working_edge_slots",job.working.edge_slots},{"working_current_bytes",common.working[i].current_bytes},
      {"assigned_current_bytes",common.assigned[i].current_bytes},{"whole_working_allocations",common.working[i].allocations},
      {"whole_working_copy_bytes",common.working[i].tracked_copy_bytes},
      {"whole_assigned_allocations",common.assigned[i].allocations},{"whole_assigned_copy_bytes",common.assigned[i].tracked_copy_bytes},
      {"native_total_ns",walk.total_ns}
    };
    static_assert(sizeof(fields) / sizeof(*fields) == 63);
    if (!row(output, "merger_walk_fanout_walk", builder, fields, 63,
             &last.scan.index,&job.scoring_budget,true)) return false;
  }
  uint64_t ids[4]{};
  for (size_t i = 0; i < common.count; ++i) ids[i] = common.phase.jobs[i].id;
  return write_merger_walk_fanout_tail(output,builder,common.count,ids,fanout,false);
}

bool write_merger_walk_fanout_tail(FILE* output, const char* builder, uint64_t count,
    const uint64_t (&ids)[4], const resident_walk_fanout_report& fanout, bool combined) noexcept {
  if (!output || !builder || !*builder || !bounded_fanout(count,fanout)) return false;
  size_t name_size{};
  while (builder[name_size]) if (++name_size > 63) return false;
  for (size_t i = 0; i < count; ++i) {
    const auto& job = fanout.jobs[i]; const auto& scan = job.search;
    const number fields[]{
      {"index",i},{"id",job.id},{"status",uint64_t(job.status)},{"problem",uint64_t(job.problem)},
      {"problem_offset",job.problem_offset},{"attempted",scan.attempted},{"baseline_scored",scan.baseline_scored},
      {"complete",scan.complete},{"incomplete",scan.incomplete},{"cancelled",scan.cancelled},
      {"baseline_score",scan.baseline_score},{"baseline_ua_score",scan.baseline_ua_score},{"pairs",scan.pairs},
      {"invalid_pairs",scan.invalid_pairs},{"scored_pairs",scan.scored_pairs},{"profitable_pairs",scan.profitable_pairs},
      {"ties",scan.ties},{"worse",scan.worse},{"query_count",scan.query_count},{"ranked_moves",scan.ranked_moves},
      {"initial_nodes",scan.initial_nodes},{"initial_edges",scan.initial_edges},
      {"initial_node_slots",scan.initial_node_slots},{"initial_edge_slots",scan.initial_edge_slots},
      {"live_nodes",scan.live_nodes},{"live_edges",scan.live_edges},{"node_slots",scan.node_slots},
      {"edge_slots",scan.edge_slots},{"total_ns",scan.total_ns}
    };
    static_assert(sizeof(fields) / sizeof(*fields) == 29);
    if (!row(output, combined ? "merger_walk_checkpoints_fanout_scan" : "merger_walk_fanout_scan", builder, fields, 29,&scan.index,&job.scoring_budget)) return false;
  }
  for (size_t k = 0; k < fanout.operation.max_moves; ++k) {
    const auto& rank = fanout.rank[k]; const auto& batch = rank.batch;
    const number fields[]{
      {"rank",k},{"eligible",rank.eligible},{"added",rank.added},{"batch_started",batch.started},
      {"workers_requested",batch.workers_requested},{"workers_used",batch.workers_used},{"submitted",batch.submitted},
      {"succeeded",batch.succeeded},{"failed",batch.failed},{"cancelled",batch.cancelled},
      {"reserved_bytes",batch.aggregate_reserved_bytes},{"total_ns",batch.total_ns},
      {"source_current_bytes",rank.source_current_bytes},{"controller_current_bytes",rank.controller_current_bytes}
    };
    static_assert(sizeof(fields) / sizeof(*fields) == 14);
    if (!row(output, combined ? "merger_walk_checkpoints_fanout_rank" : "merger_walk_fanout_rank", builder, fields, 14)) return false;
    for (size_t i = 0; i < count; ++i) {
      const auto& move = rank.jobs[i]; const auto& selected = move.selected; const auto& assigned = move.assignment;
      const number fields[]{
        {"rank",k},{"index",i},{"id",ids[i]},{"eligible",move.eligible},
        {"begun",move.begun},{"rolled_back",move.rolled_back},{"problem",uint64_t(move.problem)},
        {"problem_offset",move.problem_offset},{"candidate_index",selected.candidate_index},
        {"src",selected.src},{"dst",selected.dst},{"lca",selected.lca},
        {"selected_score",selected.score},{"selected_ua_score",selected.ua_score},
        {"assignment_attempted",assigned.attempted},{"assignment_verified",assigned.verified},
        {"assignment_status",uint64_t(assigned.status)},{"assignment_problem",uint64_t(assigned.problem)},
        {"assignment_problem_offset",assigned.problem_offset},{"assignment_score",assigned.score},
        {"assignment_ua_score",assigned.ua_score},{"compact_mutations",assigned.compact_mutations},
        {"assigned_nodes",assigned.nodes},{"assigned_edges",assigned.edges},
        {"assigned_mutations",assigned.mutations},{"assigned_alleles",assigned.alleles},
        {"add_attempted",assigned.add_attempted},{"added",assigned.added},
        {"begin_ns",move.begin_ns},{"rollback_ns",move.rollback_ns},
        {"assignment_ns",assigned.assignment_ns},{"add_ns",assigned.add_ns}
      };
      static_assert(sizeof(fields) / sizeof(*fields) == 32);
      if (!row(output, combined ? "merger_walk_checkpoints_fanout_move" : "merger_walk_fanout_move", builder, fields, 32)) return false;
    }
  }
  return true;
}
}
