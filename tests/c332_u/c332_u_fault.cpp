#include <ogi_phylo/rs_fold.hpp>
#include <ogi_phylo/rs_tree.hpp>
#include "c332_u_fault.hpp"
#include <ogi/atomic.hpp>
#include <pthread.h>
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
namespace {
bool ready{},armed{};pthread_t controller{};
uint64_t ordinal{},count{},hits{},sizes[32768]{};
bool mask_pending{};uint64_t getter_hits{};
void bind_controller() noexcept {
  if(!ogi::atomic_load(&ready,ogi::memory_order::acquire)) {
    controller=pthread_self();ogi::atomic_store(&ready,true,ogi::memory_order::release);
  }
}
bool induce(ogi_phylo::error& e) noexcept {
  if(!__atomic_load_n(&mask_pending,__ATOMIC_ACQUIRE))return false;
  if(pthread_equal(pthread_self(),controller))return false;
  bool expected=true;
  if(!__atomic_compare_exchange_n(&mask_pending,&expected,false,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return false;
  __atomic_fetch_add(&getter_hits,uint64_t{1},__ATOMIC_RELAXED);
  e={ogi_phylo::errc::invalid_graph,332,"C332 induced public getter failure"};return true;
}
}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t bytes) {
  if(!ogi::atomic_load(&ready,ogi::memory_order::acquire)||!pthread_equal(pthread_self(),controller)||!armed)
    return __real_malloc(bytes);
  const auto at=++count;if(at<=32768)sizes[at-1]=bytes;
  if(at==ordinal){++hits;errno=ENOMEM;return nullptr;}
  return __real_malloc(bytes);
}
namespace u332::fault {
void begin(uint64_t at) {
  bind_controller();count=hits=0;ordinal=at;armed=true;
}
uint64_t end(){armed=false;return hits;}
uint64_t calls(){return count;}
uint64_t size_at(uint64_t at){if(!at||at>count||at>32768)abort();return sizes[at-1];}
void arm_worker_mask(){bind_controller();__atomic_store_n(&getter_hits,uint64_t{0},__ATOMIC_RELEASE);__atomic_store_n(&mask_pending,true,__ATOMIC_RELEASE);}
void disarm_worker_mask(){__atomic_store_n(&mask_pending,false,__ATOMIC_RELEASE);}
uint64_t mask_hits(){return __atomic_load_n(&getter_hits,__ATOMIC_ACQUIRE);}
}
// Itanium names are derived from the completed public declarations, not nm.
extern "C" bool real_fold_mask(const ogi_phylo::rs_fold*,uint64_t,uint64_t,uint8_t&,ogi_phylo::error&) noexcept
  asm("__real__ZNK9ogi_phylo7rs_fold4maskEmmRhRNS_5errorE");
extern "C" bool wrap_fold_mask(const ogi_phylo::rs_fold*,uint64_t,uint64_t,uint8_t&,ogi_phylo::error&) noexcept
  asm("__wrap__ZNK9ogi_phylo7rs_fold4maskEmmRhRNS_5errorE");
extern "C" bool wrap_fold_mask(const ogi_phylo::rs_fold* self,uint64_t leaf,uint64_t site,uint8_t& value,ogi_phylo::error& e) noexcept {
  return induce(e)?false:real_fold_mask(self,leaf,site,value,e);
}
extern "C" bool real_tree_mask(const ogi_phylo::rs_tree*,uint64_t,uint64_t,uint8_t&,ogi_phylo::error&) noexcept
  asm("__real__ZNK9ogi_phylo7rs_tree4maskEmmRhRNS_5errorE");
extern "C" bool wrap_tree_mask(const ogi_phylo::rs_tree*,uint64_t,uint64_t,uint8_t&,ogi_phylo::error&) noexcept
  asm("__wrap__ZNK9ogi_phylo7rs_tree4maskEmmRhRNS_5errorE");
extern "C" bool wrap_tree_mask(const ogi_phylo::rs_tree* self,uint64_t leaf,uint64_t site,uint8_t& value,ogi_phylo::error& e) noexcept {
  return induce(e)?false:real_tree_mask(self,leaf,site,value,e);
}
