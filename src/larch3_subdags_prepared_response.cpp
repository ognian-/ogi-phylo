#include "larch3_subdags_prepared_response.hpp"
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi/c_string_build.hpp>
#include <ogi/io/stdio_row.hpp>

namespace ogi_phylo::larch3 {
namespace {
struct number { const char* key; uint64_t value; };
bool label(const char* text) noexcept {
  if (!text || !*text) return false;
  const auto letter=[](unsigned char c) { return (c>='a'&&c<='z') || (c>='A'&&c<='Z') || c=='_'; };
  if (!letter(static_cast<unsigned char>(*text))) return false;
  for (size_t i=0;text[i];++i)
    if (i>=63 || (!letter(static_cast<unsigned char>(text[i])) && !(text[i]>='0'&&text[i]<='9'))) return false;
  return true;
}
bool row(FILE* out,const char* suffix,const char* name,const number* fields,size_t count) noexcept {
  char tag[41]{};
  const ogi::string_view fragments[]{{"merge_subdags_final_prepared",28},{suffix,strlen(suffix)}};
  if (!ogi::try_build_c_string(tag,sizeof(tag),fragments,2)) return false;
  ogi::io::stdio_row writer{out};
  if (!writer.begin(tag,name)) return false;
  for (size_t i=0;i<count;++i)
    if (!writer.u64(fields[i].key,fields[i].value)) return false;
  return writer.finish();
}
template<size_t N>
bool row(FILE* out,const char* suffix,const char* name,const number (&fields)[N]) noexcept {
  return row(out,suffix,name,fields,N);
}
}
bool write_subdags_final_prepared_response(FILE* out,const char* name,
    const resident_subdag_prepared_final_report& r) noexcept {
  const auto& c=r.common; const auto& s=r.subdags; const auto& f=s.common;
  if (!out || !label(name) || c.count<2 || c.count>4 ||
      !r.unique_preparations || r.unique_preparations>=c.count || r.unique_donors>r.unique_preparations) return false;
  const uint64_t count=c.count-1;
  for (size_t i=0;i<count;++i)
    if (r.input_to_preparation[i]>=r.unique_preparations) return false;
  for (size_t i=0;i<r.unique_preparations;++i)
    if (r.preparations[i].preparation.borrowed_donor && r.preparation_to_donor[i]>=r.unique_donors) return false;
  const number summary[]{
    {"count",count},{"input_count",c.count},{"added",c.added},{"published",c.published},
    {"unique_preparations",r.unique_preparations},{"unique_donors",r.unique_donors},{"shared_donors",r.unique_donors!=0},
    {"reserved_bytes",c.reserved_bytes},{"caller_report_bytes",r.caller_report_bytes},
    {"workers_requested",c.workers_requested},{"integration_workers",c.workers_used},
    {"preparation_started",r.batch.started},{"preparation_workers_used",r.batch.workers_used},
    {"preparation_submitted",r.batch.submitted},{"preparation_succeeded",r.batch.succeeded},
    {"preparation_aggregate_reserved_bytes",r.batch.aggregate_reserved_bytes},
    {"donor_preparation_started",r.donor_batch.started},{"donor_workers_used",r.donor_batch.workers_used},
    {"donor_submitted",r.donor_batch.submitted},{"donor_succeeded",r.donor_batch.succeeded},
    {"donor_aggregate_reserved_bytes",r.donor_batch.aggregate_reserved_bytes},
    {"preparation_source_current_bytes",r.source_current_bytes},{"preparation_donor_current_bytes",r.donor_current_bytes},
    {"preparation_controller_current_bytes",r.controller_current_bytes},
    {"snapshot_attempted",c.snapshot_attempted},{"snapshot_complete",c.snapshot_complete},
    {"validated",c.validated},{"cancelled",c.cancelled},
    {"output_nodes",c.output_nodes},{"output_edges",c.output_edges},{"output_mutations",c.output_mutations},{"output_alleles",c.output_alleles},
    {"stage_attempted",f.stage_attempted},{"staged",f.staged},{"attach_attempted",f.attach_attempted},{"attached",f.attached},
    {"final_prefix_nodes",f.final_prefix_nodes},{"unique_transfer_sources",s.unique_transfer_sources},
    {"merge_graphs_added",c.merge.graphs_added},{"merge_source_nodes",c.merge.source_nodes},{"merge_source_edges",c.merge.source_edges},
    {"merge_duplicate_nodes",c.merge.duplicate_nodes},{"merge_duplicate_edges",c.merge.duplicate_edges},
    {"merger_limit_bytes",c.merger.limit_bytes},{"merger_current_bytes",c.merger.current_bytes},{"merger_peak_bytes",c.merger.peak_bytes},
    {"merger_scratch_peak_bytes",c.merger.scratch_peak_bytes},{"merger_allocations",c.merger.allocations},{"merger_tracked_copy_bytes",c.merger.tracked_copy_bytes},
    {"controller_limit_bytes",r.controller.limit_bytes},{"controller_current_bytes",r.controller.current_bytes},{"controller_peak_bytes",r.controller.peak_bytes},
    {"controller_scratch_peak_bytes",r.controller.scratch_peak_bytes},{"controller_allocations",r.controller.allocations},{"controller_tracked_copy_bytes",r.controller.tracked_copy_bytes},
    {"output_limit_bytes",c.output.limit_bytes},{"output_current_bytes",c.output.current_bytes},{"output_peak_bytes",c.output.peak_bytes},
    {"output_scratch_peak_bytes",c.output.scratch_peak_bytes},{"output_allocations",c.output.allocations},{"output_tracked_copy_bytes",c.output.tracked_copy_bytes},
    {"initialize_ns",c.initialize_ns},{"validation_ns",c.validation_ns},{"total_ns",c.total_ns}
  };
  static_assert(sizeof(summary)/sizeof(*summary)==64);
  if (!row(out,"",name,summary)) return false;
  for (size_t i=0;i<c.count;++i) {
    const auto& input=c.inputs[i];
    const number fields[]{
      {"index",i},{"source_slot",input.source.slot},{"source_generation",input.source.generation},
      {"has_preparation",i!=0},{"preparation_index",i?r.input_to_preparation[i-1]:0},
      {"attempted",input.attempted},{"added",input.added},{"problem",uint64_t(input.problem)},
      {"problem_offset",input.problem_offset},{"add_ns",input.add_ns}
    };
    static_assert(sizeof(fields)/sizeof(*fields)==10);
    if (!row(out,"_input",name,fields)) return false;
  }
  for (size_t i=0;i<r.unique_donors;++i) {
    const auto& job=r.donors[i]; const auto& p=job.preparation; const auto& b=job.memory;
    const number fields[]{
      {"index",i},{"source_slot",job.source.slot},{"source_generation",job.source.generation},{"input_index",job.input_index},
      {"status",uint64_t(job.status)},{"attempted",p.attempted},{"prepared",p.prepared},{"cancelled",p.cancelled},
      {"kind",uint64_t(p.kind)},{"scope",uint64_t(p.scope)},{"source_nodes",p.source_nodes},{"source_edges",p.source_edges},
      {"validation_nodes",p.validation.nodes_checked},{"validation_edges",p.validation.edges_checked},
      {"projection_edges",p.projection_work.edges},{"projection_records",p.projection_work.mutation_records},{"projection_alleles",p.projection_work.allele_values},
      {"alternative_scanned_edges",p.alternative_scanned_edges},{"alternative_checks",p.alternative_checks},
      {"alternative_projection_edges",p.alternative_work.edges},{"alternative_projection_records",p.alternative_work.mutation_records},
      {"handle_payload_bytes",p.payload_bytes},{"validation_ns",p.validation_ns},{"projection_ns",p.projection_ns},
      {"alternative_ns",p.alternative_ns},{"total_ns",p.total_ns},{"problem",uint64_t(p.problem)},{"problem_offset",p.problem_offset},
      {"native_current_bytes",p.budget_current_bytes},{"native_peak_bytes",p.budget_peak_bytes},
      {"owner_limit_bytes",b.limit_bytes},{"owner_current_bytes",b.current_bytes},{"owner_peak_bytes",b.peak_bytes},
      {"owner_scratch_peak_bytes",b.scratch_peak_bytes},{"owner_allocations",b.allocations},{"owner_tracked_copy_bytes",b.tracked_copy_bytes}
    };
    static_assert(sizeof(fields)/sizeof(*fields)==36);
    if (!row(out,"_donor",name,fields)) return false;
  }
  for (size_t i=0;i<r.unique_preparations;++i) {
    const auto& job=r.preparations[i]; const auto& p=job.preparation; const auto& q=p.selection; const auto& b=job.memory;
    const number fields[]{
      {"index",i},{"source_slot",job.request.donor.slot},{"source_generation",job.request.donor.generation},
      {"input_index",job.input_index},{"source_edge",job.request.source_edge},{"donor_index",p.borrowed_donor?r.preparation_to_donor[i]:0},
      {"status",uint64_t(job.status)},{"attempted",p.attempted},{"prepared",p.prepared},{"cancelled",p.cancelled},
      {"kind",uint64_t(p.kind)},{"scope",uint64_t(p.scope)},{"borrowed_donor",p.borrowed_donor},
      {"borrowed_nodes",p.borrowed_nodes},{"borrowed_genome_current_bytes",p.borrowed_genome_current_bytes},
      {"source_nodes",p.source_nodes},{"source_edges",p.source_edges},{"selected_nodes",q.selected_nodes},
      {"selected_edges",q.selected_edges},{"selected_leaves",q.selected_leaves},{"boundary_entries",p.boundary_entries},
      {"source_validated",q.source_validated},{"selection_complete",q.selection_complete},
      {"validation_nodes",p.validation.nodes_checked},{"validation_edges",p.validation.edges_checked},
      {"projection_edges",p.projection_work.edges},{"projection_records",p.projection_work.mutation_records},
      {"alternative_checks",p.alternative_checks},{"selection_payload_bytes",p.selection_payload_bytes},
      {"structural_payload_bytes",p.structural_payload_bytes},{"structural_nodes",p.structural_nodes},
      {"structural_clade_edges",p.structural_clade_edges},{"structural_partition_entries",p.structural_partition_entries},
      {"structural_names",p.structural_names},{"structural_unique_names",p.structural_unique_names},
      {"validation_ns",p.validation_ns},{"projection_ns",p.projection_ns},{"selection_ns",q.selection_ns},
      {"structure_ns",p.structure_ns},{"total_ns",p.total_ns},{"problem",uint64_t(p.problem)},{"problem_offset",p.problem_offset},
      {"native_current_bytes",p.budget_current_bytes},{"native_peak_bytes",p.budget_peak_bytes},
      {"owner_limit_bytes",b.limit_bytes},{"owner_current_bytes",b.current_bytes},{"owner_peak_bytes",b.peak_bytes},
      {"owner_scratch_peak_bytes",b.scratch_peak_bytes},{"owner_allocations",b.allocations},{"owner_tracked_copy_bytes",b.tracked_copy_bytes}
    };
    static_assert(sizeof(fields)/sizeof(*fields)==50);
    if (!row(out,"_preparation",name,fields)) return false;
  }
  for (size_t i=0;i<count;++i) {
    const auto& stage=s.stages[i]; const auto& input=f.inputs[i];
    const number fields[]{
      {"index",i},{"preparation_index",r.input_to_preparation[i]},{"source_edge",stage.source_edge},
      {"source_parent",stage.source_parent},{"source_root",stage.source_root},{"selected_nodes",stage.selected_nodes},
      {"selected_edges",stage.selected_edges},{"selected_leaves",stage.selected_leaves},
      {"stage_attempted",input.stage_attempted},{"staged",input.staged},{"attach_attempted",input.attach_attempted},{"attached",input.attached},
      {"problem",uint64_t(input.problem)},{"problem_offset",input.problem_offset},{"stage_ns",input.stage_ns},{"attach_ns",input.attach_ns},
      {"boundary_entries",stage.boundary_entries},{"rank_map_bytes",stage.rank_map_bytes},
      {"transfer_roots",stage.transfer_roots},{"transfer_map_bytes",stage.transfer_map_bytes},{"transfer_ns",stage.transfer_ns},
      {"reused_transfer",stage.reused_transfer},{"transfer_branches",stage.transfer_branches},{"transfer_memo_hits",stage.transfer_memo_hits},
      {"transfer_zeroed_bytes",stage.transfer_zeroed_bytes},{"transfer_memo_copy_bytes",stage.transfer_memo_copy_bytes},
      {"structural_nodes",stage.structural_nodes},{"structural_partition_entries",stage.structural_partition_entries},
      {"leaf_transfer_map_bytes",stage.leaf_transfer_map_bytes},{"leaf_transfer_branches",stage.leaf_transfer_branches},
      {"leaf_transfer_memo_hits",stage.leaf_transfer_memo_hits},{"leaf_transfer_ns",stage.leaf_transfer_ns}
    };
    static_assert(sizeof(fields)/sizeof(*fields)==32);
    if (!row(out,"_stage",name,fields)) return false;
  }
  const auto& t=s.transfer;
  const number transfer[]{
    {"attempted",t.attempted},{"prepared",t.prepared},{"poisoned",t.poisoned},{"released",t.released},
    {"first_input",t.first_input},{"last_input",t.last_input},{"uses",t.uses},{"source_branches",t.source_branches},
    {"calls",t.calls},{"roots",t.roots},{"branches",t.branches},{"memo_hits",t.memo_hits},
    {"zeroed_bytes",t.zeroed_bytes},{"memo_copy_bytes",t.memo_copy_bytes},{"memo_grows",t.memo_grows},
    {"dense_promotions",t.dense_promotions},{"map_slots",t.map_slots},{"map_bytes",t.map_bytes},
    {"plan_ns",t.plan_ns},{"cleanup_ns",t.cleanup_ns}
  };
  static_assert(sizeof(transfer)/sizeof(*transfer)==20);
  return row(out,"_transfer",name,transfer);
}
}
