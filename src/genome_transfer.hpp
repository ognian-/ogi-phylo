#pragma once

#include <ogi_phylo/genome.hpp>

namespace ogi_phylo::snapshot_detail {

struct transfer_metrics {
  uint64_t calls{}, failures{}, roots{};
  uint64_t source_branches{}, map_slots{}, map_bytes{}, zeroed_bytes{};
  uint64_t branches{}, memo_hits{}, intern_attempts{}, intern_hits{}, new_branches{};
  uint64_t plan_ns{};
  bool reachable_memo{};
  uint64_t memo_entries{}, memo_probes{}, memo_grows{}, dense_promotions{}, memo_copy_bytes{};
};

// Private, one-snapshot shared->shared transfer. Preparation binds distinct,
// initialized stores and zeroes one dense source-branch-ID -> destination-ID
// map, charged to the DESTINATION budget as scratch. Its bound includes every
// historical source branch, not just branches reachable from requested roots.
// Empty/encoded-leaf imports perform no branch traversal/interning, but prepare
// may still pay for that historical map. No genome member array is flattened.
//
// The source must remain immutable and both stores must outlive operations on
// this session. Source branch growth is detected. The map/session must not be reused
// for another pair or snapshot. Output handles belong to the destination and
// remain valid after destroying the source and session. The session retains
// its borrowed store pointers only until its own destruction; the destination
// retains no session, map or source pointer.
//
// A successful import publishes out only after transferring the whole root.
// Any failure preserves that output, poisons this session, and prevents private
// seeded finalization. Unpublished destination branches/private map entries may
// remain; destruction is safe, but discard the partial destination and session.
// Existing destination handles and the source never change. Prepare is one-shot;
// failed/unprepared/wrong-mode/aliased stores are not an alternate strategy.
//
// prepared/bound_to/valid_destination are only a minimal private bridge: raw
// handles lack owner tags, so numeric domain/count validation cannot prove a
// foreign coincident ID's provenance. The bound session plus controlled direct
// canonical-node assignments establish ownership; imported_roots counts those
// successful assignments' imports (including the UA's empty genome).
//
// Metrics accumulate for this session: calls counts prepare attempts, roots
// counts import attempts, failures records only the first poisoning failure.
// branches counts first source-branch visits, including partial failed work;
// memo_hits counts avoided branch visits. Intern counters include attempted and
// completed work, including unpublished destination branches. map_slots/bytes
// retain actual allocated capacity peaks, zeroed_bytes actual payload initialized, and
// source_branches the historical bound even if its allocation fails. plan_ns
// covers preparation checks, allocation and zeroing; it is a subset of the
// caller's inclusive transfer time. No per-branch clocks or copy charges occur
// on the dense path. prepare_reachable starts allocation-free and uses exact
// branch-ID keys in 16-byte sparse slots (initially 16, at most half full).
// Growth to a payload >= the historical dense payload promotes to dense once.
// Both buffers during rehash/promotion are destination-budget scratch; map_bytes
// is the largest SINGLE retained allocation, not their combined transient peak.
// zeroed_bytes accumulates all initialized payload; memo_copy_bytes counts and
// charges metadata copied during rehash/promotion. memo_entries counts resolved
// unique branches, memo_probes sparse bucket examinations (including rehash),
// memo_grows successful sparse allocations and dense_promotions successful
// fallback allocations (also when a small source starts directly dense).
class shared_genome_transfer {
  struct memo_slot { uint64_t source{}, destination{}; };
  const genome_store* source_{};
  genome_store* destination_{};
  buffer<uint64_t> map_{};
  buffer<memo_slot> sparse_{};
  transfer_metrics metrics_{};
  uint64_t imported_roots_{};
  bool attempted_{}, ready_{}, failed_{};
  bool reachable_{}, dense_{};
  uint64_t dense_bytes_{};

  void poison() noexcept;
  uint64_t find_reachable(uint64_t) noexcept;
  bool grow_reachable(error&) noexcept;
  bool remember_reachable(uint64_t, uint64_t, error&) noexcept;
  bool import_root(uint64_t root, unsigned depth, unsigned parent_split,
                   uint64_t& out, error&) noexcept;
 public:
  shared_genome_transfer() noexcept = default;
  shared_genome_transfer(const shared_genome_transfer&) = delete;
  shared_genome_transfer& operator=(const shared_genome_transfer&) = delete;

  // Checked arithmetic only, useful to plan the dense workspace before access.
  // On failure both output arguments remain unchanged. Allocation headers are
  // checked/charged by memory_budget separately from this payload requirement.
  static bool requirements(uint64_t source_branches, size_t& slots,
                           uint64_t& bytes, error&) noexcept;
  bool prepare(const genome_store& source, genome_store& destination, error&) noexcept;
  // Same one-shot/store/handle/failure contract, but allocates only when a
  // branch is imported. Empty/encoded-leaf imports require no memo allocation.
  // Sparse lookup uses mix(source_branch_id)&(capacity-1), with exact keys;
  // recursive imports retain no bucket references across growth. Allocation
  // failure poisons the session; there is no quota-driven alternate strategy.
  bool prepare_reachable(const genome_store& source, genome_store& destination, error&) noexcept;
  bool import(genome_handle, genome_handle& out, error&) noexcept;
  bool prepared() const noexcept;
  bool bound_to(const genome_store& destination) const noexcept;
  bool valid_destination(genome_handle) const noexcept;
  // Release temporary storage/bindings after seeded finalization, preserving
  // metrics for reporting. The caller includes this cleanup in transfer time.
  void release_workspace() noexcept;
  uint64_t imported_roots() const noexcept { return imported_roots_; }
  const transfer_metrics& metrics() const noexcept { return metrics_; }
};

}  // namespace ogi_phylo::snapshot_detail
