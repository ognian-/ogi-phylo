#pragma once

#include <ogi_phylo/merge.hpp>
#include <stdio.h>

namespace ogi_phylo {

// Keep the ordinary merge and SPR reports comparable. These are cumulative
// snapshot attempts, including failed work; payload plans are maxima instead.
// snapshot_output_genome_* describes the last successful destination only.
inline void report_snapshot_metrics(FILE* out, const merge_metrics& m) noexcept {
  auto integer = [&](const char* name, uint64_t value) {
    fprintf(out, "%s\t%llu\n", name, (unsigned long long)value);
  };
  auto seconds = [&](const char* name, uint64_t value) {
    fprintf(out, "%s\t%.9f\n", name, double(value) / 1e9);
  };
  auto work = [&](const char* prefix, const genome_work& value) {
    fprintf(out, "%s_genome_branch_visits\t%llu\n%s_genome_leaf_visits\t%llu\n"
        "%s_genome_shared_subtrees_skipped\t%llu\n%s_genome_shared_entries_skipped\t%llu\n",
        prefix, (unsigned long long)value.branch_visits, prefix, (unsigned long long)value.leaf_visits,
        prefix, (unsigned long long)value.shared_subtrees_skipped,
        prefix, (unsigned long long)value.shared_entries_skipped);
  };
  integer("snapshot_calls", m.snapshot_calls);
  integer("snapshot_failures", m.snapshot_failures);
  seconds("snapshot_key_seconds", m.snapshot_key_ns);
  seconds("snapshot_order_seconds", m.snapshot_order_ns);
  seconds("snapshot_clade_seconds", m.snapshot_clade_ns);
  seconds("snapshot_edge_sort_seconds", m.snapshot_edge_sort_ns);
  seconds("snapshot_mutation_count_seconds", m.snapshot_mutation_count_ns);
  seconds("snapshot_emit_seconds", m.snapshot_emit_ns);
  seconds("snapshot_mutation_write_seconds", m.snapshot_mutation_write_ns);
  integer("snapshot_leaf_placements", m.snapshot_leaf_placements);
  integer("snapshot_internal_nodes", m.snapshot_internal_nodes);
  integer("snapshot_sort_calls", m.snapshot_sort_calls);
  integer("snapshot_sort_passes", m.snapshot_sort_passes);
  integer("snapshot_sort_comparisons", m.snapshot_sort_comparisons);
  integer("snapshot_sort_primary_writes", m.snapshot_sort_primary_writes);
  integer("snapshot_sort_auxiliary_writes", m.snapshot_sort_auxiliary_writes);
  integer("snapshot_sort_copyback_writes", m.snapshot_sort_copyback_writes);
  integer("snapshot_sort_workspace_bytes", m.snapshot_sort_workspace_bytes);
  integer("snapshot_transfer_calls", m.snapshot_transfer_calls);
  integer("snapshot_transfer_failures", m.snapshot_transfer_failures);
  integer("snapshot_transfer_roots", m.snapshot_transfer_roots);
  integer("snapshot_transfer_source_branches", m.snapshot_transfer_source_branches);
  integer("snapshot_transfer_map_slots", m.snapshot_transfer_map_slots);
  integer("snapshot_transfer_map_bytes", m.snapshot_transfer_map_bytes);
  integer("snapshot_transfer_zeroed_bytes", m.snapshot_transfer_zeroed_bytes);
  integer("snapshot_transfer_branches", m.snapshot_transfer_branches);
  integer("snapshot_transfer_memo_hits", m.snapshot_transfer_memo_hits);
  integer("snapshot_transfer_intern_attempts", m.snapshot_transfer_intern_attempts);
  integer("snapshot_transfer_intern_hits", m.snapshot_transfer_intern_hits);
  integer("snapshot_transfer_new_branches", m.snapshot_transfer_new_branches);
  seconds("snapshot_transfer_seconds", m.snapshot_transfer_ns);
  seconds("snapshot_transfer_plan_seconds", m.snapshot_transfer_plan_ns);
  seconds("snapshot_seed_check_seconds", m.snapshot_seed_check_ns);
  integer("snapshot_output_genome_branches", m.snapshot_output_genome_branches);
  integer("snapshot_output_genome_branch_bytes", m.snapshot_output_genome_branch_bytes);
  integer("snapshot_output_genome_index_bytes", m.snapshot_output_genome_index_bytes);
  integer("snapshot_genome_identity_comparisons", m.snapshot_genome_identity_comparisons);
  integer("snapshot_genome_cached_comparisons", m.snapshot_genome_cached_comparisons);
  integer("snapshot_genome_direct_comparisons", m.snapshot_genome_direct_comparisons);
  integer("snapshot_partition_identity_comparisons", m.snapshot_partition_identity_comparisons);
  integer("snapshot_partition_cached_comparisons", m.snapshot_partition_cached_comparisons);
  integer("snapshot_partition_direct_comparisons", m.snapshot_partition_direct_comparisons);
  integer("snapshot_genome_key_references", m.snapshot_genome_key_references);
  integer("snapshot_genome_key_eligible_references", m.snapshot_genome_key_eligible_references);
  integer("snapshot_genome_key_candidate_keys", m.snapshot_genome_key_candidate_keys);
  integer("snapshot_genome_key_candidate_references", m.snapshot_genome_key_candidate_references);
  integer("snapshot_genome_key_coverage_rejections", m.snapshot_genome_key_coverage_rejections);
  integer("snapshot_genome_key_selected_keys", m.snapshot_genome_key_selected_keys);
  integer("snapshot_genome_key_selected_references", m.snapshot_genome_key_selected_references);
  integer("snapshot_genome_key_comparisons", m.snapshot_genome_key_comparisons);
  integer("snapshot_partition_key_references", m.snapshot_partition_key_references);
  integer("snapshot_partition_key_eligible_references", m.snapshot_partition_key_eligible_references);
  integer("snapshot_partition_key_candidate_keys", m.snapshot_partition_key_candidate_keys);
  integer("snapshot_partition_key_candidate_references", m.snapshot_partition_key_candidate_references);
  integer("snapshot_partition_key_coverage_rejections", m.snapshot_partition_key_coverage_rejections);
  integer("snapshot_partition_key_selected_keys", m.snapshot_partition_key_selected_keys);
  integer("snapshot_partition_key_selected_references", m.snapshot_partition_key_selected_references);
  integer("snapshot_partition_key_comparisons", m.snapshot_partition_key_comparisons);
  integer("snapshot_key_plan_bytes", m.snapshot_key_plan_bytes);
  integer("snapshot_clade_searches", m.snapshot_clade_searches);
  integer("snapshot_clade_probes", m.snapshot_clade_probes);
  integer("snapshot_mutation_count_edges", m.snapshot_mutation_count_edges);
  integer("snapshot_mutation_write_edges", m.snapshot_mutation_write_edges);
  integer("snapshot_mutation_count", m.snapshot_mutation_count);
  integer("snapshot_mutation_write", m.snapshot_mutation_write);
  work("snapshot_key", m.snapshot_key_work);
  work("snapshot_order", m.snapshot_order_work);
  work("snapshot_mutation_count", m.snapshot_mutation_count_work);
  work("snapshot_mutation_write", m.snapshot_mutation_write_work);
}

}  // namespace ogi_phylo
