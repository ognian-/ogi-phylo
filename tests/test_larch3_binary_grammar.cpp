#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"binary grammar assertion failed at %d\n",line);++failures;}}
#define CHECK(value) check(bool(value),__LINE__)
#define REQUIRE(value) do{if(!(value)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* value){return {reinterpret_cast<const uint8_t*>(value),strlen(value)};}
struct charge {uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
charge observe(const memory_budget& memory){return {memory.current(),memory.peak(),memory.allocation_count(),
  memory.tracked_copy_bytes(),memory.scratch_current(),memory.scratch_peak()};}
bool same(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&
  a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}

void invalid(larch3::command_frontend& frontend,larch3::workspace& empty,memory_budget& main,
    uint32_t workers,const char* source,const char* message,const char* mark=nullptr,bool last=false){
  const auto before=observe(main);error err{};larch3::dispatch_result result{};
  REQUIRE(frontend.begin(text(source),err));
  CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid&&err.code==errc::malformed);
  if(message)CHECK(strstr(err.message,message));
  if(mark){const char* at=strstr(source,mark);REQUIRE(at);if(last){const char* next=at;while((next=strstr(next+1,mark)))at=next;}
    CHECK(err.offset==uint64_t(at-source));}
  CHECK(!frontend.dispatch(empty,nullptr,result,err)&&!result.committed_commands&&
    !empty.object_count()&&!empty.load_count()&&same(before,observe(main)));
}

void syntax_and_semantic_order(uint32_t workers){
  memory_budget main{uint64_t{64}<<20},arena{uint64_t{16}<<20};error err{};
  {larch3::workspace empty{main};larch3::command_frontend frontend{arena};
    struct problem {const char* source;const char* message;const char* mark;};
    const problem problems[]={
      {"const x=18446744073709551615+1*2-1;","addition overflow","+"},
      {"const x=(18446744073709551615+1)*(1-2);","addition overflow","+"},
      {"const x=0*(1-2)+18446744073709551615*2;","subtraction underflow","-"},
      {"const x=(18446744073709551615*2)+(0-1);","multiplication overflow","*"},
      {"const x=(\n80\n-\n2\n*\n41);","subtraction underflow","-"},
      {"const p=\"not-a-number\"; const x=1+p*2;","requires a uint64 constant","p*2"},
      {"const x=later*2+1; const later=3;","unknown constant name","later"}
    };
    for(const auto& item:problems)invalid(frontend,empty,main,workers,item.source,item.message,item.mark);
    const char* malformed[]={"const x=1++2;","const x=1--2;","const x=1**2;",
      "const x=+1;","const x=-1;","const x=1/2;","const x=1<<2;"};
    for(auto source:malformed)invalid(frontend,empty,main,workers,source,nullptr);

    // Every numeric argument is structurally recognized before ANY is folded.
    // The later bad operand must win over overflow, decimal conversion and
    // missing-name reads in the earlier argument. This observes the public
    // pipeline, not an unavailable direct syntax-only graph inspection hook.
    const char* first[]={"18446744073709551615+1","18446744073709551616*0","unknown*2"};
    for(auto expression:first){char source[512]{};REQUIRE(snprintf(source,sizeof source,
        "sample(out,dag,%s,1+);",expression)>0);
      REQUIRE(frontend.begin(text(source),err));
      CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid&&
        strstr(err.message,"expected unsigned integer")&&!strstr(err.message,"overflow")&&
        !strstr(err.message,"unknown constant")&&!strstr(err.message,"unsigned decimal"));
    }

    char expression[512]{},source[1024]{};size_t used=1;expression[0]='1';
    for(unsigned i=0;i<15;++i){memcpy(expression+used,"\n+\n0",5);used+=4;}
    REQUIRE(snprintf(source,sizeof source,"sample(out,dag,%s,12);",expression)>0);
    REQUIRE(frontend.begin(text(source),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    // Complete binary/grouping expressions have an ODD meaningful-token count:
    // 31 is legal; 32 is a malformed trailing operator, not a capacity failure;
    // 33 is the next structurally complete expression and exceeds the same cap.
    memcpy(expression+used,"+",2);
    REQUIRE(snprintf(source,sizeof source,"sample(out,dag,%s,12);",expression)>0);
    REQUIRE(frontend.begin(text(source),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid&&
      strstr(err.message,"expected unsigned integer")&&!strstr(err.message,"exceeds 32 tokens"));
    memcpy(expression+used,"+0",3);
    REQUIRE(snprintf(source,sizeof source,"sample(out,dag,%s,12);",expression)>0);
    invalid(frontend,empty,main,workers,source,"exceeds 32 tokens","0,12",true);
    REQUIRE(frontend.begin(text("const x=((((((((2+3*4))))))));"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    constexpr char too_deep[]="const x=(((((((((2+3*4)))))))));";
    REQUIRE(frontend.begin(text(too_deep),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid&&
      strstr(err.message,"parenthesis depth 8")&&err.offset==strlen("const x=")+8);
    CHECK(!main.current()&&!empty.object_count());
  }CHECK(!main.current()&&!arena.current());
}

bool run(larch3::command_frontend& frontend,larch3::workspace& workspace,const char* source,
    uint32_t workers,uint64_t commands,error& err,FILE* output=nullptr){
  larch3::dispatch_result result{};
  return frontend.begin(text(source),err)&&frontend.refine(workers,err)==larch3::parse_status::ready&&
    frontend.dispatch(workspace,output,result,err)&&result.committed_commands==commands;
}

void literal_precedence(const char* path,storage_backend backing,uint32_t workers){
  memory_budget main{uint64_t{64}<<20},arena{uint64_t{16}<<20};error err{};
  {larch3::workspace workspace{main,larch3_test::options(backing,workers)};
    larch3::command_frontend frontend{arena};larch3::object_handle dag{};REQUIRE(workspace.load("dag",path,dag,err));
    const auto* source=workspace.graph_view(dag,err);REQUIRE(source);
    struct value {const char* expression;uint64_t expected;};
    const value cases[]={
      {"80-2*3+4*5-6",88},{"9*8-7*6+5*4-3*2+1",45},
      {"(80-(2*3+4))*2",140},{"80-20-3*4",48},{"100-20*3-4*5",20},
      {"18446744073709551615-2*3",__UINT64_MAX__-6},
      {"8\n*\n(9\n-\n2)\n+\n3\n*\n4",68},
      {"((((((((2+3*4))))))))",14}
    };
    for(const auto& item:cases)for(unsigned constant=0;constant<2;++constant){char script[1024]{};
      if(constant){const bool multiline=strchr(item.expression,'\n');REQUIRE(snprintf(script,sizeof script,
        "const number=%s%s%s; const alias=number; sample(out,dag,alias,3*4);",
        multiline?"(":"",item.expression,multiline?")":"")>0);}
      else REQUIRE(snprintf(script,sizeof script,"sample(out,dag,%s,3*4);",item.expression)>0);
      REQUIRE(run(frontend,workspace,script,workers,1,err));larch3::object_handle out{};
      REQUIRE(workspace.lookup("out",out,err));const auto* sampled=workspace.graph_view(out,err);REQUIRE(sampled);
      CHECK(larch3_test::independent_sample(*source,*sampled,item.expected,12));
      REQUIRE(workspace.drop_graph(out,err));
    }
    workspace.clear();
  }CHECK(!main.current()&&!arena.current());
}

void append_reuse_and_once_only(const char* path,storage_backend backing,uint32_t workers){
  memory_budget main{uint64_t{64}<<20},arena{uint64_t{16}<<20},fresh_arena{uint64_t{16}<<20};error err{};
  {larch3::workspace workspace{main,larch3_test::options(backing,workers)};
    larch3::command_frontend frontend{arena},fresh{fresh_arena};larch3::object_handle dag{};
    REQUIRE(workspace.load("dag",path,dag,err));const auto before=observe(main);larch3::dispatch_result result{};
    constexpr char prefix[]="const seed=80-2*3+4*5-6; help; const id=(3*\n";
    REQUIRE(frontend.begin(text(prefix),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input);
    CHECK(!frontend.dispatch(workspace,nullptr,result,err)&&!result.committed_commands&&same(before,observe(main)));
    const auto pending=frontend.metrics();
    REQUIRE(frontend.append(text("4); sample(out,dag,seed,id);\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    const auto completed=frontend.metrics();CHECK(completed.reused_regions>pending.reused_regions&&
      completed.invalidated_regions>pending.invalidated_regions&&same(before,observe(main)));
    constexpr char full[]="const seed=80-2*3+4*5-6; help; const id=(3*\n4); sample(out,dag,seed,id);\n";
    REQUIRE(fresh.begin(text(full),err));CHECK(fresh.refine(1,err)==larch3::parse_status::ready&&
      completed.rule_runs-pending.rule_runs<fresh.metrics().rule_runs);
    auto* output=tmpfile();REQUIRE(output);REQUIRE(frontend.dispatch(workspace,output,result,err));
    CHECK(result.committed_commands==2);larch3::object_handle out{};REQUIRE(workspace.lookup("out",out,err));
    CHECK(larch3_test::independent_sample(*workspace.graph_view(dag,err),*workspace.graph_view(out,err),88,12));
    REQUIRE(!fflush(output));const auto position=ftell(output);const auto after=observe(main);
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&frontend.metrics().rule_runs==completed.rule_runs&&
      frontend.dispatch(workspace,output,result,err)&&result.committed_commands==2&&ftell(output)==position&&same(after,observe(main)));
    CHECK(!frontend.append(text("const later=1;"),err));CHECK(!fclose(output));
    const auto old=out;REQUIRE(workspace.drop_graph(out,err));
    REQUIRE(frontend.begin(text(full),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&
      frontend.metrics().rule_runs==completed.rule_runs);
    REQUIRE(frontend.dispatch(workspace,nullptr,result,err)&&workspace.lookup("out",out,err));
    CHECK(out.slot==old.slot&&out.generation>old.generation&&!workspace.graph_view(old,err));
    REQUIRE(workspace.drop_graph(out,err));
    // A new begin() is deliberately a whole-source replacement, not a local
    // edit API. Compare P4/P1 readiness and independently verify the new value;
    // do not claim unavailable paused-fact or unrelated-owner edit inspection.
    constexpr char changed[]="const seed=80-2*(3+4)*5-6; const id=3*4; sample(out,dag,seed,id);";
    const auto previous=frontend.metrics();REQUIRE(frontend.begin(text(changed),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&
      frontend.metrics().invalidated_regions>previous.invalidated_regions);
    REQUIRE(fresh.begin(text(changed),err));CHECK(fresh.refine(1,err)==larch3::parse_status::ready);
    REQUIRE(frontend.dispatch(workspace,nullptr,result,err)&&workspace.lookup("out",out,err));
    CHECK(larch3_test::independent_sample(*workspace.graph_view(dag,err),*workspace.graph_view(out,err),4,12));
    REQUIRE(workspace.drop_graph(out,err));
    char copied[]="const seed=80-2*3+4*5-6; sample(out,dag,seed,3*4);";
    REQUIRE(frontend.begin(text(copied),err));memset(copied,'?',sizeof copied-1);
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    REQUIRE(frontend.dispatch(workspace,nullptr,result,err)&&workspace.lookup("out",out,err));
    CHECK(larch3_test::independent_sample(*workspace.graph_view(dag,err),*workspace.graph_view(out,err),88,12));
    workspace.clear();
  }CHECK(!main.current()&&!arena.current()&&!fresh_arena.current());
}
} // namespace

int main(){
  char path[]="/tmp/ogi-binary-grammar-XXXXXX";const auto descriptor=mkstemp(path);
  if(descriptor<0){perror("mkstemp");return 1;}close(descriptor);unlink(path);
  {memory_budget memory{uint64_t{32}<<20};graph source{};error err{};
    if(!larch3_test::fixture(source,{.memory=&memory},err)||!save_native(source,path,memory,err)){
      fprintf(stderr,"binary grammar fixture: %s\n",err.message);unlink(path);return 1;}}
  constexpr uint32_t workers[]{1,4};constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};
  for(auto count:workers)syntax_and_semantic_order(count);
  for(auto backing:backings)for(auto count:workers){literal_precedence(path,backing,count);append_reuse_and_once_only(path,backing,count);}
  CHECK(!unlink(path));if(!failures)puts("binary grammar precedence/manual sampled values syntax-before-semantics exact limits/spans dependencies/reuse/once-only tests passed");
  return failures?1:0;
}
