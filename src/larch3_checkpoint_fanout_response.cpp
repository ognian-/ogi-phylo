#include "larch3_checkpoint_fanout_response.hpp"
#include "larch3_checkpoint_response.hpp"
#include "larch3_fanout_response.hpp"
#include <ogi_phylo/larch3_workspace.hpp>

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
bool row(FILE* output, const char* builder, const number* fields, size_t count,
         const resident_walk_fanout_report& fanout) noexcept {
  if (fprintf(output, "merger_walk_checkpoints_fanout %s", builder) < 0) return false;
  for (size_t i = 0; i < count; ++i)
    if (fprintf(output, " %s=%llu", fields[i].name,
                static_cast<unsigned long long>(fields[i].value)) < 0) return false;
  return write_parallel_checkpoint_fields(output,fanout.materialization,fanout.checkpoint_walk)&&
    write_fanout_parallel_scan_fields(output,fanout.materialization,fanout.parallel_scan)&&
    write_fanout_materialization_fields(output,fanout.materialization,fanout.materialization_waves)&&
    fputc('\n', output) != EOF;
}
}

bool write_merger_walk_checkpoints_fanout_response(FILE* output, const char* builder,
                         const resident_merger_walk_checkpoints_fanout_report& report) noexcept {
  const auto& common = report.common; const auto& fanout = report.fanout;
  if (!output || !builder || !*builder || !common.count || common.count > 4 ||
      !common.operation.max_steps || common.operation.max_steps > 4 ||
      common.attempted_levels > 4 || common.completed_levels > 4 ||
      !bounded_fanout(common.count,fanout) ||
      !validate_parallel_checkpoint_report(fanout.materialization,common.operation,fanout.checkpoint_walk,
        common.start,common.count,&common) ||
      !validate_fanout_parallel_scan(fanout.materialization,fanout.operation,fanout.parallel_scan,&fanout,common.count) ||
      !validate_fanout_materialization_report(fanout.materialization,fanout.operation,
        fanout.materialization_waves,&fanout,common.count)) return false;
  size_t name_size{};
  while (builder[name_size]) if (++name_size > 63) return false;
  const auto& before = common.before; const auto& after = common.status;
  const auto& merge = common.merge;
  const number summary[]{
    {"builder_generation",after.handle.generation},
    {"sample_seed",common.sample_seed},{"move_seed",common.operation.move_seed},{"start",common.start},
    {"count",common.count},{"walk_radius",common.operation.radius},{"walk_pair_cap",common.operation.pair_cap},
    {"max_steps",common.operation.max_steps},{"accept_threshold",common.operation.accept_threshold},
    {"worsening_budget",common.operation.worsening_budget},{"attempted",common.attempted},
    {"completed",common.completed},{"cancelled",common.cancelled},{"problem",uint64_t(common.problem)},
    {"problem_offset",common.problem_offset},{"total_ns",common.total_ns},{"reserved_bytes",common.reserved_bytes},
    {"copied_report_bytes",common.copied_report_bytes},{"attempted_levels",common.attempted_levels},
    {"completed_levels",common.completed_levels},{"baseline_added",common.baseline_added},
    {"checkpoint_eligible",common.checkpoint_eligible},{"checkpoint_added",common.checkpoint_added},
    {"before_phase",uint64_t(before.phase)},{"before_nodes",before.nodes},{"before_edges",before.edges},
    {"after_phase",uint64_t(after.phase)},{"after_nodes",after.nodes},{"after_edges",after.edges},
    {"after_dirty",after.retained.dirty},{"after_intent_count",after.retained.intent_count},
    {"after_problem",uint64_t(after.problem)},{"after_problem_offset",after.problem_offset},
    {"cumulative_graphs_added",merge.graphs_added},{"cumulative_source_nodes",merge.source_nodes},
    {"cumulative_source_edges",merge.source_edges},{"cumulative_duplicate_nodes",merge.duplicate_nodes},
    {"cumulative_duplicate_edges",merge.duplicate_edges},{"cumulative_add_calls",merge.add_calls},
    {"cumulative_add_failures",merge.add_failures},{"source_current_bytes",common.source_budget.current_bytes},
    {"controller_current_bytes",common.controller.current_bytes},{"initial_source_nodes",common.initial.nodes},
    {"initial_source_edges",common.initial.edges},{"initial_source_mutations",common.initial.mutations},
    {"minimum_mutations",common.phase.preparation.minimum_mutations},
    {"cumulative_merge_current_bytes",after.merger.current_bytes},
    {"cumulative_merge_peak_bytes",after.merger.peak_bytes},
    {"caller_report_bytes",sizeof(report)},{"fanout_radius",fanout.operation.radius},
    {"fanout_pair_cap",fanout.operation.pair_cap},{"max_moves",fanout.operation.max_moves},
    {"selection_mode",uint64_t(fanout.operation.acceptance)},{"fanout_attempted",fanout.attempted},
    {"fanout_completed",fanout.completed},{"fanout_cancelled",fanout.cancelled},
    {"fanout_ranked_moves",fanout.ranked_moves},{"alternatives_added",fanout.alternatives_added},
    {"fanout_total_ns",fanout.total_ns},{"factory_total_ns",common.phase.total_ns}
  };
  static_assert(sizeof(summary) / sizeof(*summary) == 60);
  if (!row(output,builder,summary,60,fanout) ||
      !write_merger_walk_checkpoints_body(output,builder,common,true)) return false;
  uint64_t ids[4]{};
  for (size_t i = 0; i < common.count; ++i) ids[i] = common.final[i].id;
  return write_merger_walk_fanout_tail(output,builder,common.count,ids,fanout,true);
}
}
