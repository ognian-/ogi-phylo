#include "larch3_collect_all_response.hpp"
#include <ogi_phylo/larch3.hpp>

namespace ogi_phylo::larch3 {
namespace {
struct number { const char* name; uint64_t value; };
bool row(FILE* output, const char* tag, const char* builder,
         const number* fields, size_t count) noexcept {
  if (fprintf(output,"%s %s",tag,builder)<0) return false;
  for (size_t i=0;i<count;++i)
    if (fprintf(output," %s=%llu",fields[i].name,
                static_cast<unsigned long long>(fields[i].value))<0) return false;
  return fputc('\n',output)!=EOF;
}
bool baseline(FILE* output, const char* builder, uint64_t index, uint64_t id,
              const resident_feedback_assignment& a) noexcept {
  const number fields[]{
    {"index",index},{"id",id},{"attempted",a.attempted},{"verified",a.verified},
    {"add_attempted",a.add_attempted},{"added",a.added},{"status",uint64_t(a.status)},
    {"problem",uint64_t(a.problem)},{"problem_offset",a.problem_offset},
    {"nodes",a.nodes},{"edges",a.edges},{"mutations",a.mutations},{"alleles",a.alleles},
    {"compact_mutations",a.compact_mutations},{"score",a.score},{"ua_score",a.ua_score},
    {"assignment_ns",a.assignment_ns},{"add_ns",a.add_ns}
  };
  static_assert(sizeof(fields)/sizeof(*fields)==18);
  return row(output,"merger_collect_all_baseline",builder,fields,18);
}
}

bool write_merger_collect_all_response(FILE* output, const char* builder,
                                      const resident_merger_collect_all_report& r) noexcept {
  if (!output || !builder || !*builder || !r.count || r.count>4) return false;
  size_t name_size{};
  while (builder[name_size]) if (++name_size>63) return false;
  const auto& before=r.before; const auto& after=r.status; const auto& merge=r.merge;
  const auto& p=r.phase; const auto& source=r.source_budget; const auto& controller=r.controller;
  const number summary[]{
    {"builder_generation",after.handle.generation},{"sample_seed",r.sample_seed},
    {"start",r.start},{"count",r.count},{"radius",r.radius},{"pair_cap",r.pair_cap},
    {"attempted",r.attempted},{"completed",r.completed},{"cancelled",r.cancelled},
    {"problem",uint64_t(r.problem)},{"problem_offset",r.problem_offset},{"total_ns",r.total_ns},
    {"reserved_bytes",r.reserved_bytes},{"caller_report_bytes",r.caller_report_bytes},
    {"baseline_added",r.baseline_added},{"alternatives_added",r.alternatives_added},
    {"replay_batches_attempted",r.replay_batches_attempted},{"replay_batches_verified",r.replay_batches_verified},
    {"replay_batches_completed",r.replay_batches_completed},{"before_phase",uint64_t(before.phase)},
    {"before_nodes",before.nodes},{"before_edges",before.edges},{"after_phase",uint64_t(after.phase)},
    {"after_nodes",after.nodes},{"after_edges",after.edges},{"after_dirty",after.retained.dirty},
    {"after_intent_count",after.retained.intent_count},{"after_problem",uint64_t(after.problem)},
    {"after_problem_offset",after.problem_offset},{"cumulative_graphs_added",merge.graphs_added},
    {"cumulative_source_nodes",merge.source_nodes},{"cumulative_source_edges",merge.source_edges},
    {"cumulative_duplicate_nodes",merge.duplicate_nodes},{"cumulative_duplicate_edges",merge.duplicate_edges},
    {"cumulative_add_calls",merge.add_calls},{"cumulative_add_failures",merge.add_failures},
    {"source_current_bytes",source.current_bytes},{"source_limit_bytes",source.limit_bytes},
    {"source_peak_bytes",source.peak_bytes},{"source_allocations",source.allocations},
    {"source_copy_bytes",source.tracked_copy_bytes},{"controller_current_bytes",controller.current_bytes},
    {"controller_limit_bytes",controller.limit_bytes},{"controller_peak_bytes",controller.peak_bytes},
    {"controller_allocations",controller.allocations},{"controller_copy_bytes",controller.tracked_copy_bytes},
    {"cumulative_merge_current_bytes",after.merger.current_bytes},{"cumulative_merge_peak_bytes",after.merger.peak_bytes},
    {"initial_source_nodes",r.initial.nodes},{"initial_source_edges",r.initial.edges},
    {"initial_source_mutations",r.initial.mutations},{"minimum_mutations",p.preparation.minimum_mutations}
  };
  // max_moves==0 means NOT APPLICABLE in this copied ALL phase, never K=0
  // truncation. Publication observations are LAST batch, not replay totals.
  const number phase[]{
    {"max_moves",p.max_moves},{"runtime_workers_requested",p.runtime.workers_requested},
    {"runtime_workers_used",p.runtime.workers_used},{"prepare_ns",p.prepare_ns},
    {"source_prepare_ns",p.source_prepare_ns},{"sampling_ns",p.sampling_ns},{"total_ns",p.total_ns},
    {"search_started",p.search.started},{"search_workers_requested",p.search.workers_requested},
    {"search_workers_used",p.search.workers_used},{"search_submitted",p.search.submitted},
    {"search_succeeded",p.search.succeeded},{"search_failed",p.search.failed},
    {"search_cancelled",p.search.cancelled},{"search_reserved_bytes",p.search.aggregate_reserved_bytes},
    {"search_total_ns",p.search.total_ns},{"search_source_current_bytes",p.search_source_current_bytes},
    {"search_controller_current_bytes",p.search_controller_current_bytes},
    {"baseline_started",r.baseline_batch.started},{"baseline_workers_requested",r.baseline_batch.workers_requested},
    {"baseline_workers_used",r.baseline_batch.workers_used},{"baseline_submitted",r.baseline_batch.submitted},
    {"baseline_succeeded",r.baseline_batch.succeeded},{"baseline_failed",r.baseline_batch.failed},
    {"baseline_cancelled",r.baseline_batch.cancelled},{"baseline_reserved_bytes",r.baseline_batch.aggregate_reserved_bytes},
    {"baseline_total_ns",r.baseline_batch.total_ns},{"baseline_source_current_bytes",r.baseline_source_current_bytes},
    {"baseline_controller_current_bytes",r.baseline_controller_current_bytes},
    {"last_publication_started",p.publication.started},{"last_publication_submitted",p.publication.submitted},
    {"last_publication_succeeded",p.publication.succeeded},{"last_publication_failed",p.publication.failed},
    {"last_publication_cancelled",p.publication.cancelled},{"last_publication_total_ns",p.publication.total_ns},
    {"publication_source_current_bytes",p.publication_source_current_bytes},
    {"publication_controller_current_bytes",p.publication_controller_current_bytes}
  };
  static_assert(sizeof(summary)/sizeof(*summary)==52);
  static_assert(sizeof(phase)/sizeof(*phase)==37);
  if (!row(output,"merger_collect_all",builder,summary,52) ||
      !row(output,"merger_collect_all_phase",builder,phase,37)) return false;
  for (size_t i=0;i<r.count;++i) {
    const auto& j=p.jobs[i]; const auto& s=j.search; const auto& w=j.working;
    const auto& working=r.working[i]; const auto& assigned=r.assigned[i];
    const number job[]{
      {"index",i},{"id",j.id},{"initialized",j.initialized},{"status",uint64_t(j.status)},
      {"search_status",uint64_t(j.search_status)},{"publication_status",uint64_t(j.publication_status)},
      {"problem",uint64_t(j.problem)},{"problem_offset",j.problem_offset},{"native_attempted",s.attempted},
      {"baseline_scored",s.baseline_scored},{"complete",s.complete},{"incomplete",s.incomplete},
      {"native_cancelled",s.cancelled},{"baseline_score",s.baseline_score},{"baseline_ua_score",s.baseline_ua_score},
      {"pairs",s.pairs},{"invalid_pairs",s.invalid_pairs},{"scored_pairs",s.scored_pairs},
      {"profitable_pairs",s.profitable_pairs},{"ties",s.ties},{"worse",s.worse},{"query_count",s.query_count},
      {"selected_moves",s.ranked_moves},{"alternatives_added",r.alternatives_added_per_row[i]},
      {"working_attempted",w.attempted},{"working_trial_started",w.trial_started},
      {"working_trial_committed",w.trial_committed},{"working_trial_rolled_back",w.trial_rolled_back},
      {"working_node_slots",w.node_slots},{"working_edge_slots",w.edge_slots},
      {"working_current_bytes",working.current_bytes},{"working_limit_bytes",working.limit_bytes},
      {"working_peak_bytes",working.peak_bytes},{"working_allocations",working.allocations},
      {"working_copy_bytes",working.tracked_copy_bytes},{"assigned_current_bytes",assigned.current_bytes},
      {"assigned_limit_bytes",assigned.limit_bytes},{"assigned_peak_bytes",assigned.peak_bytes},
      {"assigned_allocations",assigned.allocations},{"assigned_copy_bytes",assigned.tracked_copy_bytes},
      {"last_reassignment_score",j.reassignment.score},{"last_reassignment_ua_score",j.reassignment.ua_score},
      {"last_validation_score",j.validation.score},{"last_validation_ua_score",j.validation.ua_score},
      {"prepare_ns",j.prepare_ns},{"search_ns",j.search_ns},{"last_publication_ns",j.publication_ns},
      {"native_total_ns",s.total_ns}
    };
    static_assert(sizeof(job)/sizeof(*job)==48);
    if (!row(output,"merger_collect_all_job",builder,job,48)) return false;
  }
  for (size_t i=0;i<r.count;++i)
    if (!baseline(output,builder,i,p.jobs[i].id,r.baseline[i])) return false;
  if (!r.replay_batches_attempted) return true;
  const auto& last=r.last; const auto& batch=last.batch;
  const number replay[]{
    {"ordinal",last.rank},{"eligible",last.eligible},{"added",last.added},
    {"assignment_started",batch.started},{"assignment_workers_requested",batch.workers_requested},
    {"assignment_workers_used",batch.workers_used},{"assignment_submitted",batch.submitted},
    {"assignment_succeeded",batch.succeeded},{"assignment_failed",batch.failed},
    {"assignment_cancelled",batch.cancelled},{"assignment_reserved_bytes",batch.aggregate_reserved_bytes},
    {"assignment_total_ns",batch.total_ns},{"source_current_bytes",last.source_current_bytes},
    {"controller_current_bytes",last.controller_current_bytes}
  };
  static_assert(sizeof(replay)/sizeof(*replay)==14);
  if (!row(output,"merger_collect_all_last",builder,replay,14)) return false;
  for (size_t i=0;i<r.count;++i) {
    const auto& j=last.jobs[i]; if (!j.eligible) continue;
    const auto& selected=j.selected; const auto& a=j.assignment;
    const number move[]{
      {"ordinal",last.rank},{"index",i},{"id",p.jobs[i].id},{"eligible",j.eligible},
      {"begun",j.begun},{"rolled_back",j.rolled_back},{"candidate_index",selected.candidate_index},
      {"src",selected.src},{"dst",selected.dst},{"lca",selected.lca},
      {"selected_score",selected.score},{"selected_ua_score",selected.ua_score},
      {"problem",uint64_t(j.problem)},{"problem_offset",j.problem_offset},
      {"begin_ns",j.begin_ns},{"rollback_ns",j.rollback_ns},{"assignment_attempted",a.attempted},
      {"verified",a.verified},{"add_attempted",a.add_attempted},{"added",a.added},
      {"assignment_status",uint64_t(a.status)},{"assignment_problem",uint64_t(a.problem)},
      {"assignment_problem_offset",a.problem_offset},{"nodes",a.nodes},{"edges",a.edges},
      {"mutations",a.mutations},{"alleles",a.alleles},{"compact_mutations",a.compact_mutations},
      {"score",a.score},{"ua_score",a.ua_score},{"assignment_ns",a.assignment_ns},{"add_ns",a.add_ns}
    };
    static_assert(sizeof(move)/sizeof(*move)==32);
    if (!row(output,"merger_collect_all_last_move",builder,move,32)) return false;
  }
  return true;
}
}
