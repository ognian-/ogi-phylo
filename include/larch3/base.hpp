#pragma once

#include <ogi/type_traits.hpp>
#include <ogi/new.hpp>
#include <ogi/owned_byte_storage.hpp>
#include <ogi/reclaiming_heap.hpp>
#include <ogi/time.hpp>
#include <stdint.h>
#include <stddef.h>
#ifndef LARCH3_CHAIN_ONLY
#include <stdlib.h>
#include <string.h>
#endif

namespace matsen {

enum class errc { none, io, malformed, overflow, resource_limit, unsupported, invalid_graph };
struct error {
  errc code{errc::none};
  uint64_t offset{};
  const char* message{""};
};
inline bool fail(error& out, errc code, uint64_t offset, const char* message) noexcept {
  out = {code, offset, message};
  return false;
}
struct byte_view {
  const uint8_t* data{};
  size_t size{};
  uint64_t offset{};
};
using bytes = byte_view;
inline bool checked_add(uint64_t a, uint64_t b, uint64_t& out) noexcept {
  if (a > __UINT64_MAX__ - b) return false;
  out = a + b;
  return true;
}
inline bool checked_mul(uint64_t a, uint64_t b, uint64_t& out) noexcept {
  if (b && a > __UINT64_MAX__ / b) return false;
  out = a * b;
  return true;
}
inline uint64_t clock_ns() noexcept {
  const auto now = ogi::now<ogi::capi::expected_policy>();
  return now ? uint64_t(now->sec) * 1000000000ULL + uint64_t(now->nsec) : 0;
}

namespace budget_detail {
#ifdef LARCH3_PRIVATE_LIBC_BUDGET
#ifdef LARCH3_CHAIN_ONLY
#error The private libc fault-injection backend is unavailable in the public build.
#endif
// The private historical fault tests interpose on the legacy allocator ABI.
void* try_allocate_backing(size_t bytes) noexcept;
void release_backing(void* data) noexcept;
inline ogi::byte_callback_allocator backing_provider() noexcept {
  return {nullptr,
          [](void*, size_t bytes) noexcept { return try_allocate_backing(bytes); },
          [](void*, void* data) noexcept { release_backing(data); }};
}
#else
inline void* try_allocate_backing(size_t bytes) noexcept {
  return ogi::try_allocate_heap_bytes(bytes);
}
inline void release_backing(void* data) noexcept {
  ogi::release_heap_bytes(data);
}
inline ogi::byte_callback_allocator backing_provider() noexcept {
  return ogi::reclaiming_heap_allocator();
}
#endif
}  // namespace budget_detail

// Accounts requested owned storage and its allocation headers, including
// overlapping old/new scratch during growth, explicit worker stacks, and codec
// allocations. OS file mappings are capped/reported separately.
class memory_budget {
  struct alignas(16) header { uint64_t bytes; uint64_t scratch; };
  uint64_t limit_;
  uint64_t current_{};
  uint64_t peak_{};
  uint64_t allocations_{};
  uint64_t copied_{};
  uint64_t scratch_current_{}, scratch_peak_{};
 public:
  explicit memory_budget(uint64_t limit = uint64_t{512} << 20) noexcept : limit_{limit} {}
  memory_budget(const memory_budget&) = delete;
  memory_budget& operator=(const memory_budget&) = delete;
  uint64_t limit() const noexcept { return limit_; }
  uint64_t current() const noexcept { return current_; }
  uint64_t peak() const noexcept { return peak_; }
  uint64_t begin_peak_window() noexcept {
    const auto previous = peak_;
    peak_ = current_;
    return previous;
  }
  uint64_t end_peak_window(uint64_t previous) noexcept {
    const auto window = peak_;
    if (previous > peak_) peak_ = previous;
    return window;
  }
  uint64_t allocation_count() const noexcept { return allocations_; }
  uint64_t tracked_copy_bytes() const noexcept { return copied_; }
  // Opt-in temporary workspace accounting, including allocation headers and
  // overlapping old/new buffers during growth. Always a subset of owned bytes.
  uint64_t scratch_current() const noexcept { return scratch_current_; }
  uint64_t scratch_peak() const noexcept { return scratch_peak_; }
  void note_copy(uint64_t bytes) noexcept { copied_ = bytes > __UINT64_MAX__ - copied_ ? __UINT64_MAX__ : copied_ + bytes; }
  void* allocate(size_t bytes, error& err, bool scratch = false) noexcept {
    if (!bytes) return nullptr;
    uint64_t charge{};
    if (!checked_add(bytes, sizeof(header), charge) || charge > __SIZE_MAX__)
      return fail(err, errc::overflow, 0, "allocation size overflow"), nullptr;
    if (charge > limit_ - current_)
      return fail(err, errc::resource_limit, 0, "owned-memory budget exceeded"), nullptr;
    auto* backing = budget_detail::try_allocate_backing(size_t(charge));
    if (!backing) return fail(err, errc::resource_limit, 0, "allocation failed"), nullptr;
    auto* h = ::new (backing) header{charge, scratch};
    current_ += charge;
    if (scratch) {
      scratch_current_ += charge;
      if (scratch_current_ > scratch_peak_) scratch_peak_ = scratch_current_;
    }
    ++allocations_;
    if (current_ > peak_) peak_ = current_;
    return h + 1;
  }
  void deallocate(void* p) noexcept {
    if (!p) return;
    auto* h = static_cast<header*>(p) - 1;
    current_ -= h->bytes;
    if (h->scratch) scratch_current_ -= h->bytes;
    budget_detail::release_backing(h);
  }
  bool charge(uint64_t bytes, error& err) noexcept {
    if (bytes > limit_ - current_)
      return fail(err, errc::resource_limit, 0, "owned-memory budget exceeded");
    current_ += bytes;
    ++allocations_;
    if (current_ > peak_) peak_ = current_;
    return true;
  }
  void uncharge(uint64_t bytes) noexcept { current_ -= bytes; }
};

namespace buffer_detail {
inline void release(void* context,void* data) noexcept {
  static_cast<memory_budget*>(context)->deallocate(data);
}
struct acquisition {memory_budget* memory;error* problem;bool scratch;};
inline void* allocate(void* context,size_t bytes) noexcept {
  auto& value=*static_cast<acquisition*>(context);
  return value.memory->allocate(bytes,*value.problem,value.scratch);
}
inline void observe_growth(void* context,size_t copied) noexcept {
  if(copied)static_cast<acquisition*>(context)->memory->note_copy(copied);
}
} // namespace buffer_detail

template<class T> class buffer {
  static_assert(ogi::is_trivially_copyable_v<T>);
  ogi::owned_byte_storage storage_{};
  size_t size_{};
  bool scratch_{};
 public:
  explicit buffer(memory_budget& memory, bool scratch = false) noexcept
      :storage_{ogi::byte_storage_release{&memory,buffer_detail::release}},scratch_{scratch}{}
  buffer() noexcept = default;
  ~buffer() = default;
  buffer(const buffer&) = delete;
  buffer& operator=(const buffer&) = delete;
  buffer(buffer&& other) noexcept
      :storage_{static_cast<ogi::owned_byte_storage&&>(other.storage_)},size_{other.size_},scratch_{other.scratch_}{
    other.size_=0;
  }
  buffer& operator=(buffer&& other) noexcept {
    if (this != &other) {
      size_=0;storage_=static_cast<ogi::owned_byte_storage&&>(other.storage_);
      size_=other.size_;scratch_=other.scratch_;other.size_=0;
    }
    return *this;
  }
  bool reserve(size_t count, error& err) noexcept {
    if (count <= capacity()) return true;
    auto* memory=static_cast<memory_budget*>(storage_.release_binding().context);
    uint64_t byte_count{};
    if (!memory || !checked_mul(count, sizeof(T), byte_count) || byte_count > __SIZE_MAX__)
      return fail(err, errc::overflow, 0, "scratch capacity overflow");
    buffer_detail::acquisition current{memory,&err,scratch_};
    return bool(storage_.reserve_exact(size_t(byte_count),size_*sizeof(T),
      {&current,buffer_detail::allocate,buffer_detail::observe_growth}));
  }
  bool resize(size_t count, error& err) noexcept {
    if (!reserve(count, err)) return false;
    for (size_t i = size_; i < count; ++i) ::new (static_cast<void*>(data() + i)) T{};
    size_ = count;
    return true;
  }
  bool push(const T& value, error& err) noexcept {
    const auto available=capacity();
    if (size_ == available) {
      if (available > __SIZE_MAX__ / 2) return fail(err, errc::overflow, 0, "scratch growth overflow");
      // Keep the existing direct-copy requirement without adding a callable
      // destructor requirement for trivially copyable T with private teardown.
      alignas(T) unsigned char staged_bytes[sizeof(T)];
      const auto* staged=::new(static_cast<void*>(staged_bytes)) T(value);
      if (!reserve(available ? available * 2 : 16, err)) return false;
      ::new (static_cast<void*>(data() + size_++)) T(*staged);
      return true;
    }
    ::new (static_cast<void*>(data() + size_++)) T(value);
    return true;
  }
  void pop() noexcept { if (size_) --size_; }
  void clear() noexcept { size_ = 0; }
  size_t size() const noexcept { return size_; }
  bool empty() const noexcept { return !size_; }
  size_t capacity() const noexcept { return storage_.capacity_bytes()/sizeof(T); }
  T* data() noexcept { return static_cast<T*>(storage_.data()); }
  const T* data() const noexcept { return static_cast<const T*>(storage_.data()); }
  T& operator[](size_t i) noexcept { return data()[i]; }
  const T& operator[](size_t i) const noexcept { return data()[i]; }
  T* begin() noexcept { return data(); }
  T* end() noexcept { return size_ ? data() + size_ : data(); }
  const T* begin() const noexcept { return data(); }
  const T* end() const noexcept { return size_ ? data() + size_ : data(); }
};

}  // namespace matsen
