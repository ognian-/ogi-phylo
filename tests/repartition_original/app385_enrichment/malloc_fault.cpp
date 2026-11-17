#include "malloc_fault.hpp"
namespace {thread_local bool armed{},was_hit{};thread_local size_t calls{},target{};thread_local void(*callback)(){};}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t bytes){if(armed){++calls;if(target&&calls==target){was_hit=true;if(callback)callback();else return nullptr;}}return __real_malloc(bytes);}
namespace app385_fault {void begin(size_t at,void(*hook)()) noexcept {calls=0;target=at;callback=hook;was_hit=false;armed=true;}size_t finish() noexcept {armed=false;callback=nullptr;return calls;}bool hit() noexcept{return was_hit;}}
