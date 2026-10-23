#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"resident stream assertion failed at %d\n",line);++failures;}}
#define CHECK(value) check(bool(value),__LINE__)
#define REQUIRE(value) do{if(!(value)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* source){return {reinterpret_cast<const uint8_t*>(source),strlen(source)};}
FILE* input(const char* source){auto* file=tmpfile();if(!file)return nullptr;const auto size=strlen(source);
  if(fwrite(source,1,size,file)!=size||fseek(file,0,SEEK_SET)){fclose(file);return nullptr;}return file;}
bool contents(FILE* file,char* destination,size_t size){if(fflush(file)||fseek(file,0,SEEK_SET))return false;
  const auto count=fread(destination,1,size-1,file);destination[count]=0;return !ferror(file)&&fgetc(file)==EOF;}
// Help has no product size cap. Keep only one chunk plus the substring's
// overlap, and continue reading to EOF even after an early match.
bool streamed_contains(FILE* file,const char* needle,bool& found,bool& empty){
  constexpr size_t chunk=256;char window[2*chunk]{};const auto length=strlen(needle);
  found=false;empty=true;if(!length||length>chunk||fflush(file)||fseek(file,0,SEEK_SET))return false;
  size_t kept{};
  for(;;){const auto count=fread(window+kept,1,chunk,file);if(!count)break;
    empty=false;const auto size=kept+count;window[size]=0;
    if(strstr(window,needle))found=true;
    kept=length-1<size?length-1:size;memmove(window,window+size-kept,kept);
  }
  return !ferror(file)&&feof(file);
}
void help_scan_boundaries(){
  auto* file=tmpfile();REQUIRE(file);char padding[256]{};memset(padding,'x',sizeof(padding));
  constexpr char witness[]="cross-chunk-help-witness";
  REQUIRE(fwrite(padding,1,253,file)==253&&fwrite(witness,1,strlen(witness),file)==strlen(witness));
  for(unsigned i=0;i<70;++i)REQUIRE(fwrite(padding,1,sizeof(padding),file)==sizeof(padding));
  const auto expected=long(253+strlen(witness)+70*sizeof(padding));bool found{},empty{};
  REQUIRE(streamed_contains(file,witness,found,empty));CHECK(found&&!empty&&feof(file)&&ftell(file)==expected&&expected>16384);
  REQUIRE(streamed_contains(file,"absent-help-witness",found,empty));CHECK(!found&&!empty&&feof(file)&&ftell(file)==expected);
  CHECK(!fclose(file));file=tmpfile();REQUIRE(file);
  REQUIRE(streamed_contains(file,witness,found,empty));CHECK(!found&&empty&&feof(file));CHECK(!fclose(file));
}
struct charge {uint64_t current{},peak{},allocations{},copies{};};
charge observe(const memory_budget& memory){return {memory.current(),memory.peak(),memory.allocation_count(),memory.tracked_copy_bytes()};}
bool same(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies;}

void diagnostics(uint32_t workers,uint64_t prior,bool legacy=false,bool no_commands=false){
  memory_budget memory{uint64_t{64}<<20},arena{uint64_t{16}<<20};error err{};
  {larch3::workspace w{memory};larch3::command_frontend frontend{arena};auto* in=input(no_commands?"unknown;\n":"help;\nunknown;\n");
    auto* output=tmpfile();auto* errors=tmpfile();REQUIRE(in&&output&&errors);
    const bool okay=legacy?larch3::run_stream(in,output,errors,false,w,frontend,workers,err):
      larch3::run_stream(in,output,errors,false,w,frontend,workers,err,prior);
    CHECK(!okay&&err.code==errc::malformed&&!w.object_count()&&!w.load_count()&&!memory.current());
    char actual[1024]{},expected[1024]{};bool help_found{},empty_output{};
    REQUIRE(contents(errors,actual,sizeof(actual))&&streamed_contains(output,"load(NAME, \"PATH\")",help_found,empty_output));
    const uint64_t local=no_commands?0:1;
    if(prior<=__UINT64_MAX__-local)snprintf(expected,sizeof(expected),"larch3: stopped after committed_commands=%llu; %s (offset %llu)\n",
      (unsigned long long)(prior+local),err.message,(unsigned long long)err.offset);
    else snprintf(expected,sizeof(expected),"larch3: stopped after committed_commands=overflow; prior_committed_commands=%llu; stream_committed_commands=%llu; %s (offset %llu)\n",
      (unsigned long long)prior,(unsigned long long)local,err.message,(unsigned long long)err.offset);
    CHECK(!strcmp(actual,expected));CHECK(no_commands?empty_output:!empty_output&&help_found);
    // Overflow is diagnostic-only: HELP genuinely ran, and the real malformed
    // command remains the error rather than an artificial accounting gate.
    CHECK(fclose(in)==0&&fclose(output)==0&&fclose(errors)==0);
  }CHECK(!memory.current()&&!arena.current());
}

void resident_lifetime(const char* path,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20},reference_memory{uint64_t{64}<<20},arena{uint64_t{16}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {larch3::workspace w{memory,o},reference{reference_memory,o};larch3::command_frontend frontend{arena};larch3::object_handle expected{},source{},tree{};
    REQUIRE(reference.load("expected",path,expected,err));const auto* original=reference.graph_view(expected,err);REQUIRE(original);
    char setup[1024]{};snprintf(setup,sizeof(setup),"const file=\"%s\"; const alias=file; const seed=2000-21; load(source,alias); sample(tree,source,seed,12);",path);
    REQUIRE(frontend.begin(text(setup),err)&&frontend.refine(workers,err)==larch3::parse_status::ready);larch3::dispatch_result setup_result{};
    REQUIRE(frontend.dispatch(w,nullptr,setup_result,err)&&w.lookup("source",source,err)&&w.lookup("tree",tree,err));CHECK(setup_result.committed_commands==2);
    CHECK(larch3_test::same_graph(*original,*w.graph_view(source,err))&&larch3_test::independent_sample(*original,*w.graph_view(tree,err),1979,12));
    const auto before=observe(memory);const auto old_frontend=frontend.metrics();auto* in=input("");auto* output=tmpfile();auto* errors=tmpfile();REQUIRE(in&&output&&errors);
    REQUIRE(larch3::run_stream(in,output,errors,false,w,frontend,workers,err,setup_result.committed_commands));
    CHECK(frontend.metrics().source_bytes==0&&frontend.metrics().regions==0&&frontend.metrics().invalidated_regions>old_frontend.invalidated_regions&&
      same(before,observe(memory))&&w.object_count()==2&&w.load_count()==1&&ftell(output)==0&&ftell(errors)==0);
    CHECK(fclose(in)==0&&fclose(output)==0&&fclose(errors)==0);
    // Same frontend owner, but BOTH setup value types are now retired. The
    // loaded graph and sampled tree retain independent scientific ownership.
    const char* retired[]{"sample(no,source,seed,12);","load(no,alias);"};
    for(const auto* text_source:retired){REQUIRE(frontend.begin(text(text_source),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid&&strstr(err.message,"unknown constant name"));
      CHECK(same(before,observe(memory))&&w.graph_view(source,err)&&w.graph_view(tree,err));}
    in=input("sample(out,source,1979,14);\ndrop(tree);\n");output=tmpfile();errors=tmpfile();REQUIRE(in&&output&&errors);
    REQUIRE(larch3::run_stream(in,output,errors,false,w,frontend,workers,err,2));larch3::object_handle out{};REQUIRE(w.lookup("out",out,err));
    CHECK(w.load_count()==1&&w.object_count()==2&&!w.graph_view(tree,err)&&larch3_test::same_graph(*original,*w.graph_view(source,err))&&
      larch3_test::independent_sample(*original,*w.graph_view(out,err),1979,14)&&ftell(errors)==0);
    CHECK(fclose(in)==0&&fclose(output)==0&&fclose(errors)==0);
    // One valid stdin command precedes a malformed one: cumulative2+1=3,
    // while the retained graph and the later operation stay untouched.
    in=input("objects;\nsample(no,source,seed,12);\ndrop(source);\n");output=tmpfile();errors=tmpfile();REQUIRE(in&&output&&errors);
    CHECK(!larch3::run_stream(in,output,errors,false,w,frontend,workers,err,2));char diagnostic[1024]{};REQUIRE(contents(errors,diagnostic,sizeof(diagnostic)));
    CHECK(strstr(diagnostic,"committed_commands=3;")&&strstr(diagnostic,"unknown constant name")&&w.graph_view(source,err)&&w.graph_view(out,err));
    CHECK(fclose(in)==0&&fclose(output)==0&&fclose(errors)==0);w.clear();reference.clear();
  }CHECK(!memory.current()&&!reference_memory.current()&&!arena.current());
}

void interactive_recovery(uint32_t workers){
  memory_budget memory{uint64_t{64}<<20},arena{uint64_t{16}<<20};error err{};
  {larch3::workspace w{memory};larch3::command_frontend frontend{arena};auto* in=input("unknown;\nobjects;\nquit;\n");auto* out=tmpfile();auto* errors=tmpfile();REQUIRE(in&&out&&errors);
    REQUIRE(larch3::run_stream(in,out,errors,true,w,frontend,workers,err,7));char response[8192]{},diagnostic[1024]{};REQUIRE(contents(out,response,sizeof(response))&&contents(errors,diagnostic,sizeof(diagnostic)));
    CHECK(strstr(response,"larch3> ")&&strstr(response,"objects graphs=0")&&strstr(diagnostic,"committed_commands=7;")&&strstr(diagnostic,"unknown command"));
    CHECK(fclose(in)==0&&fclose(out)==0&&fclose(errors)==0&&!w.object_count()&&!memory.current());
  }CHECK(!memory.current()&&!arena.current());
}
} // namespace
int main(){
  help_scan_boundaries();
  char path[]="/tmp/ogi-stay-XXXXXX";const auto descriptor=mkstemp(path);if(descriptor<0){perror("mkstemp");return 1;}close(descriptor);unlink(path);
  {memory_budget memory{uint64_t{32}<<20};graph source{};error err{};if(!larch3_test::fixture(source,{.memory=&memory},err)||!save_native(source,path,memory,err)){
      fprintf(stderr,"stay fixture: %s\n",err.message);unlink(path);return 1;}}
  constexpr uint32_t workers[]{1,4};constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};
  for(auto count:workers){diagnostics(count,0,true);diagnostics(count,0);diagnostics(count,7);diagnostics(count,__UINT64_MAX__-1);diagnostics(count,__UINT64_MAX__);diagnostics(count,__UINT64_MAX__,false,true);interactive_recovery(count);}
  for(auto backing:backings)for(auto count:workers)resident_lifetime(path,backing,count);
  CHECK(!unlink(path));if(!failures)printf("resident stream default/cumulative/overflow/binding-retirement/science tests passed\n");return failures?1:0;
}
