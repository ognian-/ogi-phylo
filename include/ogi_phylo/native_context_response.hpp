#pragma once
#include <ogi_phylo/native_context_search.hpp>

namespace ogi_phylo {
class native_context_boundary;
struct native_context_local_topology;
// One ORIGINAL observation class, not an ordinary chart pattern ordinal.
// All original columns occur exactly once through positive WEIGHT; invariant
// carrier classes retain their exact singleton mask and zero inside cost.
struct native_context_response_cell {
  uint64_t original_class{},representative_site{},weight{};
  uint8_t reference{},mask{};
};
// Immediate immutable lease for one FINAL delivered endpoint. SCOPE, original
// W and ENDPOINT stay alive/unchanged through the joined callback only. CELLS
// cover every original class in class order, including inactive/invariant ones.
// WEIGHTED_INSIDE is ONE aggregate inside minimum over that complete basis;
// it excludes fixed exterior/attachment and supplies no per-class costs, UA,
// coherent whole score, Source membership, bound or family optimum authority.
struct native_context_response_view {
  const native_context_boundary* scope{};
  const graph* original_witness{};
  const native_context_local_topology* endpoint{};
  const native_context_response_cell* cells{};
  size_t class_count{};
  // SITE_COUNT equals ORIGINAL_COLUMNS. For original one-based SITE,
  // site_classes[SITE-1] is a ZERO-based original-class ID into CELLS;
  // these are never compressed/ordinary chart pattern IDs.
  const uint64_t* site_classes{};size_t site_count{};
  uint64_t endpoint_index{},carrier{},original_columns{},weighted_inside{};
};
using native_context_response_sink=bool(*)(void*,const native_context_response_view&,error&) noexcept;
// Callback obeys the local topology sink's nonmutation/nonreentry rules. It may
// make separately owned copies or write artifacts, but retain no view pointers.
// False stops only optional response capture unless it reports a malformed/
// invalid/overflow contradiction; those errors refuse local topology delivery.
struct native_context_response_limits {
  // Independent delivery-only ownership/work, cumulative across all selected
  // endpoints. These never refill/debit local search or outcome retention work.
  uint64_t owner_bytes{uint64_t{32}<<20},scratch_bytes{uint64_t{16}<<20};
  uint64_t max_work{100000000},max_masks{16000000},max_classes{1000000};
};
struct native_context_response_capture {
  native_context_response_limits limits{};
  native_context_response_sink sink{};void* context{};
};
// Pure finite-policy reservation; sink-off needs zero bytes. Caller charges
// any consumer-owned copies separately. Bad policy preserves BYTES.
bool native_context_response_reservation(const native_context_response_capture&,uint64_t& bytes,error&) noexcept;
struct native_context_response_report {
  // CLASSES/ORIGINAL_COLUMNS are dimensions of the once-shared full basis.
  // MASKS counts cells offered cumulatively across endpoints. SINK_CALLS
  // includes a refused callback; CAPTURED counts successful callbacks only.
  uint64_t requested{},attempted{},captured{},sink_calls{},classes{},original_columns{},masks{},work{},copy_bytes{};
  uint64_t reserved_bytes{},owner_peak_bytes{},scratch_peak_bytes{},owner_current_bytes{},scratch_current_bytes{},total_ns{};
  error problem{},sink_error{};
  // INVALID withdraws local delivery; other refusals leave ordinary local
  // delivery/ranking intact. COMPLETED requires every final selected endpoint.
  bool enabled{},completed{},refused{},cancelled{},owners_retired{},invalid{};
};
struct native_context_response_copy_report {
  uint64_t classes{},original_columns{},masks{},work{},copy_bytes{},limit_bytes{},current_bytes{},peak_bytes{};
  // ATTEMPTED includes well-framed fresh invocations refused by ordinary
  // work/mask/provider resource caps; bad structural/finite arguments do not.
  bool attempted{},completed{};
};
// Optional independently owned PAYLOAD copy. It retains no boundary, original
// witness or endpoint lease. Copied descriptors/masks/aggregate can outlive all
// inputs, but do not constitute a live Native frame or verification receipt.
// The private provider counts allocation headers and outlives its cells.
class native_context_owned_response {
  memory_budget memory_;
  buffer<native_context_response_cell> cells_;
  buffer<uint64_t> site_classes_;
  uint64_t columns_{},inside_{},endpoint_index_{};bool ready_{};
 public:
  explicit native_context_owned_response(uint64_t bytes=uint64_t{32}<<20) noexcept:memory_{bytes},cells_{memory_},site_classes_{memory_}{}
  native_context_owned_response(const native_context_owned_response&)=delete;
  native_context_owned_response& operator=(const native_context_owned_response&)=delete;
  void reset() noexcept;
  // Fresh output only; bad/failed copies preserve destroy-only/fresh ownership.
  // MAX_WORK and MAX_MASKS are positive finite and bound this one copy.
  // Work is two class visits plus one original-column visit, never search work.
  bool copy(const native_context_response_view&,uint64_t max_work,uint64_t max_masks,
      native_context_response_copy_report&,error&) noexcept;
  bool usable() const noexcept {return ready_;}
  const native_context_response_cell* cells() const noexcept {return ready_?cells_.data():nullptr;}
  size_t class_count() const noexcept {return ready_?cells_.size():0;}
  const uint64_t* site_classes() const noexcept {return ready_?site_classes_.data():nullptr;}
  uint64_t original_columns() const noexcept {return ready_?columns_:0;}
  uint64_t weighted_inside() const noexcept {return ready_?inside_:0;}
  uint64_t endpoint_index() const noexcept {return ready_?endpoint_index_:0;}
};
} // namespace ogi_phylo
