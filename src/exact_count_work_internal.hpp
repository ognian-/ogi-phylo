#pragma once

#include <ogi_phylo/base.hpp>
#include <ogi/bounded_natural.hpp>
#include <ogi/coro/stop_token.hpp>

namespace ogi_phylo::exact_count_work_detail {

enum class work_failure {
  none, cancelled, work_limit, copy_overflow, growth_overflow,
  storage_limit, allocator_failure, pool_overflow
};

// Borrow only the common observations. Query reports, limits, error text and
// publication remain in the callers; none of their domain types enter here.
struct observations {
  uint64_t& work_units;
  uint64_t& count_limb_work;
  uint64_t& count_limb_products;
  uint64_t& count_limb_copies;
  uint64_t& count_limb_zeroes;
  uint64_t& count_limb_normalizations;
  uint64_t& copied_bytes;
  uint64_t& growth_copied_bytes;
  bool& cancelled;
};

class limb_work {
  memory_budget& memory_;
  uint64_t max_work_;
  observations observed_;
  const ogi::stop_token& stop_;
  work_failure failure_{};

  bool reject(work_failure reason) noexcept { failure_=reason;return false; }
  bool limb(uint64_t* subset=nullptr) noexcept {
    if(!spend(1,observed_.count_limb_work))return false;
    if(subset)++*subset;
    return true;
  }

 public:
  // All references, including the token, outlive this synchronous state. The
  // caller keeps work_units <= max_work and phase counters distinct from it.
  // No buffer, allocation, token copy or result is owned by this adapter.
  limb_work(memory_budget& memory,uint64_t max_work,observations observed,
      const ogi::stop_token& stop) noexcept
      :memory_{memory},max_work_{max_work},observed_{observed},stop_{stop}{}
  work_failure failure() const noexcept { return failure_; }

  // Keep graph/index/coefficient admission inline: extracting word loops must
  // not introduce an out-of-line call at every existing scalar work site.
  bool cancelled() noexcept {
    if(!stop_.stop_requested())return false;
    observed_.cancelled=true;reject(work_failure::cancelled);return true;
  }
  bool room(uint64_t amount) noexcept {
    return amount<=max_work_-observed_.work_units||reject(work_failure::work_limit);
  }
  bool spend(uint64_t amount,uint64_t& counter) noexcept {
    if(cancelled()||!room(amount))return false;
    observed_.work_units+=amount;counter+=amount;return true;
  }

  bool copy_plan(size_t count,size_t width,uint64_t& bytes,uint64_t& after) noexcept;
  bool reserve_words(buffer<uint32_t>&,size_t required,size_t limit,error&) noexcept;
  bool resize_words(buffer<uint32_t>&,size_t required,size_t limit,error&) noexcept;
  // Validate the pool extent, then prepare begin before reserve/copy. Source
  // stays live, unchanged and disjoint from the backing storage through growth.
  // Failure may retain capacity and an initialized append prefix; begin alone
  // is not a published slice. Empty appends still check cancellation.
  bool append_words(buffer<uint32_t>& out,ogi::span<const uint32_t> source,
      size_t& begin,error&) noexcept;
  // Existing caller slices must stay live/disjoint throughout the forward
  // copy. This adds no overlap-safe or transactional-scratch promise.
  bool copy_words(uint32_t* output,ogi::span<const uint32_t> source) noexcept;
  static bool natural_step(void*,ogi::natural_step) noexcept;
};

// Private whole-overwrite workspace. The backing buffer's logical size stays
// zero: prior arithmetic contents are neither initialized pool values nor a
// live range to copy during growth. Borrowed results expire on prepare/growth
// or destruction; the caller keeps every input disjoint from this owner.
class arithmetic_scratch {
  buffer<uint32_t> storage_;
 public:
  explicit arithmetic_scratch(memory_budget& memory) noexcept:storage_{memory,true}{}
  arithmetic_scratch(const arithmetic_scratch&)=delete;
  arithmetic_scratch& operator=(const arithmetic_scratch&)=delete;
  uint32_t* data() noexcept { return storage_.data(); }
  const uint32_t* data() const noexcept { return storage_.data(); }
  size_t capacity() const noexcept { return storage_.capacity(); }
  // Start word lifetimes without value initialization. Only success assigns
  // the required-length span; the kernel must write every word it later reads.
  // A failed preparation can retain grown private capacity, not a count result.
  bool prepare(limb_work&,size_t required,size_t limit,
      ogi::span<uint32_t>& output,error&) noexcept;
};

} // namespace ogi_phylo::exact_count_work_detail
