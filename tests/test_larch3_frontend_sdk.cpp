#include <ogi_phylo/larch3_frontend.hpp>
#include <ogi_phylo/larch3_frontend.hpp>
#include <ogi_phylo/base.hpp>
#include <stdio.h>

using namespace ogi_phylo;
using namespace ogi_phylo::larch3;
namespace {
template<class T> concept complete_type = requires { sizeof(T); };
static_assert(!complete_type<workspace>);
static_assert(complete_type<command_frontend>);
static_assert(uint8_t(parse_status::ready)==0&&uint8_t(parse_status::need_input)==1&&
              uint8_t(parse_status::invalid)==2&&uint8_t(parse_status::pending)==3);
constexpr frontend_options defaults{};
static_assert(defaults.max_source_bytes==(uint64_t{1}<<20)&&defaults.memory_bytes==(uint64_t{16}<<20)&&defaults.max_commands==256);
constexpr frontend_refinement initial{};
static_assert(initial.status==parse_status::need_input&&!initial.calls&&!initial.rounds&&
              !initial.pending_regions&&!initial.blocked_regions&&!initial.paused);
constexpr dispatch_result undispatched{};
static_assert(!undispatched.committed_commands&&!undispatched.quit);
using dispatch_signature=bool(command_frontend::*)(workspace&,FILE*,dispatch_result&,error&) noexcept;
static_assert(ogi::is_same_v<decltype(&command_frontend::dispatch),dispatch_signature>);
using stream_signature=bool(*)(FILE*,FILE*,FILE*,bool,workspace&,command_frontend&,uint32_t,error&,uint64_t) noexcept;
static_assert(ogi::is_same_v<decltype(&run_stream),stream_signature>);

int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"frontend SDK assertion failed at %d\n",line);++failures;}}
#define CHECK(value) check(bool(value),__LINE__)
#define REQUIRE(value) do{if(!(value)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
struct counts {uint64_t begins{},appends{},slices{},unbounded{},calls{},rounds{},pending{},blocked{},final_pauses{};} totals;
struct released {
  const memory_budget& memory;
  ~released(){CHECK(!memory.current()&&!memory.scratch_current());}
};
struct frontend {
  memory_budget memory{uint64_t{32}<<20};
  released cleanup{memory}; // Checks after the real command_frontend dies.
  command_frontend value;
  error err{};
  explicit frontend(frontend_options options={}):value{memory,options}{}
  bool begin(const char* s){++totals.begins;err={};return value.begin(text(s),err);}
  bool append(const char* s){++totals.appends;err={};return value.append(text(s),err);}
  parse_status unbounded(uint32_t workers){++totals.unbounded;err={};return value.refine(workers,err);}
  frontend_refinement slice(uint32_t workers,uint32_t rounds){
    ++totals.slices;err={};const auto before=value.metrics().rule_runs;
    const auto p=value.refine_slice(workers,rounds,err);
    CHECK(value.metrics().rule_runs-before==p.calls);
    totals.calls+=p.calls;totals.rounds+=p.rounds;
    if(p.status==parse_status::pending){++totals.pending;if(p.blocked_regions)++totals.blocked;
      if(!p.pending_regions&&!p.blocked_regions)++totals.final_pauses;}
    return p;
  }
};
struct drained {frontend_refinement last{};bool blocked{},final_pause{};};
drained drain(frontend& f,uint32_t workers,bool varied=false){
  drained d{};
  for(unsigned i=0;i<128;++i){const uint32_t limit=varied?i%3+1:1;
    const auto p=f.slice(varied&&i%2?(workers==1?4:1):workers,limit);d.last=p;
    CHECK(p.rounds<=limit&&p.pending_regions+p.blocked_regions<=f.value.metrics().regions);
    if(p.status!=parse_status::pending){CHECK(!p.paused);return d;}
    CHECK(p.paused&&f.err.code==errc::none);d.blocked|=p.blocked_regions!=0;
    d.final_pause|=!p.pending_regions&&!p.blocked_regions;
  }CHECK(false);return d;
}
void constants_and_interoperation(uint32_t workers){
  frontend f;const auto empty=f.value.metrics();
  CHECK(!empty.source_bytes&&!empty.regions&&!empty.rule_runs&&!empty.live_bytes&&!empty.peak_bytes);
  char source[]="const base=2000; const seed=base-21; const id=3*4; sample(tree,dag,seed,id); help; objects; quit;";
  const auto bytes=strlen(source);REQUIRE(f.begin(source));memset(source,'?',bytes);
  const auto d=drain(f,workers);
  CHECK(d.last.status==parse_status::ready&&d.blocked&&d.final_pause&&!d.last.calls&&!d.last.rounds);
  CHECK(f.err.code==errc::none&&f.value.metrics().source_bytes==bytes);
  const auto runs=f.value.metrics().rule_runs;auto p=f.slice(workers,2);
  CHECK(p.status==parse_status::ready&&!p.paused&&!p.calls&&!p.rounds);
  CHECK(f.unbounded(workers)==parse_status::ready&&f.value.metrics().rule_runs==runs);
  REQUIRE(f.begin("const zero=0; const one=zero+1; help; objects;"));
  REQUIRE(f.slice(workers,1).status==parse_status::pending);
  CHECK(f.unbounded(workers)==parse_status::ready);p=f.slice(workers,1);
  CHECK(p.status==parse_status::ready&&!p.calls&&!p.rounds&&!p.paused);
  REQUIRE(f.begin("const zero=0; sample(tree,dag,zero,12); quit;"));
  CHECK(f.unbounded(workers)==parse_status::ready);p=f.slice(workers,3);
  CHECK(p.status==parse_status::ready&&!p.calls&&!p.rounds&&!p.paused);
}
void appending_and_reset(uint32_t workers){
  frontend f;REQUIRE(f.begin("const base=2000; const seed=(base-\n"));
  REQUIRE(f.slice(workers,1).status==parse_status::pending);
  REQUIRE(f.append("21); const id=3*4; sample(tree,dag,seed,id); help;"));
  CHECK(drain(f,workers,true).last.status==parse_status::ready&&f.err.code==errc::none);
  REQUIRE(f.begin("const base=2000; const seed=(base-\n"));
  CHECK(drain(f,workers).last.status==parse_status::need_input&&f.err.code==errc::none);
  auto p=f.slice(workers,1);CHECK(p.status==parse_status::need_input&&!p.calls&&!p.rounds);
  REQUIRE(f.append("21); const id=3*4; sample(tree,dag,seed,id); objects; quit;"));
  CHECK(drain(f,workers,true).last.status==parse_status::ready);
  REQUIRE(f.begin("help; load(dag,\"unfinished"));
  CHECK(drain(f,workers).last.status==parse_status::need_input&&f.err.code==errc::none);
  REQUIRE(f.append("-path\"); quit;"));CHECK(drain(f,workers).last.status==parse_status::ready);
  REQUIRE(f.begin("const abandoned=unknown; help;"));
  REQUIRE(f.slice(workers,1).status==parse_status::pending);
  REQUIRE(f.begin("quit;"));const auto d=drain(f,workers);
  CHECK(d.last.status==parse_status::ready&&d.final_pause&&!d.last.calls&&!d.last.rounds&&f.err.code==errc::none);
}
void parameters(uint32_t workers){
  frontend f;auto p=f.slice(workers,1);
  CHECK(p.status==parse_status::invalid&&f.err.code==errc::malformed&&!p.calls&&!p.rounds);
  REQUIRE(f.begin("const a=2; const b=a+1; help;"));
  REQUIRE(f.slice(workers,1).status==parse_status::pending);
  constexpr uint32_t invalid_workers[]{0,2,3};
  for(auto w:invalid_workers){p=f.slice(w,1);CHECK(p.status==parse_status::invalid&&f.err.code==errc::resource_limit&&!p.calls&&!p.rounds);}
  p=f.slice(workers,0);CHECK(p.status==parse_status::invalid&&f.err.code==errc::resource_limit&&!p.calls&&!p.rounds);
  CHECK(drain(f,workers).last.status==parse_status::ready);
  p=f.slice(workers,0);CHECK(p.status==parse_status::invalid&&f.err.code==errc::resource_limit&&!p.calls&&!p.rounds);
  p=f.slice(workers,1);CHECK(p.status==parse_status::ready&&!p.calls&&!p.rounds&&!p.paused);
  REQUIRE(f.begin("help; help;"));REQUIRE(f.slice(workers,1).status==parse_status::pending);
  ++totals.begins;f.err={};CHECK(!f.value.begin({nullptr,1},f.err)&&f.err.code==errc::resource_limit);
  p=f.slice(workers,1);CHECK(p.status==parse_status::invalid&&f.err.code==errc::malformed&&!p.calls&&!p.rounds);
  REQUIRE(f.begin("help; objects;"));REQUIRE(f.slice(workers,1).status==parse_status::pending);
  ++totals.appends;f.err={};CHECK(!f.value.append({nullptr,1},f.err)&&f.err.code==errc::malformed);
  p=f.slice(workers,1);CHECK(p.status==parse_status::invalid&&f.err.code==errc::malformed&&!p.calls&&!p.rounds);
  REQUIRE(f.begin("help;"));CHECK(drain(f,workers).last.status==parse_status::ready);
  frontend capped{{.max_source_bytes=4}};
  CHECK(!capped.begin("help;")&&capped.err.code==errc::resource_limit);
  p=capped.slice(workers,1);CHECK(p.status==parse_status::invalid&&!p.calls&&!p.rounds);
}
void closed_negative_diagnostics(uint32_t workers){
  struct bad {const char* source;const char* at;const char* message;bool last{};};
  const bad cases[]{
    {"const self=self;","self","unknown constant name",true},
    {"const a=later; const later=1;","later","unknown constant name"},
    {"const a=missing; help;","missing","unknown constant name"},
    {"const a=1; const a=2;","a","duplicate constant name",true},
    {"const a=18446744073709551615+1; help;","+","addition overflow"},
    {"const a=missing; load(x,];","missing","unknown constant name"}
  };
  frontend f;
  for(const auto& c:cases){REQUIRE(f.begin(c.source));const auto d=drain(f,workers);
    const auto* at=strstr(c.source,c.at);if(c.last){for(const auto* next=at;(next=strstr(next+1,c.at));)at=next;}
    CHECK(d.last.status==parse_status::invalid&&f.err.code==errc::malformed&&f.err.offset==uint64_t(at-c.source)&&strstr(f.err.message,c.message));
    const auto offset=f.err.offset,runs=f.value.metrics().rule_runs;
    CHECK(f.unbounded(workers)==parse_status::invalid&&f.err.code==errc::malformed&&f.err.offset==offset&&f.value.metrics().rule_runs==runs);
    const auto p=f.slice(workers,1);CHECK(p.status==parse_status::invalid&&!p.calls&&!p.rounds&&f.err.offset==offset&&strstr(f.err.message,c.message));
  }
  REQUIRE(f.begin("const zero=0; help; objects; quit;"));CHECK(drain(f,workers).last.status==parse_status::ready);
}
} // namespace
int main(){
  constexpr uint32_t workers[]{1,4};
  for(auto w:workers){constants_and_interoperation(w);appending_and_reset(w);parameters(w);closed_negative_diagnostics(w);}
  printf("frontend_sdk public_calls begin=%llu append=%llu slice=%llu unbounded=%llu dispatch=0 run_stream=0 reported_rule_calls=%llu reported_rounds=%llu pending_returns=%llu blocked_returns=%llu final_pauses=%llu\n",
    (unsigned long long)totals.begins,(unsigned long long)totals.appends,(unsigned long long)totals.slices,(unsigned long long)totals.unbounded,
    (unsigned long long)totals.calls,(unsigned long long)totals.rounds,(unsigned long long)totals.pending,(unsigned long long)totals.blocked,(unsigned long long)totals.final_pauses);
  return failures?1:0;
}
