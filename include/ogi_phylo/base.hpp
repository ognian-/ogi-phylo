#pragma once

#include <ogi/type_traits.hpp>
#include <ogi/new.hpp>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

namespace ogi_phylo {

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
  timespec t{};
  if (clock_gettime(CLOCK_MONOTONIC, &t)) return 0;
  return uint64_t(t.tv_sec) * 1000000000ULL + uint64_t(t.tv_nsec);
}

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
    auto* h = static_cast<header*>(malloc(size_t(charge)));
    if (!h) return fail(err, errc::resource_limit, 0, "allocation failed"), nullptr;
    h->bytes = charge;
    h->scratch = scratch;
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
    free(h);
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

template<class T> class buffer {
  static_assert(ogi::is_trivially_copyable_v<T>);
  memory_budget* memory_{};
  T* data_{};
  size_t size_{};
  size_t capacity_{};
  bool scratch_{};
 public:
  explicit buffer(memory_budget& memory, bool scratch = false) noexcept : memory_{&memory}, scratch_{scratch} {}
  buffer() noexcept = default;
  ~buffer() { if (memory_) memory_->deallocate(data_); }
  buffer(const buffer&) = delete;
  buffer& operator=(const buffer&) = delete;
  buffer(buffer&& other) noexcept : memory_{other.memory_}, data_{other.data_}, size_{other.size_}, capacity_{other.capacity_}, scratch_{other.scratch_} {
    other.data_ = nullptr; other.size_ = other.capacity_ = 0;
  }
  buffer& operator=(buffer&& other) noexcept {
    if (this != &other) {
      if (memory_) memory_->deallocate(data_);
      memory_ = other.memory_; data_ = other.data_; size_ = other.size_; capacity_ = other.capacity_;
      scratch_ = other.scratch_;
      other.data_ = nullptr; other.size_ = other.capacity_ = 0;
    }
    return *this;
  }
  bool reserve(size_t count, error& err) noexcept {
    if (count <= capacity_) return true;
    uint64_t byte_count{};
    if (!memory_ || !checked_mul(count, sizeof(T), byte_count) || byte_count > __SIZE_MAX__)
      return fail(err, errc::overflow, 0, "scratch capacity overflow");
    auto* next = static_cast<T*>(memory_->allocate(size_t(byte_count), err, scratch_));
    if (!next) return false;
    if (size_) {
      memcpy(next, data_, size_ * sizeof(T));
      memory_->note_copy(size_ * sizeof(T));
    }
    memory_->deallocate(data_);
    data_ = next; capacity_ = count;
    return true;
  }
  bool resize(size_t count, error& err) noexcept {
    if (!reserve(count, err)) return false;
    for (size_t i = size_; i < count; ++i) ::new (static_cast<void*>(data_ + i)) T{};
    size_ = count;
    return true;
  }
  bool push(const T& value, error& err) noexcept {
    if (size_ == capacity_) {
      if (capacity_ > __SIZE_MAX__ / 2) return fail(err, errc::overflow, 0, "scratch growth overflow");
      if (!reserve(capacity_ ? capacity_ * 2 : 16, err)) return false;
    }
    ::new (static_cast<void*>(data_ + size_++)) T(value);
    return true;
  }
  void pop() noexcept { if (size_) --size_; }
  void clear() noexcept { size_ = 0; }
  size_t size() const noexcept { return size_; }
  bool empty() const noexcept { return !size_; }
  size_t capacity() const noexcept { return capacity_; }
  T* data() noexcept { return data_; }
  const T* data() const noexcept { return data_; }
  T& operator[](size_t i) noexcept { return data_[i]; }
  const T& operator[](size_t i) const noexcept { return data_[i]; }
  T* begin() noexcept { return data_; }
  T* end() noexcept { return size_ ? data_ + size_ : data_; }
  const T* begin() const noexcept { return data_; }
  const T* end() const noexcept { return size_ ? data_ + size_ : data_; }
};

}  // namespace ogi_phylo
