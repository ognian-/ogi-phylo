#pragma once

#include <ogi_phylo/graph.hpp>

namespace ogi_phylo {

// Per-attempt observations, reset on entry. Topology counts exclude the UA and
// its edge; max_depth is the maximum live stack depth (real root depth1).
// encoded_bytes counts staging stores; bytes_written counts successful kernel
// writes, including a partial write before failure. write_calls includes failed
// and interrupted syscalls. stack_bytes is retained stack capacity in bytes;
// scratch_charge_bytes is live private scratch charge after preflight, including
// allocation headers (the budget separately records growth-overlap peaks).
// Work counts are complete only on success. tracked_copy_bytes records explicit
// stack-growth copies, not the ordinary stores used to encode output.
struct newick_save_metrics {
  uint64_t nodes{}, edges{}, leaves{};
  uint64_t encoded_bytes{}, bytes_written{}, write_calls{}, max_depth{};
  uint64_t buffer_bytes{}, stack_bytes{}, scratch_charge_bytes{};
  uint64_t allocations{}, tracked_copy_bytes{}, total_ns{};
};

// Exclusive topology-only Newick output for an actual finalized TREE. Omit the
// sole UA and its edge, preserve stored child order, and quote every primary
// LEAF name (compat_sample, otherwise first sample), doubling apostrophes.
// Missing/empty/control-containing names reject. Internal labels, aliases,
// weights, genomes, mutations, annotations and fixed-UA context are OMITTED:
// this is a topology projection, not an archival graph format. No DAG sampling
// or genome traversal is implicit. A single real leaf is a valid TREE.
//
// All shape/name checks and the iterative stack plus fixed65536-byte staging
// buffer are acquired BEFORE O_EXCL. Scratch is released on every return. A
// write/close failure can leave a newly created partial or complete file; no
// overwrite, rename, fsync or transactional filesystem rollback is promised.
// The budget must remain alive and must not be used concurrently by another
// operation. The finalized graph and all its payload owners remain untouched.
bool save_newick(const graph&, const char* path, memory_budget&, error&) noexcept;
bool save_newick(const graph&, const char* path, memory_budget&, error&,
                 newick_save_metrics&) noexcept;

}  // namespace ogi_phylo
