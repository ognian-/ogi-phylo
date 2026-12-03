#include "u333_fault.hpp"
#include <larch3/rs_fold.hpp>
#include <errno.h>
#include <stdlib.h>
// Serial, controller-only originals. Link with --wrap=malloc and the public
// share_from symbol named in proposed-CMake.cmake. No private seam is used.
namespace {bool armed{};u333::fault::kind selected{};uint64_t target{},count{},hits{},sizes[32768]{};}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t n){
  if(armed&&selected==u333::fault::kind::allocation){const auto at=++count;if(at<=32768)sizes[at-1]=n;if(at==target){++hits;errno=ENOMEM;return nullptr;}}
  return __real_malloc(n);
}
extern "C" bool real_share(matsen::rs_fold*,const matsen::rs_fold&,matsen::error&) noexcept
  asm("__real__ZN6matsen7rs_fold10share_fromERKS0_RNS_5errorE");
extern "C" bool wrap_share(matsen::rs_fold*,const matsen::rs_fold&,matsen::error&) noexcept
  asm("__wrap__ZN6matsen7rs_fold10share_fromERKS0_RNS_5errorE");
extern "C" bool wrap_share(matsen::rs_fold* to,const matsen::rs_fold& from,matsen::error& e) noexcept {
  if(armed&&selected==u333::fault::kind::share&&++count==target){++hits;return matsen::fail(e,matsen::errc::resource_limit,333,"induced public share refusal");}
  return real_share(to,from,e);
}
namespace u333::fault {
void begin(kind k,uint64_t at) noexcept {selected=k;target=at;count=hits=0;armed=true;}
uint64_t end() noexcept {armed=false;return hits;}
uint64_t calls() noexcept{return count;}
uint64_t request(uint64_t n) noexcept{if(!n||n>count||n>32768)abort();return sizes[n-1];}
}
