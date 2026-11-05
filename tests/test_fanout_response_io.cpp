#include "merger_checkpoints_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include "../src/larch3_fanout_response.hpp"
#include "../src/larch3_checkpoint_fanout_response.hpp"
#include <ogi_phylo/save_native.hpp>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr const char* subject="copied%{}";
int failures{};
void check(bool good,int line){
  if(!good){fprintf(stderr,"fanout response I/O assertion at %d\n",line);++failures;}
}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct observation {
  FILE* file{};
  bool inject{},failed{};
  unsigned prints{},newlines{},other_chars{},later{},injections{};
} observed;
}

// Executable-local libc interposition needs no production hooks/linker flags.
// Calls for other files use real vfprintf/putc_unlocked. The one injected
// failure writes a real prefix; later attempted output is detected and blocked.
extern "C" int fprintf(FILE* file,const char* format,...){
  va_list args;va_start(args,format);
  if(file==observed.file&&observed.file){
    ++observed.prints;
    if(observed.failed){++observed.later;va_end(args);errno=ENOSPC;return -1;}
    if(observed.inject&&!strcmp(format," %s=%llu")){
      va_list inspect;va_copy(inspect,args);
      const char* key=va_arg(inspect,const char*);
      const auto value=va_arg(inspect,unsigned long long);va_end(inspect);
      if(!strcmp(key,"count")){
        CHECK(value==1);++observed.injections;
        const auto written=fwrite(" co",1,3,file);
        observed.failed=true;va_end(args);errno=ENOSPC;
        CHECK(written==3);return -1;
      }
    }
  }
  const int result=vfprintf(file,format,args);va_end(args);return result;
}
extern "C" int fputc(int byte,FILE* file){
  if(file==observed.file&&observed.file){
    if(byte=='\n')++observed.newlines;else ++observed.other_chars;
    if(observed.failed){++observed.later;errno=ENOSPC;return EOF;}
  }
  return putc_unlocked(byte,file);
}

namespace {
struct owned_file {
  FILE* file{tmpfile()};
  int fd{file?fileno(file):-1};
  char buffer[65536]{};
  bool ready{file&&fd>=0&&!setvbuf(file,buffer,_IOFBF,sizeof buffer)};
  bool live()const{return fd>=0&&fcntl(fd,F_GETFD)>=0;}
  bool unflushed()const{struct stat s{};return !fstat(fd,&s)&&!s.st_size;}
  bool read(char* out,size_t capacity,size_t& used){
    if(!live()||fflush(file)||fseek(file,0,SEEK_SET))return false;
    used=fread(out,1,capacity-1,file);out[used]=0;
    return !ferror(file)&&feof(file)&&!fseek(file,0,SEEK_END);
  }
  ~owned_file(){if(file&&live())CHECK(!fclose(file));}
};

bool open(larch3::workspace& workspace,const char* path,
          larch3::merger_handle& handle,error& err){
  larch3::object_handle source{};larch3::resident_merger_begin_report report{};
  return workspace.load("source",path,source,err)&&
    workspace.begin_merger("builder",source,handle,report,err)&&
    workspace.drop_graph(source,err);
}

void capture(const char* path,larch3::resident_merger_walk_fanout_report& fanout,
             larch3::resident_merger_walk_checkpoints_fanout_report& checkpoints,
             uint64_t (&generations)[2]){
  memory_budget memory{64*mib};error err{};
  const auto options=larch3_test::options(storage_backend::chain,1);
  for(unsigned kind=0;kind<2;++kind){
    larch3::workspace workspace{memory,options};larch3::merger_handle handle{};
    REQUIRE(open(workspace,path,handle,err));generations[kind]=handle.generation;
    const radius_spr_walk_options walk{3,64,1,2718,1,1};
    const radius_spr_collect_options collect{3,64,1};
    if(!kind){
      REQUIRE(workspace.walk_merger_fanout(handle,1979,12,1,walk,collect,fanout,err));
      CHECK(fanout.common.completed&&fanout.common.baseline_added==1&&
        fanout.common.endpoint_added==1&&fanout.fanout.completed&&
        fanout.fanout.alternatives_added==1);
    }else{
      REQUIRE(workspace.walk_merger_checkpoints_fanout(handle,1979,12,1,
        walk,collect,checkpoints,err));
      CHECK(checkpoints.common.completed&&checkpoints.common.completed_levels==1&&
        checkpoints.common.baseline_added==1&&checkpoints.common.checkpoint_added==1&&
        checkpoints.fanout.completed&&checkpoints.fanout.alternatives_added==1);
    }
    larch3::resident_merger_retire_report retired{};
    REQUIRE(workspace.retire_merger(handle,retired,err));workspace.clear();
    CHECK(!memory.current());
  }
}

bool row_order(const char* bytes,const char* tag,bool checkpoints){
  constexpr const char* direct[]{"","_walk","_scan","_rank","_move"};
  constexpr const char* checkpoint[]{"","_baseline","_level","_job","_last",
    "_assignment","_final","_scan","_rank","_move"};
  const char* const* suffixes=checkpoints?checkpoint:direct;
  const unsigned rows=checkpoints?10:5;
  for(unsigned i=0;i<rows;++i){
    char prefix[160]{};const int n=snprintf(prefix,sizeof prefix,"%s%s %s ",tag,suffixes[i],subject);
    if(n<=0||size_t(n)>=sizeof prefix||strncmp(bytes,prefix,size_t(n)))return false;
    const char* end=strchr(bytes,'\n');if(!end)return false;bytes=end+1;
  }
  return !*bytes;
}

template<class Report>
void exercise(const Report& report,uint64_t generation,const char* tag,bool checkpoints,
              bool (*write)(FILE*,const char*,const Report&) noexcept){
  auto* before=static_cast<unsigned char*>(malloc(sizeof report));
  REQUIRE(before);::memcpy(before,&report,sizeof report);
  for(unsigned fault=0;fault<2;++fault){
    owned_file file;
    if(!file.ready){CHECK(false);continue;}
    observed={.file=file.file,.inject=bool(fault)};errno=0;
    const bool good=write(file.file,subject,report);const int saved_errno=errno;
    const auto calls=observed;observed={};
    CHECK(!::memcmp(before,&report,sizeof report)&&file.live()&&file.unflushed());
    CHECK(!calls.later&&!calls.other_chars);
    char actual[65536]{},prefix[512]{};size_t used{};
    CHECK(file.read(actual,sizeof actual,used));
    const int n=snprintf(prefix,sizeof prefix,
      "%s %s builder_generation=%llu sample_seed=1979 move_seed=2718 start=12%s",
      tag,subject,(unsigned long long)generation,fault?" co":" count=1 ");
    CHECK(n>0&&size_t(n)<sizeof prefix);
    if(fault){
      CHECK(!good&&saved_errno==ENOSPC&&calls.failed&&calls.injections==1&&
        calls.prints==6&&!calls.newlines&&used==size_t(n)&&
        !::memcmp(actual,prefix,size_t(n)));
    }else{
      CHECK(good&&!calls.failed&&!calls.injections&&calls.prints>6&&
        calls.newlines==(checkpoints?10u:5u)&&used>size_t(n)&&
        !::memcmp(actual,prefix,size_t(n))&&row_order(actual,tag,checkpoints));
    }
    CHECK(fwrite("|caller|",1,8,file.file)==8);
    char after[65536]{};size_t appended{};
    CHECK(file.read(after,sizeof after,appended)&&appended==used+8&&
      !::memcmp(after,actual,used)&&!::memcmp(after+used,"|caller|",8));
  }
  free(before);
}
}

int main(){
  char directory[]="/tmp/ogi-fanout-response-io-XXXXXX";
  if(!mkdtemp(directory))return 1;
  char path[256]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {
    memory_budget memory{32*mib},writer{8*mib};graph source{};error err{};
    if(!budgeted_command_test::source(source,{.memory=&memory},err)||
       !save_native(source,path,writer,err))return 1;
  }
  static larch3::resident_merger_walk_fanout_report fanout{};
  static larch3::resident_merger_walk_checkpoints_fanout_report checkpoints{};
  uint64_t generations[2]{};capture(path,fanout,checkpoints,generations);
  if(!failures){
    exercise(fanout,generations[0],"merger_walk_fanout",false,
      larch3::write_merger_walk_fanout_response);
    exercise(checkpoints,generations[1],"merger_walk_checkpoints_fanout",true,
      larch3::write_merger_walk_checkpoints_fanout_response);
  }
  CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("two actual copied-report emitters: stable ordered rows, later-field prefix failure, unchanged reports and caller FILE ownership");
  return failures?1:0;
}
