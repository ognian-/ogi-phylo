#include "fault.hpp"
namespace {thread_local bool armed{},struck{};thread_local size_t at{},target{};thread_local ogi::stop_source* stop{};}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t size){if(armed){++at;if(target&&at==target){struck=true;if(stop)(void)stop->request_stop();else return nullptr;}}return __real_malloc(size);}
namespace ordinary384_fault {
void begin(size_t ordinal,ogi::stop_source* cancellation) noexcept{at=0;target=ordinal;stop=cancellation;struck=false;armed=true;}
size_t finish() noexcept{armed=false;stop=nullptr;return at;}
bool hit() noexcept{return struck;}
}
