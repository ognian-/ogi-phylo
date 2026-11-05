#include <ogi_phylo/input.hpp>
#include <ogi_phylo/rs_spr.hpp>
#include "rs_spr_batch_fixture.hpp"
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
#define CHECK(x) do{if(!(x)){fprintf(stderr,"input/archive ownership:%d %s\n",__LINE__,#x);abort();}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr uint8_t binary[]{'A',0,255,'D'};
struct file {
  char path[64]{"/tmp/ogi-input-owner-XXXXXX"};int fd{mkstemp(path)};
  file(){CHECK(fd>=0);}~file(){if(fd>=0)CHECK(!close(fd));CHECK(!unlink(path));}
  void bytes(const uint8_t* p,size_t n){CHECK(!ftruncate(fd,0)&&lseek(fd,0,SEEK_SET)==0);if(n)CHECK(write(fd,p,n)==ssize_t(n));}
};
struct standard_input {
  int saved{dup(STDIN_FILENO)};
  standard_input(const uint8_t* bytes,size_t n){CHECK(saved>=0);int p[2]{};CHECK(!pipe(p));CHECK(write(p[1],bytes,n)==ssize_t(n));CHECK(!close(p[1])&&dup2(p[0],STDIN_FILENO)>=0&&!close(p[0]));}
  ~standard_input(){CHECK(dup2(saved,STDIN_FILENO)>=0&&!close(saved));}
};
struct trace {
  bool active{},mapped{},fail_stat{},fail_map{};const char* path{};int fd{-1},stat_error{EIO},map_error{ENOMEM},close_error{},reuse_from{-1},reused{-1};
  unsigned stats{},reads{},maps{},unmaps{},closes{},unmap_failures{};void* mapping{};size_t extent{};char order[8]{};unsigned order_size{};
} io;
void arm(const char* path){io={};io.active=true;io.path=path;}
void stop(){io.active=false;}
void mark(char c){CHECK(io.order_size<sizeof io.order);io.order[io.order_size++]=c;}
void order(const char* s){CHECK(io.order_size==strlen(s)&&!memcmp(io.order,s,io.order_size));}
void exact_error(const error& e,errc code,const char* text){CHECK(e.code==code&&!e.offset&&!strcmp(e.message,text));}
void view(const input_source& s,const uint8_t* p,size_t n){CHECK(s.view().size==n&&(!n||!::memcmp(s.view().data,p,n)));}
void unmapped(const input_source& s){CHECK(!s.view().data&&!s.view().size);}
void drained(const memory_budget& m){CHECK(!m.current()&&!m.scratch_current());}
void metrics(const input_source& s,uint64_t size,bool spooled,bool compressed){const auto& m=s.metrics();CHECK(m.decoded_bytes==size&&m.spool_bytes==(spooled?size:0)&&m.mapped_bytes==size&&m.spooled==spooled&&m.compressed==compressed);}
}
extern "C" int __real_open(const char*,int,...);
extern "C" int __real_fstat(int,struct stat*);
extern "C" ssize_t __real_read(int,void*,size_t);
extern "C" void* __real_mmap(void*,size_t,int,int,int,off_t);
extern "C" int __real_munmap(void*,size_t);
extern "C" int __real_close(int);
extern "C" int __wrap_open(const char* path,int flags,...){
  mode_t mode{};if(flags&O_CREAT){va_list a;va_start(a,flags);mode=mode_t(va_arg(a,int));va_end(a);}
  const int r=(flags&O_CREAT)?__real_open(path,flags,mode):__real_open(path,flags);
  if(io.active&&path&&io.path&&!strcmp(path,io.path)&&r>=0)io.fd=r;return r;
}
extern "C" int __wrap_fstat(int fd,struct stat* s){
  if(!io.active||fd!=io.fd)return __real_fstat(fd,s);++io.stats;
  if(io.fail_stat){errno=io.stat_error;return -1;}return __real_fstat(fd,s);
}
extern "C" ssize_t __wrap_read(int fd,void* p,size_t n){if(io.active&&fd==io.fd)++io.reads;return __real_read(fd,p,n);}
extern "C" void* __wrap_mmap(void* at,size_t n,int prot,int flags,int fd,off_t offset){
  if(!io.active||fd!=io.fd)return __real_mmap(at,n,prot,flags,fd,offset);++io.maps;
  CHECK(n&&prot==PROT_READ&&flags==MAP_PRIVATE&&!offset);
  if(io.fail_map){errno=io.map_error;return MAP_FAILED;}
  io.mapping=__real_mmap(at,n,prot,flags,fd,offset);io.extent=n;io.mapped=io.mapping!=MAP_FAILED;return io.mapping;
}
extern "C" int __wrap_munmap(void* p,size_t n){
  if(!io.active||!io.mapped||p!=io.mapping)return __real_munmap(p,n);++io.unmaps;mark('U');CHECK(n==io.extent);
  if(io.unmap_failures){--io.unmap_failures;errno=EBUSY;return -1;}
  const int r=__real_munmap(p,n);if(!r)io.mapped=false;return r;
}
extern "C" int __wrap_close(int fd){
  if(!io.active||fd!=io.fd)return __real_close(fd);++io.closes;mark('C');const int r=__real_close(fd);
  if(io.close_error){CHECK(!r);if(io.reuse_from>=0)io.reused=dup2(io.reuse_from,fd);errno=io.close_error;return -1;}return r;
}
namespace {
void regular_failures_retry_and_priority(){
  file input;input.bytes(binary,sizeof binary);memory_budget memory{0};error e{};
  for(unsigned failure=0;failure<2;++failure){
    int held_fd=-1;{input_source source;arm(input.path);io.fail_stat=!failure;io.fail_map=bool(failure);
    CHECK(!source.open(input.path,{.max_input_bytes=4,.buffer_bytes=2},memory,e));unmapped(source);
    exact_error(e,errc::io,failure?"input mmap failed":"cannot stat input");
    CHECK(io.stats==1&&io.closes==1&&io.maps==failure&&io.reads==failure);order("C");
    CHECK(source.metrics().source_bytes==(failure?2u:0u)&&!source.metrics().decoded_bytes&&!source.metrics().mapped_bytes);drained(memory);stop();
    e={};arm(input.path);CHECK(source.open(input.path,{.max_input_bytes=4,.buffer_bytes=2},memory,e));view(source,binary,4);metrics(source,4,false,false);
    CHECK(io.stats==1&&io.maps==1&&io.reads==1&&!io.closes&&source.metrics().source_bytes==4);drained(memory);
    const int fd=io.fd;const auto* address=source.view().data;
    e={};CHECK(!source.open("/never-opened",{},memory,e));exact_error(e,errc::io,"input source is already open");CHECK(source.view().data==address);view(source,binary,4);
    // The source remains live until the containing scope ends below.
    stop();CHECK(fcntl(fd,F_GETFD)>=0);held_fd=fd;
    }CHECK(fcntl(held_fd,F_GETFD)<0&&errno==EBADF);
  }
  arm(input.path);{input_source source;CHECK(!source.open(input.path,{.max_input_bytes=3,.buffer_bytes=2},memory,e));exact_error(e,errc::resource_limit,"input byte limit exceeded");unmapped(source);CHECK(io.stats==1&&!io.reads&&!io.maps&&io.closes==1);}stop();
  input.bytes(nullptr,0);arm(input.path);{input_source source;CHECK(source.open(input.path,{.max_input_bytes=0,.buffer_bytes=2},memory,e));unmapped(source);metrics(source,0,false,false);CHECK(io.fd>=0&&!io.maps&&!io.closes);e={};CHECK(!source.open(input.path,{},memory,e));exact_error(e,errc::io,"input source is already open");}CHECK(!io.maps&&!io.unmaps&&io.closes==1);stop();drained(memory);
  CHECK(!memory.allocation_count()&&!memory.tracked_copy_bytes());
}
// RFC1952 header + one final uncompressed RFC1951 block + independently
// calculated CRC32/ISIZE. No production serializer or zlib encoder is used.
size_t gzip(uint8_t* out,const uint8_t* bytes,size_t n){
  CHECK(n<256);constexpr uint8_t header[]{31,139,8,0,0,0,0,0,0,255};::memcpy(out,header,10);
  size_t p=10;out[p++]=1;out[p++]=uint8_t(n);out[p++]=0;out[p++]=uint8_t(~n);out[p++]=255;
  ::memcpy(out+p,bytes,n);p+=n;uint32_t crc=~uint32_t{};
  for(size_t i=0;i<n;++i){crc^=bytes[i];for(unsigned bit=0;bit<8;++bit)crc=(crc>>1)^(0xedb88320u&uint32_t(0-int(crc&1)));}crc=~crc;
  for(unsigned i=0;i<4;++i)out[p++]=uint8_t(crc>>(8*i));for(unsigned i=0;i<4;++i)out[p++]=uint8_t(n>>(8*i));return p;
}
void transports_and_codec(){
  file input;input.bytes(binary,4);char suffix[96]{};CHECK(snprintf(suffix,sizeof suffix,"%s.pb.gz",input.path)>0&&link(input.path,suffix)==0);
  memory_budget zero{0};error e{};{input_source s;CHECK(s.open(suffix,{},zero,e));view(s,binary,4);metrics(s,4,false,false);}CHECK(!unlink(suffix));drained(zero);
  {standard_input stdin_owner{binary,4};memory_budget memory{18};{input_source s;CHECK(s.open("-",{.max_input_bytes=4,.max_spool_bytes=4,.buffer_bytes=2},memory,e));view(s,binary,4);metrics(s,4,true,false);CHECK(fcntl(STDIN_FILENO,F_GETFD)>=0);drained(memory);}drained(memory);CHECK(memory.peak()==18&&memory.allocation_count()==1&&!memory.tracked_copy_bytes());}
  char directory[]{"/tmp/ogi-input-fifo-XXXXXX"};CHECK(mkdtemp(directory));char fifo[96]{};CHECK(snprintf(fifo,sizeof fifo,"%s/stream",directory)>0&&!mkfifo(fifo,0600));
  const auto child=fork();CHECK(child>=0);if(!child){const int fd=open(fifo,O_WRONLY);if(fd<0)_exit(2);const bool good=write(fd,binary,4)==4&&!close(fd);_exit(good?0:3);}
  memory_budget fifo_memory{18};{input_source s;CHECK(s.open(fifo,{.max_input_bytes=4,.max_spool_bytes=4,.buffer_bytes=2},fifo_memory,e));view(s,binary,4);metrics(s,4,true,false);}int waited{};CHECK(waitpid(child,&waited,0)==child&&WIFEXITED(waited)&&!WEXITSTATUS(waited));CHECK(!unlink(fifo)&&!rmdir(directory));drained(fifo_memory);CHECK(fifo_memory.peak()==18&&fifo_memory.allocation_count()==1&&!fifo_memory.tracked_copy_bytes());
  uint8_t encoded[96]{};const auto first=gzip(encoded,binary,4);constexpr uint8_t tail[]{'E',0};const auto second=gzip(encoded+first,tail,2);constexpr uint8_t joined[]{'A',0,255,'D','E',0};
  input.bytes(encoded,first+second);
#ifdef OGI_PHYLO_ZLIB
  for(unsigned from_stdin=0;from_stdin<2;++from_stdin){memory_budget memory{mib};
    if(from_stdin){standard_input stdin_owner{encoded,first+second};{input_source s;CHECK(s.open("-",{.max_input_bytes=96,.max_spool_bytes=6,.buffer_bytes=2},memory,e));view(s,joined,6);metrics(s,6,true,true);CHECK(s.metrics().source_bytes==first+second&&s.metrics().codec_peak_bytes);}}
    else {input_source s;CHECK(s.open(input.path,{.max_input_bytes=96,.max_spool_bytes=6,.buffer_bytes=2},memory,e));view(s,joined,6);metrics(s,6,true,true);CHECK(s.metrics().source_bytes==first+second&&s.metrics().codec_peak_bytes);}drained(memory);
  }
  for(unsigned kind=0;kind<3;++kind){memory_budget memory{mib};uint8_t bad[96]{};::memcpy(bad,encoded,first);size_t n=first;if(kind==0)--n;if(kind==1)bad[first-8]^=1;input.bytes(bad,n);
    {input_source s;CHECK(!s.open(input.path,{.max_input_bytes=96,.max_spool_bytes=kind==2?3u:96u,.buffer_bytes=2},memory,e));unmapped(s);CHECK(e.code==(kind==2?errc::resource_limit:errc::malformed)&&s.metrics().compressed&&s.metrics().spooled&&!s.metrics().mapped_bytes);}drained(memory);
  }
#else
  memory_budget memory{mib};{input_source s;CHECK(!s.open(input.path,{},memory,e));exact_error(e,errc::unsupported,"gzip input requires the optional zlib adapter");unmapped(s);CHECK(!s.metrics().spooled);}drained(memory);
#endif
}
void build(rs_fold& source,memory_budget& owner){
  namespace f=rs_context_test;f::domain d{};d.sites=4;const uint8_t masks[][6]{{2,1,2,1,1,1},{2,1,2,1,1,1},{1,1,1,2,1,2},{3,1,1,1,1,1}};
  for(unsigned s=0;s<4;++s){d.reference[s]=uint8_t(s==3);for(unsigned n=0;n<6;++n)d.masks[n][s]=masks[s][n];}
  memory_budget raw{16*mib};graph g{};error e{};rs_fold_metrics m{};CHECK(f::fixture(g,{.memory=&raw},e,"(((a,b),c),((d,e),f))",d)&&source.initialize(g,{.memory=&owner},rs_normalization::input_order_left_comb,{},m,e));
}
void archive_finish_faults(){
  char directory[]{"/tmp/ogi-map-archive-XXXXXX"};CHECK(mkdtemp(directory));char path[128]{};CHECK(snprintf(path,sizeof path,"%s/paused.spr",directory)>0);
  memory_budget owner{16*mib},query{16*mib},io_memory{16*mib};
  {rs_fold source;build(source,owner);error e{};rs_spr_limits limits{};limits.reuse_inside=true;limits.cut_batch=1;limits.tile_classes=2;limits.work.max_work=1000000000;
    rs_spr_session original;rs_spr_session_metrics prefix{};CHECK(original.begin(source,query,limits,prefix,e)&&original.advance(1,prefix,e)&&prefix.phase==rs_spr_session_phase::paused);
    rs_spr_persistence_metrics saved{};CHECK(original.checkpoint(path,io_memory,{},saved,e)&&saved.completed&&saved.published&&saved.bytes&&saved.bytes<65536);original.reset();drained(query);drained(io_memory);
    uint8_t held[65536]{};const int fd=open(path,O_RDONLY);CHECK(fd>=0&&pread(fd,held,sizeof held,0)==ssize_t(saved.bytes)&&!close(fd));const auto source_bytes=owner.current();
    for(unsigned fault=0;fault<4;++fault){file foreign;foreign.bytes(binary,4);memory_budget q{16*mib},scratch{16*mib};arm(path);
      io.fail_map=fault==0;io.unmap_failures=fault==1||fault==3;io.close_error=fault>=2?EINTR:0;io.reuse_from=fault>=2?foreign.fd:-1;
      {rs_spr_session resumed;rs_spr_persistence_metrics r{};r.completed=r.restored=true;r.session.advances=999;e={};
        CHECK(!resumed.restore(source,path,q,scratch,{},r,e));exact_error(e,errc::io,fault==0?"cannot map RS SPR archive":fault==2?"cannot close RS SPR archive":"cannot unmap RS SPR archive");
        CHECK(!r.completed&&!r.restored&&r.session.phase==rs_spr_session_phase::unavailable&&r.bytes==saved.bytes&&r.mapped_bytes==(fault? saved.bytes:0));rs_spr_session_metrics absent{};CHECK(!resumed.inspect(absent,e));drained(q);drained(scratch);CHECK(source.usable()&&owner.current()==source_bytes);
      }
      CHECK(io.maps==1&&io.closes==1&&io.unmaps==(fault==0?0u:fault==2?1u:2u));order(fault==0?"C":fault==2?"UC":"UCU");
      const int consumed=io.fd;if(fault>=2){CHECK(io.reused==consumed&&fcntl(consumed,F_GETFD)>=0);uint8_t actual[4]{};CHECK(pread(consumed,actual,4,0)==4&&!memcmp(actual,binary,4));}stop();if(fault>=2)CHECK(!close(consumed));
      uint8_t actual[65536]{};const int verify=open(path,O_RDONLY);CHECK(verify>=0&&pread(verify,actual,sizeof actual,0)==ssize_t(saved.bytes)&&!memcmp(actual,held,size_t(saved.bytes))&&!close(verify));
    }
    {rs_spr_session restored;rs_spr_persistence_metrics r{};CHECK(restored.restore(source,path,query,io_memory,{},r,e)&&r.completed&&r.restored&&r.session.next_source==prefix.next_source&&r.session.sweep.work==prefix.sweep.work&&r.session.sweep.seed_score==7&&r.session.sweep.seed_ua_score==1);restored.reset();}
    rs_score_metrics scored{};CHECK(source.usable()&&source.score({},scored,e,&io_memory)&&scored.completed&&scored.score==7&&scored.ua_score==1&&owner.current()==source_bytes);drained(query);drained(io_memory);CHECK(!unlink(path));
  }drained(owner);CHECK(!rmdir(directory));
}
}
int main(){alarm(120);regular_failures_retry_and_priority();transports_and_codec();archive_finish_faults();alarm(0);puts("PASS actual input/archive owners: staged stat/map retry, empty/cap priority, binary stdin/FIFO/plain/gzip, real archive finish faults, first cause, FD reuse and retirement");}
