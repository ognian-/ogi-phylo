#pragma once

#include <ogi_phylo/graph.hpp>

namespace ogi_phylo::snapshot_detail {
class shared_genome_transfer;

// Private snapshot bridge, not a raw-handle adoption API. The caller assigns
// every node directly through one successful destination-bound transfer batch.
// Numeric validity is checked here; provenance follows that controlled path.
// Common structural validation is identical to public finalization, but known
// output-owned genomes are checked rather than reconstructed. The root must
// exactly match options.root_boundary, or reference when no seed is supplied.
// No session or source pointer survives the call. Failure leaves an unpublished destination
// to destroy before retrying, not a poisoned merge owner.
// The optional outlet reports attempted seed checks only, excluding structure.
bool finalize_shared_snapshot(graph&, const load_options&, const shared_genome_transfer&,
                              error&, uint64_t* seed_check_ns = nullptr) noexcept;
}  // namespace ogi_phylo::snapshot_detail
