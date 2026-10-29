#include "rs_tree_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdlib.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"RS authored command:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
byte_view text(const char* source){return {reinterpret_cast<const uint8_t*>(source),strlen(source)};}
bool contains(FILE* output,const char* expected){
  CHECK(!fflush(output)&&!fseek(output,0,SEEK_SET));char line[4096]{};
  while(fgets(line,sizeof line,output))if(strstr(line,expected))return true;return false;
}
uint64_t occurrences(FILE* output,const char* prefix){
  CHECK(!fflush(output)&&!fseek(output,0,SEEK_SET));char line[4096]{};uint64_t count{};
  while(fgets(line,sizeof line,output))count+=!strncmp(line,prefix,strlen(prefix));return count;
}
void fixture(const char* path){
  rs_tree_test::specification spec{};spec.sites=5;const uint8_t reference[]{0,1,0,0,2},observed[]{1,1,1,2,4};
  for(unsigned site=0;site<5;++site){spec.reference[site]=reference[site];spec.overrides[2][site]=spec.overrides[3][site]=observed[site];}
  memory_budget memory{16*mib};graph source{};error err{};CHECK(rs_tree_test::fixture(source,{.memory=&memory},err,spec));
  CHECK(save_native(source,path,memory,err));
}
void actual_authored_append_and_single_dispatch(const char* path,storage_backend storage,uint32_t workers){
  memory_budget main_memory{64*mib},parse_memory{16*mib};
  {error err{};larch3::workspace workspace{main_memory,larch3_test::options(storage,workers)};larch3::object_handle source{};
    CHECK(workspace.load("source",path,source,err));const auto owned=workspace.owned_bytes();larch3::command_frontend front{parse_memory};
    larch3::resident_rs_score_report native{};CHECK(workspace.rs_score(source,{},native,err)&&native.completed&&native.scoring.completed);
    CHECK(native.scoring.score==2&&native.scoring.ua_score==2&&native.scoring.classes==4&&workspace.owned_bytes()==owned);
    larch3::resident_rs_score_report limited{};CHECK(!workspace.rs_score(source,{1},limited,err)&&!limited.completed&&err.code==errc::resource_limit);
    CHECK(workspace.owned_bytes()==owned&&workspace.object_count()==1);
    CHECK(front.begin(text("stats(source);rs_score("),err)&&front.refine(workers,err)==larch3::parse_status::need_input);
    larch3::dispatch_result dispatch{};CHECK(!front.dispatch(workspace,nullptr,dispatch,err)&&!dispatch.committed_commands&&workspace.inspection_count()==0);
    CHECK(front.append(text("source);\n"),err)&&front.refine(workers,err)==larch3::parse_status::ready);
    // Repeated effect-free refinement must not load or inspect the input.
    CHECK(front.refine(workers,err)==larch3::parse_status::ready&&workspace.load_count()==1&&workspace.inspection_count()==0);
    FILE* output=tmpfile();CHECK(output);CHECK(front.dispatch(workspace,output,dispatch,err)&&dispatch.committed_commands==2);
    CHECK(occurrences(output,"rs_score ")==1&&contains(output," total=2 ")&&contains(output," ua=2 "));
    CHECK(contains(output,"classes=4")&&contains(output,"logical_leaves=2")&&workspace.object_count()==1&&workspace.owned_bytes()==owned);
    // dispatch_result reports the submission's cumulative committed prefix.
    // Replay preserves that count while producing no new row or inspection.
    const auto replay_inspections=workspace.inspection_count();
    CHECK(front.dispatch(workspace,output,dispatch,err)&&dispatch.committed_commands==2&&occurrences(output,"rs_score ")==1&&workspace.inspection_count()==replay_inspections);
    fclose(output);
    // A deliberate new submission switches between the shared stats command
    // family selectors in both orders without leaking one query's semantics.
    CHECK(front.begin(text("rs_score(source);stats(source);rs_score(source);"),err)&&front.refine(workers,err)==larch3::parse_status::ready);
    output=tmpfile();CHECK(output);CHECK(front.dispatch(workspace,output,dispatch,err)&&dispatch.committed_commands==3);
    CHECK(occurrences(output,"rs_score ")==2&&workspace.object_count()==1&&workspace.load_count()==1&&workspace.owned_bytes()==owned);fclose(output);
    const char* malformed[]{"rs_score();","rs_score(a,b);","rs_score(1);","rs_score((source));","rs_score(source,);","rs_score source;"};
    for(const auto* command:malformed){const auto inspections=workspace.inspection_count();CHECK(front.begin(text(command),err));
      CHECK(front.refine(workers,err)==larch3::parse_status::invalid&&!front.dispatch(workspace,nullptr,dispatch,err));
      CHECK(!dispatch.committed_commands&&workspace.inspection_count()==inspections&&workspace.object_count()==1);}
    // Syntactically valid unknown handles are a runtime failure. A failed
    // query neither publishes a row nor executes or retries the suffix.
    const auto inspections=workspace.inspection_count();CHECK(front.begin(text("stats(source);rs_score(absent);stats(source);"),err));
    CHECK(front.refine(workers,err)==larch3::parse_status::ready);output=tmpfile();CHECK(output);
    CHECK(!front.dispatch(workspace,output,dispatch,err)&&dispatch.committed_commands==1&&workspace.inspection_count()==inspections+1);
    CHECK(occurrences(output,"rs_score ")==0);CHECK(!front.dispatch(workspace,output,dispatch,err)&&dispatch.committed_commands==1);
    CHECK(workspace.inspection_count()==inspections+1);fclose(output);CHECK(workspace.drop_graph(source,err)&&workspace.object_count()==0);
  }CHECK(!main_memory.current()&&!parse_memory.current());
}
void admission_memory_cancellation_and_stale_handles(const char* path){
  for(unsigned variant=0;variant<4;++variant){memory_budget main_memory{64*mib};ogi::stop_source stop{};
    auto options=larch3_test::options(storage_backend::chain,1);
    if(variant==0)options.aggregate_bytes=main_memory.limit()+options.score_bytes-1;
    if(variant==1)options.score_bytes=64;
    if(variant==2)options.cancellation=stop.get_token();
    {error err{};larch3::workspace workspace{main_memory,options};larch3::object_handle source{};CHECK(workspace.load("source",path,source,err));
      const auto owned=workspace.owned_bytes();if(variant==2)CHECK(stop.request_stop());
      if(variant==3)CHECK(workspace.drop_graph(source,err));larch3::resident_rs_score_report report{};
      CHECK(!workspace.rs_score(source,{},report,err)&&!report.completed&&!report.score.current_bytes);
      if(variant==0)CHECK(!report.attempted&&err.code==errc::resource_limit);
      if(variant==1)CHECK(report.attempted&&report.preparation.status==rs_status::incomplete&&err.code==errc::resource_limit);
      if(variant==2)CHECK(report.attempted&&report.cancelled&&report.preparation.status==rs_status::incomplete&&!report.score.allocations);
      if(variant!=3)CHECK(workspace.object_count()==1&&workspace.owned_bytes()==owned);else CHECK(workspace.object_count()==0);
    }CHECK(!main_memory.current());}
}
}
int main(){
  char path[]="/tmp/ogi-rs-command-XXXXXX";const auto descriptor=mkstemp(path);CHECK(descriptor>=0&&!close(descriptor)&&!unlink(path));fixture(path);
  constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t counts[]{1,4};
  for(auto storage:backends)for(uint32_t workers:counts)actual_authored_append_and_single_dispatch(path,storage,workers);
  admission_memory_cancellation_and_stale_handles(path);
  CHECK(!unlink(path));puts("RS authored command: incremental grammar, stats/query selectors, effect-free refine, exact objective, once-only dispatch and failure prefixes agree under workers1/4");
}
