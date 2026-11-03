#include "larch3_weighted_response.hpp"
#include "larch3_automatic_response.hpp"
#include <ogi_phylo/larch3_workspace.hpp>

namespace ogi_phylo::larch3 {
namespace {
struct number { const char* name; uint64_t value; };
struct real { const char* name; double value; };

bool row(FILE* output, const char* tag, const char* builder,
         const number* fields, size_t count,
         const real* floating = nullptr, size_t floating_count = 0,
         const working_fitch_index_metrics* index=nullptr,const resident_spr_budget* scoring=nullptr) noexcept {
  if (fprintf(output, "%s %s", tag, builder) < 0) return false;
  for (size_t i = 0; i < count; ++i)
    if (fprintf(output, " %s=%llu", fields[i].name,
                static_cast<unsigned long long>(fields[i].value)) < 0) return false;
  for (size_t i = 0; i < floating_count; ++i)
    if (fprintf(output, " %s=%a", floating[i].name, floating[i].value) < 0) return false;
  return write_walk_scoring_fields(output,"last_scan_",index,scoring) && fputc('\n', output) != EOF;
}

bool assignment(FILE* output, const char* builder, uint64_t index, uint64_t id,
                uint64_t role, const resident_feedback_assignment& a) noexcept {
  const number fields[]{
    {"index",index},{"id",id},{"role",role},{"attempted",a.attempted},
    {"verified",a.verified},{"add_attempted",a.add_attempted},{"added",a.added},
    {"status",uint64_t(a.status)},{"problem",uint64_t(a.problem)},
    {"problem_offset",a.problem_offset},{"nodes",a.nodes},{"edges",a.edges},
    {"mutations",a.mutations},{"alleles",a.alleles},{"compact_mutations",a.compact_mutations},
    {"score",a.score},{"ua_score",a.ua_score},{"assignment_ns",a.assignment_ns},{"add_ns",a.add_ns}
  };
  static_assert(sizeof(fields) / sizeof(*fields) == 19);
  return row(output,"merger_walk_weighted_assignment",builder,fields,19);
}
}

bool write_merger_walk_weighted_response(FILE* output, const char* builder,
                                         const resident_merger_walk_report& report) noexcept {
  if (!output || !builder || !*builder || !report.count || report.count > 4 ||
      !report.operation.max_steps || report.operation.max_steps > final_walk_step_capacity) return false;
  size_t name_size{};
  while (builder[name_size]) if (++name_size > 63) return false;
  const auto& before = report.before; const auto& after = report.status;
  const auto& merge = report.merge; const auto& phase = report.phase;
  const auto& operation = report.operation;
  const number summary[]{
    {"builder_generation",after.handle.generation},
    {"sample_seed",report.sample_seed},{"move_seed",operation.move_seed},{"start",report.start},
    {"count",report.count},{"radius",operation.radius},{"pair_cap",operation.pair_cap},
    {"max_steps",operation.max_steps},{"accept_threshold",operation.accept_threshold},
    {"worsening_budget",operation.worsening_budget},{"attempted",report.attempted},
    {"completed",report.completed},{"cancelled",report.cancelled},{"problem",uint64_t(report.problem)},
    {"problem_offset",report.problem_offset},{"total_ns",report.total_ns},
    {"reserved_bytes",report.reserved_bytes},{"baseline_added",report.baseline_added},
    {"endpoint_eligible",report.endpoint_eligible},{"endpoint_added",report.endpoint_added},
    {"before_phase",uint64_t(before.phase)},{"before_nodes",before.nodes},{"before_edges",before.edges},
    {"after_phase",uint64_t(after.phase)},{"after_nodes",after.nodes},{"after_edges",after.edges},
    {"after_dirty",after.retained.dirty},{"after_intent_count",after.retained.intent_count},
    {"after_problem",uint64_t(after.problem)},{"after_problem_offset",after.problem_offset},
    {"cumulative_graphs_added",merge.graphs_added},{"cumulative_source_nodes",merge.source_nodes},
    {"cumulative_source_edges",merge.source_edges},{"cumulative_duplicate_nodes",merge.duplicate_nodes},
    {"cumulative_duplicate_edges",merge.duplicate_edges},{"cumulative_add_calls",merge.add_calls},
    {"cumulative_add_failures",merge.add_failures},{"source_current_bytes",report.source_budget.current_bytes},
    {"controller_current_bytes",report.controller.current_bytes},
    {"workers_requested",phase.search.workers_requested},{"workers_used",phase.search.workers_used},
    {"initial_source_nodes",report.initial.nodes},{"initial_source_edges",report.initial.edges},
    {"initial_source_mutations",report.initial.mutations},{"minimum_mutations",phase.preparation.minimum_mutations},
    {"cumulative_merge_current_bytes",after.merger.current_bytes},
    {"cumulative_merge_peak_bytes",after.merger.peak_bytes},{"selection_mode",uint64_t(operation.selection)},
    {"caller_report_bytes",sizeof(report)},{"factory_total_ns",phase.total_ns}
  };
  const real configuration[]{
    {"initial_temperature",operation.initial_temperature},{"cooling_rate",operation.cooling_rate}
  };
  static_assert(sizeof(summary) / sizeof(*summary) == 50);
  static_assert(sizeof(configuration) / sizeof(*configuration) == 2);
  if (!row(output,"merger_walk_weighted",builder,summary,50,configuration,2)) return false;
  for (size_t i = 0; i < report.count; ++i) {
    const auto& j = phase.jobs[i]; const auto& search = j.search; const auto& last = search.last;
    const auto& scan = last.scan; const auto& work = j.working;
    const auto& working = report.working[i]; const auto& assigned = report.assigned[i];
    // Native counts/T/index are this trajectory. Working/assigned observations
    // are whole-call histories after cleanup, not sums of independent peaks.
    const number job[]{
      {"index",i},{"id",j.id},{"initialized",j.initialized},{"status",uint64_t(j.status)},
      {"search_status",uint64_t(j.search_status)},{"publication_status",uint64_t(j.publication_status)},
      {"problem",uint64_t(j.problem)},{"problem_offset",j.problem_offset},
      {"native_attempted",search.attempted},{"score_known",search.score_known},
      {"native_cancelled",search.cancelled},{"no_eligible",search.no_eligible},
      {"step_limit_reached",search.step_limit_reached},{"worsening_budget_exhausted",search.worsening_budget_exhausted},
      {"initial_score",search.initial_score},{"initial_ua_score",search.initial_ua_score},
      {"score",search.score},{"ua_score",search.ua_score},{"attempted_steps",search.attempted_steps},
      {"completed_steps",search.completed_steps},{"accepted_steps",search.accepted_steps},
      {"profitable_commits",search.profitable_commits},{"neutral_commits",search.neutral_commits},
      {"worsening_commits",search.worsening_commits},{"worsening_spent",search.worsening_spent},
      {"blocked_worsening",search.blocked_worsening},{"pairs",search.pairs},
      {"invalid_pairs",search.invalid_pairs},{"scored_pairs",search.scored_pairs},{"query_count",search.query_count},
      {"initial_rng_state",search.initial_rng_state},{"final_rng_state",search.final_rng_state},{"rng_draws",search.rng_draws},
      {"working_current_bytes",working.current_bytes},{"assigned_current_bytes",assigned.current_bytes},
      {"native_total_ns",search.total_ns},{"trajectory_spent_before",search.trajectory_spent_before},
      {"trajectory_spent_after",search.trajectory_spent_after},{"cooling_step_before",search.cooling_step_before},
      {"cooling_step_after",search.cooling_step_after},{"reassignment_score",j.reassignment.score},
      {"reassignment_ua_score",j.reassignment.ua_score},{"validation_score",j.validation.score},
      {"validation_ua_score",j.validation.ua_score},{"working_limit_bytes",working.limit_bytes},
      {"working_peak_bytes",working.peak_bytes},{"working_allocations",working.allocations},
      {"working_copy_bytes",working.tracked_copy_bytes},{"assigned_limit_bytes",assigned.limit_bytes},
      {"assigned_peak_bytes",assigned.peak_bytes},{"assigned_allocations",assigned.allocations},
      {"assigned_copy_bytes",assigned.tracked_copy_bytes},{"working_attempted",work.attempted},
      {"working_trial_started",work.trial_started},{"working_trial_committed",work.trial_committed},
      {"working_trial_rolled_back",work.trial_rolled_back},{"working_node_slots",work.node_slots},
      {"working_edge_slots",work.edge_slots}
    };
    const real temperatures[]{
      {"temperature_before",search.temperature_before},{"temperature_after",search.temperature_after}
    };
    static_assert(sizeof(job) / sizeof(*job) == 58);
    static_assert(sizeof(temperatures) / sizeof(*temperatures) == 2);
    // STRICT scan best is not the sampled witness; this is LAST only, even
    // when aggregate attempted/accepted_steps above exceed one.
    const number witness[]{
      {"index",i},{"id",j.id},{"attempted",last.attempted},{"completed",last.completed},
      {"selected",last.selected},{"committed",last.committed},{"cancelled",last.cancelled},
      {"problem",uint64_t(last.problem)},{"problem_offset",last.problem_offset},{"budget_blocked",last.budget_blocked},
      {"worsening_delta",last.worsening_delta},{"worsening_spent_before",last.worsening_spent_before},
      {"worsening_spent_after",last.worsening_spent_after},{"eligible",last.eligible},
      {"chosen_ordinal",last.chosen_ordinal},{"chosen_index",last.chosen_index},
      {"src",last.src},{"dst",last.dst},{"lca",last.lca},{"chosen_score",last.chosen_score},
      {"chosen_ua_score",last.chosen_ua_score},{"initial_rng_state",last.initial_rng_state},
      {"final_rng_state",last.final_rng_state},{"rng_draws",last.rng_draws},
      {"scan_complete",scan.complete},{"scan_incomplete",scan.incomplete},
      {"baseline_score",scan.baseline_score},{"baseline_ua_score",scan.baseline_ua_score},
      {"scan_best_score",scan.best_score},{"scan_best_ua_score",scan.best_ua_score},
      {"scan_best_index",scan.best_index},{"cooling_step",last.cooling_step}
    };
    const real temperature[]{{"temperature",last.temperature}};
    static_assert(sizeof(witness) / sizeof(*witness) == 32);
    if (!row(output,"merger_walk_weighted_job",builder,job,58,temperatures,2) ||
        !row(output,"merger_walk_weighted_last",builder,witness,32,temperature,1,&scan.index,&j.scoring_budget) ||
        !assignment(output,builder,i,j.id,0,report.baseline[i]) ||
        !assignment(output,builder,i,j.id,1,report.endpoint[i])) return false;
  }
  return true;
}
}
