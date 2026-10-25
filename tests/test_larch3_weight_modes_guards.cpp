#include "weighted_refresh_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using status=larch3::resident_merger_optimize_status_report;
int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"script weight mode guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same_state(const status& a,const status& b){return !memcmp(&a.state,&b.state,sizeof a.state)&&a.current_revision==b.current_revision&&
  a.initialized==b.initialized&&a.stale==b.stale&&a.ready==b.ready&&a.usable==b.usable&&a.status.nodes==b.status.nodes&&a.status.edges==b.status.edges&&a.status.phase==b.status.phase;}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=1;o.aggregate_bytes=512*mib;
  o.max_nodes=128;o.max_edges=512;o.merge_bytes=32*mib;o.output_bytes=o.controller_bytes=16*mib;o.working_bytes=o.score_bytes=o.seed_bytes=8*mib;
  o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
bool ready(larch3::command_frontend& f,const char* s,error& e){return f.begin(text(s),e)&&f.refine(4,e)==larch3::parse_status::ready;}
bool open(larch3::workspace& w,const char* path,larch3::object_handle& base,larch3::merger_handle& h,error& e){larch3::resident_merger_begin_report r{};
  return w.load("base",path,base,e)&&w.begin_merger("builder",base,h,r,e);}
struct command_case{bool begin{};const char* name="builder";const char* mode="edge_weight";
  const char* number[10]{"1979","12","1","16777216","16777216","1","1","1","64","1"};};
void command(char* out,size_t cap,const command_case& c,const char* suffix=""){
  const auto n=snprintf(out,cap,"%s(%s,%s,%s,%s,sampling(%s,%s,%s),rounds(%s,%s,%s,%s,%s));%s",
    c.begin?"merger_optimize_begin":"merger_optimize",c.name,c.number[0],c.number[1],c.number[2],c.mode,c.number[3],c.number[4],
    c.number[5],c.number[6],c.number[7],c.number[8],c.number[9],suffix);CHECK(n>0&&size_t(n)<cap);}
command_case begin_case(const char* mode){command_case c{};c.begin=true;c.mode=mode;c.number[2]="0";c.number[5]="6";c.number[6]="10";c.number[9]="0";return c;}
void dispatch(larch3::command_frontend& f,larch3::workspace& w,const char* source,uint64_t committed,error& e){larch3::dispatch_result r{};
  REQUIRE(ready(f,source,e)&&f.dispatch(w,nullptr,r,e));CHECK(r.committed_commands==committed);}
void sticky(larch3::command_frontend& f,larch3::workspace& w,memory_budget& main,larch3::merger_handle h,uint64_t committed){
  error e{};status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));const auto memory=observe(main);larch3::dispatch_result r{};
  CHECK(!f.dispatch(w,nullptr,r,e)&&r.committed_commands==committed&&same(memory,observe(main)));
  REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(same_state(before,after));}
void numeric_order(){memory_budget main{64*mib},parse{16*mib};error e{};
 {larch3::workspace w{main,options()};larch3::command_frontend f{parse};char source[4096]{};uint64_t rejected_offset{};
  const auto reject=[&](const command_case& c,const char* message){command(source,sizeof source,c);const auto memory=observe(main);larch3::dispatch_result r{};
    CHECK(f.begin(text(source),e)&&f.refine(4,e)==larch3::parse_status::invalid&&(!message||strstr(e.message,message)));rejected_offset=e.offset;
    CHECK(!f.dispatch(w,nullptr,r,e)&&!r.committed_commands&&!w.object_count()&&same(memory,observe(main)));};
  const char* modes[]{"edge_weight","edge_weight_uniform"};
  for(unsigned i=0;i<2;++i){auto c=i?begin_case(modes[i]):command_case{};c.mode=modes[i];
    // All numeric ranges are parsed before NAME admission or any arithmetic fold.
    char long_name[65]{};memset(long_name,'n',64);c.name=long_name;c.number[0]="0-1";c.number[9]="1+";reject(c,"expected unsigned integer");
    c.number[9]=i?"0":"1";reject(c,"object name exceeds 63 bytes");c.name="builder";reject(c,"subtraction underflow");
    c.number[0]="0*(18446744073709551615+1)";reject(c,"addition overflow");
    c.number[0]="MISSING_SEED";c.number[3]="MISSING_SOURCE";reject(c,"unknown constant name");CHECK(rejected_offset==uint64_t(strstr(source,"MISSING_SEED")-source));
    c.number[0]="1979";c.number[3]="later";command(source,sizeof source,c,"const later=16777216;");
    CHECK(f.begin(text(source),e)&&f.refine(4,e)==larch3::parse_status::invalid&&strstr(e.message,"unknown constant name"));
    REQUIRE(ready(f,"const prior=16777216;",e));c.number[3]="prior";reject(c,"unknown constant name");
    c.number[3]="16777216";c.mode=i?"(edge_weight_uniform)":"edge_weight+0";reject(c,nullptr);
  }
  CHECK(ready(f,"const b=16777216;merger_optimize(absent,1900+79,3*4,1,sampling(edge_weight,b,b),rounds(1,1,1,8*8,1));",e));
  CHECK(ready(f,"const b=16777216;merger_optimize_begin(absent,1900+79,3*4,0,sampling(edge_weight_uniform,b,b),rounds(6,10,1,8*8,0));",e));
 }CHECK(!main.current()&&!parse.current());}
void cheap_count_and_drift(const char* path,const char* mode){memory_budget main{64*mib},parse{16*mib};error e{};
 {larch3::workspace w{main,options()};larch3::object_handle base{};larch3::merger_handle h{};REQUIRE(open(w,path,base,h,e));larch3::command_frontend f{parse};
  auto c=begin_case(mode);char source[2048]{};command(source,sizeof source,c);dispatch(f,w,source,1,e);status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));
  command_case bad{};bad.mode=mode;bad.number[2]="5";command(source,sizeof source,bad,"drop(base);");
  const auto memory=observe(main);const auto held=w.reserved_bytes();larch3::dispatch_result r{};
  CHECK(f.begin(text(source),e)&&f.refine(4,e)==larch3::parse_status::invalid&&strstr(e.message,"COUNT must be 1..4"));
  CHECK(!f.dispatch(w,nullptr,r,e)&&!r.committed_commands&&same(memory,observe(main))&&w.reserved_bytes()==held);
  REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(same_state(before,after)&&w.graph_view(base,e));sticky(f,w,main,h,0);
  snprintf(source,sizeof source,"merger_optimize_drift_begin(builder,1979,12,0,sampling(%s,16777216,16777216),rounds(6,10,1,64,0),drift(uniform,final,1,0,0,1000,900000,1));drop(base);",mode);
  const auto saved=observe(main);CHECK(f.begin(text(source),e)&&f.refine(4,e)==larch3::parse_status::invalid&&strstr(e.message,"automatic drift requires minimum or minimum_uniform"));
  CHECK(!f.dispatch(w,nullptr,r,e)&&!r.committed_commands&&same(saved,observe(main)));REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(same_state(before,after)&&w.graph_view(base,e));
 }CHECK(!main.current()&&!parse.current());}
void admitted_source_failure(const char* path,const char* mode){memory_budget main{64*mib},parse{16*mib};error e{};
 {larch3::workspace w{main,options()};larch3::object_handle base{};larch3::merger_handle h{};REQUIRE(open(w,path,base,h,e));larch3::command_frontend f{parse};
  auto c=begin_case(mode);char source[2048]{};command(source,sizeof source,c);dispatch(f,w,source,1,e);
  c.number[3]="1";command(source,sizeof source,c,"drop(base);");REQUIRE(ready(f,source,e));const auto live=main.current(),held=w.reserved_bytes();larch3::dispatch_result r{};
  CHECK(!f.dispatch(w,nullptr,r,e)&&e.code==errc::resource_limit&&r.committed_commands==1);status s{};REQUIRE(w.inspect_merger_automatic(h,s,e));
  CHECK(s.initialized&&!s.stale&&s.ready&&s.usable&&s.state.progress.terminal&&s.state.progress.failed&&!s.state.progress.next_iteration&&
    s.state.progress.attempted_iterations==1&&!s.state.progress.completed_iterations&&!s.state.progress.public_add_attempts&&
    s.state.operation.rounds.sampling_domain==tree_sampling_domain::minimum_edge_weight&&s.state.operation.rounds.source_bytes==1&&main.current()==live&&w.reserved_bytes()==held&&w.graph_view(base,e));
  sticky(f,w,main,h,1);dispatch(f,w,"merger_optimize_status(builder);",0,e);
  // The one-shot wrapper has no retained-cursor effect before its first add.
  command_case once{};once.mode=mode;once.number[3]="1";command(source,sizeof source,once,"drop(base);");REQUIRE(ready(f,source,e));const auto memory=observe(main);
  CHECK(!f.dispatch(w,nullptr,r,e)&&e.code==errc::resource_limit&&!r.committed_commands&&main.current()==memory.current&&w.reserved_bytes()==held&&w.graph_view(base,e));
  status after{};REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(same_state(s,after));sticky(f,w,main,h,0);
  c.number[3]="16777216";command(source,sizeof source,c);dispatch(f,w,source,1,e);REQUIRE(w.inspect_merger_automatic(h,s,e));CHECK(!s.state.progress.failed&&!s.state.progress.terminal&&s.state.progress.next_iteration==1);
 }CHECK(!main.current()&&!parse.current());}
void session_and_stale(const char* path,const char* mode,bool counted){memory_budget main{64*mib},parse{16*mib};error e{};
 {larch3::workspace w{main,options()};larch3::object_handle base{};larch3::merger_handle h{};REQUIRE(open(w,path,base,h,e));larch3::command_frontend f{parse};auto c=begin_case(mode);char source[2048]{};
  command(source,sizeof source,c);dispatch(f,w,source,1,e);status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));
  CHECK(before.initialized&&!before.stale&&before.ready&&before.usable&&before.state.progress.next_iteration==1&&!before.state.operation.drift.enabled&&
    before.state.operation.rounds.sampling_domain==tree_sampling_domain::minimum_edge_weight&&
    before.state.operation.rounds.sampling_policy==(counted?minimum_sampling_policy::full_minimum_trees:minimum_sampling_policy::local_edges)&&
    before.state.progress.objective_observed&&before.state.progress.observed_sampled_edge_weight==-.5&&before.state.progress.best_sampled_edge_weight==-.5);
  const auto memory=observe(main);larch3::dispatch_result repeat{};CHECK(f.dispatch(w,nullptr,repeat,e)&&repeat.committed_commands==1);
  REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(same_state(before,after)&&same(memory,observe(main)));
  dispatch(f,w,"merger_optimize_status(builder);",0,e);REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(same_state(before,after)&&same(memory,observe(main)));
  dispatch(f,w,"merger_optimize_step(builder,2);",1,e);REQUIRE(w.inspect_merger_automatic(h,before,e));CHECK(before.state.progress.next_iteration==3&&before.state.progress.public_add_attempts==3&&!before.state.progress.terminal);
  // An actual public duplicate add advances the owner revision even if its DAG is unchanged.
  larch3::resident_merger_add_report add{};REQUIRE(w.add_merger(h,base,add,e)&&w.inspect_merger_automatic(h,after,e));
  CHECK(after.stale&&after.current_revision>before.current_revision&&!memcmp(&before.state,&after.state,sizeof before.state));before=after;
  dispatch(f,w,"merger_optimize_status(builder);",0,e);REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(same_state(before,after));
  REQUIRE(ready(f,"merger_optimize_step(builder,1);drop(base);",e));const auto saved=observe(main);larch3::dispatch_result r{};
  CHECK(!f.dispatch(w,nullptr,r,e)&&!r.committed_commands&&same(saved,observe(main))&&w.graph_view(base,e));REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(same_state(before,after));sticky(f,w,main,h,0);
  command(source,sizeof source,c);dispatch(f,w,source,1,e);REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(!after.stale&&after.state.progress.next_iteration==1&&after.state.progress.mutation_revision==after.current_revision);
 }CHECK(!main.current()&&!parse.current());}
void io_once(const char* path,unsigned variant){memory_budget main{64*mib},parse{16*mib};error e{};
 {larch3::workspace w{main,options()};larch3::object_handle base{};larch3::merger_handle h{};REQUIRE(open(w,path,base,h,e));larch3::command_frontend f{parse};char source[2048]{};
  auto c=begin_case(variant<2?"edge_weight":"edge_weight_uniform");
  if(variant>=2){command(source,sizeof source,c);dispatch(f,w,source,1,e);}
  if(!variant){command_case one{};command(source,sizeof source,one,"drop(base);");}
  else if(variant==1)command(source,sizeof source,c,"drop(base);");
  else snprintf(source,sizeof source,"%sdrop(base);",variant==2?"merger_optimize_step(builder,2);":"merger_optimize_status(builder);");
  REQUIRE(ready(f,source,e));int descriptors[2]{};REQUIRE(!pipe(descriptors)&&!close(descriptors[0]));const auto previous=signal(SIGPIPE,SIG_IGN);REQUIRE(previous!=SIG_ERR);
  FILE* sink=fdopen(descriptors[1],"w");REQUIRE(sink&&!setvbuf(sink,nullptr,_IONBF,0));larch3::dispatch_result r{};
  CHECK(!f.dispatch(w,sink,r,e)&&e.code==errc::io&&r.committed_commands==uint64_t(variant!=3));fclose(sink);signal(SIGPIPE,previous);
  status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));CHECK(w.graph_view(base,e));
  if(variant)CHECK(before.initialized&&!before.stale&&before.state.progress.next_iteration==(variant==2?3u:1u));else CHECK(!before.initialized);
  sticky(f,w,main,h,uint64_t(variant!=3));REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(same_state(before,after));
 }CHECK(!main.current()&&!parse.current());}
fc::model model(){fc::model m{};m.nodes=6;m.name[3]='c';m.name[4]='a';m.name[5]='b';fc::add(m,0,1,0,-.5f);fc::add(m,1,2,0,0);fc::add(m,1,3,1,0);fc::add(m,2,4,0,0);fc::add(m,2,5,1,0);return m;}
} // namespace
int main(){char directory[]="/tmp/ogi-script-weight-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
 {memory_budget source{16*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(model(),g,{.memory=&source},e)||!save_native(g,path,writer,e))return 1;}
 numeric_order();const char* modes[]{"edge_weight","edge_weight_uniform"};for(unsigned i=0;i<2;++i){cheap_count_and_drift(path,modes[i]);admitted_source_failure(path,modes[i]);session_and_stale(path,modes[i],bool(i));}
 for(unsigned i=0;i<4;++i)io_once(path,i);CHECK(!unlink(path)&&!rmdir(directory));
 if(!failures)puts("script weight guards pass: both modes, NOFOLD/name/source-order arithmetic, cheap COUNT5/drift0, admitted SOURCE1/one-shot0, retained stale/status/restart and sticky optimize/begin/step/status EPIPE");return failures?1:0;}
