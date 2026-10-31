#include <ogi_phylo/input.hpp>
#include <ogi_phylo/graph.hpp>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace {
[[noreturn]]void test_failure(const char* expression,int line){fprintf(stderr,"FD consumers:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))test_failure(#x,__LINE__);}while(false)
enum class mode {plain,interrupted_short,partial_block,partial_first,zero,negative};
struct script_state {
  bool active{},spool{},anonymous{},cloexec{};int fd{-1};mode action{};unsigned step{};
  uint64_t calls{},bytes{};uint8_t observed[32]{};ssize_t observed_size{};
} script;
void arm(bool spool,int fd,mode action){script={};script.active=true;script.spool=spool;script.fd=fd;script.action=action;}
void disarm(){script.active=false;}
constexpr uint8_t input_bytes[]{'a','b',0,'d','e','f',255,'h','i','j'};
struct standard_input {
  int saved{dup(STDIN_FILENO)};
  standard_input(){CHECK(saved>=0);int descriptors[2]{};CHECK(!pipe(descriptors));
    CHECK(write(descriptors[1],input_bytes,sizeof input_bytes)==ssize_t(sizeof input_bytes));
    CHECK(!close(descriptors[1])&&dup2(descriptors[0],STDIN_FILENO)>=0&&!close(descriptors[0]));}
  ~standard_input(){CHECK(dup2(saved,STDIN_FILENO)>=0&&!close(saved));}
};
struct temporary {
  char path[48]{"/tmp/ogi-FD-consumers-XXXXXX"};int fd{mkstemp(path)};
  ~temporary(){if(fd>=0)close(fd);unlink(path);}
};
}
extern "C" ssize_t __real_write(int,const void*,size_t);
extern "C" ssize_t __wrap_write(int fd,const void* data,size_t count){
  if(!script.active)return __real_write(fd,data,count);
  if(script.spool&&script.fd<0){struct stat state{};
    if(!fstat(fd,&state)&&S_ISREG(state.st_mode)&&!state.st_nlink){script.fd=fd;script.anonymous=true;const auto flags=fcntl(fd,F_GETFD);script.cloexec=flags>=0&&(flags&FD_CLOEXEC);}}
  if(fd!=script.fd)return __real_write(fd,data,count);
  ++script.calls;const auto step=script.step++;
  if(script.action==mode::interrupted_short&&!step){errno=EINTR;return -1;}
  if(script.action==mode::zero)return 0;
  if(script.action==mode::negative){errno=EIO;return -1;}
  if((script.action==mode::partial_block&&step>=2)||(script.action==mode::partial_first&&step)){errno=EAGAIN;return -1;}
  if((script.action==mode::interrupted_short&&step==1)||(script.action==mode::partial_block&&step==1)||(script.action==mode::partial_first&&!step))
    if(count>1)count=1;
  const auto result=__real_write(fd,data,count);
  if(result>0){script.bytes+=uint64_t(result);
    // Read back the real unlinked spool while the caller still owns its FD;
    // no observer dup keeps it alive after the public failure returns.
    if(script.spool)script.observed_size=pread(fd,script.observed,sizeof script.observed,0);}
  return result;
}
namespace {
void input_success(){
  standard_input stdin_owner;memory_budget memory{1024};error err{};int descriptor=-1;
  {input_source source;arm(true,-1,mode::interrupted_short);
    const bool ok=source.open("-",{.max_input_bytes=100,.max_spool_bytes=100,.buffer_bytes=4},memory,err);disarm();
    CHECK(ok&&err.code==errc::none&&source.view().size==10&&!memcmp(source.view().data,input_bytes,10));
    const auto& m=source.metrics();CHECK(m.source_bytes==10&&m.decoded_bytes==10&&m.spool_bytes==10&&m.mapped_bytes==10&&m.spooled&&!m.compressed&&!m.codec_peak_bytes);
    CHECK(script.calls==5&&script.bytes==10&&script.anonymous&&script.cloexec&&script.observed_size==10&&!memcmp(script.observed,input_bytes,10));
    descriptor=script.fd;CHECK(descriptor>=0&&fcntl(descriptor,F_GETFD)>=0&&fcntl(stdin_owner.saved,F_GETFD)>=0);
    CHECK(!memory.current()&&memory.peak()==20&&memory.scratch_peak()==20&&memory.allocation_count()==1&&!memory.tracked_copy_bytes());}
  CHECK(fcntl(descriptor,F_GETFD)<0&&errno==EBADF);CHECK(!memory.current()&&!memory.scratch_current());
}
void input_failures(){
  for(unsigned which=0;which<3;++which){standard_input stdin_owner;memory_budget memory{1024};error err{};
    {input_source source;arm(true,-1,which==0?mode::partial_block:which==1?mode::zero:mode::plain);
      const input_limits limits{.max_input_bytes=100,.max_spool_bytes=which==2?3u:100u,.buffer_bytes=4};
      const bool ok=source.open("-",limits,memory,err);disarm();CHECK(!ok&&!source.view().data&&!source.view().size);
      const auto& m=source.metrics();CHECK(m.spooled&&!m.compressed&&!m.mapped_bytes&&!m.codec_peak_bytes);
      if(which==0){CHECK(err.code==errc::io&&err.offset==3&&!strcmp(err.message,"temporary spool write failed"));
        CHECK(m.source_bytes==6&&m.decoded_bytes==2&&m.spool_bytes==2&&script.calls==3&&script.bytes==3&&script.observed_size==3&&!memcmp(script.observed,input_bytes,3));}
      else if(which==1){CHECK(err.code==errc::io&&!err.offset&&!strcmp(err.message,"temporary spool write failed"));
        CHECK(m.source_bytes==2&&!m.decoded_bytes&&!m.spool_bytes&&script.calls==1&&!script.bytes&&!script.observed_size);}
      else{CHECK(err.code==errc::resource_limit&&err.offset==2&&!strcmp(err.message,"temporary spool byte limit exceeded"));
        CHECK(m.source_bytes==6&&m.decoded_bytes==2&&m.spool_bytes==2&&script.calls==1&&script.bytes==2&&script.observed_size==2&&!memcmp(script.observed,input_bytes,2));}
      CHECK(script.anonymous&&script.cloexec&&script.fd>=0&&fcntl(script.fd,F_GETFD)<0&&errno==EBADF);
      CHECK(fcntl(stdin_owner.saved,F_GETFD)>=0&&!memory.current()&&!memory.scratch_current()&&memory.allocation_count()==1);}
    CHECK(!memory.current()&&!memory.scratch_current());}
}
struct dump_fixture {
  memory_budget memory{8*1024*1024};load_options options{.memory=&memory};graph value{};error err{};
  dump_fixture(){CHECK(value.initialize({.nodes=2,.edges=1,.strings=3001,.samples=1},options,err));
    value.strings[0]='A';constexpr uint8_t pattern[]{0,255,'A'};for(size_t i=0;i<3000;++i)value.strings[i+1]=pattern[i%3];
    value.reference_sequence={0,1};value.nodes[0].source_id=0;value.nodes[1].source_id=1;
    value.nodes[1].compat_sample_present=true;value.nodes[1].compat_sample={1,3000};value.nodes[1].samples_begin=0;value.nodes[1].sample_count=1;value.samples[0]={1,3000};
    value.edges[0]={.source_id=0,.parent=0,.child=1,.clade=0,.weight=1.0f};CHECK(finalize_graph(value,options,err)&&validate_semantics(value,options,err));}
};
size_t golden(char* bytes,size_t capacity){
  const char head[]{"R\t41\nN\t0\tua\t\t\nN\t1\tleaf\t"},tail[]{"\t\nE\t0\t0\t1\t3f800000\t\n"};
  constexpr size_t count=sizeof(head)-1+6000+sizeof(tail)-1;CHECK(capacity>=count);
  size_t at{};memcpy(bytes,head,sizeof(head)-1);at+=sizeof(head)-1;
  for(unsigned i=0;i<1000;++i){memcpy(bytes+at,"00ff41",6);at+=6;}
  memcpy(bytes+at,tail,sizeof(tail)-1);at+=sizeof(tail)-1;CHECK(at==count);return at;
}
void dump_contract(){
  dump_fixture fixture;temporary file;CHECK(file.fd>=0);char expected[7000]{},actual[7000]{};const auto size=golden(expected,sizeof expected);
  const auto current=fixture.memory.current(),peak=fixture.memory.peak(),allocations=fixture.memory.allocation_count(),copies=fixture.memory.tracked_copy_bytes();const auto flags=fcntl(file.fd,F_GETFD);
  for(unsigned which=0;which<5;++which){CHECK(!ftruncate(file.fd,0)&&lseek(file.fd,0,SEEK_SET)==0);error err{};
    arm(false,file.fd,which==0?mode::plain:which==1?mode::interrupted_short:which==2?mode::partial_first:which==3?mode::zero:mode::negative);
    const bool ok=dump_graph(fixture.value,file.fd,err);disarm();const auto count=pread(file.fd,actual,sizeof actual,0);CHECK(count>=0);
    if(which<2){CHECK(ok&&err.code==errc::none&&size_t(count)==size&&!memcmp(actual,expected,size)&&script.bytes==size);}
    else{CHECK(!ok&&err.code==errc::io&&!err.offset);
      if(which==2)CHECK(!strcmp(err.message,"dump write failed")&&count==1&&actual[0]=='R'&&script.calls==2&&script.bytes==1);
      else if(which==3)CHECK(!strcmp(err.message,"dump write made no progress")&&!count&&script.calls==1&&!script.bytes);
      else CHECK(!strcmp(err.message,"dump write failed")&&!count&&script.calls==1&&!script.bytes);}
    CHECK(fcntl(file.fd,F_GETFD)==flags&&fixture.memory.current()==current&&fixture.memory.peak()==peak&&fixture.memory.allocation_count()==allocations&&fixture.memory.tracked_copy_bytes()==copies);
    CHECK(fixture.value.reference_sequence.size==1&&fixture.value.strings[0]=='A'&&fixture.value.nodes.size()==2&&fixture.value.edges.size()==1&&fixture.value.edges[0].weight==1.0f);
    constexpr uint8_t pattern[]{0,255,'A'};for(size_t i=0;i<3000;++i)CHECK(fixture.value.strings[i+1]==pattern[i%3]);}
}
}
int main(){input_success();input_failures();dump_contract();puts("PASS: actual input spool offsets/lifetime/budget and graph dump literal bytes/error ownership");}
