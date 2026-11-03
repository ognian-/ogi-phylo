#include "exact_count_work_internal.hpp"
#include <ogi/capacity_plan.hpp>

namespace ogi_phylo::exact_count_work_detail {

bool limb_work::copy_plan(size_t count,size_t width,uint64_t& bytes,uint64_t& after) noexcept {
  return (checked_mul(count,width,bytes)&&checked_add(observed_.copied_bytes,bytes,after))||
    reject(work_failure::copy_overflow);
}

bool limb_work::reserve_words(buffer<uint32_t>& out,size_t required,size_t limit,error& err) noexcept {
  if(required<=out.capacity())return true;
  const auto capacity=ogi::try_geometric_capacity(out.capacity(),required,limit,16);
  if(!capacity)return reject(work_failure::storage_limit);
  const auto moved=out.size();uint64_t bytes{},after{},growth{};
  if(cancelled()||!room(moved)||!copy_plan(moved,sizeof(uint32_t),bytes,after))return false;
  if(!checked_add(observed_.growth_copied_bytes,bytes,growth))return reject(work_failure::growth_overflow);
  if(!out.reserve(*capacity,err))return reject(work_failure::allocator_failure);
  // buffer::reserve has copied and note_copy'd the old live range. Record it
  // immediately: no later fallible/cancellation gate can erase actual work.
  observed_.work_units+=moved;observed_.count_limb_work+=moved;observed_.count_limb_copies+=moved;
  observed_.copied_bytes=after;observed_.growth_copied_bytes=growth;return true;
}

bool limb_work::resize_words(buffer<uint32_t>& out,size_t required,size_t limit,error& err) noexcept {
  if(!reserve_words(out,required,limit,err))return false;
  const auto grown=required>out.size()?required-out.size():0;
  if(!spend(grown,observed_.count_limb_work))return false;
  if(!out.resize(required,err))return reject(work_failure::allocator_failure);
  observed_.count_limb_zeroes+=grown;return true;
}

bool limb_work::append_words(buffer<uint32_t>& out,ogi::span<const uint32_t> source,
    size_t& begin,error& err) noexcept {
  const auto limit=__SIZE_MAX__/sizeof(uint32_t);
  const auto start=out.size();
  if(start>limit||source.count>limit-start)return reject(work_failure::pool_overflow);
  begin=start;
  if(!reserve_words(out,start+source.count,limit,err)||cancelled())return false;
  for(size_t i=0;i<source.count;++i){
    uint64_t bytes{},after{};
    if(!copy_plan(1,sizeof(uint32_t),bytes,after)||!limb(&observed_.count_limb_copies))return false;
    // The full reserve prevents push from growing. Each completed push adds
    // one initialized word; a denied step leaves no uninitialized live tail.
    if(!out.push(source.data[i],err))return reject(work_failure::allocator_failure);
    memory_.note_copy(bytes);observed_.copied_bytes=after;
  }
  return true;
}

bool arithmetic_scratch::prepare(limb_work& work,size_t required,size_t limit,
    ogi::span<uint32_t>& output,error& err) noexcept {
  if(!work.reserve_words(storage_,required,limit,err)||work.cancelled())return false;
  // Default initialization starts scalar lifetimes without storing values.
  // Both kernels write every scratch word before reading it.
  for(size_t i=0;i<required;++i)::new(static_cast<void*>(storage_.data()+i)) uint32_t;
  output={storage_.data(),required};return true;
}

bool limb_work::copy_words(uint32_t* output,ogi::span<const uint32_t> source) noexcept {
  for(size_t i=0;i<source.count;++i){
    uint64_t bytes{},after{};
    if(!copy_plan(1,sizeof(uint32_t),bytes,after)||!limb(&observed_.count_limb_copies))return false;
    output[i]=source.data[i];memory_.note_copy(bytes);observed_.copied_bytes=after;
  }
  return true;
}

bool limb_work::natural_step(void* context,ogi::natural_step kind) noexcept {
  auto& self=*static_cast<limb_work*>(context);
  if(kind==ogi::natural_step::product)return self.limb(&self.observed_.count_limb_products);
  if(kind==ogi::natural_step::zero)return self.limb(&self.observed_.count_limb_zeroes);
  if(kind==ogi::natural_step::normalization)return self.limb(&self.observed_.count_limb_normalizations);
  return self.limb();
}

} // namespace ogi_phylo::exact_count_work_detail
