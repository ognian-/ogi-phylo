#include "selected_dag_prepared_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include "../src/larch3_subdags_prepared_response.hpp"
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
namespace ps=selected_dag_prepared_test;
namespace {
constexpr const char* label="Owned_311";
constexpr const char* tags[]{"merge_subdags_final_prepared","merge_subdags_final_prepared_input",
  "merge_subdags_final_prepared_donor","merge_subdags_final_prepared_preparation",
  "merge_subdags_final_prepared_stage","merge_subdags_final_prepared_transfer"};
static_assert(sizeof("merge_subdags_final_prepared_preparation")==41);
using report_type=larch3::resident_subdag_prepared_final_report;
int failures{};
void check(bool good,int line){
  if(!good){fprintf(stderr,"prepared response I/O assertion at %d\n",line);++failures;}
}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct observation {
  FILE* file{};
  bool inject{},failed{},preparation{};
  unsigned preparations{},newlines{},later{},injections{},other_chars{};
} observed;
}

// Existing executable-local C309 interception, with real libc forwarding and
// one later field fault in an actual prepared transaction's longest tag row.
extern "C" int fprintf(FILE* file,const char* format,...){
  va_list args;va_start(args,format);
  if(file==observed.file&&observed.file){
    if(observed.failed){++observed.later;va_end(args);errno=ENOSPC;return -1;}
    if(!strcmp(format,"%s %s")){
      va_list inspect;va_copy(inspect,args);const char* tag=va_arg(inspect,const char*);va_end(inspect);
      observed.preparation=!strcmp(tag,tags[3]);
      if(observed.preparation)++observed.preparations;
    }
    if(observed.inject&&observed.preparation&&observed.preparations==1&&
       !strcmp(format," %s=%llu")){
      va_list inspect;va_copy(inspect,args);const char* key=va_arg(inspect,const char*);va_end(inspect);
      if(!strcmp(key,"source_edge")){
        CHECK(fwrite(" so",1,3,file)==3);observed.failed=true;++observed.injections;
        va_end(args);errno=ENOSPC;return -1;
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

bool schema(const char* bytes){
  constexpr unsigned fields[]{64,10,36,50,32,20},counts[]{1,4,1,2,3,1};
  for(unsigned group=0;group<6;++group)for(unsigned row=0;row<counts[group];++row){
    char prefix[128]{};const int n=snprintf(prefix,sizeof prefix,"%s %s ",tags[group],label);
    if(n<=0||size_t(n)>=sizeof prefix||strncmp(bytes,prefix,size_t(n)))return false;
    const char* end=strchr(bytes,'\n');if(!end)return false;unsigned actual{};
    for(const char* p=bytes;p<end;++p)actual+=*p=='=';
    if(actual!=fields[group])return false;bytes=end+1;
  }
  return !*bytes;
}

void render(const report_type& report,const unsigned char* before,bool fault,
            char (&bytes)[65536],size_t& used){
  owned_file file;REQUIRE(file.ready);observed={.file=file.file,.inject=fault};errno=0;
  const bool good=larch3::write_subdags_final_prepared_response(file.file,label,report);
  const int saved_errno=errno;const auto calls=observed;observed={};
  CHECK(!::memcmp(before,&report,sizeof report)&&file.live()&&file.unflushed()&&
    !calls.later&&!calls.other_chars);
  REQUIRE(file.live());CHECK(file.read(bytes,sizeof bytes,used));
  if(fault)CHECK(!good&&saved_errno==ENOSPC&&calls.failed&&calls.injections==1&&
    calls.preparations==1&&calls.newlines==6);
  else CHECK(good&&!calls.failed&&!calls.injections&&calls.preparations==2&&
    calls.newlines==12&&schema(bytes));
  CHECK(fwrite("|caller|",1,8,file.file)==8);
  char appended[65536]{};size_t size{};
  CHECK(file.read(appended,sizeof appended,size)&&size==used+8&&
    !::memcmp(appended,bytes,used)&&!::memcmp(appended+used,"|caller|",8));
}

void capture(const char* const (&paths)[2],report_type& report,unsigned char* before,
             char (&bytes)[65536],size_t& used){
  memory_budget main{64*ps::mib},scratch{32*ps::mib};error err{};
  auto options=larch3_test::options(storage_backend::chain,1);
  options.merge_preparation_bytes=options.merge_donor_bytes=16*ps::mib;
  {
    larch3::workspace workspace{main,options};larch3::object_handle base{},donor{},output{};
    REQUIRE(workspace.load("base",paths[0],base,err)&&workspace.load("donor",paths[1],donor,err));
    const larch3::resident_subdag_request requests[]{{donor,1},{donor,4},{donor,1}};
    REQUIRE(workspace.merge_subdags_final_prepared(label,base,requests,3,output,report,err));
    const auto& common=report.common;
    CHECK(common.count==4&&common.added==4&&common.published==1&&common.snapshot_complete&&
      common.validated&&!common.cancelled&&report.unique_preparations==2&&report.unique_donors==1&&
      report.input_to_preparation[0]==0&&report.input_to_preparation[1]==1&&
      report.input_to_preparation[2]==0&&common.output_nodes==14&&common.output_edges==21&&
      common.output_mutations==22&&common.output_alleles==22);
    const auto* graph=workspace.graph_view(output,err);REQUIRE(graph);
    CHECK(ps::sd::science(*graph,ps::sd::expected(-3.5f),scratch,err));
    ::memcpy(before,&report,sizeof report);render(report,before,false,bytes,used);
    REQUIRE(workspace.drop_graph(base,err)&&workspace.drop_graph(donor,err)&&workspace.drop_graph(output,err));
    CHECK(!workspace.object_count()&&!workspace.owned_bytes());workspace.clear();
  }
  CHECK(!main.current()&&!scratch.current()&&!::memcmp(before,&report,sizeof report));
}
}

int main(){
  char directory[]="/tmp/larch3-prepared-response-io-XXXXXX";if(!mkdtemp(directory))return 1;
  char paths[2][256]{};const char* names[2]{};
  const ps::sd::model literals[]{ps::sd::base(),ps::sd::donor()};
  for(unsigned i=0;i<2;++i){
    snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);names[i]=paths[i];
    memory_budget memory{32*ps::mib},writer{8*ps::mib};graph source{};error err{};
    if(!ps::fc::emit(literals[i],source,{.memory=&memory,.max_nodes=64,.max_edges=128},err)||
       !save_native(source,paths[i],writer,err))return 1;
  }
  static report_type report{};static unsigned char before[sizeof report]{};
  char live[65536]{};size_t live_size{};capture(names,report,before,live,live_size);
  if(!failures){
    char retired[65536]{};size_t retired_size{};render(report,before,false,retired,retired_size);
    CHECK(retired_size==live_size&&!::memcmp(retired,live,live_size));
    char failed[65536]{};size_t failed_size{};render(report,before,true,failed,failed_size);
    const char* row=strstr(live,tags[3]);const char* edge=row?strstr(row," source_edge="):nullptr;
    const char* end=row?strchr(row,'\n'):nullptr;
    if(!edge||!end||edge>=end)CHECK(false);
    else{const auto prefix=size_t(edge-live);CHECK(failed_size==prefix+3&&
      !::memcmp(failed,live,prefix)&&!::memcmp(failed+prefix," so",3));}
  }
  for(const char* path:names)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("prepared copied response: six exact tags, live/retired whole bytes, late preparation prefix failure and caller FILE ownership");
  return failures?1:0;
}
