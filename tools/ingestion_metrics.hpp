#pragma once

#include <ogi_phylo/merge.hpp>
#include <stdio.h>

namespace ogi_phylo {

// Shared ordinary-merge/SPR report. These are attempted cumulative ingestion
// observations, not aliases of successful add_ns or retained storage metrics.
inline void report_ingestion_metrics(FILE* out, const merge_metrics& m) noexcept {
  auto integer = [&](const char* key, uint64_t value) {
    fprintf(out, "%s\t%llu\n", key, (unsigned long long)value);
  };
  auto seconds = [&](const char* key, uint64_t value) {
    fprintf(out, "%s\t%.9f\n", key, double(value) / 1e9);
  };
#define INGEST_COUNT(field) integer("merge_" #field, m.field)
#define INGEST_SECONDS(field) seconds("merge_" #field "_seconds", m.field##_ns)
  INGEST_COUNT(add_calls); INGEST_COUNT(add_successes); INGEST_COUNT(add_failures);
  INGEST_SECONDS(add_attempt); INGEST_SECONDS(add_setup); INGEST_SECONDS(add_projection);
  INGEST_SECONDS(add_alternative); INGEST_SECONDS(add_samples); INGEST_SECONDS(add_ranks);
  INGEST_SECONDS(add_canonical); INGEST_SECONDS(add_edges); INGEST_SECONDS(add_cycle); INGEST_SECONDS(add_statistics);
  INGEST_COUNT(add_alternative_scanned_edges); INGEST_COUNT(add_alternative_checks); INGEST_COUNT(add_genome_intern_attempts);
  INGEST_COUNT(add_samples); INGEST_COUNT(add_generated_names); INGEST_COUNT(add_rank_builds); INGEST_COUNT(add_rank_reuses);
  INGEST_COUNT(add_canonical_nodes); INGEST_COUNT(add_clade_edges); INGEST_COUNT(add_edge_intern_attempts);
  INGEST_COUNT(add_cycle_checks); INGEST_COUNT(add_statistics_leaf_sets);
  INGEST_COUNT(add_leaf_reuse_hits); INGEST_COUNT(add_leaf_reuse_fallbacks);
  INGEST_COUNT(add_rank_sort_calls); INGEST_COUNT(add_rank_sort_failures); INGEST_COUNT(add_rank_sort_passes);
  INGEST_COUNT(add_rank_sort_comparisons); INGEST_COUNT(add_rank_sort_primary_writes); INGEST_COUNT(add_rank_sort_auxiliary_writes);
  INGEST_COUNT(add_rank_sort_copyback_writes); INGEST_COUNT(add_rank_sort_workspace_bytes);
  INGEST_COUNT(working_calls); INGEST_COUNT(working_successes); INGEST_COUNT(working_failures);
  INGEST_SECONDS(working_attempt); INGEST_SECONDS(working_validation);
  INGEST_COUNT(working_node_slot_scans); INGEST_COUNT(working_edge_slot_scans);
#undef INGEST_SECONDS
#undef INGEST_COUNT
  auto projection = [&](const char* prefix, const merge_add_projection_work& w) {
#define INGEST_WORK(field) fprintf(out, "%s_" #field "\t%llu\n", prefix, (unsigned long long)w.field)
    INGEST_WORK(edges); INGEST_WORK(mutation_records); INGEST_WORK(allele_values);
    INGEST_WORK(shared_updates); INGEST_WORK(copied_materializations); INGEST_WORK(copied_builds);
#undef INGEST_WORK
  };
  projection("merge_add_projection", m.add_projection_work);
  projection("merge_add_alternative", m.add_alternative_work);
  integer("merge_working_projection_branch_visits", m.working_projection_work.branch_visits);
  integer("merge_working_projection_leaf_visits", m.working_projection_work.leaf_visits);
  integer("merge_working_projection_shared_subtrees_skipped", m.working_projection_work.shared_subtrees_skipped);
  integer("merge_working_projection_shared_entries_skipped", m.working_projection_work.shared_entries_skipped);
}

}  // namespace ogi_phylo
