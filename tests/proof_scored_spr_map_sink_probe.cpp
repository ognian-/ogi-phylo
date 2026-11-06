// Compile the actual private adapter once, in its own translation unit.
#include "../tools/scored_spr_cli.cpp"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern "C" void proof_map_arm(const char*,unsigned);
extern "C" void proof_map_disarm();
extern "C" uint64_t proof_map_metric(unsigned);
namespace {
int scored_failures{};
void scored_check(bool value,int line){if(!value){fprintf(stderr,"scored map adapter:%d\n",line);++scored_failures;}}
#define SCORED_CHECK(value) ::scored_check(bool(value),__LINE__)
bool scored_path(char* path,size_t capacity,const char* directory,const char* leaf){
  const auto n=snprintf(path,capacity,"%s/scored-%s.map",directory,leaf);
  return n>0&&size_t(n)<capacity;
}
bool scored_contents(const char* path,const uint8_t* expected,size_t count,bool pattern=false){
  const int fd=open(path,O_RDONLY|O_CLOEXEC);if(fd<0)return false;
  uint8_t bytes[4096]{};size_t total{};bool valid=true;
  for(;;){const auto got=read(fd,bytes,sizeof bytes);if(got<0&&errno==EINTR)continue;
    if(got<0){valid=false;break;}if(!got)break;
    for(ssize_t i=0;i<got;++i){const auto at=total+size_t(i);
      const auto wanted=pattern?uint8_t(at*37u+11u):at<count?expected[at]:uint8_t{};
      if(at>=count||bytes[i]!=wanted)valid=false;
    }
    total+=size_t(got);
  }
  return !close(fd)&&valid&&total==count;
}
void scored_retired(const memory_budget& memory){
  SCORED_CHECK(!memory.current()&&!memory.scratch_current()&&memory.limit()==65552);
  SCORED_CHECK(memory.peak()==65552&&memory.scratch_peak()==65552&&memory.allocation_count()==1&&!memory.tracked_copy_bytes());
}
void scored_u64(uint8_t* bytes,size_t& at,uint64_t value){for(unsigned shift=0;shift<64;shift+=8)bytes[at++]=uint8_t(value>>shift);}
int scored_run(const char* directory){
  char path[1024]{};
  // Literal wire bytes, separate from the adapter's serializer.
  SCORED_CHECK(scored_path(path,sizeof path,directory,"wire"));
  {memory_budget graphs{2u<<20};graph source{},output{};error e{};
    SCORED_CHECK(source.initialize({.nodes=2,.edges=1},{.memory=&graphs},e));
    SCORED_CHECK(output.initialize({.nodes=3,.edges=2},{.memory=&graphs},e));
    memory_budget memory{65552};proof_map_arm(path,0);
    SCORED_CHECK(save_map(source,output,0xfedcba9876543210ULL,path,memory,e));
    SCORED_CHECK(proof_map_metric(0)==1&&proof_map_metric(2)==1&&proof_map_metric(3)==1&&proof_map_metric(4)==1&&proof_map_metric(5)==88);
    proof_map_disarm();scored_retired(memory);
    uint8_t expected[88]{'O','G','I','F','M','A','P','1'};size_t at=8;
    const uint64_t values[]{0xfedcba9876543210ULL,2,1,3,2,0,1,2,0,1};for(const auto value:values)scored_u64(expected,at,value);
    SCORED_CHECK(at==sizeof expected&&scored_contents(path,expected,sizeof expected)&&!unlink(path));
  }
  SCORED_CHECK(scored_path(path,sizeof path,directory,"budget"));
  memory_budget denied{65551};error denied_error{};proof_map_arm(path,0);
  {map_writer out{denied,denied_error};SCORED_CHECK(!out.open(path));}
  SCORED_CHECK(denied_error.code==errc::resource_limit&&!denied.current()&&!denied.peak()&&!denied.scratch_peak()&&!denied.allocation_count()&&!denied.tracked_copy_bytes());
  SCORED_CHECK(!proof_map_metric(0)&&!proof_map_metric(2)&&!proof_map_metric(3));proof_map_disarm();
  SCORED_CHECK(access(path,F_OK)<0&&errno==ENOENT);
  memory_budget exact{65552};error exact_error{};proof_map_arm(path,0);
  {map_writer out{exact,exact_error};SCORED_CHECK(out.open(path));
    SCORED_CHECK(exact.current()==65552&&exact.scratch_current()==65552&&proof_map_metric(0)==1&&proof_map_metric(4)==1);
    const auto fd=int(proof_map_metric(1));SCORED_CHECK(fd>=0&&(fcntl(fd,F_GETFD)&FD_CLOEXEC));
    SCORED_CHECK(out.byte('a')&&out.finish()&&proof_map_metric(2)==1&&proof_map_metric(3)==1);
    SCORED_CHECK(fcntl(fd,F_GETFD)<0&&errno==EBADF);
  }
  SCORED_CHECK(proof_map_metric(3)==1);proof_map_disarm();scored_retired(exact);
  const uint8_t a[]{'a'};SCORED_CHECK(scored_contents(path,a,sizeof a)&&!unlink(path));
  SCORED_CHECK(scored_path(path,sizeof path,directory,"exclusive"));
  {const int fd=open(path,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);SCORED_CHECK(fd>=0);
    if(fd>=0)SCORED_CHECK(write(fd,"abc",3)==3&&!close(fd));}
  memory_budget existing{65552};error existing_error{};proof_map_arm(path,0);
  {map_writer out{existing,existing_error};SCORED_CHECK(!out.open(path)&&proof_map_metric(0)==1&&proof_map_metric(4)==1&&!proof_map_metric(3));}
  SCORED_CHECK(existing_error.code==errc::io&&!existing_error.offset&&!strcmp(existing_error.message,"cannot exclusively create scored-SPR Fitch map"));
  proof_map_disarm();scored_retired(existing);const uint8_t abc[]{'a','b','c'};
  SCORED_CHECK(scored_contents(path,abc,sizeof abc)&&!unlink(path));
  SCORED_CHECK(scored_path(path,sizeof path,directory,"boundary"));
  memory_budget boundary{65552};error boundary_error{};proof_map_arm(path,0);
  {map_writer out{boundary,boundary_error};SCORED_CHECK(out.open(path));bool accepted=true;
    for(size_t i=0;i<65545;++i)if(!out.byte(uint8_t(i*37u+11u))){accepted=false;break;}
    SCORED_CHECK(accepted&&out.flush()&&out.flush()&&out.finish()&&proof_map_metric(2)==2&&proof_map_metric(5)==65545&&proof_map_metric(3)==1);
  }
  proof_map_disarm();scored_retired(boundary);SCORED_CHECK(scored_contents(path,nullptr,65545,true)&&!unlink(path));
  SCORED_CHECK(scored_path(path,sizeof path,directory,"short"));
  memory_budget short_memory{65552};error short_error{};proof_map_arm(path,1);
  {map_writer out{short_memory,short_error};SCORED_CHECK(out.open(path));
    for(unsigned i=0;i<6;++i)SCORED_CHECK(out.byte(uint8_t('a'+i)));
    SCORED_CHECK(out.finish()&&short_error.code==errc::none&&proof_map_metric(2)==3&&proof_map_metric(5)==6&&proof_map_metric(3)==1);
  }
  proof_map_disarm();scored_retired(short_memory);const uint8_t abcdef[]{'a','b','c','d','e','f'};
  SCORED_CHECK(scored_contents(path,abcdef,sizeof abcdef)&&!unlink(path));
  // New shared sink is sticky; the old private helper was not retry-safe.
  SCORED_CHECK(scored_path(path,sizeof path,directory,"partial"));
  memory_budget partial{65552};error partial_error{};proof_map_arm(path,2);
  {map_writer out{partial,partial_error};SCORED_CHECK(out.open(path));for(unsigned i=0;i<6;++i)SCORED_CHECK(out.byte(uint8_t('a'+i)));
    SCORED_CHECK(!out.flush()&&proof_map_metric(2)==2&&proof_map_metric(5)==3);
    SCORED_CHECK(partial_error.code==errc::io&&!partial_error.offset&&!strcmp(partial_error.message,"scored-SPR map write failed"));
    SCORED_CHECK(!out.byte('g')&&!out.flush()&&proof_map_metric(2)==2&&!proof_map_metric(3));
    SCORED_CHECK(!out.finish()&&proof_map_metric(2)==2&&proof_map_metric(3)==1);
  }
  SCORED_CHECK(proof_map_metric(3)==1);proof_map_disarm();scored_retired(partial);SCORED_CHECK(scored_contents(path,abc,sizeof abc)&&!unlink(path));
  SCORED_CHECK(scored_path(path,sizeof path,directory,"zero"));
  memory_budget zero{65552};error zero_error{};proof_map_arm(path,4);
  {map_writer out{zero,zero_error};SCORED_CHECK(out.open(path)&&out.byte('a')&&!out.flush());
    SCORED_CHECK(zero_error.code==errc::io&&!zero_error.offset&&!strcmp(zero_error.message,"scored-SPR map write failed"));
    SCORED_CHECK(!out.flush()&&!out.byte('b')&&proof_map_metric(2)==1&&!proof_map_metric(5)&&!proof_map_metric(3));
    SCORED_CHECK(!out.finish()&&proof_map_metric(2)==1&&!proof_map_metric(5)&&proof_map_metric(3)==1);
  }
  SCORED_CHECK(proof_map_metric(3)==1);proof_map_disarm();scored_retired(zero);SCORED_CHECK(scored_contents(path,nullptr,0)&&!unlink(path));
  SCORED_CHECK(scored_path(path,sizeof path,directory,"close"));
  memory_budget closed{65552};error close_error{};proof_map_arm(path,3);
  {map_writer out{closed,close_error};SCORED_CHECK(out.open(path)&&out.byte('a')&&!out.finish());
    SCORED_CHECK(close_error.code==errc::io&&!close_error.offset&&!strcmp(close_error.message,"scored-SPR map close failed"));
    SCORED_CHECK(proof_map_metric(2)==1&&proof_map_metric(3)==1);
  }
  SCORED_CHECK(proof_map_metric(3)==1);proof_map_disarm();scored_retired(closed);SCORED_CHECK(scored_contents(path,a,sizeof a)&&!unlink(path));
  SCORED_CHECK(scored_path(path,sizeof path,directory,"unflushed"));
  memory_budget staged{65552};error staged_error{};proof_map_arm(path,0);
  {map_writer out{staged,staged_error};SCORED_CHECK(out.open(path)&&out.byte('a')&&!proof_map_metric(2));}
  SCORED_CHECK(!proof_map_metric(2)&&proof_map_metric(3)==1);proof_map_disarm();scored_retired(staged);SCORED_CHECK(scored_contents(path,nullptr,0)&&!unlink(path));
  return scored_failures;
}
#undef SCORED_CHECK
} // namespace
int proof_scored_adapter_tests(const char* directory){return scored_run(directory);}
