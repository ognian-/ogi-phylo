#include "larch3_collect_rounds_response.hpp"
#include "larch3_collect_all_response.hpp"
#include <ogi_phylo/larch3.hpp>

namespace ogi_phylo::larch3 {
namespace {
struct number { const char* name; uint64_t value; };
bool row(FILE* output, const char* builder, const char* tag,
         const number* fields, size_t count) noexcept {
  if (fprintf(output,"%s %s",tag,builder)<0) return false;
  for (size_t i=0;i<count;++i)
    if (fprintf(output," %s=%llu",fields[i].name,
                static_cast<unsigned long long>(fields[i].value))<0) return false;
  return fputc('\n',output)!=EOF;
}
}

bool write_merger_collect_all_rounds_response(FILE* output, const char* builder,
                                             const resident_merger_collect_rounds_report& r) noexcept {
  if (!output || !builder || !*builder || !r.count || r.count>4 ||
      !r.max_rounds || r.max_rounds>4 || !r.patience || r.patience>4 ||
      r.attempted_rounds>r.max_rounds || r.completed_rounds>r.attempted_rounds ||
      (r.attempted_rounds && r.last.count!=r.count)) return false;
  size_t name_size{};
  while (builder[name_size]) if (++name_size>63) return false;
  const auto& before=r.before; const auto& after=r.status; const auto& merge=r.merge;
  const number summary[]{
    {"builder_generation",after.handle.generation},{"sample_seed",r.sample_seed},
    {"start",r.start},{"count",r.count},{"radius",r.radius},{"pair_cap",r.pair_cap},
    {"max_rounds",r.max_rounds},{"patience",r.patience},
    {"attempted",r.attempted},{"completed",r.completed},{"cancelled",r.cancelled},
    {"problem",uint64_t(r.problem)},{"problem_offset",r.problem_offset},
    {"attempted_rounds",r.attempted_rounds},{"completed_rounds",r.completed_rounds},
    {"objective_observed",r.objective_observed},
    {"observed_pre_round_objective",r.observed_pre_round_objective},
    {"best_observed_objective",r.best_observed_objective},{"idle_rounds",r.idle_rounds},
    {"patience_triggered",r.patience_triggered},{"round_limit_reached",r.round_limit_reached},
    {"public_add_attempts",r.public_add_attempts},{"baseline_added",r.baseline_added},
    {"alternatives_added",r.alternatives_added},
    {"replay_batches_attempted",r.replay_batches_attempted},
    {"replay_batches_verified",r.replay_batches_verified},
    {"replay_batches_completed",r.replay_batches_completed},
    {"reserved_bytes",r.reserved_bytes},{"caller_report_bytes",r.caller_report_bytes},
    {"total_ns",r.total_ns},{"rounds_ns",r.rounds_ns},
    {"temporary_allocations",r.temporary_allocations},
    {"temporary_copy_bytes",r.temporary_tracked_copy_bytes},
    {"last_report_present",bool(r.attempted_rounds)},
    {"before_phase",uint64_t(before.phase)},{"before_nodes",before.nodes},{"before_edges",before.edges},
    {"after_phase",uint64_t(after.phase)},{"after_nodes",after.nodes},{"after_edges",after.edges},
    {"after_dirty",after.retained.dirty},{"after_intent_count",after.retained.intent_count},
    {"after_problem",uint64_t(after.problem)},{"after_problem_offset",after.problem_offset},
    {"cumulative_graphs_added",merge.graphs_added},{"cumulative_source_nodes",merge.source_nodes},
    {"cumulative_source_edges",merge.source_edges},{"cumulative_duplicate_nodes",merge.duplicate_nodes},
    {"cumulative_duplicate_edges",merge.duplicate_edges},{"cumulative_add_calls",merge.add_calls},
    {"cumulative_add_failures",merge.add_failures},
    {"cumulative_merge_current_bytes",after.merger.current_bytes},
    {"cumulative_merge_peak_bytes",after.merger.peak_bytes}
  };
  static_assert(sizeof(summary)/sizeof(*summary)==53);
  if (!row(output,builder,"merger_collect_all_rounds",summary,53)) return false;
  for (uint64_t k=0;k<r.attempted_rounds;++k) {
    const auto& t=r.rounds[k];
    const number trace[]{
      {"round",t.round},{"start",t.start},{"attempted",t.attempted},
      {"completed",t.completed},{"cancelled",t.cancelled},{"problem",uint64_t(t.problem)},
      {"problem_offset",t.problem_offset},{"objective_observed",t.objective_observed},
      {"observed_pre_round_objective",t.observed_pre_round_objective},
      {"best_observed_objective",t.best_observed_objective},{"idle_rounds",t.idle_rounds},
      {"public_add_attempts",t.public_add_attempts},{"baseline_added",t.baseline_added},
      {"alternatives_added",t.alternatives_added},{"pairs",t.pairs},{"scored_pairs",t.scored_pairs},
      {"query_count",t.query_count},{"ranked_moves",t.ranked_moves},
      {"reserved_bytes",t.reserved_bytes},{"total_ns",t.total_ns},
      {"temporary_allocations",t.temporary_allocations},
      {"temporary_copy_bytes",t.temporary_tracked_copy_bytes}
    };
    static_assert(sizeof(trace)/sizeof(*trace)==22);
    if (!row(output,builder,"merger_collect_all_round",trace,22)) return false;
  }
  // The nested serializer receives the ACTUAL LAST call, not a synthesized
  // aggregate. Its original tags/keys/order distinguish no new fake journals;
  // this suffix may describe a failed LAST after earlier public progress.
  return !r.attempted_rounds || write_merger_collect_all_response(output,builder,r.last);
}
}
