#include "larch3_checkpoint_response.hpp"
#include "larch3_automatic_response.hpp"
#include <ogi_phylo/larch3.hpp>

namespace ogi_phylo::larch3 {
namespace {
struct number { const char* name; uint64_t value; };

bool row(FILE* output, const char* tag, const char* builder,
         const number* fields, size_t count,const working_fitch_index_metrics* index=nullptr,
         const resident_spr_budget* scoring=nullptr) noexcept {
  if (fprintf(output, "%s %s", tag, builder) < 0) return false;
  for (size_t i = 0; i < count; ++i)
    if (fprintf(output, " %s=%llu", fields[i].name,
                static_cast<unsigned long long>(fields[i].value)) < 0) return false;
  return write_walk_scoring_fields(output,"last_scan_",index,scoring) && fputc('\n', output) != EOF;
}

bool assignment(FILE* output, const char* builder, bool baseline, bool combined,
                uint64_t level, uint64_t index, uint64_t id,
                const resident_feedback_assignment& a) noexcept {
  const number fields[]{
    {"level",level},{"index",index},{"id",id},{"attempted",a.attempted},
    {"verified",a.verified},{"add_attempted",a.add_attempted},{"added",a.added},
    {"status",uint64_t(a.status)},{"problem",uint64_t(a.problem)},
    {"problem_offset",a.problem_offset},{"nodes",a.nodes},{"edges",a.edges},
    {"mutations",a.mutations},{"alleles",a.alleles},{"compact_mutations",a.compact_mutations},
    {"score",a.score},{"ua_score",a.ua_score},{"assignment_ns",a.assignment_ns},{"add_ns",a.add_ns}
  };
  static_assert(sizeof(fields) / sizeof(*fields) == 19);
  return baseline ? row(output, combined ? "merger_walk_checkpoints_fanout_baseline" : "merger_walk_checkpoints_baseline", builder, fields + 1, 18)
                  : row(output, combined ? "merger_walk_checkpoints_fanout_assignment" : "merger_walk_checkpoints_assignment", builder, fields, 19);
}
}

bool write_merger_walk_checkpoints_response(FILE* output, const char* builder,
                         const resident_merger_walk_checkpoints_report& report) noexcept {
  if (!output || !builder || !*builder || !report.count || report.count > 4 ||
      !report.operation.max_steps || report.operation.max_steps > 4 ||
      report.attempted_levels > 4 || report.completed_levels > 4) return false;
  size_t name_size{};
  while (builder[name_size]) if (++name_size > 63) return false;
  const auto& before = report.before; const auto& after = report.status;
  const auto& merge = report.merge;
  const number summary[]{
    {"builder_generation",after.handle.generation},
    {"sample_seed",report.sample_seed},{"move_seed",report.operation.move_seed},{"start",report.start},
    {"count",report.count},{"radius",report.operation.radius},{"pair_cap",report.operation.pair_cap},
    {"max_steps",report.operation.max_steps},{"accept_threshold",report.operation.accept_threshold},
    {"worsening_budget",report.operation.worsening_budget},{"attempted",report.attempted},
    {"completed",report.completed},{"cancelled",report.cancelled},{"problem",uint64_t(report.problem)},
    {"problem_offset",report.problem_offset},{"total_ns",report.total_ns},{"reserved_bytes",report.reserved_bytes},
    {"copied_report_bytes",report.copied_report_bytes},{"attempted_levels",report.attempted_levels},
    {"completed_levels",report.completed_levels},{"baseline_added",report.baseline_added},
    {"checkpoint_eligible",report.checkpoint_eligible},{"checkpoint_added",report.checkpoint_added},
    {"before_phase",uint64_t(before.phase)},{"before_nodes",before.nodes},{"before_edges",before.edges},
    {"after_phase",uint64_t(after.phase)},{"after_nodes",after.nodes},{"after_edges",after.edges},
    {"after_dirty",after.retained.dirty},{"after_intent_count",after.retained.intent_count},
    {"after_problem",uint64_t(after.problem)},{"after_problem_offset",after.problem_offset},
    {"cumulative_graphs_added",merge.graphs_added},{"cumulative_source_nodes",merge.source_nodes},
    {"cumulative_source_edges",merge.source_edges},{"cumulative_duplicate_nodes",merge.duplicate_nodes},
    {"cumulative_duplicate_edges",merge.duplicate_edges},{"cumulative_add_calls",merge.add_calls},
    {"cumulative_add_failures",merge.add_failures},{"source_current_bytes",report.source_budget.current_bytes},
    {"controller_current_bytes",report.controller.current_bytes},{"initial_source_nodes",report.initial.nodes},
    {"initial_source_edges",report.initial.edges},{"initial_source_mutations",report.initial.mutations},
    {"minimum_mutations",report.phase.preparation.minimum_mutations},
    {"cumulative_merge_current_bytes",after.merger.current_bytes},
    {"cumulative_merge_peak_bytes",after.merger.peak_bytes}
  };
  static_assert(sizeof(summary) / sizeof(*summary) == 48);
  if (!row(output, "merger_walk_checkpoints", builder, summary, 48)) return false;
  return write_merger_walk_checkpoints_body(output,builder,report,false);
}

bool write_merger_walk_checkpoints_body(FILE* output, const char* builder,
                         const resident_merger_walk_checkpoints_report& report, bool combined) noexcept {
  if (!output || !builder || !*builder || !report.count || report.count > 4 ||
      !report.operation.max_steps || report.operation.max_steps > 4 ||
      report.attempted_levels > 4 || report.completed_levels > 4) return false;
  size_t name_size{};
  while (builder[name_size]) if (++name_size > 63) return false;
  for (size_t i = 0; i < report.count; ++i)
    if (!assignment(output, builder, true, combined, 0, i, report.final[i].id, report.baseline[i])) return false;
  for (size_t k = 0; k < 4; ++k) {
    const auto& level = report.level[k]; if (!level.attempted) continue;
    const auto& search = level.search; const auto& assigned = level.assignment;
    const number observation[]{
      {"level",level.index},{"active_rows",level.active_rows},{"eligible",level.eligible},{"added",level.added},
      {"attempted",level.attempted},{"joined",level.joined},{"successful",level.successful},
      {"verified",level.verified},{"completed",level.completed},{"total_ns",level.total_ns},
      {"search_started",search.started},{"search_workers_requested",search.workers_requested},
      {"search_workers_used",search.workers_used},{"search_submitted",search.submitted},
      {"search_succeeded",search.succeeded},{"search_failed",search.failed},{"search_cancelled",search.cancelled},
      {"search_reserved_bytes",search.aggregate_reserved_bytes},{"search_total_ns",search.total_ns},
      {"assignment_started",assigned.started},{"assignment_workers_requested",assigned.workers_requested},
      {"assignment_workers_used",assigned.workers_used},{"assignment_submitted",assigned.submitted},
      {"assignment_succeeded",assigned.succeeded},{"assignment_failed",assigned.failed},
      {"assignment_cancelled",assigned.cancelled},{"assignment_reserved_bytes",assigned.aggregate_reserved_bytes},
      {"assignment_total_ns",assigned.total_ns},{"search_source_current_bytes",level.search_source_current_bytes},
      {"search_controller_current_bytes",level.search_controller_current_bytes},
      {"assignment_source_current_bytes",level.assignment_source_current_bytes},
      {"assignment_controller_current_bytes",level.assignment_controller_current_bytes}
    };
    static_assert(sizeof(observation) / sizeof(*observation) == 32);
    if (!row(output, combined ? "merger_walk_checkpoints_fanout_level" : "merger_walk_checkpoints_level", builder, observation, 32)) return false;
    for (size_t i = 0; i < report.count; ++i) {
      const auto& job = level.jobs[i]; if (!job.active) continue;
      const auto& segment = job.segment; const auto& last = segment.last; const auto& scan = last.scan;
      const number native[]{
        {"level",level.index},{"index",i},{"id",job.id},{"active",job.active},{"eligible",job.eligible},
        {"ended",job.ended},{"status",uint64_t(job.status)},{"problem",uint64_t(job.problem)},
        {"problem_offset",job.problem_offset},{"native_attempted",segment.attempted},
        {"score_known",segment.score_known},{"native_cancelled",segment.cancelled},{"no_eligible",segment.no_eligible},
        {"segment_step_limit_reached",segment.step_limit_reached},
        {"worsening_budget_exhausted",segment.worsening_budget_exhausted},
        {"initial_score",segment.initial_score},{"initial_ua_score",segment.initial_ua_score},
        {"score",segment.score},{"ua_score",segment.ua_score},{"attempted_steps",segment.attempted_steps},
        {"completed_steps",segment.completed_steps},{"accepted_steps",segment.accepted_steps},
        {"profitable_commits",segment.profitable_commits},{"neutral_commits",segment.neutral_commits},
        {"worsening_commits",segment.worsening_commits},{"segment_worsening_spent",segment.worsening_spent},
        {"trajectory_spent_before",segment.trajectory_spent_before},{"trajectory_spent_after",segment.trajectory_spent_after},
        {"blocked_worsening",segment.blocked_worsening},{"pairs",segment.pairs},{"invalid_pairs",segment.invalid_pairs},
        {"scored_pairs",segment.scored_pairs},{"query_count",segment.query_count},
        {"initial_rng_state",segment.initial_rng_state},{"final_rng_state",segment.final_rng_state},
        {"rng_draws",segment.rng_draws},{"native_total_ns",segment.total_ns}
      };
      static_assert(sizeof(native) / sizeof(*native) == 37);
      const number witness[]{
        {"level",level.index},{"index",i},{"id",job.id},{"attempted",last.attempted},{"completed",last.completed},
        {"selected",last.selected},{"committed",last.committed},{"cancelled",last.cancelled},
        {"problem",uint64_t(last.problem)},{"problem_offset",last.problem_offset},{"budget_blocked",last.budget_blocked},
        {"worsening_delta",last.worsening_delta},{"trajectory_spent_before",last.worsening_spent_before},
        {"trajectory_spent_after",last.worsening_spent_after},{"eligible",last.eligible},
        {"chosen_ordinal",last.chosen_ordinal},{"chosen_index",last.chosen_index},
        {"src",last.src},{"dst",last.dst},{"lca",last.lca},{"chosen_score",last.chosen_score},
        {"chosen_ua_score",last.chosen_ua_score},{"initial_rng_state",last.initial_rng_state},
        {"final_rng_state",last.final_rng_state},{"rng_draws",last.rng_draws},
        {"scan_complete",scan.complete},{"scan_incomplete",scan.incomplete},
        {"baseline_score",scan.baseline_score},{"baseline_ua_score",scan.baseline_ua_score},
        {"scan_best_score",scan.best_score},{"scan_best_ua_score",scan.best_ua_score},{"scan_best_index",scan.best_index}
      };
      static_assert(sizeof(witness) / sizeof(*witness) == 32);
      if (!row(output, combined ? "merger_walk_checkpoints_fanout_job" : "merger_walk_checkpoints_job", builder, native, 37) ||
          !row(output, combined ? "merger_walk_checkpoints_fanout_last" : "merger_walk_checkpoints_last", builder, witness, 32,&scan.index) ||
          !assignment(output, builder, false, combined, level.index, i, job.id, job.checkpoint)) return false;
    }
  }
  for (size_t i = 0; i < report.count; ++i) {
    const auto& final = report.final[i];
    const auto& whole = report.phase.jobs[i].working;
    const number outcome[]{
      {"index",i},{"id",final.id},{"initialized",final.initialized},{"stopped",final.stopped},
      {"score_known",final.score_known},{"search_status",uint64_t(final.search_status)},
      {"problem",uint64_t(final.problem)},{"problem_offset",final.problem_offset},{"rng_state",final.rng_state},
      {"worsening_spent",final.worsening_spent},{"score",final.score},{"ua_score",final.ua_score},
      {"accepted_steps",final.accepted_steps},{"checkpoint_added",final.checkpoint_added},
      {"working_current_bytes",report.working[i].current_bytes},{"assigned_current_bytes",report.assigned[i].current_bytes},
      {"whole_working_attempted",whole.attempted},{"whole_working_trial_started",whole.trial_started},
      {"whole_working_trial_committed",whole.trial_committed},{"whole_working_trial_rolled_back",whole.trial_rolled_back},
      {"whole_working_node_slots",whole.node_slots},{"whole_working_edge_slots",whole.edge_slots},
      {"whole_working_allocations",report.working[i].allocations},
      {"whole_working_copy_bytes",report.working[i].tracked_copy_bytes},
      {"whole_assigned_allocations",report.assigned[i].allocations},
      {"whole_assigned_copy_bytes",report.assigned[i].tracked_copy_bytes},
      {"whole_working_peak_bytes",report.working[i].peak_bytes},{"whole_assigned_peak_bytes",report.assigned[i].peak_bytes}
    };
    static_assert(sizeof(outcome) / sizeof(*outcome) == 28);
    if (!row(output, combined ? "merger_walk_checkpoints_fanout_final" : "merger_walk_checkpoints_final", builder, outcome, combined ? 28 : 16,
             nullptr,&report.phase.jobs[i].scoring_budget)) return false;
  }
  return true;
}
}
