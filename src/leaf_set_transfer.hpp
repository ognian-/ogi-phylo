#pragma once

#include <ogi_phylo/leaf_set.hpp>

namespace ogi_phylo::merge_detail {

// One import-local session, bound to BOTH immutable source and mutable
// destination stores. prepare uses an identical lexical rank universe;
// prepare_remapped uses the caller's explicit monotone subset binding.
// Source cursors/metrics are never touched. The dense historical-branch map
// belongs to the destination budget as scratch; no member list is flattened.
// Stores outlive the session; imported handles outlive source/session. A failed
// session is destroy-only; partial destination branches may remain charged.
class leaf_set_transfer {
  const leaf_set_store* source_{};
  leaf_set_store* destination_{};
  buffer<uint64_t> map_{};
  uint64_t bound_{};
  const uint64_t* ranks_{};
  size_t rank_count_{};
  bool remapped_{};
  bool attempted_{}, ready_{};
  bool import_root(uint64_t, unsigned, uint64_t&, error&) noexcept;
  bool prepare_impl(const leaf_set_store&, leaf_set_store&, const uint64_t*, size_t,
                     bool, bool, error&) noexcept;
 public:
  leaf_set_transfer() noexcept = default;
  leaf_set_transfer(const leaf_set_transfer&) = delete;
  leaf_set_transfer& operator=(const leaf_set_transfer&) = delete;
  uint64_t roots{}, branches{}, memo_hits{}, intern_attempts{};
  uint64_t union_calls{}, union_visits{}, new_branches{};
  bool prepare(const leaf_set_store&, leaf_set_store&, error&) noexcept;
  // Borrow a strictly increasing local-rank -> destination-rank map for the
  // entire session. Its byte span is caller-owned/live/immutable and has no
  // destination-store aliases. Each source branch is visited once; changed
  // radix splits are rebuilt by destination unions, NEVER blind branch intern.
  // Union visits/new destination branches can exceed source branch visits.
  bool prepare_remapped(const leaf_set_store&, leaf_set_store&, const uint64_t*,
                         size_t count, error&) noexcept;
  // Unknown local names use UINT64_MAX. Known entries must still be strictly
  // increasing/injective and <=INT64_MAX. Import ONLY roots containing known
  // ranks exclusively; an unknown leaf fails and poisons this session. The caller
  // proves containment before import, without flattening descendant members.
  bool prepare_known_ranks(const leaf_set_store&, leaf_set_store&, const uint64_t*,
                            size_t count, error&) noexcept;
  bool import(leaf_set_handle, leaf_set_handle&, error&) noexcept;
  uint64_t source_branches() const noexcept { return bound_; }
  uint64_t map_bytes() const noexcept { return map_.capacity() * sizeof(uint64_t); }
};
} // namespace ogi_phylo::merge_detail
