#pragma once

#include <ogi_phylo/graph.hpp>

namespace ogi_phylo {

class sampled_tree_view;

// Per-attempt observations, reset on entry. encoded_bytes counts ordinary
// stores of encoded wire bytes into the bounded staging buffer; bytes_written
// counts successful kernel writes, including partial writes before a failure.
// Neither is an owned graph/genome payload-copy count. tracked_copy_bytes is
// the writer budget's explicit note_copy delta (normally zero), NOT a claim
// that serialization avoids staging stores. write_calls includes failed and
// interrupted write syscalls. Work counts describe records reached/intended
// during an attempt and are complete only on success.
struct native_save_metrics {
  uint64_t nodes{}, edges{}, mutations{}, alleles{};
  uint64_t encoded_bytes{}, bytes_written{}, write_calls{};
  uint64_t buffer_bytes{}, scratch_charge_bytes{}, allocations{}, tracked_copy_bytes{};
  uint64_t total_ns{};
};

// Exclusive plain protobuf output. Serializes dense graph IDs, projected
// full sample alias lists in original order, edge payloads/weights and reference.
// Without a full list, the compatibility sample (or empty sample) is retained.
// This is not an archival conversion of MAT-only annotations/labels. The
// finalized graph remains untouched. A failure after creation can leave a new partial file.
// One fixed 65,536-byte private scratch buffer (plus its budget header) is
// acquired BEFORE exclusive creation and released on every return. No fsync or
// rename/transactional publication is implied. The writer budget must not be
// used concurrently by another operation.
// The current wire has no UA-genome field: an invalid actual root/handle is
// invalid_graph; a nonempty fixed-UA genome is unsupported. Both reject BEFORE
// writer allocation or file creation, with zero encoded/written/work counters
// (the measured overload still records total_ns). No rebasing is performed.
bool save_native(const graph&, const char* path, memory_budget&, error&) noexcept;
bool save_native(const graph&, const char* path, memory_budget&, error&, native_save_metrics&) noexcept;
// Same format and exclusive creation. Encoded and written bytes never exceed
// the supplied capacity, including on a failed or incomplete attempt.
bool save_native_bounded(const graph&, const char* path, uint64_t byte_limit,
                         memory_budget&, error&, native_save_metrics&) noexcept;
// Write a sibling temporary and publish the completed graph without replacing
// an existing destination. An unsuccessful save owns only its temporary.
bool save_native_bounded_atomic(const graph&, const char* path, uint64_t byte_limit,
                                memory_budget&, error&, native_save_metrics&) noexcept;
// Exact size of the ordinary encoding, with the same boundary and payload
// checks. No file, byte buffer or allocation is needed.
bool measure_native(const graph&, uint64_t byte_limit, uint64_t& bytes, error&) noexcept;

// Explicit owned-PAYLOAD export for callers that preserve a fixed UA boundary
// OUTSIDE the protobuf. The supplied nonnull owning store/handle must exactly
// match the actual UA genome by CONTENT, checked read-only BEFORE writer
// allocation or creation; missing/invalid/mismatching seeds are invalid_graph.
// The seed IS NOT SERIALIZED or retained. The caller must separately preserve
// it and supply it to load/finalize/validation on reload; the PB alone is NOT a
// complete fixed-boundary graph. Ordinary writer bytes/exclusive/partial-file
// semantics are unchanged. This is not an unchecked default-writer escape.
bool save_native_with_external_boundary(const graph&, root_genome_boundary,
                                       const char* path, memory_budget&, error&) noexcept;
bool save_native_with_external_boundary(const graph&, root_genome_boundary,
                                       const char* path, memory_budget&, error&, native_save_metrics&) noexcept;

// Explicit read-only projection output, byte-identical to saving its owned
// materialization. Requires a previously verified view with its finalized
// immutable source, payload/genome owners and budgets alive for the whole call.
// Borrows selected payload directly: no materialization, genome traversal or
// RNG. It retains full sample aliases as the owned writer does, while still
// omitting annotations and source provenance from this topology projection.
// Dense view node0 must map to the source's actual UA; its fixed boundary obeys
// the same pre-allocation guard, not an assumed empty/reference root.
bool save_native(const sampled_tree_view&, const char* path, memory_budget&, error&) noexcept;
bool save_native(const sampled_tree_view&, const char* path, memory_budget&, error&, native_save_metrics&) noexcept;

}  // namespace ogi_phylo
