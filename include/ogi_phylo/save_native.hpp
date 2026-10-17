#pragma once

#include <ogi_phylo/graph.hpp>

namespace ogi_phylo {

// Exclusive plain protobuf output. Serializes dense graph IDs, projected
// primary sample identities, edge payloads/weights and reference. Not an
// archival conversion of MAT-only annotations/labels. The finalized graph
// remains untouched. A failure after creation can leave a new partial file.
bool save_native(const graph&, const char* path, memory_budget&, error&) noexcept;

}  // namespace ogi_phylo
