#include "exact_count_work_internal.hpp"

namespace ogi_phylo::exact_count_work_detail {
namespace {
void release(void* context,void* data) noexcept {
  static_cast<memory_budget*>(context)->deallocate(data);
}
}
ogi::natural_storage_release release_binding(memory_budget& memory) noexcept {return {&memory,release};}

bool limb_work::copy_plan(size_t count,size_t width,uint64_t& bytes,uint64_t& after) noexcept {
  return (checked_mul(count,width,bytes)&&checked_add(observed_.copied_bytes,bytes,after))||
    reject(work_failure::copy_overflow);
}

bool limb_work::storage_failure(ogi::natural_storage_errc reason) noexcept {
  if(reason==ogi::natural_storage_errc::storage_limit)return reject(work_failure::storage_limit);
  if(reason==ogi::natural_storage_errc::allocation_failure)return reject(work_failure::allocator_failure);
  if(reason==ogi::natural_storage_errc::extent_overflow)return reject(work_failure::pool_overflow);
  return false; // interrupted already has its exact callback failure cause.
}
void* storage_call::allocate(void* context,ogi::size_t bytes) noexcept {
  auto& self=*static_cast<storage_call*>(context);
  return self.work_.memory_.allocate(bytes,self.err_,self.scratch_);
}
bool storage_call::admit(void* context,ogi::natural_storage_event event,ogi::size_t words) noexcept {
  auto& self=*static_cast<storage_call*>(context);auto& work=self.work_;
  if(event==ogi::natural_storage_event::checkpoint)return !work.cancelled();
  if(event==ogi::natural_storage_event::growth){
    if(work.cancelled()||!work.room(words)||!work.copy_plan(words,sizeof(uint32_t),self.bytes_,self.after_))return false;
    return checked_add(work.observed_.growth_copied_bytes,self.bytes_,self.growth_)||
      work.reject(work_failure::growth_overflow);
  }
  // Copy-byte overflow precedes cancellation/WORK, as in the old append.
  if(!work.copy_plan(words,sizeof(uint32_t),self.bytes_,self.after_)||
     !work.spend(words,work.observed_.count_limb_work))return false;
  work.observed_.count_limb_copies+=words;return true;
}
void storage_call::observe(void* context,ogi::natural_storage_event event,ogi::size_t words) noexcept {
  auto& self=*static_cast<storage_call*>(context);auto& work=self.work_;
  if(event==ogi::natural_storage_event::growth){
    work.observed_.work_units+=words;work.observed_.count_limb_work+=words;
    work.observed_.count_limb_copies+=words;work.observed_.growth_copied_bytes=self.growth_;
  }else if(event!=ogi::natural_storage_event::copy)return;
  if(words)work.memory_.note_copy(self.bytes_);
  work.observed_.copied_bytes=self.after_;
}

bool limb_work::natural_step(void* context,ogi::natural_step kind) noexcept {
  auto& self=*static_cast<limb_work*>(context);
  if(kind==ogi::natural_step::product)return self.limb(&self.observed_.count_limb_products);
  if(kind==ogi::natural_step::zero)return self.limb(&self.observed_.count_limb_zeroes);
  if(kind==ogi::natural_step::normalization)return self.limb(&self.observed_.count_limb_normalizations);
  return self.limb();
}

} // namespace ogi_phylo::exact_count_work_detail
