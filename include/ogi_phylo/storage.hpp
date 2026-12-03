#pragma once

#include <ogi_phylo/base.hpp>
#include <ogi/chain.hpp>
#ifndef OGI_PHYLO_CHAIN_ONLY
#include <ogi/experimental/cdra.hpp>
#endif

namespace ogi_phylo {

enum class storage_backend { chain, cdra };
struct graph_metrics {
  uint32_t workers_used{1};
  uint64_t worker_stack_bytes{};
  uint64_t scan_ns{}, materialize_ns{}, validation_ns{}, genome_ns{};
  uint64_t source_records{}, copied_bytes{}, planned_bytes{}, reserved_bytes{}, metadata_bytes{}, virtual_bytes{};
  uint64_t native_clade_repair_work{}, native_clade_groups_repaired{}, native_clade_edges_reassigned{};
};
struct storage_block {
  void* data{};
  uint64_t bytes{};
#ifndef OGI_PHYLO_CHAIN_ONLY
  ogi::experimental::cdra_region token{};
#endif
};
class storage_pool {
  memory_budget* memory_{};
#ifndef OGI_PHYLO_CHAIN_ONLY
  using cdra_type = ogi::experimental::cooperative_dyadic_region_allocator<32, 12>;
  storage_backend backend_{storage_backend::chain};
  cdra_type cdra_{};
  void* arena_{};
  void* metadata_{};
#endif
 public:
  // Both storage backends provide this minimum alignment.
  static constexpr size_t minimum_alignment = 16;
  graph_metrics metrics{};
  ~storage_pool();
  bool initialize(memory_budget&, storage_backend, error&) noexcept;
  bool acquire(uint64_t bytes, storage_block&, error&) noexcept;
  void release(storage_block&) noexcept;
};

// Existing immutable import tables retain their precisely planned chain layout.
// The backing pool owns complete reservations, not arbitrary CDRA subranges.
template<class T> class table {
  using allocator_type = ogi::bump_allocator<64>;
  using chain_type = ogi::chain<T, allocator_type>;
  storage_pool* pool_{};
  storage_block block_{};
  alignas(allocator_type) unsigned char allocator_storage_[sizeof(allocator_type)];
  allocator_type* allocator_{};
  chain_type values_{};
 public:
  table() noexcept = default;
  table(const table&) = delete;
  table& operator=(const table&) = delete;
  ~table() {
    values_ = chain_type{};
    if (allocator_) allocator_->~allocator_type();
    if (pool_) pool_->release(block_);
  }
  bool initialize(uint64_t count, storage_pool& pool, error& err) noexcept {
    if (!count) return true;
    if (pool_) return fail(err, errc::invalid_graph, 0, "table initialized twice");
    if (count > __SIZE_MAX__ / sizeof(T)) return fail(err, errc::overflow, 0, "table size overflow");
    auto request = chain_type::requirements_for_append_capacity(size_t(count));
    if (!request) return fail(err, errc::overflow, 0, "chain plan overflow");
    uint64_t arena_bytes{};
    if (!checked_add(request->backing_bytes, 64, arena_bytes))
      return fail(err, errc::overflow, 0, "chain backing overflow");
    if (!pool.acquire(arena_bytes, block_, err)) return false;
    pool.metrics.metadata_bytes += request->metadata_bytes;
    pool_ = &pool;
    allocator_ = ::new (static_cast<void*>(allocator_storage_)) allocator_type{
      ogi::writable_memory<64>{static_cast<ogi::byte*>(block_.data), block_.bytes}};
    values_ = chain_type{*allocator_};
    auto reserved = values_.try_reserve(size_t(count));
    if (!reserved) return fail(err, errc::resource_limit, 0, "chain backing exhausted");
    if constexpr (ogi::is_same_v<T, uint8_t>) {
      // Constant private input cannot alias this graph's acquired arena. The
      // chain bulk API constructs its own pieces without a contiguous promise.
      static constexpr uint8_t zero[4096]{};
      for (uint64_t initialized = 0; initialized < count;) {
        const auto remaining = count - initialized;
        const auto chunk = remaining < sizeof(zero) ? size_t(remaining) : sizeof(zero);
        if (!values_.try_append_range_no_grow_noalias(zero, chunk))
          return fail(err, errc::resource_limit, 0, "planned chain construction failed");
        initialized += chunk;
      }
      (void)values_.at(0); // Flush the index before disjoint worker writes.
      return true;
    }
    for (uint64_t i = 0; i < count; ++i)
      if (!values_.try_emplace_back_no_grow())
        return fail(err, errc::resource_limit, 0, "planned chain construction failed");
    (void)values_.at(0); // Flush the index before disjoint worker writes.
    return true;
  }
  uint64_t size() const noexcept { return values_.size(); }
  // Logical chain iteration; no contiguous-storage promise.
  auto begin() noexcept { return values_.begin(); }
  auto end() noexcept { return values_.end(); }
  auto begin() const noexcept { return values_.begin(); }
  auto end() const noexcept { return values_.end(); }
  // Seek a logical element, or end() before narrowing an out-of-range index.
  auto iter_at(uint64_t i) noexcept {
    return i >= size() ? end() : values_.iter_at(size_t(i));
  }
  auto iter_at(uint64_t i) const noexcept {
    return i >= size() ? end() : values_.iter_at(size_t(i));
  }
  T& operator[](uint64_t i) noexcept { return values_.at(size_t(i)); }
  const T& operator[](uint64_t i) const noexcept { return values_.at(size_t(i)); }
};

// Stable records in retained chunks. The descriptor array may move, but
// surviving records never do. Push appends the next element index; explicit
// pop_back expires only the removed tail and permits its index to be reused.
template<class T, size_t ChunkElements = 1024> class append_table {
  static_assert(ogi::is_trivially_copyable_v<T>);
  static_assert(ChunkElements > 0);
  struct chunk { storage_block block{}; T* data{}; };
  storage_pool* pool_{};
  memory_budget* memory_{};
  buffer<chunk> chunks_{};
  uint64_t size_{};
 public:
  append_table() noexcept = default;
  append_table(const append_table&) = delete;
  append_table& operator=(const append_table&) = delete;
  ~append_table() {
    if (pool_) for (auto& value : chunks_) pool_->release(value.block);
  }
  bool initialize(storage_pool& pool, memory_budget& memory, error& err) noexcept {
    if (pool_) return fail(err, errc::invalid_graph, 0, "append table initialized twice");
    pool_ = &pool; memory_ = &memory;
    chunks_ = buffer<chunk>{memory};
    return true;
  }
  bool push(const T& value, uint64_t& index, error& err) noexcept {
    if (!pool_) return fail(err, errc::invalid_graph, 0, "uninitialized append table");
    if (size_ == __UINT64_MAX__) return fail(err, errc::overflow, 0, "append handle overflow");
    if (size_ % ChunkElements == 0 && size_ / ChunkElements == chunks_.size()) {
      uint64_t bytes{}, request{};
      constexpr auto padding = alignof(T) > storage_pool::minimum_alignment ? alignof(T) - 1 : 0;
      if (!checked_mul(ChunkElements, sizeof(T), bytes) || !checked_add(bytes, padding, request))
        return fail(err, errc::overflow, 0, "append chunk size overflow");
      chunk next{};
      if (!pool_->acquire(request, next.block, err)) return false;
      auto address = reinterpret_cast<uintptr_t>(next.block.data);
      auto aligned = (address + alignof(T) - 1) & ~(uintptr_t(alignof(T)) - 1);
      next.data = reinterpret_cast<T*>(aligned);
      if (!chunks_.push(next, err)) { pool_->release(next.block); return false; }
    }
    index = size_;
    auto* destination = chunks_[size_t(size_ / ChunkElements)].data + size_t(size_ % ChunkElements);
    ::new (static_cast<void*>(destination)) T(value);
    ++size_;
    return true;
  }
  uint64_t size() const noexcept { return size_; }
  // Logical tail removal retains allocated blocks for the next push. Earlier
  // record addresses stay fixed; references to the removed record expire.
  bool pop_back() noexcept { if (!size_) return false; --size_; return true; }
  T& operator[](uint64_t i) noexcept { return chunks_[size_t(i / ChunkElements)].data[size_t(i % ChunkElements)]; }
  const T& operator[](uint64_t i) const noexcept { return chunks_[size_t(i / ChunkElements)].data[size_t(i % ChunkElements)]; }
};

} // namespace ogi_phylo
