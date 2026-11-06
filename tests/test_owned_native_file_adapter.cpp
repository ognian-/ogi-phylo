#include "../src/owned_native_file_internal.hpp"
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

extern "C" int __real_fstat(int,struct stat*);
extern "C" int __real_fcntl(int,int,...);

namespace {
using namespace ogi_phylo;
using file=native_detail::owned_native_file;
[[noreturn]] void failed(const char* expression,int line){
  fprintf(stderr,"owned native file adapter:%d %s\n",line,expression);abort();
}
#define CHECK(value) do{if(!(value))failed(#value,__LINE__);}while(false)
int inspection_error{},protection_error{},created_descriptor{-1};
struct paths {
  char root[64]{"/tmp/ogi-native-file-adapter-XXXXXX"};
  char destination[112]{},other[112]{},temporary[128]{};
  paths(){
    CHECK(mkdtemp(root));
    snprintf(destination,sizeof destination,"%s/final",root);
    snprintf(other,sizeof other,"%s/other",root);
  }
  ~paths(){
    inspection_error=protection_error=0;unlink(destination);unlink(other);
    if(*temporary)unlink(temporary);
    CHECK(!rmdir(root));
  }
  void remember(const file& output){
    CHECK(output.path()&&strlen(output.path())<sizeof temporary);
    strcpy(temporary,output.path());
  }
};
constexpr uint8_t payload[]{'p',0,'b',255,'\n'};
constexpr uint8_t foreign[]{'u','s','e','r',0,255};
constexpr uint64_t suffix_bytes=sizeof ".tmp.XXXXXX";
void error_is(const error& err,errc code,const char* message){
  CHECK(err.code==code&&!err.offset&&!strcmp(err.message,message));
}
void write_exact(int descriptor,const uint8_t* bytes,size_t size){
  size_t total{};
  while(total<size){const auto count=write(descriptor,bytes+total,size-total);
    if(count<0&&errno==EINTR)continue;
    CHECK(count>0);total+=size_t(count);
  }
}
void make_file(const char* path,const uint8_t* bytes,size_t size){
  const auto descriptor=open(path,O_WRONLY|O_CREAT|O_EXCL,0600);CHECK(descriptor>=0);
  write_exact(descriptor,bytes,size);CHECK(!close(descriptor));
}
bool contents(const char* path,const uint8_t* expected,size_t size){
  const auto descriptor=open(path,O_RDONLY);if(descriptor<0)return false;
  uint8_t bytes[32]{};size_t total{};bool valid=true;
  while(total<sizeof bytes){const auto count=read(descriptor,bytes+total,sizeof bytes-total);
    if(count<0&&errno==EINTR)continue;
    if(count<0){valid=false;break;}
    if(!count)break;
    total+=size_t(count);
  }
  return !close(descriptor)&&valid&&total==size&&(!size||!memcmp(bytes,expected,size));
}
void finish(file& output){
  CHECK(output.output().owns_descriptor()&&created_descriptor>=0);
  CHECK((fcntl(created_descriptor,F_GETFD)&FD_CLOEXEC)!=0);
  uint8_t scratch[8]{};
  CHECK(!output.output().bind_buffer({scratch,sizeof scratch}));
  CHECK(!output.output().raw({payload,sizeof payload})&&!output.output().finish());
  CHECK(!output.output().owns_descriptor());
}
uint64_t path_copy_charge(size_t length){return 2*length+1+suffix_bytes;}

void copied_paths_exact_accounting_and_local_states(){
  paths p;memory_budget memory{16384};const auto length=strlen(p.destination);
  char caller[sizeof p.destination]{};strcpy(caller,p.destination);
  {file output{memory};error err{};CHECK(!output.path()&&!output.temporary_created()&&output.temporary_cleaned());
    CHECK(output.create(caller,err)&&output.temporary_created()&&!output.temporary_cleaned());p.remember(output);
    // Both buffers are scratch allocations; each public budget allocation adds
    // its established sixteen-byte ownership header.
    const auto charge=path_copy_charge(length);
    CHECK(memory.allocation_count()==2&&memory.tracked_copy_bytes()==charge);
    CHECK(memory.current()==charge+32&&memory.peak()==charge+32&&memory.scratch_current()==charge+32);
    memset(caller,'x',length);caller[length]=0;
    CHECK(!output.create(p.other,err));error_is(err,errc::invalid_graph,"native temporary initialized twice");
    CHECK(!output.publish_no_replace(err));error_is(err,errc::io,"native publication needs its closed owned temporary");
    CHECK(access(p.destination,F_OK)&&access(p.other,F_OK));finish(output);
    CHECK(!output.output().owns_descriptor()&&output.publish_no_replace(err)&&output.published()&&output.temporary_cleaned());
    CHECK(contents(p.destination,payload,sizeof payload)&&access(p.temporary,F_OK)&&access(p.other,F_OK));
    CHECK(!output.publish_no_replace(err));error_is(err,errc::invalid_graph,"native temporary already published");
    CHECK(memory.allocation_count()==2&&memory.tracked_copy_bytes()==charge&&memory.current()==charge+32);
  }
  CHECK(!memory.current()&&!memory.scratch_current()&&contents(p.destination,payload,sizeof payload));
}
void empty_paths_and_exact_policy_boundary(){
  for(unsigned mode=0;mode<2;++mode){memory_budget memory{16384};file output{memory};error err{};
    CHECK(!output.create(mode?"":nullptr,err));error_is(err,errc::malformed,"native output path is empty");
    CHECK(!memory.allocation_count()&&!memory.tracked_copy_bytes()&&!memory.current()&&!output.path());
    CHECK(!output.create("unused",err));error_is(err,errc::invalid_graph,"native temporary initialized twice");
  }
  char path[4097]{};memset(path,'x',sizeof path-1);
  {memory_budget memory{16384};file output{memory};error err{};
    CHECK(!output.create(path,err));error_is(err,errc::resource_limit,"native output path exceeds4095 bytes");
    CHECK(!memory.allocation_count()&&!memory.tracked_copy_bytes()&&!memory.current()&&!output.path());
  }
  path[4095]=0;memory_budget memory{16384};
  {file output{memory};error err{};
    // The legal consumer length passes policy/allocation/copy admission. The
    // host rejects this single overlong filename component at exclusive create.
    CHECK(!output.create(path,err));error_is(err,errc::io,"cannot exclusively create native sibling temporary");
    CHECK(memory.allocation_count()==2&&memory.tracked_copy_bytes()==path_copy_charge(4095));
    CHECK(memory.current()==path_copy_charge(4095)+32&&!output.temporary_created()&&output.temporary_cleaned());
  }
  CHECK(!memory.current()&&!memory.scratch_current());
}
void first_and_second_path_allocation_failures(){
  paths p;const auto length=strlen(p.destination);
  for(unsigned mode=0;mode<2;++mode){memory_budget memory{mode?length+17:1};
    {file output{memory};error err{};CHECK(!output.create(p.destination,err));
      error_is(err,errc::resource_limit,"owned-memory budget exceeded");
      CHECK(memory.allocation_count()==mode&&!memory.tracked_copy_bytes()&&!output.path());
      CHECK(memory.current()==(mode?length+17:0)&&!output.temporary_created()&&output.temporary_cleaned());
      CHECK(access(p.destination,F_OK));
    }
    CHECK(!memory.current()&&!memory.scratch_current());
  }
}
void failed_creation_keeps_local_error_and_retires_buffers(){
  paths p;char missing[160]{};snprintf(missing,sizeof missing,"%s/missing/final",p.root);
  memory_budget memory{16384};
  {file output{memory};error err{};CHECK(!output.create(missing,err));
    error_is(err,errc::io,"cannot exclusively create native sibling temporary");
    CHECK(memory.allocation_count()==2&&memory.tracked_copy_bytes()==path_copy_charge(strlen(missing)));
    CHECK(!output.temporary_created()&&output.temporary_cleaned()&&!output.output().owns_descriptor());
  }
  CHECK(!memory.current()&&!memory.scratch_current()&&access(p.destination,F_OK));
}
void descriptor_failures_keep_local_errors_and_cleanup_contract(){
  for(unsigned mode=0;mode<2;++mode){paths p;memory_budget memory{16384};
    {file output{memory};error err{};inspection_error=mode?0:EIO;protection_error=mode?EPERM:0;
      CHECK(!output.create(p.destination,err));
      error_is(err,errc::io,mode?"cannot protect native temporary descriptor":"cannot inspect owned native temporary");
      p.remember(output);CHECK(output.temporary_created()&&!output.temporary_cleaned()&&!output.published());
      inspection_error=protection_error=0;
    }
    CHECK(!memory.current()&&!memory.scratch_current()&&access(p.destination,F_OK));
    if(mode)CHECK(access(p.temporary,F_OK));
    else{CHECK(!access(p.temporary,F_OK));CHECK(!unlink(p.temporary));}
  }
}
void existing_output_retains_bytes_and_local_error(){
  paths p;make_file(p.destination,foreign,sizeof foreign);memory_budget memory{16384};
  {file output{memory};error err{};CHECK(output.create(p.destination,err));p.remember(output);finish(output);
    CHECK(!output.publish_no_replace(err));error_is(err,errc::io,"cannot publish native output without replacing destination");
    CHECK(!output.published()&&!output.temporary_cleaned()&&contents(p.destination,foreign,sizeof foreign));
  }
  CHECK(!memory.current()&&!memory.scratch_current()&&access(p.temporary,F_OK)&&contents(p.destination,foreign,sizeof foreign));
}
}

extern "C" int __wrap_fstat(int descriptor,struct stat* state){
  created_descriptor=descriptor;
  if(inspection_error){errno=inspection_error;return -1;}
  return __real_fstat(descriptor,state);
}
extern "C" int __wrap_fcntl(int descriptor,int command,...){
  if(command==F_SETFD){
    va_list args;va_start(args,command);const auto flags=va_arg(args,int);va_end(args);
    if(protection_error){errno=protection_error;return -1;}
    return __real_fcntl(descriptor,command,flags);
  }
  return __real_fcntl(descriptor,command);
}

int main(){
  copied_paths_exact_accounting_and_local_states();empty_paths_and_exact_policy_boundary();
  first_and_second_path_allocation_failures();failed_creation_keeps_local_error_and_retires_buffers();
  descriptor_failures_keep_local_errors_and_cleanup_contract();existing_output_retains_bytes_and_local_error();
  puts("PASS: 6 native adapter groups, exact path allocation/copy charges, 4095-byte policy and local errors");
}
