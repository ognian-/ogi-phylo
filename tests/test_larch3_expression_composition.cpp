#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"expression composition assertion at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
#define REQUIRE(x) do{if(!(x)){check(false,__LINE__);return;}}while(false)
byte_view text(char const* value){return {reinterpret_cast<uint8_t const*>(value),strlen(value)};}
void rejected(larch3::command_frontend& frontend,larch3::workspace& empty,uint32_t workers,
    char const* source,char const* message,char const* mark=nullptr){
  error e{};larch3::dispatch_result result{};
  REQUIRE(frontend.begin(text(source),e));
  CHECK(frontend.refine(workers,e)==larch3::parse_status::invalid&&e.code==errc::malformed);
  CHECK(strstr(e.message,message));
  if(mark){auto const* found=strstr(source,mark);REQUIRE(found);CHECK(e.offset==uint64_t(found-source));}
  CHECK(!frontend.dispatch(empty,nullptr,result,e)&&!result.committed_commands&&!empty.object_count());
}
void public_syntax_before_native_leaves(uint32_t workers){
  memory_budget main{uint64_t{64}<<20},arena{uint64_t{16}<<20};error e{};
  {larch3::workspace empty{main};larch3::command_frontend frontend{arena};
    // Later missing children win before earlier conversion, binding or folding.
    char const* first[]{"18446744073709551616","missing","18446744073709551615+1"};
    for(auto expression:first){char source[256]{};
      REQUIRE(snprintf(source,sizeof source,"sample(out,dag,(%s),(2+));",expression)>0);
      rejected(frontend,empty,workers,source,"expected unsigned integer");
    }
    rejected(frontend,empty,workers,"const value=(1 2);","expected ')'","2)");
    rejected(frontend,empty,workers,"const value=((1+));","expected unsigned integer",")");
    rejected(frontend,empty,workers,"const value=(missing+1); const missing=2;","unknown constant name","missing");
    rejected(frontend,empty,workers,"const path=\"x\"; const value=((path)*2);","requires a uint64 constant","path)*");
    rejected(frontend,empty,workers,"const value=((18446744073709551615)+1);","addition overflow","+1");
    rejected(frontend,empty,workers,"const value=(((((((((1)))))))));","parenthesis depth 8","(1)");
    REQUIRE(frontend.begin(text("const value=((((((((1+2*3))))))));"),e));
    CHECK(frontend.refine(workers,e)==larch3::parse_status::ready);
    char source[256]{},expression[128]{};size_t length=1;expression[0]='1';
    for(unsigned i=0;i<15;++i){memcpy(expression+length,"+0",3);length+=2;}
    REQUIRE(snprintf(source,sizeof source,"const value=%s;",expression)>0);
    REQUIRE(frontend.begin(text(source),e));CHECK(frontend.refine(workers,e)==larch3::parse_status::ready);
    memcpy(expression+length,"+0",3); //31 ->33 tokens, not a fake valid32.
    REQUIRE(snprintf(source,sizeof source,"const value=%s;",expression)>0);
    rejected(frontend,empty,workers,source,"exceeds 32 tokens");
    CHECK(!main.current()&&!empty.object_count());
  }CHECK(!main.current()&&!arena.current());
}
bool sample_is(larch3::workspace& workspace,larch3::object_handle dag,uint64_t seed,error& e){
  larch3::object_handle out{};if(!workspace.lookup("out",out,e))return false;
  auto const* source=workspace.graph_view(dag,e);auto const* sampled=workspace.graph_view(out,e);
  return source&&sampled&&larch3_test::independent_sample(*source,*sampled,seed,12);
}
void nested_dependencies_and_once(char const* path,storage_backend backing,uint32_t workers){
  memory_budget main{uint64_t{64}<<20},arena{uint64_t{16}<<20},fresh_arena{uint64_t{16}<<20};error e{};
  {larch3::workspace workspace{main,larch3_test::options(backing,workers)};
    larch3::command_frontend frontend{arena},fresh{fresh_arena};larch3::object_handle dag{};
    REQUIRE(workspace.load("dag",path,dag,e));const auto objects=workspace.object_count();const auto loads=workspace.load_count();
    const auto current=main.current();larch3::dispatch_result result{};
    constexpr char prefix[]="const base=(2+3)*4; help; const seed=((base*4)+(\n";
    REQUIRE(frontend.begin(text(prefix),e));
    CHECK(frontend.refine(workers,e)==larch3::parse_status::need_input);
    CHECK(!frontend.dispatch(workspace,nullptr,result,e)&&!result.committed_commands&&
      workspace.object_count()==objects&&workspace.load_count()==loads&&main.current()==current);
    const auto pending=frontend.metrics();
    REQUIRE(frontend.append(text("6*2)); const id=((2+1)*(6-2)); sample(out,dag,seed,id);\n"),e));
    REQUIRE(frontend.refine(workers,e)==larch3::parse_status::ready);const auto complete=frontend.metrics();
    CHECK(complete.reused_regions>pending.reused_regions&&complete.invalidated_regions>pending.invalidated_regions);
    CHECK(main.current()==current&&workspace.object_count()==objects);
    constexpr char full[]="const base=(2+3)*4; help; const seed=((base*4)+(\n6*2)); const id=((2+1)*(6-2)); sample(out,dag,seed,id);\n";
    REQUIRE(fresh.begin(text(full),e));CHECK(fresh.refine(1,e)==larch3::parse_status::ready&&
      complete.rule_runs-pending.rule_runs<fresh.metrics().rule_runs);
    auto* output=tmpfile();REQUIRE(output);
    REQUIRE(frontend.dispatch(workspace,output,result,e));CHECK(result.committed_commands==2&&sample_is(workspace,dag,92,e));
    REQUIRE(!fflush(output));const auto position=ftell(output);const auto after=main.current();
    CHECK(frontend.refine(workers,e)==larch3::parse_status::ready&&frontend.metrics().rule_runs==complete.rule_runs);
    CHECK(frontend.dispatch(workspace,output,result,e)&&result.committed_commands==2&&
      ftell(output)==position&&main.current()==after);CHECK(!fclose(output));
    larch3::object_handle out{};REQUIRE(workspace.lookup("out",out,e));REQUIRE(workspace.drop_graph(out,e));
    // New submissions cannot read an old submission's completed environment.
    REQUIRE(frontend.begin(text("sample(out,dag,seed,12);"),e));
    CHECK(frontend.refine(workers,e)==larch3::parse_status::invalid&&strstr(e.message,"unknown constant name"));
    CHECK(!frontend.dispatch(workspace,nullptr,result,e)&&!result.committed_commands&&workspace.object_count()==objects);
    char copied[]="const base=(2+3*4); const seed=base*4+12; sample(out,dag,seed,((2+1)*4));";
    REQUIRE(frontend.begin(text(copied),e));memset(copied,'?',sizeof copied-1);
    REQUIRE(frontend.refine(workers,e)==larch3::parse_status::ready);
    REQUIRE(frontend.dispatch(workspace,nullptr,result,e));CHECK(result.committed_commands==1&&sample_is(workspace,dag,68,e));
    REQUIRE(workspace.lookup("out",out,e));REQUIRE(workspace.drop_graph(out,e));
    // Real22-declaration support plus syntax/predecessor uses read24. No
    // surrogate consumer facts are published to make a name appear ready.
    char chain[2048]{};size_t used{};
    for(unsigned i=0;i<22;++i){const auto n=i?snprintf(chain+used,sizeof chain-used,"const c%u=(c%u+1);",i,i-1):
        snprintf(chain+used,sizeof chain-used,"const c0=(1);");REQUIRE(n>0&&size_t(n)<sizeof chain-used);used+=size_t(n);}
    REQUIRE(snprintf(chain+used,sizeof chain-used,"sample(out,dag,(c0+c21),12);")>0);
    REQUIRE(frontend.begin(text(chain),e));REQUIRE(frontend.refine(workers,e)==larch3::parse_status::ready);
    REQUIRE(frontend.dispatch(workspace,nullptr,result,e));CHECK(result.committed_commands==1&&sample_is(workspace,dag,23,e));
    workspace.clear();
  }CHECK(!main.current()&&!arena.current()&&!fresh_arena.current());
}
} // namespace
int main(){
  char path[]="/tmp/ogi-expression-composition-XXXXXX";const auto descriptor=mkstemp(path);
  if(descriptor<0){perror("mkstemp");return 1;}close(descriptor);unlink(path);
  {memory_budget memory{uint64_t{32}<<20};graph source{};error e{};
    if(!larch3_test::fixture(source,{.memory=&memory},e)||!save_native(source,path,memory,e)){
      fprintf(stderr,"expression fixture: %s\n",e.message);unlink(path);return 1;}}
  constexpr uint32_t workers[]{1,4};constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};
  for(auto count:workers)public_syntax_before_native_leaves(count);
  for(auto backing:backings)for(auto count:workers)nested_dependencies_and_once(path,backing,count);
  CHECK(!unlink(path));if(!failures)puts("public numeric expression composition/dependencies/limits/reuse/once P1/P4 passed");
  return failures?1:0;
}
