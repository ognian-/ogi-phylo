#pragma once

#include <ogi_phylo/working_fitch.hpp>

namespace ogi_phylo::working_fitch_detail {struct sparse_publication_view;}

namespace ogi_phylo::spr_publication_detail {
struct metrics {
  // Shared output shapes only: DP/journal/source-score fields remain zero
  // (unused). mutations/alleles include preserved terminal observations and
  // need not equal score; no-op records carry no edge objective cost.
  fitch_metrics assignment{};
  fitch_validation_metrics verification{};
  uint64_t work{},support_records{},assignment_records{},parent_lookups{};
  uint64_t source_terminal_records{},source_terminal_alleles{},verified_records{};
  uint64_t copied_bytes{},prepare_ns{},verify_ns{},total_ns{};
  bool attempted{},completed{},cancelled{};
};
// The existing ordinary numerical index selects concrete source states. Admit
// only actual A/C/G/T references and singleton allele unions, never normalize
// broader observations. Duplicate identical alleles remain intact in output.
bool admit_source(const graph&,error&,ogi::stop_token={}) noexcept;

// Synchronous current-index borrow; all worker/view users have joined. Both
// providers and the working tree survive this call. No index mutation occurs.
// Output is fresh/independently owned; partial failure is destroy-only. The
// private scratch budget differs from SOURCE/WORK/output. Preserve source leaf
// genomes and every original terminal record, including no-op observations;
// their count is separate from the exact scored parent/child changes.
// Copied source node IDs remain intact; new nodes use checked sequential IDs
// above every original nonnegative source ID (or zero when all are negative).
// max_work meters explicit helper loops. Existing bounded finalization and
// semantic validation are synchronous host phases, checked before/after.
bool publish(const working_tree&,const working_fitch_detail::sparse_publication_view&,
             graph&,const load_options&,memory_budget& scratch,uint64_t max_work,
             metrics&,error&,ogi::stop_token={}) noexcept;
}
