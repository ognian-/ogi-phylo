// Existing independently authored POSIX transport-wrapper pattern, narrowed
// to the current synchronous call. No production/private interface is used.
#include "io_fault.hpp"
#include "io_files.hpp"
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <sys/mman.h>
#include <unistd.h>

extern "C" int __real_open(const char*,int,...);
extern "C" ssize_t __real_write(int,const void*,size_t);
extern "C" int __real_close(int);
extern "C" void* __real_mmap(void*,size_t,int,int,int,off_t);
extern "C" int __real_munmap(void*,size_t);
extern "C" void* __real_malloc(size_t);

namespace app368_io {
namespace {
struct mapping {void* address{};size_t bytes{};};
struct state {
  bool active{};fault mode{};const char* archive{};int archive_fd{-1};
  ogi::stop_source* cancellation{};io_observation seen{};mapping held[64]{};
} current;
struct allocation_state {bool active{};uint64_t ordinal{};allocation_observation seen{};} allocation;
void cancel(){IO368(current.cancellation&&current.cancellation->request_stop());current.seen.triggered=true;}
}
void arm(fault mode,const char* archive,ogi::stop_source* cancellation){
  IO368(!current.active);current={};current.active=true;current.mode=mode;
  current.archive=archive;current.archive_fd=-1;current.cancellation=cancellation;
}
io_observation disarm(){IO368(current.active);current.active=false;return current.seen;}
void reject_allocation(uint64_t ordinal){IO368(!allocation.active&&ordinal);allocation={true,ordinal,{}};}
allocation_observation finish_allocation(){IO368(allocation.active);allocation.active=false;return allocation.seen;}
}

extern "C" void* __wrap_malloc(size_t bytes){
  auto& s=app368_io::allocation;if(s.active&&++s.seen.attempts==s.ordinal){++s.seen.rejected;errno=ENOMEM;return nullptr;}return __real_malloc(bytes);
}

extern "C" int __wrap_open(const char* path,int flags,...){
  mode_t mode{};if(flags&O_CREAT){va_list arguments;va_start(arguments,flags);mode=mode_t(va_arg(arguments,int));va_end(arguments);}
  const int fd=flags&O_CREAT?__real_open(path,flags,mode):__real_open(path,flags);
  auto& s=app368_io::current;
  if(s.active&&s.archive&&path&&!strcmp(path,s.archive)&&fd>=0)s.archive_fd=fd;
  return fd;
}
extern "C" ssize_t __wrap_write(int fd,const void* data,size_t bytes){
  using namespace app368_io;auto& s=current;
  if(!s.active||fd<=2)return __real_write(fd,data,bytes);
  ++s.seen.writes;
  if((s.mode==fault::short_writes||s.mode==fault::write_error)&&!s.seen.interrupts){++s.seen.interrupts;errno=EINTR;return -1;}
  if(s.mode==fault::write_error&&s.seen.written>=17){s.seen.triggered=true;errno=EIO;return -1;}
  size_t count=bytes;
  if((s.mode==fault::short_writes||s.mode==fault::write_error)&&count>7)count=7;
  if(s.mode==fault::write_error&&count>17-s.seen.written)count=size_t(17-s.seen.written);
  if(count<bytes)++s.seen.partials;
  const auto done=__real_write(fd,data,count);
  if(done>0){s.seen.written+=uint64_t(done);if(s.mode==fault::cancel_after_write&&!s.seen.triggered)cancel();}
  return done;
}
extern "C" void* __wrap_mmap(void* address,size_t bytes,int protection,int flags,int fd,off_t offset){
  using namespace app368_io;void* mapped=__real_mmap(address,bytes,protection,flags,fd,offset);auto& s=current;
  if(s.active&&mapped!=MAP_FAILED){
    unsigned slot{};while(slot<64&&s.held[slot].address)++slot;IO368(slot<64);
    s.held[slot]={mapped,bytes};++s.seen.maps;++s.seen.active_mappings;s.seen.map_bytes+=bytes;
    if(s.mode==fault::cancel_after_map&&!s.seen.triggered)cancel();
  }
  return mapped;
}
extern "C" int __wrap_munmap(void* address,size_t bytes){
  using namespace app368_io;auto& s=current;
  if(s.active)for(auto& item:s.held)if(item.address==address){IO368(item.bytes==bytes&&s.seen.active_mappings);item={};++s.seen.unmaps;--s.seen.active_mappings;break;}
  return __real_munmap(address,bytes);
}
extern "C" int __wrap_close(int fd){
  using namespace app368_io;auto& s=current;
  if(!s.active||fd!=s.archive_fd)return __real_close(fd);
  ++s.seen.closes;s.archive_fd=-1;const int result=__real_close(fd);
  if(s.mode==fault::read_close_error){IO368(result==0);s.seen.triggered=true;errno=EIO;return -1;}
  return result;
}
