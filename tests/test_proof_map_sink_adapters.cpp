// Compile the actual Fitch adapter; its anonymous namespace stays in this TU.
#include "../tools/fitch_cli.cpp"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

namespace {
struct proof_call_state {
  const char* path{};int fd{-1};unsigned mode{},step{};
  uint64_t opens{},writes{},closes{},flags_ok{},written{};
} proof_calls;
}
extern "C" int __real_open(const char*,int,...);
extern "C" ssize_t __real_write(int,const void*,size_t);
extern "C" int __real_close(int);
extern "C" void proof_map_arm(const char* path,unsigned mode){proof_calls={};proof_calls.path=path;proof_calls.fd=-1;proof_calls.mode=mode;}
extern "C" void proof_map_disarm(){proof_calls.path=nullptr;proof_calls.fd=-1;}
// 0 opens,1 FD,2 write attempts,3 close attempts,4 flags/mode,5 written bytes.
extern "C" uint64_t proof_map_metric(unsigned which){
  switch(which){case 0:return proof_calls.opens;case 1:return uint64_t(proof_calls.fd);
    case 2:return proof_calls.writes;case 3:return proof_calls.closes;
    case 4:return proof_calls.flags_ok;default:return proof_calls.written;}
}
extern "C" int __wrap_open(const char* path,int flags,...){
  mode_t mode{};if(flags&O_CREAT){va_list args;va_start(args,flags);mode=mode_t(va_arg(args,int));va_end(args);}
  const bool target=proof_calls.path&&!strcmp(path,proof_calls.path);
  if(target){++proof_calls.opens;proof_calls.flags_ok=flags==(O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC)&&mode==0666;}
  const int fd=(flags&O_CREAT)?__real_open(path,flags,mode):__real_open(path,flags);
  if(target)proof_calls.fd=fd;
  return fd;
}
extern "C" ssize_t __wrap_write(int fd,const void* bytes,size_t count){
  if(!proof_calls.path||fd!=proof_calls.fd)return __real_write(fd,bytes,count);
  ++proof_calls.writes;const auto step=proof_calls.step++;
  if(proof_calls.mode==1&&!step){errno=EINTR;return -1;}
  if(proof_calls.mode==2&&step){errno=EAGAIN;return -1;}
  if(proof_calls.mode==4)return 0;
  if(proof_calls.mode==1&&step==1&&count>2)count=2;
  if(proof_calls.mode==2&&count>3)count=3;
  const auto result=__real_write(fd,bytes,count);if(result>0)proof_calls.written+=uint64_t(result);return result;
}
extern "C" int __wrap_close(int fd){
  if(!proof_calls.path||fd!=proof_calls.fd)return __real_close(fd);
  ++proof_calls.closes;const auto result=__real_close(fd);
  if(proof_calls.mode==3){errno=EIO;return -1;}return result;
}
extern int proof_anchor_adapter_tests(const char*);
extern int proof_scored_adapter_tests(const char*);
extern int proof_retained_groups_adapter_tests(const char*);
extern int proof_retained_session_adapter_tests(const char*);

namespace {
int fitch_failures{};
void fitch_check(bool value,int line){if(!value){fprintf(stderr,"fitch map adapter:%d\n",line);++fitch_failures;}}
#define fitch_CHECK(value) fitch_check(bool(value),__LINE__)
bool fitch_path(char* out,size_t size,const char* directory,const char* leaf){
  const auto count=snprintf(out,size,"%s/fitch-%s.map",directory,leaf);return count>0&&size_t(count)<size;
}
bool fitch_contents(const char* path,size_t count,bool pattern){
  const int fd=open(path,O_RDONLY|O_CLOEXEC);if(fd<0)return false;
  uint8_t bytes[4096]{};size_t total{};bool valid=true;
  for(;;){const auto got=read(fd,bytes,sizeof bytes);if(got<0&&errno==EINTR)continue;
    if(got<0){valid=false;break;}if(!got)break;
    for(ssize_t i=0;i<got;++i){const auto expected=pattern?uint8_t((total+size_t(i))*37u+11u):uint8_t('a'+total+size_t(i));
      if(bytes[i]!=expected)valid=false;}
    total+=size_t(got);
  }
  return !close(fd)&&valid&&total==count;
}
void fitch_retired(const memory_budget& memory){
  fitch_CHECK(!memory.current()&&!memory.scratch_current()&&memory.limit()==65552);
  fitch_CHECK(memory.peak()==65552&&memory.scratch_peak()==65552&&memory.allocation_count()==1&&!memory.tracked_copy_bytes());
}
int fitch_run(const char* directory){
  char path[1024]{};
  // Exact requested bytes plus the existing sixteen-byte memory_budget header.
  fitch_CHECK(fitch_path(path,sizeof path,directory,"budget"));
  memory_budget denied{65551};error denied_error{};proof_map_arm(path,0);
  {map_writer out{denied,denied_error};fitch_CHECK(!out.open(path));}
  fitch_CHECK(denied_error.code==errc::resource_limit&&!denied.current()&&!denied.peak()&&!denied.scratch_current()&&!denied.scratch_peak());
  fitch_CHECK(!denied.allocation_count()&&!denied.tracked_copy_bytes()&&!proof_map_metric(0)&&!proof_map_metric(3));
  proof_map_disarm();fitch_CHECK(access(path,F_OK)<0&&errno==ENOENT);
  memory_budget exact{65552};error exact_error{};proof_map_arm(path,0);
  {map_writer out{exact,exact_error};fitch_CHECK(out.open(path));
    fitch_CHECK(exact.current()==65552&&exact.scratch_current()==65552);
    fitch_CHECK(proof_map_metric(0)==1&&proof_map_metric(4)==1);
    const auto fd=int(proof_map_metric(1));fitch_CHECK(fd>=0&&(fcntl(fd,F_GETFD)&FD_CLOEXEC));
    fitch_CHECK(out.byte('a')&&out.finish());fitch_CHECK(proof_map_metric(2)==1&&proof_map_metric(3)==1);
    fitch_CHECK(fcntl(fd,F_GETFD)<0&&errno==EBADF);
  }
  fitch_CHECK(proof_map_metric(3)==1);proof_map_disarm();fitch_retired(exact);
  fitch_CHECK(fitch_contents(path,1,false)&&!unlink(path));
  // Existing files are preserved despite scratch having been prepared first.
  fitch_CHECK(fitch_path(path,sizeof path,directory,"exclusive"));
  int sentinel=open(path,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);fitch_CHECK(sentinel>=0);
  if(sentinel>=0){fitch_CHECK(write(sentinel,"abc",3)==3);fitch_CHECK(!close(sentinel));}
  memory_budget existing{65552};error existing_error{};proof_map_arm(path,0);
  {map_writer out{existing,existing_error};fitch_CHECK(!out.open(path));
    fitch_CHECK(existing.current()==65552&&proof_map_metric(0)==1&&proof_map_metric(4)==1&&!proof_map_metric(3));}
  fitch_CHECK(existing_error.code==errc::io&&!strcmp(existing_error.message,"cannot exclusively create Fitch provenance map"));
  proof_map_disarm();fitch_retired(existing);fitch_CHECK(fitch_contents(path,3,false)&&!unlink(path));
  // More than one whole buffer, including zero/high-bit bytes and repeated flush.
  fitch_CHECK(fitch_path(path,sizeof path,directory,"boundary"));
  memory_budget boundary{65552};error boundary_error{};proof_map_arm(path,0);
  {map_writer out{boundary,boundary_error};fitch_CHECK(out.open(path));
    bool accepted=true;for(size_t i=0;i<65545;++i)if(!out.byte(uint8_t(i*37u+11u))){accepted=false;break;}
    fitch_CHECK(accepted&&out.flush()&&out.flush()&&out.finish());
    fitch_CHECK(proof_map_metric(2)==2&&proof_map_metric(5)==65545&&proof_map_metric(3)==1);}
  proof_map_disarm();fitch_retired(boundary);fitch_CHECK(fitch_contents(path,65545,true)&&!unlink(path));
  // The wrapper retries EINTR and a real short positive write through the adapter.
  fitch_CHECK(fitch_path(path,sizeof path,directory,"short"));
  memory_budget short_memory{65552};error short_error{};proof_map_arm(path,1);
  {map_writer out{short_memory,short_error};fitch_CHECK(out.open(path));
    fitch_CHECK(out.byte('a')&&out.byte('b')&&out.byte('c')&&out.byte('d')&&out.byte('e')&&out.byte('f')&&out.finish());
    fitch_CHECK(short_error.code==errc::none&&proof_map_metric(2)==3&&proof_map_metric(5)==6&&proof_map_metric(3)==1);}
  proof_map_disarm();fitch_retired(short_memory);fitch_CHECK(fitch_contents(path,6,false)&&!unlink(path));
  // A positive prefix followed by EAGAIN must never be flushed/replayed later.
  fitch_CHECK(fitch_path(path,sizeof path,directory,"partial"));
  memory_budget partial{65552};error partial_error{};proof_map_arm(path,2);
  {map_writer out{partial,partial_error};fitch_CHECK(out.open(path));
    fitch_CHECK(out.byte('a')&&out.byte('b')&&out.byte('c')&&out.byte('d')&&out.byte('e')&&out.byte('f'));
    fitch_CHECK(!out.flush()&&proof_map_metric(2)==2&&proof_map_metric(5)==3);
    fitch_CHECK(partial_error.code==errc::io&&!strcmp(partial_error.message,"Fitch provenance map write failed"));
    fitch_CHECK(!out.byte('g')&&!out.flush()&&proof_map_metric(2)==2&&!proof_map_metric(3));
    fitch_CHECK(!out.finish()&&proof_map_metric(2)==2&&proof_map_metric(3)==1);}
  fitch_CHECK(proof_map_metric(3)==1);proof_map_disarm();fitch_retired(partial);
  fitch_CHECK(fitch_contents(path,3,false)&&!unlink(path));
  // Real close succeeds, wrapper reports EIO: finish owns this one close attempt.
  fitch_CHECK(fitch_path(path,sizeof path,directory,"close"));
  memory_budget closed{65552};error close_error{};proof_map_arm(path,3);
  {map_writer out{closed,close_error};fitch_CHECK(out.open(path));const auto fd=int(proof_map_metric(1));
    fitch_CHECK(out.byte('a')&&out.byte('b')&&!out.finish());
    fitch_CHECK(close_error.code==errc::io&&!strcmp(close_error.message,"Fitch provenance map close failed"));
    fitch_CHECK(proof_map_metric(2)==1&&proof_map_metric(5)==2&&proof_map_metric(3)==1);
    fitch_CHECK(fcntl(fd,F_GETFD)<0&&errno==EBADF);}
  fitch_CHECK(proof_map_metric(3)==1);proof_map_disarm();fitch_retired(closed);
  fitch_CHECK(fitch_contents(path,2,false)&&!unlink(path));
  // Destructor closes only; staging is deliberately not publication.
  fitch_CHECK(fitch_path(path,sizeof path,directory,"unflushed"));
  memory_budget staged{65552};error staged_error{};proof_map_arm(path,0);
  {map_writer out{staged,staged_error};fitch_CHECK(out.open(path)&&out.byte('a')&&!proof_map_metric(2));}
  fitch_CHECK(!proof_map_metric(2)&&proof_map_metric(3)==1);proof_map_disarm();fitch_retired(staged);
  fitch_CHECK(fitch_contents(path,0,false)&&!unlink(path));
  return fitch_failures;
}
#undef fitch_CHECK
}

int main(){
  char directory[]{"/tmp/ogi-proof-map-sink-XXXXXX"};
  if(!mkdtemp(directory)){perror("mkdtemp");return 1;}
  const int failures=fitch_run(directory)+proof_anchor_adapter_tests(directory)+proof_scored_adapter_tests(directory)+proof_retained_groups_adapter_tests(directory)+proof_retained_session_adapter_tests(directory);
  if(rmdir(directory)){perror("rmdir");return 1;}
  if(!failures)puts("PASS: actual Fitch/anchor map adapters, exact scratch, partial I/O and one-shot close");
  return failures?1:0;
}
