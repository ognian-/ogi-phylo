#include "larch3_trim_response.hpp"
#include <ogi_phylo/larch3_workspace.hpp>

namespace ogi_phylo::larch3 {
namespace {
struct number { const char* name; uint64_t value; };
bool valid_label(const char* text) noexcept {
  if (!text || !*text) return false;
  const auto letter = [](unsigned char c) { return (c>='a' && c<='z') || (c>='A' && c<='Z') || c=='_'; };
  if (!letter(static_cast<unsigned char>(*text))) return false;
  for (size_t i=0;text[i];++i)
    if (i>=63 || (!letter(static_cast<unsigned char>(text[i])) && !(text[i]>='0' && text[i]<='9'))) return false;
  return true;
}
bool fields(FILE* output, const number* values, size_t count) noexcept {
  for (size_t i=0;i<count;++i)
    if (fprintf(output," %s=%llu",values[i].name,static_cast<unsigned long long>(values[i].value))<0) return false;
  return fputc('\n',output)!=EOF;
}
bool row(FILE* output, const char* tag, const char* destination, const number* values, size_t count) noexcept {
  return fprintf(output,"%s %s",tag,destination)>=0 && fields(output,values,count);
}
}

bool write_merger_publish_trimmed_response(FILE* output, const char* destination, const char* builder,
    const resident_merger_trimmed_publish_report& r) noexcept {
  if (!output || !valid_label(destination) || !valid_label(builder)) return false;
  char result[48]{"none"};
  if (r.published) snprintf(result,sizeof(result),"%u:%llu",r.result.slot,
    static_cast<unsigned long long>(r.result.generation));
  const auto& reconciliation=r.reconciliation;
  const number summary[]{
    {"builder_generation",r.status.handle.generation},{"phase",uint64_t(r.status.phase)},
    {"published",r.published},{"cancelled",r.cancelled},{"problem",uint64_t(r.problem)},
    {"problem_offset",r.problem_offset},{"reserved_bytes",r.reserved_bytes},{"total_ns",r.total_ns},
    {"output_nodes",r.output_nodes},{"output_edges",r.output_edges},
    {"output_mutations",r.output_mutations},{"output_alleles",r.output_alleles},
    {"retained_dirty",r.status.retained.dirty},{"retained_intents",r.status.retained.intent_count},
    {"reconcile_attempted",reconciliation.attempted},{"waiting",reconciliation.waiting},
    {"ready",reconciliation.ready},{"processed_intents",reconciliation.processed_intents},
    {"context_attachments",reconciliation.work.context_attachments},
    {"cumulative_graphs_added",r.merge.graphs_added},{"cumulative_source_nodes",r.merge.source_nodes},
    {"cumulative_source_edges",r.merge.source_edges},{"cumulative_snapshot_calls",r.merge.snapshot_calls},
    {"cumulative_snapshot_failures",r.merge.snapshot_failures}
  };
  static_assert(sizeof(summary)/sizeof(*summary)==24);
  if (fprintf(output,"merger_publish_trimmed %s builder=%s result=%s",destination,builder,result)<0 ||
      !fields(output,summary,24)) return false;
  const auto& source=r.snapshot;
  const number snapshot[]{
    {"attempted",source.attempted},{"complete",source.complete},{"validated",source.validated},
    {"nodes",source.nodes},{"edges",source.edges},{"mutations",source.mutations},{"alleles",source.alleles},
    {"snapshot_ns",source.snapshot_ns},{"validation_ns",source.validation_ns},
    {"snapshot_plan_attempted",source.plan.attempted},{"snapshot_plan_hit",source.plan.hit},
    {"snapshot_plan_built",source.plan.built}
  };
  static_assert(sizeof(snapshot)/sizeof(*snapshot)==12);
  if (!row(output,"merger_publish_trimmed_source",destination,snapshot,12)) return false;
  const auto& p=r.preparation;
  const number preparation[]{
    {"attempted",p.attempted},{"prepared",p.prepared},{"cancelled",p.cancelled},
    {"minimum_mutations",p.minimum_mutations},{"policy",uint64_t(p.policy)},
    {"dp_nodes",p.dp_nodes},{"dp_edges",p.dp_edges},{"dp_clades",p.dp_clades},
    {"payload_bytes",p.payload_bytes},{"validation_ns",p.validation_ns},{"dp_ns",p.dp_ns},
    {"total_ns",p.total_ns},{"problem",uint64_t(p.problem)},{"problem_offset",p.problem_offset}
  };
  static_assert(sizeof(preparation)/sizeof(*preparation)==14);
  if (!row(output,"merger_publish_trimmed_plan",destination,preparation,14)) return false;
  const auto& t=r.trim;
  const number trim[]{
    {"attempted",t.attempted},{"complete",t.complete},{"cancelled",t.cancelled},
    {"minimum_mutations",t.minimum_mutations},{"nodes",t.projection.selected_nodes},
    {"edges",t.projection.selected_edges},{"mutations",t.projection.selected_mutations},
    {"alleles",t.projection.selected_alleles},{"source_edges_examined",t.projection.source_edges_examined},
    {"payload_copied_bytes",t.projection.payload_copied_bytes},{"workspace_bytes",t.projection.workspace_bytes},
    {"total_ns",t.total_ns},{"problem",uint64_t(t.problem)},{"problem_offset",t.problem_offset}
  };
  static_assert(sizeof(trim)/sizeof(*trim)==14);
  if (!row(output,"merger_publish_trimmed_trim",destination,trim,14)) return false;
  const auto& v=r.verification;
  const number verification[]{
    {"attempted",v.attempted},{"complete",v.complete},{"cancelled",v.cancelled},
    {"minimum_mutations",v.minimum_mutations},{"nodes",v.validation.nodes},{"edges",v.validation.edges},
    {"source_edges_examined",v.source_edges_examined},{"workspace_bytes",v.workspace_bytes},
    {"total_ns",v.total_ns},{"problem",uint64_t(v.problem)},{"problem_offset",v.problem_offset}
  };
  static_assert(sizeof(verification)/sizeof(*verification)==11);
  if (!row(output,"merger_publish_trimmed_verify",destination,verification,11)) return false;
  const number budgets[]{
    {"source_limit_bytes",r.source.limit_bytes},{"source_current_bytes",r.source.current_bytes},
    {"source_peak_bytes",r.source.peak_bytes},{"source_scratch_peak_bytes",r.source.scratch_peak_bytes},
    {"source_allocation_count",r.source.allocations},{"source_tracked_copy_bytes",r.source.tracked_copy_bytes},
    {"controller_limit_bytes",r.controller.limit_bytes},{"controller_current_bytes",r.controller.current_bytes},
    {"controller_peak_bytes",r.controller.peak_bytes},{"controller_scratch_peak_bytes",r.controller.scratch_peak_bytes},
    {"controller_allocation_count",r.controller.allocations},{"controller_tracked_copy_bytes",r.controller.tracked_copy_bytes},
    {"score_limit_bytes",r.score.limit_bytes},{"score_current_bytes",r.score.current_bytes},
    {"score_peak_bytes",r.score.peak_bytes},{"score_scratch_peak_bytes",r.score.scratch_peak_bytes},
    {"score_allocation_count",r.score.allocations},{"score_tracked_copy_bytes",r.score.tracked_copy_bytes},
    {"output_limit_bytes",r.output.limit_bytes},{"output_current_bytes",r.output.current_bytes},
    {"output_peak_bytes",r.output.peak_bytes},{"output_scratch_peak_bytes",r.output.scratch_peak_bytes},
    {"output_allocation_count",r.output.allocations},{"output_tracked_copy_bytes",r.output.tracked_copy_bytes}
  };
  static_assert(sizeof(budgets)/sizeof(*budgets)==24);
  return row(output,"merger_publish_trimmed_budget",destination,budgets,24);
}
}
