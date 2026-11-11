#include "u342_fault.hpp"
#include <ogi_phylo/base.hpp>
#include <errno.h>
#include <stdlib.h>
namespace {
bool armed{},deny_all{};
uint64_t target{},count{},hits{},currents[512]{};
size_t sizes[512]{};
const ogi_phylo::memory_budget* observed{};
bool refuse(size_t bytes) noexcept {
  if(!armed)return false;
  const auto ordinal=++count;
  if(ordinal<=512){sizes[ordinal-1]=bytes;currents[ordinal-1]=observed?observed->current():0;}
  if(deny_all||ordinal==target){++hits;errno=ENOMEM;return true;}
  return false;
}
}
extern "C" void* __real_malloc(size_t);
extern "C" void* __real_calloc(size_t,size_t);
extern "C" void* __real_realloc(void*,size_t);
extern "C" void* __wrap_malloc(size_t bytes){
  if(refuse(bytes))return nullptr;
  return __real_malloc(bytes);
}
extern "C" void* __wrap_calloc(size_t count,size_t bytes){
  const auto requested=bytes&&count>__SIZE_MAX__/bytes?__SIZE_MAX__:count*bytes;
  if(refuse(requested))return nullptr;
  return __real_calloc(count,bytes);
}
extern "C" void* __wrap_realloc(void* prior,size_t bytes){
  if(refuse(bytes))return nullptr;
  return __real_realloc(prior,bytes);
}
namespace u342::fault {
void begin(uint64_t at,bool deny,const ogi_phylo::memory_budget* memory) noexcept {
  target=at;deny_all=deny;observed=memory;count=hits=0;armed=true;
}
uint64_t end() noexcept {armed=false;observed=nullptr;return hits;}
uint64_t calls() noexcept{return count;}
size_t request(uint64_t at) noexcept{if(!at||at>count||at>512)abort();return sizes[at-1];}
uint64_t current_at(uint64_t at) noexcept{if(!at||at>count||at>512)abort();return currents[at-1];}
}
