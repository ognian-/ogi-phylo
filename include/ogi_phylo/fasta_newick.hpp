#pragma once

#include <ogi_phylo/graph.hpp>

namespace ogi_phylo {

// Per-attempt observations, reset on entry. Counts describe the parsed/planned
// prefix and are complete only on success. workspace_bytes is maximum retained
// parser/index/reference payload, excluding allocation headers, growth overlap
// and finalizer scratch; the supplied budget records their actual owner peaks.
// finalize_ns includes exact semantic validation after graph finalization.
struct fasta_newick_metrics {
  uint64_t records{}, leaves{}, sites{}, nodes{}, edges{}, mutations{};
  uint64_t workspace_bytes{}, parse_ns{}, build_ns{}, finalize_ns{}, total_ns{};
};

// Build an independently owned, finalized TREE from borrowed aligned FASTA,
// Newick topology and an explicit one-record FASTA or raw reference sequence.
// Inputs remain immutable/alive during this synchronous call only. No full
// alignment matrix is copied. The destination must be fresh; as with the other
// loaders, destroy partial output after any admitted allocation failure.
//
// FASTA names are full headers with leading/trailing space/tab removed; interior
// spaces/high bytes remain exact. Decoded Newick LEAF names must form a nonempty,
// duplicate-free bijection with these names. All names reject ASCII controls.
// Newick internal labels (including empty) and child/clade order are preserved.
// Branch lengths are syntax only: every initial objective weight is positive0.
// graph.newick is empty; this does not archive the original input spelling.
//
// LF/CRLF, multiline sequences, EOF without newline and lowercase ACGT are
// accepted. Space/tab in sequence lines is ignored. Every sequence must have
// the same nonzero reference width, at most INT32_MAX. N/IUPAC/gaps and any other
// non-ACGT base reject explicitly: concrete genome/Fitch storage does not encode
// uncertain leaf observations. Missing records never imply reference sequence.
// max_record_bytes bounds each raw FASTA record, raw reference and Newick input.
//
// Only ordinary reference-UA load options are accepted. Initial UA/inner states
// equal reference; leaf edges contain exact reference differences. Use existing
// tree_fitch assignment/verification to choose optimal ancestors in a separate
// owned output. Reference FASTA headers become reference_id; raw references use
// an empty ID. All reference, names and concrete genomes are owned on success.
bool load_fasta_newick(byte_view alignment, byte_view newick, byte_view reference,
                      const load_options&, graph&, error&) noexcept;
bool load_fasta_newick(byte_view alignment, byte_view newick, byte_view reference,
                      const load_options&, graph&, error&, fasta_newick_metrics&) noexcept;

}  // namespace ogi_phylo
