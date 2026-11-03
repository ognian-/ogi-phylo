#include <ogi_phylo/input.hpp>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
[[noreturn]] void failed(const char* expression,int line) {
  fprintf(stderr,"input_read297:%d %s\n",line,expression);abort();
}
#define CHECK(x) do { if(!(x)) failed(#x,__LINE__); } while(false)
enum class action {bytes,eof,error};
struct event {size_t request;action kind;size_t amount;int error;};
struct state {
  bool active{},capture_first{},capture_close{},inject_close{};
  int source{-1},spool{-1};const event* events{};size_t length{},used{};
  unsigned source_closes{},spool_closes{};bool anonymous{},cloexec{};
  void* pointers[16]{};char retirement[8]{};size_t retired{};
  uint8_t spool_bytes[16]{};ssize_t spool_size{};
} script;
void arm(const event* events,size_t size,bool first=false,bool close_capture=false,bool inject=false) {
  script={};script.active=true;script.events=events;script.length=size;
  script.capture_first=first;script.capture_close=close_capture;script.inject_close=inject;
}
void stop(size_t used) { CHECK(script.used==used);script.active=false; }
constexpr uint8_t abc[]{'A',0,255};
constexpr uint8_t abcd[]{'A',0,255,'D'};
struct standard_input {
  int saved{dup(STDIN_FILENO)};
  standard_input(const uint8_t* data,size_t count) {
    CHECK(saved>=0);int ends[2]{};CHECK(!pipe(ends));
    if(count) CHECK(write(ends[1],data,count)==ssize_t(count));
    CHECK(!close(ends[1])&&dup2(ends[0],STDIN_FILENO)>=0&&!close(ends[0]));
  }
  ~standard_input() { CHECK(dup2(saved,STDIN_FILENO)>=0&&!close(saved)); }
};
struct file {
  char path[48]{"/tmp/ogi-input-read297-XXXXXX"};int fd{mkstemp(path)};
  file(const uint8_t* data,size_t count) {
    CHECK(fd>=0);if(count) CHECK(write(fd,data,count)==ssize_t(count));
  }
  ~file() { CHECK(!close(fd)&&!unlink(path)); }
};
void ledger(const memory_budget& memory,uint64_t peak,uint64_t allocations) {
  CHECK(!memory.current()&&!memory.scratch_current()&&memory.peak()==peak&&
    memory.scratch_peak()==peak&&memory.allocation_count()==allocations&&!memory.tracked_copy_bytes());
}
void metrics(const input_source& source,uint64_t read,uint64_t decoded,uint64_t mapped,bool spooled) {
  const auto& m=source.metrics();
  CHECK(m.source_bytes==read&&m.decoded_bytes==decoded&&m.spool_bytes==(spooled?decoded:0)&&
    m.mapped_bytes==mapped&&m.spooled==spooled&&!m.compressed&&!m.codec_peak_bytes);
}
void error_is(const error& e,errc code,uint64_t offset,const char* message) {
  CHECK(e.code==code&&e.offset==offset&&!strcmp(e.message,message));
}
void retired(const char* expected) {
  CHECK(script.retired==strlen(expected)&&!memcmp(script.retirement,expected,script.retired));
  CHECK(script.source_closes==1);
  if(script.spool>=0) CHECK(script.spool_closes==1&&script.anonymous&&script.cloexec);
  CHECK(script.source>=0&&fcntl(script.source,F_GETFD)<0&&errno==EBADF);
  if(script.spool>=0) CHECK(fcntl(script.spool,F_GETFD)<0&&errno==EBADF);
}
}
extern "C" ssize_t __real_read(int,void*,size_t);
extern "C" int __real_close(int);
extern "C" int __real_dup(int);
extern "C" int __real_mkstemp(char*);
extern "C" int __wrap_dup(int fd) {
  const int result=__real_dup(fd);
  if(script.active&&fd==STDIN_FILENO) { CHECK(script.source<0);script.source=result; }
  return result;
}
extern "C" int __wrap_mkstemp(char* path) {
  const int result=__real_mkstemp(path);
  if(script.active) { CHECK(script.spool<0);script.spool=result; }
  return result;
}
extern "C" ssize_t __wrap_read(int fd,void* data,size_t count) {
  if(!script.active) return __real_read(fd,data,count);
  if(script.source<0&&script.capture_first) script.source=fd;
  if(fd!=script.source) return __real_read(fd,data,count);
  CHECK(script.used<script.length&&script.used<16);
  const auto e=script.events[script.used];script.pointers[script.used++]=data;
  CHECK(count==e.request);
  if(e.kind==action::error) { errno=e.error;return -1; }
  if(e.kind==action::eof) { const auto n=__real_read(fd,data,count);CHECK(!n);return n; }
  CHECK(e.amount&&e.amount<=count);
  const auto n=__real_read(fd,data,e.amount);CHECK(n==ssize_t(e.amount));return n;
}
extern "C" int __wrap_close(int fd) {
  bool observed=false;
  if(script.active) {
    if(script.source<0&&script.capture_close) script.source=fd;
    if(fd==script.source) {
      CHECK(script.retired<sizeof script.retirement);script.retirement[script.retired++]='I';
      ++script.source_closes;observed=true;
    }
    if(fd==script.spool) {
      CHECK(script.retired<sizeof script.retirement);script.retirement[script.retired++]='S';
      ++script.spool_closes;observed=true;struct stat status{};
      CHECK(!fstat(fd,&status));script.anonymous=S_ISREG(status.st_mode)&&!status.st_nlink;
      const auto flags=fcntl(fd,F_GETFD);script.cloexec=flags>=0&&(flags&FD_CLOEXEC);
      script.spool_size=pread(fd,script.spool_bytes,sizeof script.spool_bytes,0);
      CHECK(script.spool_size>=0);
    }
  }
  const int result=__real_close(fd);
  if(observed&&script.inject_close) { CHECK(!result);errno=EIO;return -1; }
  return result;
}
namespace {
void exact_pipe(bool interrupted,bool close_error) {
  standard_input stdin_owner{abc,sizeof abc};memory_budget memory{18};error e{};
  const event plain[]{{2,action::bytes,1,0},{1,action::bytes,1,0},
    {2,action::bytes,1,0},{1,action::eof,0,0}};
  const event interruptions[]{{2,action::error,0,EINTR},{2,action::bytes,1,0},
    {1,action::bytes,1,0},{2,action::error,0,EINTR},{2,action::bytes,1,0},{1,action::eof,0,0}};
  const auto* events=interrupted?interruptions:plain;const size_t n=interrupted?6:4;
  arm(events,n,false,false,close_error);
  { input_source source;
    CHECK(source.open("-",{.max_input_bytes=3,.max_spool_bytes=3,.buffer_bytes=2},memory,e));
    CHECK(e.code==errc::none&&script.used==n&&source.view().size==3&&
      !memcmp(source.view().data,abc,3));metrics(source,3,3,3,true);ledger(memory,18,1);
    CHECK(script.source_closes==1&&!script.spool_closes&&script.spool>=0);
    CHECK(fcntl(STDIN_FILENO,F_GETFD)>=0&&fcntl(stdin_owner.saved,F_GETFD)>=0&&
      fcntl(script.spool,F_GETFD)>=0);
    struct stat status{};CHECK(!fstat(script.spool,&status)&&S_ISREG(status.st_mode)&&!status.st_nlink);
    CHECK(fcntl(script.spool,F_GETFD)&FD_CLOEXEC);
    if(interrupted) CHECK(script.pointers[0]==script.pointers[1]&&script.pointers[3]==script.pointers[4]);
  }
  retired("IS");CHECK(script.spool_size==3&&!memcmp(script.spool_bytes,abc,3));
  ledger(memory,18,1);stop(n);
}
void extra_byte() {
  standard_input stdin_owner{abcd,sizeof abcd};memory_budget memory{18};error e{};
  const event events[]{{2,action::bytes,1,0},{1,action::bytes,1,0},
    {2,action::bytes,1,0},{1,action::bytes,1,0}};
  arm(events,4);
  { input_source source;
    CHECK(!source.open("-",{.max_input_bytes=3,.max_spool_bytes=3,.buffer_bytes=2},memory,e));
    error_is(e,errc::resource_limit,3,"input byte limit exceeded");metrics(source,3,3,0,true);
    CHECK(!source.view().data&&!source.view().size);retired("SI");ledger(memory,18,1);
    CHECK(script.spool_size==3&&!memcmp(script.spool_bytes,abc,3));
  }
  stop(4);
}
void read_errors() {
  for(unsigned body=0;body<2;++body) {
    standard_input stdin_owner{abc,sizeof abc};memory_budget memory{18};error e{};
    const event prefix[]{{2,action::bytes,1,0},{1,action::error,0,EINTR},{1,action::error,0,EIO}};
    const event after_prefix[]{{2,action::bytes,2,0},{2,action::error,0,EAGAIN}};
    arm(body?after_prefix:prefix,body?2:3);
    { input_source source;
      CHECK(!source.open("-",{.max_input_bytes=3,.max_spool_bytes=3,.buffer_bytes=2},memory,e));
      error_is(e,errc::io,body?2:1,"input read failed");
      CHECK(!source.view().data&&!source.view().size);
      metrics(source,body?2:1,body?2:0,0,bool(body));ledger(memory,body?18:0,body?1:0);
      retired(body?"SI":"I");
      if(body) CHECK(script.spool_size==2&&!memcmp(script.spool_bytes,abc,2));
      else CHECK(script.spool<0&&script.pointers[1]==script.pointers[2]);
    }
    stop(body?2:3);
  }
}
void zero_input_limit() {
  for(unsigned extra=0;extra<2;++extra) {
    standard_input stdin_owner{abc,extra?1u:0u};memory_budget memory{18};error e{};
    const event empty[]{{1,action::eof,0,0},{1,action::eof,0,0}};
    const event denied[]{{1,action::bytes,1,0}};arm(extra?denied:empty,extra?1:2);
    { input_source source;const bool ok=source.open("-",{.max_input_bytes=0,.max_spool_bytes=0,.buffer_bytes=2},memory,e);
      CHECK(ok==!extra&&!source.view().data&&!source.view().size);
      if(extra) { error_is(e,errc::resource_limit,0,"input byte limit exceeded");metrics(source,0,0,0,false);ledger(memory,0,0);retired("I"); }
      else { CHECK(e.code==errc::none);metrics(source,0,0,0,true);ledger(memory,18,1);CHECK(script.source_closes==1&&!script.spool_closes); }
    }
    if(!extra) { retired("IS");CHECK(!script.spool_size); }
    stop(extra?1:2);
  }
}
void spool_and_memory_denials() {
  for(unsigned memory_denial=0;memory_denial<2;++memory_denial) {
    standard_input stdin_owner{abc,sizeof abc};memory_budget memory{memory_denial?17u:18u};error e{};
    const event prefix[]{{2,action::bytes,2,0}};arm(prefix,1);
    { input_source source;
      CHECK(!source.open("-",{.max_input_bytes=3,.max_spool_bytes=memory_denial?3u:1u,.buffer_bytes=2},memory,e));
      error_is(e,errc::resource_limit,0,memory_denial?"owned-memory budget exceeded":"temporary spool byte limit exceeded");
      metrics(source,2,0,0,true);CHECK(!source.view().data&&!source.view().size);
      ledger(memory,memory_denial?0:18,memory_denial?0:1);retired("SI");CHECK(!script.spool_size);
    }
    stop(1);
  }
}
void regular_files() {
  { file input{abc,sizeof abc};memory_budget memory{0};error e{};
    const event prefix[]{{2,action::bytes,2,0}};arm(prefix,1,true);
    { input_source source;CHECK(source.open(input.path,{.max_input_bytes=3,.buffer_bytes=2},memory,e));
      CHECK(e.code==errc::none&&source.view().size==3&&!memcmp(source.view().data,abc,3));
      metrics(source,3,3,3,false);ledger(memory,0,0);
      CHECK(script.source>=0&&!script.source_closes&&fcntl(script.source,F_GETFD)>=0);
      e={};CHECK(!source.open(input.path,{},memory,e));error_is(e,errc::io,0,"input source is already open");
      metrics(source,3,3,3,false);CHECK(script.used==1);
    }
    retired("I");stop(1);
    e={};arm(nullptr,0,false,true);
    { input_source source;CHECK(!source.open(input.path,{.max_input_bytes=2,.buffer_bytes=2},memory,e));
      error_is(e,errc::resource_limit,0,"input byte limit exceeded");metrics(source,0,0,0,false); }
    retired("I");stop(0);ledger(memory,0,0);
  }
  { file input{nullptr,0};memory_budget memory{0};error e{};
    const event empty[]{{1,action::eof,0,0}};arm(empty,1,true);
    { input_source source;CHECK(source.open(input.path,{.max_input_bytes=0,.buffer_bytes=2},memory,e));
      CHECK(e.code==errc::none&&!source.view().data&&!source.view().size);metrics(source,0,0,0,false);
      CHECK(script.source>=0&&!script.source_closes&&fcntl(script.source,F_GETFD)>=0);ledger(memory,0,0); }
    retired("I");stop(1);
  }
  memory_budget memory{0};error e{};arm(nullptr,0);
  { input_source source;CHECK(!source.open("not-opened",{.buffer_bytes=0},memory,e));
    error_is(e,errc::resource_limit,0,"input buffer must contain 1..UINT_MAX bytes");
    metrics(source,0,0,0,false);CHECK(!script.source_closes&&script.source<0); }
  stop(0);ledger(memory,0,0);
}
}
int main() {
  exact_pipe(false,false);exact_pipe(true,false);exact_pipe(false,true);
  extra_byte();read_errors();zero_input_limit();spool_and_memory_denials();regular_files();
  puts("PASS U297 input_source: literal binary/range probes, exact cap/offsets, close retirement and whole scratch18/alloc1/copy0 ledger");
}
