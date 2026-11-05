#pragma once

#include <ogi_phylo/base.hpp>
#include <ogi/owned_natural.hpp>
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

ogi::natural_storage_release release_binding(memory_budget&) noexcept;
class storage_call;

class limb_work {
  friend class storage_call;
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
  bool storage_failure(ogi::natural_storage_errc) noexcept;
  static bool natural_step(void*,ogi::natural_step) noexcept;
};

// All diagnostic/report/cancellation state is borrowed only for one call.
// Generic owners retain release_binding(memory), never this adapter's address.
class storage_call {
  limb_work& work_;
  error& err_;
  bool scratch_;
  uint64_t bytes_{},after_{},growth_{};
  static void* allocate(void*,ogi::size_t) noexcept;
  static bool admit(void*,ogi::natural_storage_event,ogi::size_t) noexcept;
  static void observe(void*,ogi::natural_storage_event,ogi::size_t) noexcept;
 public:
  storage_call(limb_work& work,error& err,bool scratch) noexcept
      :work_{work},err_{err},scratch_{scratch}{}
  storage_call(const storage_call&)=delete;
  storage_call& operator=(const storage_call&)=delete;
  // Allocation-only is used for the exact empty final-root reservation,
  // preserving allocation before the append's cancellation/work admission.
  ogi::natural_storage_call callbacks(bool metered=true) noexcept {
    return {this,allocate,metered?admit:nullptr,metered?observe:nullptr};
  }
};

} // namespace ogi_phylo::exact_count_work_detail
