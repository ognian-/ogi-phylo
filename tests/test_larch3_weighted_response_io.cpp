#include "merger_checkpoints_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include "../src/larch3_weighted_response.hpp"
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
constexpr const char* subject="weighted%{}";
int failures{};
void check(bool good,int line){
  if(!good){fprintf(stderr,"weighted response I/O assertion at %d\n",line);++failures;}
}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct observation {
  FILE* file{};
  unsigned mode{},newlines{},later{},injections{},other_chars{};
  bool failed{};
} observed;
int partial(FILE* file,va_list& args,const char* bytes){
  CHECK(fwrite(bytes,1,3,file)==3);observed.failed=true;++observed.injections;
  va_end(args);errno=ENOSPC;return -1;
}
}

// Same executable-local interception as the held C309 consumer original.
// Every nonwatched call still uses real libc; no production hooks/link flags.
extern "C" int fprintf(FILE* file,const char* format,...){
  va_list args;va_start(args,format);
  if(file==observed.file&&observed.file){
    if(observed.failed){++observed.later;va_end(args);errno=ENOSPC;return -1;}
    if(observed.mode==1&&!strcmp(format," %s=%a")){
      va_list inspect;va_copy(inspect,args);const char* key=va_arg(inspect,const char*);
      const auto value=va_arg(inspect,double);va_end(inspect);
      if(!strcmp(key,"cooling_rate")){CHECK(value==.5);return partial(file,args," co");}
    }
    if(observed.mode==2&&!strcmp(format," %s%s=%llu")){
      va_list inspect;va_copy(inspect,args);const char* prefix=va_arg(inspect,const char*);
      const char* key=va_arg(inspect,const char*);va_end(inspect);
      if(!strcmp(prefix,"last_scan_")&&!strcmp(key,"index_active_nodes"))
        return partial(file,args," la");
    }
  }
  const int result=vfprintf(file,format,args);va_end(args);return result;
}
extern "C" int fputc(int byte,FILE* file){
  if(file==observed.file&&observed.file){
    if(byte=='\n')++observed.newlines;else ++observed.other_chars;
    if(observed.failed){++observed.later;errno=ENOSPC;return EOF;}
    if(observed.mode==3){observed.failed=true;++observed.injections;errno=ENOSPC;return EOF;}
  }
  return putc_unlocked(byte,file);
}

namespace {
struct owned_file {
  FILE* file{tmpfile()};int fd{file?fileno(file):-1};char buffer[65536]{};
  bool ready{file&&fd>=0&&!setvbuf(file,buffer,_IOFBF,sizeof buffer)};
  bool live()const{return fd>=0&&fcntl(fd,F_GETFD)>=0;}
  bool unflushed()const{struct stat value{};return !fstat(fd,&value)&&!value.st_size;}
  bool read(char* out,size_t size,size_t& used){
    if(!live()||fflush(file)||fseek(file,0,SEEK_SET))return false;
    used=fread(out,1,size-1,file);out[used]=0;
    return !ferror(file)&&feof(file)&&!fseek(file,0,SEEK_END);
  }
  ~owned_file(){if(file&&live())CHECK(!fclose(file));}
};

void capture(const char* path,larch3::resident_merger_walk_report& report,uint64_t& generation){
  memory_budget memory{64*mib};error err{};
  auto options=larch3_test::options(storage_backend::chain,1);
  options.radius_scoring=working_fitch_scoring::affected_ancestors;
  {
    larch3::workspace workspace{memory,options};larch3::object_handle source{};
    larch3::merger_handle handle{};larch3::resident_merger_begin_report begin{};
    REQUIRE(workspace.load("source",path,source,err)&&
      workspace.begin_merger("builder",source,handle,begin,err)&&workspace.drop_graph(source,err));
    generation=handle.generation;radius_spr_walk_options walk{3,64,1,2718,1,1};
    walk.selection=radius_spr_walk_selection::random_weighted;
    walk.initial_temperature=.75;walk.cooling_rate=.5;
    REQUIRE(workspace.walk_merger(handle,1979,12,1,walk,report,err));
    const auto& job=report.phase.jobs[0];
    CHECK(report.completed&&report.count==1&&report.baseline_added==1&&
      report.operation.selection==radius_spr_walk_selection::random_weighted&&
      report.operation.initial_temperature==.75&&report.operation.cooling_rate==.5&&
      job.search.attempted_steps==1&&job.search.last.temperature==.75&&
      job.search.last.scan.index.prepared&&job.scoring_budget.limit_bytes==8*mib&&
      !job.scoring_budget.current_bytes);
    larch3::resident_merger_retire_report retired{};
    REQUIRE(workspace.retire_merger(handle,retired,err));workspace.clear();
  }
  CHECK(!memory.current());
}

bool row_order(const char* bytes){
  constexpr const char* suffixes[]{"","_job","_last","_assignment","_assignment"};
  for(const char* suffix:suffixes){
    char prefix[160]{};const int n=snprintf(prefix,sizeof prefix,"merger_walk_weighted%s %s ",suffix,subject);
    if(n<=0||size_t(n)>=sizeof prefix||strncmp(bytes,prefix,size_t(n)))return false;
    const char* end=strchr(bytes,'\n');if(!end)return false;bytes=end+1;
  }
  return !*bytes;
}

void exercise(const larch3::resident_merger_walk_report& report,uint64_t generation){
  auto* before=static_cast<unsigned char*>(malloc(sizeof report));REQUIRE(before);
  ::memcpy(before,&report,sizeof report);
  char complete[65536]{};size_t complete_size{};
  for(unsigned mode=0;mode<4;++mode){
    owned_file file;if(!file.ready){CHECK(false);continue;}
    observed={.file=file.file,.mode=mode};errno=0;
    const bool good=larch3::write_merger_walk_weighted_response(file.file,subject,report);
    const int saved_errno=errno;const auto calls=observed;observed={};
    CHECK(!::memcmp(before,&report,sizeof report)&&file.live()&&file.unflushed()&&
      !calls.later&&!calls.other_chars);
    char actual[65536]{};size_t used{};CHECK(file.read(actual,sizeof actual,used));
    if(!mode){
      char prefix[256]{};const int n=snprintf(prefix,sizeof prefix,
        "merger_walk_weighted %s builder_generation=%llu sample_seed=1979 move_seed=2718 start=12 count=1 radius=3 pair_cap=64 max_steps=1 ",
        subject,(unsigned long long)generation);
      CHECK(good&&!calls.failed&&!calls.injections&&calls.newlines==5&&n>0&&
        size_t(n)<sizeof prefix&&used>size_t(n)&&!::memcmp(actual,prefix,size_t(n))&&row_order(actual));
      const char* floats=strstr(actual," initial_temperature=0x1.8p-1 cooling_rate=0x1p-1");
      const char* scoring=strstr(actual," last_scan_index_prepared=1 last_scan_index_active_nodes=");
      const char* newline=strchr(actual,'\n');
      CHECK(floats&&scoring&&newline&&floats<newline&&floats<scoring&&
        strstr(scoring," serial_scoring_limit_bytes=8388608 "));
      ::memcpy(complete,actual,used+1);complete_size=used;
    }else{
      const char* at=mode==1?strstr(complete," cooling_rate="):
        mode==2?strstr(complete," last_scan_index_active_nodes="):strchr(complete,'\n');
      if(!at){CHECK(false);continue;}
      const auto prefix=size_t(at-complete),partial_size=mode==3?size_t{0}:size_t{3};
      const char* partial_bytes=mode==1?" co":" la";unsigned newlines{};
      for(size_t i=0;i<prefix;++i)newlines+=complete[i]=='\n';
      CHECK(!good&&saved_errno==ENOSPC&&calls.failed&&calls.injections==1&&
        calls.newlines==newlines+unsigned(mode==3)&&prefix<complete_size&&
        used==prefix+partial_size&&!::memcmp(actual,complete,prefix)&&
        (!partial_size||!::memcmp(actual+prefix,partial_bytes,partial_size)));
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
  char directory[]="/tmp/larch3-weighted-response-io-XXXXXX";if(!mkdtemp(directory))return 1;
  char path[256]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {
    memory_budget memory{32*mib},writer{8*mib};graph source{};error err{};
    if(!budgeted_command_test::source(source,{.memory=&memory},err)||
       !save_native(source,path,writer,err))return 1;
  }
  static larch3::resident_merger_walk_report report{};uint64_t generation{};
  capture(path,report,generation);if(!failures)exercise(report,generation);
  CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("weighted copied response: actual retired report, exact hex floats/order, late float/scoring/newline prefixes and caller FILE ownership");
  return failures?1:0;
}
