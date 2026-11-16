#pragma once
#include <ogi_phylo/base.hpp>
#include <ogi/owned_object_array.hpp>
#include <ogi/interval.hpp>

namespace ogi_phylo::working_fitch_detail {
struct sparse_cell {
  uint64_t site{},counts[4]{},cost{};
  uint8_t mask{};
};
struct sparse_entry {uint64_t row{};sparse_cell cell{};};
struct sparse_row {
  uint64_t degree{};
  bool leaf{};
  buffer<sparse_cell> cells;
  explicit sparse_row(memory_budget& memory) noexcept:cells{memory}{}
};

// Missing support is DEGREE reference-singleton votes (zero for a leaf), with
// reference output and zero local cost. Rows retain support deviations even
// when the derived output is reference. No search or fixed-UA policy is owned.
// The external provider and this immovable allocator context outlive all rows.
class sparse_support {
  memory_budget& memory_;
  error allocation_error_{};
  ogi::owned_object_array<sparse_row> rows_;
  buffer<uint8_t> references_;
  buffer<uint64_t> last_append_;
  bool attempted_{},ready_{};
  static void* acquire(void*,size_t) noexcept;
  static void release(void*,void*) noexcept;
 public:
  explicit sparse_support(memory_budget& memory) noexcept
    :memory_{memory},references_{memory},last_append_{memory}{}
  ~sparse_support()=default;
  sparse_support(const sparse_support&)=delete;
  sparse_support& operator=(const sparse_support&)=delete;
  sparse_support(sparse_support&&)=delete;
  sparse_support& operator=(sparse_support&&)=delete;
  bool initialize(size_t row_capacity,ogi::span<const uint64_t> degrees,
      ogi::span<const uint8_t> reference_masks,error&) noexcept;
  // End all row/value borrows first. Reset releases every allocation and
  // permits another initialize with the same stable provider/context.
  void reset() noexcept;
  bool initialized() const noexcept {return ready_;}
  const sparse_row* row_at(size_t) const noexcept;
  sparse_row* row_at(size_t) noexcept;
  uint8_t reference(size_t) const noexcept;
  size_t site_count() const noexcept {return ready_?references_.size():0;}
  size_t row_capacity() const noexcept {return ready_?rows_.size():0;}
  sparse_cell value(size_t row,uint64_t site) const noexcept;
  // Synchronous zero-rebase transfer only, between buffers in this SAME
  // provider. No row borrow may survive. Cells came from this ready owner and
  // are immutable while detached; exact site/reference/leaf identities are
  // checked by scan_index before attachment. These methods allocate nothing.
  bool detach_leaf_cells(size_t,buffer<sparse_cell>&,uint64_t& append_site,error&) noexcept;
  bool attach_leaf_cells(size_t,buffer<sparse_cell>&,uint64_t append_site,error&) noexcept;
  bool detach_reference_masks(buffer<uint8_t>&,error&) noexcept;
  // Input sites strictly increase per row, including skipped defaults. A
  // failed append leaves that row and its append cursor unchanged.
  bool append(const sparse_entry&,error&) noexcept;
  // STAGED belongs to MEMORY and must not alias this row or PATCHES. Old
  // unpatched counts remain exact values, not inferred degree adjustments:
  // the caller supplies every coordinate affected by its structural edit.
  // Merge rechecks defaults under NEW_DEGREE, inserting/removing records.
  // Failure leaves this owner unchanged and STAGED private/destructible.
  bool replacement(size_t row,uint64_t new_degree,ogi::span<const sparse_cell> sorted_patches,
      buffer<sparse_cell>& staged,error&) const noexcept;
  // Diagnostic explicit payload (headers are observed by MEMORY); saturates
  // only if summing externally altered public row capacities overflows.
  uint64_t payload_bytes() const noexcept;
};

// Masks 1..15 preserve ambiguity; zero means no fixed state or absent child.
// Fixed masks are singleton. Rejection preserves the output arguments.
bool sparse_reduce(const uint64_t counts[4],uint64_t degree,uint8_t fixed_or0,
    uint8_t& mask,uint64_t& cost,error&) noexcept;
bool sparse_replace(uint64_t counts[4],uint8_t oldmask_or0,uint8_t newmask_or0,error&) noexcept;
bool capture_sparse(buffer<sparse_entry>&,uint64_t row,uint64_t site,const uint64_t counts[4],
    uint64_t degree,uint8_t mask,uint64_t cost,uint8_t reference,bool leaf,
    memory_budget&,error&) noexcept;
}
