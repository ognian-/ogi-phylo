// Exercise the actual private writer. No product flags or alternate writer.
#define main anchored_retained_map_tool_main
#include "../tools/anchored_retained_spr.cpp"
#undef main
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

namespace {
enum class adapter_fault { none, interrupted_short, partial_error, close_error, zero, io_error };
struct adapter_calls {
  const char* path{};int fd{-1};adapter_fault fault{};unsigned step{};
  uint64_t opens{},writes{},closes{},flags_ok{},written{},writes_at_close{};
} adapter_io;
void adapter_arm(const char* path,adapter_fault fault=adapter_fault::none){
  adapter_io={};adapter_io.path=path;adapter_io.fault=fault;
}
void adapter_disarm(){adapter_io.path=nullptr;adapter_io.fd=-1;}
}
extern "C" int __real_open(const char*,int,...);
extern "C" ssize_t __real_write(int,const void*,size_t);
extern "C" int __real_close(int);
extern "C" int __wrap_open(const char* name,int flags,...){
  mode_t mode{};if(flags&O_CREAT){va_list args;va_start(args,flags);mode=mode_t(va_arg(args,int));va_end(args);}
  const bool target=adapter_io.path&&!strcmp(name,adapter_io.path);
  if(target){++adapter_io.opens;adapter_io.flags_ok=flags==(O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC)&&mode==0666;}
  const int fd=(flags&O_CREAT)?__real_open(name,flags,mode):__real_open(name,flags);
  if(target)adapter_io.fd=fd;
  return fd;
}
extern "C" ssize_t __wrap_write(int fd,const void* bytes,size_t count){
  if(!adapter_io.path||fd!=adapter_io.fd)return __real_write(fd,bytes,count);
  ++adapter_io.writes;const auto step=adapter_io.step++;
  if(adapter_io.fault==adapter_fault::interrupted_short&&!step){errno=EINTR;return -1;}
  if(adapter_io.fault==adapter_fault::partial_error&&step){errno=EAGAIN;return -1;}
  if(adapter_io.fault==adapter_fault::zero)return 0;
  if(adapter_io.fault==adapter_fault::io_error){errno=EIO;return -1;}
  if(adapter_io.fault==adapter_fault::interrupted_short&&step==1&&count>2)count=2;
  if(adapter_io.fault==adapter_fault::partial_error&&count>3)count=3;
  const auto result=__real_write(fd,bytes,count);
  if(result>0)adapter_io.written+=uint64_t(result);
  return result;
}
extern "C" int __wrap_close(int fd){
  if(!adapter_io.path||fd!=adapter_io.fd)return __real_close(fd);
  ++adapter_io.closes;adapter_io.writes_at_close=adapter_io.writes;
  const auto result=__real_close(fd);
  if(adapter_io.fault==adapter_fault::close_error){errno=EIO;return -1;}
  return result;
}

namespace {
int adapter_failures{};
void adapter_check(bool value,int line){
  if(!value){fprintf(stderr,"anchored retained map adapter:%d\n",line);++adapter_failures;}
}
#define ADAPTER_CHECK(value) adapter_check(bool(value),__LINE__)
bool adapter_path(char* out,size_t capacity,const char* directory,const char* leaf){
  const auto size=snprintf(out,capacity,"%s/%s.map",directory,leaf);
  return size>0&&size_t(size)<capacity;
}
bool adapter_contents(const char* name,const uint8_t* expected,size_t count,bool pattern=false){
  const int fd=open(name,O_RDONLY|O_CLOEXEC);if(fd<0)return false;
  uint8_t bytes[4096]{};size_t total{};bool valid=true;
  for(;;){const auto got=read(fd,bytes,sizeof bytes);
    if(got<0&&errno==EINTR)continue;if(got<0){valid=false;break;}if(!got)break;
    for(ssize_t i=0;i<got;++i){const auto at=total+size_t(i);
      const auto wanted=pattern?uint8_t(at*37u+11u):at<count?expected[at]:uint8_t{};
      if(at>=count||bytes[i]!=wanted)valid=false;
    }
    total+=size_t(got);
  }
  return !close(fd)&&valid&&total==count;
}
void adapter_retired(const memory_budget& memory){
  ADAPTER_CHECK(!memory.current()&&!memory.scratch_current()&&memory.limit()==65552);
  ADAPTER_CHECK(memory.peak()==65552&&memory.scratch_peak()==65552&&
    memory.allocation_count()==1&&!memory.tracked_copy_bytes());
}
void adapter_write_error(const error& err){
  ADAPTER_CHECK(err.code==errc::io&&!err.offset&&!strcmp(err.message,"anchor map write failed"));
}
bool adapter_source(graph& source,const load_options& options,error& err){
  if(!source.initialize({.nodes=4,.edges=3,.strings=3,.samples=2},options,err))return false;
  source.strings[0]='A';source.strings[1]='x';source.strings[2]='y';
  source.reference_sequence={0,1};source.samples[0]={1,1};source.samples[1]={2,1};
  for(uint64_t i=0;i<4;++i)source.nodes[i].source_id=i%2?-17:991;
  for(uint64_t i=0;i<2;++i){auto& node=source.nodes[i+2];
    node.compat_sample_present=true;node.compat_sample=source.samples[i];node.samples_begin=i;node.sample_count=1;
  }
  source.edges[0]={.source_id=-99,.parent=0,.child=1,.clade=0};
  source.edges[1]={.source_id=711,.parent=1,.child=2,.clade=0};
  source.edges[2]={.source_id=-99,.parent=1,.child=3,.clade=1};
  return finalize_graph(source,options,err);
}
void adapter_wire_and_reachable_abort(const char* directory){
  memory_budget graphs{2u<<20};graph source{};error err{};const load_options options{.memory=&graphs};
  const bool made=adapter_source(source,options,err);ADAPTER_CHECK(made);if(!made)return;
  anchored_source atlas{};anchor_handle anchor{};
  const bool initialized=atlas.initialize(source,0x8877665544332211ULL,options,err);
  ADAPTER_CHECK(initialized);if(!initialized)return;
  const bool prepared=atlas.prepare_anchor(1,anchor,err);ADAPTER_CHECK(prepared);if(!prepared)return;
  ADAPTER_CHECK(anchor.source_node()==1&&anchor.source_parent()==0&&anchor.source_edge()==0&&
    anchor.preorder_begin()==1&&anchor.preorder_end()==4);
  ADAPTER_CHECK(atlas.preorder_node(1)==1&&atlas.preorder_node(2)==2&&atlas.preorder_node(3)==3);
  const anchored_retained_job job{.id=0xfedcba9876543210ULL,.anchor=&anchor};
  char name[1024]{};ADAPTER_CHECK(adapter_path(name,sizeof name,directory,"wire"));
  memory_budget memory{65552};adapter_arm(name);
  ADAPTER_CHECK(save_map(atlas,job,name,memory,err));
  ADAPTER_CHECK(err.code==errc::none&&adapter_io.opens==1&&adapter_io.flags_ok==1&&
    adapter_io.writes==1&&adapter_io.written==152&&adapter_io.closes==1&&adapter_io.writes_at_close==1);
  adapter_disarm();adapter_retired(memory);
  // Literal bytes, independent of the writer's number/fold/decoder routines.
  // Runtime ordinals deliberately differ from duplicated archival source IDs.
  const uint8_t expected[]{
    'O','G','I','A','M','A','P','1',
    0x10,0x32,0x54,0x76,0x98,0xba,0xdc,0xfe,
    0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,
    4,0,0,0,0,0,0,0, 3,0,0,0,0,0,0,0,
    1,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0, 1,0,0,0,0,0,0,0,
    4,0,0,0,0,0,0,0, 4,0,0,0,0,0,0,0,
    3,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,
    1,0,0,0,0,0,0,0, 2,0,0,0,0,0,0,0,
    3,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,
    1,0,0,0,0,0,0,0, 2,0,0,0,0,0,0,0,
  };
  static_assert(sizeof expected==152);
  ADAPTER_CHECK(adapter_contents(name,expected,sizeof expected)&&!unlink(name));
  // Real save_map aborts its first failed finish; ownership retires once.
  // The tool preserves the partial file; only this test later removes it.
  ADAPTER_CHECK(adapter_path(name,sizeof name,directory,"save-map-abort"));
  memory_budget partial{65552};error partial_error{};adapter_arm(name,adapter_fault::partial_error);
  ADAPTER_CHECK(!save_map(atlas,job,name,partial,partial_error));adapter_write_error(partial_error);
  ADAPTER_CHECK(adapter_io.opens==1&&adapter_io.writes==2&&adapter_io.written==3&&adapter_io.closes==1);
  adapter_disarm();adapter_retired(partial);const uint8_t prefix[]{'O','G','I'};
  ADAPTER_CHECK(adapter_contents(name,prefix,sizeof prefix)&&!unlink(name));
}
void adapter_budget_exclusive_and_boundary(const char* directory){
  char name[1024]{};ADAPTER_CHECK(adapter_path(name,sizeof name,directory,"budget"));
  memory_budget denied{65551};error denied_error{};adapter_arm(name);
  {map_writer out{denied,denied_error};ADAPTER_CHECK(!out.open(name));}
  ADAPTER_CHECK(denied_error.code==errc::resource_limit&&!denied.current()&&!denied.peak()&&
    !denied.scratch_current()&&!denied.scratch_peak()&&!denied.allocation_count()&&!denied.tracked_copy_bytes());
  ADAPTER_CHECK(!adapter_io.opens&&!adapter_io.writes&&!adapter_io.closes);adapter_disarm();
  ADAPTER_CHECK(access(name,F_OK)<0&&errno==ENOENT);
  memory_budget exact{65552};error exact_error{};adapter_arm(name);
  {map_writer out{exact,exact_error};ADAPTER_CHECK(out.open(name));
    ADAPTER_CHECK(exact.current()==65552&&exact.scratch_current()==65552&&adapter_io.opens==1&&adapter_io.flags_ok);
    const int fd=adapter_io.fd;ADAPTER_CHECK(fd>=0&&(fcntl(fd,F_GETFD)&FD_CLOEXEC));
    ADAPTER_CHECK(out.byte('a')&&out.flush()&&!adapter_io.closes&&fcntl(fd,F_GETFD)>=0);
    ADAPTER_CHECK(out.finish()&&exact_error.code==errc::none&&adapter_io.writes==1&&adapter_io.closes==1);
    ADAPTER_CHECK(fcntl(fd,F_GETFD)<0&&errno==EBADF);
  }
  ADAPTER_CHECK(adapter_io.closes==1);adapter_disarm();adapter_retired(exact);
  const uint8_t a[]{'a'};ADAPTER_CHECK(adapter_contents(name,a,sizeof a)&&!unlink(name));
  ADAPTER_CHECK(adapter_path(name,sizeof name,directory,"exclusive"));
  {const int fd=open(name,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);ADAPTER_CHECK(fd>=0);
    if(fd>=0){ADAPTER_CHECK(write(fd,"abc",3)==3);ADAPTER_CHECK(!close(fd));}}
  memory_budget existing{65552};error existing_error{};adapter_arm(name);
  {map_writer out{existing,existing_error};ADAPTER_CHECK(!out.open(name));
    ADAPTER_CHECK(existing.current()==65552&&adapter_io.opens==1&&adapter_io.flags_ok&&!adapter_io.closes);}
  ADAPTER_CHECK(existing_error.code==errc::io&&!existing_error.offset&&
    !strcmp(existing_error.message,"cannot exclusively create anchor map"));
  adapter_disarm();adapter_retired(existing);const uint8_t abc[]{'a','b','c'};
  ADAPTER_CHECK(adapter_contents(name,abc,sizeof abc)&&!unlink(name));
  ADAPTER_CHECK(adapter_path(name,sizeof name,directory,"boundary"));
  memory_budget boundary{65552};error boundary_error{};adapter_arm(name);
  {map_writer out{boundary,boundary_error};ADAPTER_CHECK(out.open(name));bool accepted=true;
    for(size_t i=0;i<65545;++i)if(!out.byte(uint8_t(i*37u+11u))){accepted=false;break;}
    ADAPTER_CHECK(accepted&&out.flush()&&out.flush()&&out.finish()&&boundary_error.code==errc::none);
    ADAPTER_CHECK(adapter_io.writes==2&&adapter_io.written==65545&&adapter_io.closes==1&&adapter_io.writes_at_close==2);
  }
  adapter_disarm();adapter_retired(boundary);
  ADAPTER_CHECK(adapter_contents(name,nullptr,65545,true)&&!unlink(name));
}
void adapter_faults_and_cleanup(const char* directory){
  char name[1024]{};ADAPTER_CHECK(adapter_path(name,sizeof name,directory,"short"));
  memory_budget short_memory{65552};error short_error{};adapter_arm(name,adapter_fault::interrupted_short);
  {map_writer out{short_memory,short_error};ADAPTER_CHECK(out.open(name));
    for(unsigned i=0;i<6;++i)ADAPTER_CHECK(out.byte(uint8_t('a'+i)));
    ADAPTER_CHECK(out.finish()&&short_error.code==errc::none&&adapter_io.writes==3&&adapter_io.written==6&&adapter_io.closes==1);}
  adapter_disarm();adapter_retired(short_memory);const uint8_t abcdef[]{'a','b','c','d','e','f'};
  ADAPTER_CHECK(adapter_contents(name,abcdef,sizeof abcdef)&&!unlink(name));
  // After an error production aborts. These additional private retries check
  // the sticky guarantee; failed prepared finish retires its descriptor once.
  const adapter_fault faults[]{adapter_fault::partial_error,adapter_fault::zero,adapter_fault::io_error};
  const char* leaves[]{"partial","zero","eio"};
  for(unsigned fault=0;fault<3;++fault){
    ADAPTER_CHECK(adapter_path(name,sizeof name,directory,leaves[fault]));
    memory_budget memory{65552};error err{};adapter_arm(name,faults[fault]);
    {map_writer out{memory,err};ADAPTER_CHECK(out.open(name));
      for(unsigned i=0;i<6;++i)ADAPTER_CHECK(out.byte(uint8_t('a'+i)));
      ADAPTER_CHECK(!out.flush());adapter_write_error(err);
      const uint64_t calls=fault?1:2,bytes=fault?0:3;
      ADAPTER_CHECK(adapter_io.writes==calls&&adapter_io.written==bytes&&!adapter_io.closes);
      ADAPTER_CHECK(!out.byte('g')&&!out.flush()&&adapter_io.writes==calls&&!adapter_io.closes);
      ADAPTER_CHECK(!out.finish()&&adapter_io.writes==calls&&adapter_io.closes==1);
    }
    ADAPTER_CHECK(adapter_io.closes==1);adapter_write_error(err);adapter_disarm();adapter_retired(memory);
    ADAPTER_CHECK(adapter_contents(name,abcdef,fault?0:3)&&!unlink(name));
  }
  ADAPTER_CHECK(adapter_path(name,sizeof name,directory,"close"));
  memory_budget closed{65552};error close_error{};adapter_arm(name,adapter_fault::close_error);
  {map_writer out{closed,close_error};ADAPTER_CHECK(out.open(name));const int fd=adapter_io.fd;
    ADAPTER_CHECK(out.byte('a')&&!out.finish());
    ADAPTER_CHECK(close_error.code==errc::io&&!close_error.offset&&!strcmp(close_error.message,"anchor map close failed"));
    ADAPTER_CHECK(adapter_io.writes==1&&adapter_io.written==1&&adapter_io.closes==1&&adapter_io.writes_at_close==1);
    ADAPTER_CHECK(fcntl(fd,F_GETFD)<0&&errno==EBADF);
  }
  ADAPTER_CHECK(adapter_io.closes==1);adapter_disarm();adapter_retired(closed);const uint8_t a[]{'a'};
  ADAPTER_CHECK(adapter_contents(name,a,sizeof a)&&!unlink(name));
  ADAPTER_CHECK(adapter_path(name,sizeof name,directory,"unflushed"));
  memory_budget staged{65552};error staged_error{};adapter_arm(name);
  {map_writer out{staged,staged_error};ADAPTER_CHECK(out.open(name)&&out.byte('a')&&!adapter_io.writes);}
  ADAPTER_CHECK(adapter_io.closes==1&&!adapter_io.writes&&staged_error.code==errc::none);
  adapter_disarm();adapter_retired(staged);ADAPTER_CHECK(adapter_contents(name,nullptr,0)&&!unlink(name));
}
#undef ADAPTER_CHECK
}
int main(){
  char directory[]{"/tmp/ogi-anchored-retained-map-XXXXXX"};
  if(!mkdtemp(directory)){perror("mkdtemp");return 1;}
  adapter_wire_and_reachable_abort(directory);adapter_budget_exclusive_and_boundary(directory);adapter_faults_and_cleanup(directory);
  if(rmdir(directory)){perror("rmdir");return 1;}
  if(!adapter_failures)puts("PASS: actual anchored-retained map bytes, exact scratch, partial I/O and one-close ownership");
  return adapter_failures?1:0;
}
