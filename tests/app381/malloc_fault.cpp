// Closed App380 wrapper mechanics, renamed. Only this test executable links it.
#include "malloc_fault.hpp"
namespace {thread_local bool armed{},was_hit{};thread_local size_t ordinal{},target{};thread_local void(*callback)(){};}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t bytes){if(armed){++ordinal;if(target&&ordinal==target){was_hit=true;if(callback)callback();else return nullptr;}}return __real_malloc(bytes);}
namespace app381_fault {
void begin(size_t fail_at,void(*hook)()) noexcept {ordinal=0;target=fail_at;callback=hook;was_hit=false;armed=true;}
size_t finish() noexcept {armed=false;callback=nullptr;return ordinal;}
bool hit() noexcept {return was_hit;}
}

