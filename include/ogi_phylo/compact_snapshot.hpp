#pragma once

#include <ogi_phylo/spr.hpp>

namespace ogi_phylo {

struct compact_snapshot_metrics {
  uint64_t nodes{}, edges{}, mutations{}, strings{}, samples{}, annotations{};
  // Explicit remap payload scales with this owner's stable fragment IDs,
  // including tombstones, never source nodes or retained genome history.
  // Tracked copies are retained string bytes plus sample/annotation text_ref
  // tables, matching existing snapshot ledgers; synthesized records are not
  // counted as copies and this is not a count of every ordinary CPU store.
  uint64_t remap_bytes{}, payload_copied_bytes{};
  uint64_t count_edges{}, write_edges{};
  genome_work count_work{}, write_work{};
  uint64_t plan_ns{}, count_ns{}, emit_ns{}, write_ns{}, finalize_ns{}, total_ns{};
};

// Additive, independently owned publication. Copy the original reference and
// only active original-node text/sample/annotation payloads; synthetic UA and
// grafts have no payload. Working IDs remain source_id provenance. Canonical
// mutations are rebuilt from exact endpoint states, then ordinary finalization
// reconstructs requested copied/shared genomes locally. No full-source table,
// shared-history transfer map, full-source genome copy or source query write is used.
// The fixed boundary is latched by the working owner; requested.root_boundary
// cannot reseed it. Source must survive this call, not the resulting output.
// Output must be fresh; its budget may equal the working budget but not the
// borrowed source budget. Failed partial outputs are destroy-only. Explicit
// remap scratch is released before finalization and on every failure.
bool snapshot_working_tree_compact(const working_tree&, graph&, const load_options&,
                                   compact_snapshot_metrics&, error&) noexcept;

}  // namespace ogi_phylo
