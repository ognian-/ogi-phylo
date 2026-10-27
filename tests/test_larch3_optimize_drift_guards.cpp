#include "weighted_refresh_fixture.hpp"
#include "optimize_drift_fixture.hpp"
#include "../src/larch3_grammar.hpp"
#include "../src/larch3_resume_response.hpp"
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
int failures{};void check(bool value,int line){if(!value){fprintf(stderr,"optimizer drift guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=1;o.aggregate_bytes=512*mib;
  o.max_nodes=128;o.max_edges=512;o.merge_bytes=32*mib;o.output_bytes=16*mib;o.controller_bytes=16*mib;o.working_bytes=o.score_bytes=o.seed_bytes=8*mib;
  o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
bool ready(larch3::command_frontend& f,const char* s,error& e){return f.begin(text(s),e)&&f.refine(4,e)==larch3::parse_status::ready;}
struct command_case{const char* name="builder";const char* mode="minimum";const char* select="uniform";const char* emit="final";
  const char* base[10]{"1979","12","0","16777216","16777216","4","10","1","64","0"};
  const char* policy[6]{"1","0","0","1000","900000","1"};};
void command(char* out,size_t cap,const command_case& c){const auto n=snprintf(out,cap,
  "merger_optimize_drift_begin(%s,%s,%s,%s,sampling(%s,%s,%s),rounds(%s,%s,%s,%s,%s),drift(%s,%s,%s,%s,%s,%s,%s,%s));",
  c.name,c.base[0],c.base[1],c.base[2],c.mode,c.base[3],c.base[4],c.base[5],c.base[6],c.base[7],c.base[8],c.base[9],c.select,c.emit,
  c.policy[0],c.policy[1],c.policy[2],c.policy[3],c.policy[4],c.policy[5]);CHECK(n>0&&size_t(n)<cap);}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report r{};
  return w.load("base",path,source,e)&&w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e);}
using status=larch3::resident_merger_optimize_status_report;
bool same_state(const status& a,const status& b){return !memcmp(&a.state,&b.state,sizeof(a.state));}
fc::model constant(){fc::model m{};m.nodes=6;for(unsigned n=1;n<6;++n)m.state[n][0]=1;m.name[3]='c';m.name[4]='a';m.name[5]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;}
void numeric_priority(){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::command_frontend f{parse};char source[8192]{};uint64_t rejected_offset{};
    const auto reject=[&](const command_case& c,const char* message){command(source,sizeof source,c);const auto saved=observe(main);larch3::dispatch_result r{};
      CHECK(f.begin(text(source),e)&&f.refine(4,e)==larch3::parse_status::invalid&&(!message||strstr(e.message,message)));rejected_offset=e.offset;
      CHECK(!f.dispatch(w,nullptr,r,e)&&!r.committed_commands&&!w.object_count()&&same(saved,observe(main)));};
    command_case c{};char long_name[65]{};memset(long_name,'n',64);c.name=long_name;c.base[0]="0*(18446744073709551615+1)";c.policy[5]="1+";
    reject(c,"expected unsigned integer");c.policy[5]="1";reject(c,"object name exceeds 63 bytes");c.name="builder";reject(c,"addition overflow");
    c={};c.policy[1]="0-1";c.policy[2]="18446744073709551615+1";reject(c,"subtraction underflow");
    c={};c.base[0]="BASE_MISSING";c.policy[0]="POLICY_MISSING";reject(c,"unknown constant name");CHECK(rejected_offset==uint64_t(strstr(source,"BASE_MISSING")-source));
    c={};c.mode="all_local";c.policy[3]="0*(18446744073709551615+1)";reject(c,"automatic drift requires minimum or minimum_uniform");c.mode="all_uniform";reject(c,"automatic drift requires minimum or minimum_uniform");
    struct bad{unsigned slot;const char* value;const char* message;};const bad cases[]{{0,"0","STEPS must"},{0,"65","STEPS must"},{1,"0-1","subtraction underflow"},
      {2,"0-1","subtraction underflow"},{3,"1000.5",nullptr},{4,"1000001","COOL_PPM must"},{5,"0","ATTEMPTS must"},{5,"5","ATTEMPTS must"}};
    for(const auto& b:cases){c={};c.policy[b.slot]=b.value;reject(c,b.message);}c={};c.select="random";reject(c,nullptr);c={};c.emit="stages";reject(c,nullptr);
    c={};c.policy[5]="4";c.base[1]="18446744073709551597";reject(c,"START + TOTAL * (STAGES + ATTEMPTS)");c.base[1]="18446744073709551596";command(source,sizeof source,c);CHECK(ready(f,source,e));
    c={};c.select="weighted";c.policy[3]="0";c.policy[4]="0";command(source,sizeof source,c);CHECK(ready(f,source,e));c.policy[3]="18446744073709551615";c.policy[4]="1000000";command(source,sizeof source,c);CHECK(ready(f,source,e));
    CHECK(ready(f,"const prior=1;",e));c={};c.policy[0]="prior";reject(c,"unknown constant name");
  }CHECK(!main.current()&&!parse.current());}
constexpr char old_begin[]="merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(4,10,1,64,0));";
void dispatch(larch3::command_frontend& f,larch3::workspace& w,const char* source,uint64_t commands,error& e){larch3::dispatch_result r{};
  REQUIRE(ready(f,source,e));REQUIRE(f.dispatch(w,nullptr,r,e));CHECK(r.committed_commands==commands);}
void policy_and_stale(const char* path){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::command_frontend f{parse};char source[2048]{};command_case c{};
    c.select="weighted";c.emit="checkpoints";c.policy[3]="125";c.policy[4]="500000";command(source,sizeof source,c);dispatch(f,w,source,1,e);status s{},before{};
    REQUIRE(w.inspect_merger_automatic(h,s,e));const auto& p=s.state.operation;const auto& d=p.drift;
    CHECK(s.initialized&&!s.stale&&s.ready&&s.usable&&s.state.progress.next_iteration==1&&p.total_iterations==4&&p.rounds.radii.scoring.scan_lanes==1&&
      d.enabled&&d.every_step&&d.walk.selection==radius_spr_walk_selection::random_weighted&&d.walk.initial_temperature==.125&&d.walk.cooling_rate==.5&&
      d.sample_seed==1979&&d.walk.move_seed==1979&&d.objective_source_bytes==16*mib&&d.walk.radius==2&&d.walk.pair_cap==64&&d.walk.max_steps==1&&
      !d.walk.accept_threshold&&!d.walk.worsening_budget&&d.max_attempts==1&&d.fanout.max_moves==1&&d.fanout.pair_cap==64&&d.fanout_radius==larch3::fanout_radius_policy::endpoint_depth);
    before=s;const auto saved=observe(main);dispatch(f,w,"merger_optimize_status(builder);",0,e);REQUIRE(w.inspect_merger_automatic(h,s,e));CHECK(same_state(before,s)&&same(saved,observe(main)));
    larch3::object_handle duplicate{};larch3::resident_merger_add_report add{};REQUIRE(w.load("duplicate",path,duplicate,e)&&w.add_merger(h,duplicate,add,e)&&w.drop_graph(duplicate,e));
    REQUIRE(w.inspect_merger_automatic(h,s,e));CHECK(s.stale&&same_state(before,s)&&s.current_revision>before.current_revision&&s.status.nodes==before.status.nodes&&s.status.edges==before.status.edges);
    before=s;REQUIRE(ready(f,"merger_optimize_step(builder,1);",e));larch3::dispatch_result result{};CHECK(!f.dispatch(w,nullptr,result,e)&&!result.committed_commands);
    REQUIRE(w.inspect_merger_automatic(h,s,e));CHECK(same_state(before,s));dispatch(f,w,source,1,e);REQUIRE(w.inspect_merger_automatic(h,s,e));CHECK(!s.stale&&s.state.progress.next_iteration==1&&s.state.operation.drift.enabled);
    c.policy[3]="18446744073709551615";c.policy[4]="1000000";command(source,sizeof source,c);dispatch(f,w,source,1,e);REQUIRE(w.inspect_merger_automatic(h,s,e));
    CHECK(s.state.operation.drift.walk.initial_temperature==double(__UINT64_MAX__)/1000.&&s.state.operation.drift.walk.cooling_rate==1.);
    dispatch(f,w,old_begin,1,e);REQUIRE(w.inspect_merger_automatic(h,s,e));CHECK(!s.state.operation.drift.enabled&&s.state.progress.next_iteration==1);
  }CHECK(!main.current()&&!parse.current());}
void admission(const char* path,unsigned variant){auto o=options();o.aggregate_bytes=200*mib-uint64_t(variant==0);ogi::stop_source stop{};o.cancellation=stop.get_token();
  memory_budget main{64*mib},parse{16*mib};error e{};{larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::command_frontend f{parse};
    if(variant==2)dispatch(f,w,old_begin,1,e);status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));if(variant==2)REQUIRE(stop.request_stop());
    command_case c{};char source[2048]{};command(source,sizeof source,c);REQUIRE(ready(f,source,e));const auto saved=observe(main);const auto held=w.reserved_bytes();larch3::dispatch_result result{};
    const bool good=variant==1;CHECK(f.dispatch(w,nullptr,result,e)==good&&result.committed_commands==uint64_t(good));const auto problem=e.code;REQUIRE(w.inspect_merger_automatic(h,after,e));
    CHECK(main.current()==saved.current&&w.reserved_bytes()==held);if(good)CHECK(after.state.operation.drift.enabled&&after.state.progress.next_iteration==1);
    else CHECK(same_state(before,after)&&same(saved,observe(main))&&problem!=errc::none);
    // Held MAIN64+MERGE32, CTRL16, normal row56, SOURCE16 and refresh16 =200MiB.
    // Walk152/probe128 are sequential phases; TOTAL and ATTEMPTS do not multiply MAX.
  }CHECK(!main.current()&&!parse.current());}
void admitted_failure(const char* path){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::command_frontend f{parse};dispatch(f,w,old_begin,1,e);
    command_case c{};c.base[3]="1";char source[2048]{};command(source,sizeof source,c);REQUIRE(ready(f,source,e));const auto live=main.current(),held=w.reserved_bytes();larch3::dispatch_result r{};
    CHECK(!f.dispatch(w,nullptr,r,e)&&r.committed_commands==1&&e.code==errc::resource_limit);status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));
    CHECK(before.initialized&&before.ready&&before.usable&&!before.stale&&before.state.operation.drift.enabled&&before.state.progress.terminal&&before.state.progress.failed&&
      before.state.progress.attempted_iterations==1&&!before.state.progress.completed_iterations&&!before.state.progress.public_add_attempts&&main.current()==live&&w.reserved_bytes()==held);
    const auto saved=observe(main);CHECK(!f.dispatch(w,nullptr,r,e)&&r.committed_commands==1&&same(saved,observe(main)));REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(same_state(before,after));
    dispatch(f,w,"merger_optimize_status(builder);",0,e);c={};command(source,sizeof source,c);dispatch(f,w,source,1,e);REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(!after.state.progress.failed&&!after.state.progress.terminal);
  }CHECK(!main.current()&&!parse.current());}
void pending_stale(const char* path){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::command_frontend f{parse};command_case c{};
    c.base[1]="13";c.base[2]="3";c.base[3]=c.base[4]="33554432";c.base[5]="3";c.base[6]="1";c.base[9]="3";char source[2048]{};command(source,sizeof source,c);
    dispatch(f,w,source,1,e);dispatch(f,w,"merger_optimize_step(builder,1);",1,e);status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));CHECK(before.state.progress.pending_resume&&!before.state.progress.terminal&&before.state.progress.next_iteration==2);
    larch3::object_handle duplicate{};larch3::resident_merger_add_report add{};REQUIRE(w.load("duplicate",path,duplicate,e)&&w.add_merger(h,duplicate,add,e)&&w.drop_graph(duplicate,e));
    REQUIRE(ready(f,"merger_optimize_step(builder,1);",e));larch3::dispatch_result r{};CHECK(!f.dispatch(w,nullptr,r,e)&&!r.committed_commands);REQUIRE(w.inspect_merger_automatic(h,after,e));
    CHECK(after.stale&&same_state(before,after)&&after.state.progress.pending_resume);dispatch(f,w,source,1,e);REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(!after.stale&&!after.state.progress.pending_resume&&after.state.progress.next_iteration==1);
  }CHECK(!main.current()&&!parse.current());}
void input_and_io(const char* path,unsigned variant){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::command_frontend f{parse};command_case c{};char source[2048]{};command(source,sizeof source,c);
    if(variant)dispatch(f,w,source,1,e);larch3::dispatch_result r{};
    if(!variant){const auto length=strlen(source);source[length-2]=0;const auto saved=observe(main);REQUIRE(f.begin(text(source),e));CHECK(f.refine(4,e)==larch3::parse_status::need_input&&same(saved,observe(main)));
      CHECK(!f.dispatch(w,nullptr,r,e)&&!r.committed_commands);REQUIRE(f.append(text(");"),e)&&f.refine(4,e)==larch3::parse_status::ready);}
    else REQUIRE(ready(f,variant==1?"merger_optimize_step(builder,1);":"merger_optimize_status(builder);",e));
    int pipes[2]{};REQUIRE(!pipe(pipes)&&!close(pipes[0]));const auto previous=signal(SIGPIPE,SIG_IGN);REQUIRE(previous!=SIG_ERR);FILE* sink=fdopen(pipes[1],"w");REQUIRE(sink&&!setvbuf(sink,nullptr,_IONBF,0));
    CHECK(!f.dispatch(w,sink,r,e)&&e.code==errc::io&&r.committed_commands==uint64_t(variant!=2));fclose(sink);signal(SIGPIPE,previous);status before{},after{};
    REQUIRE(w.inspect_merger_automatic(h,before,e));CHECK(before.state.progress.next_iteration==(variant==1?2u:1u)&&before.state.operation.drift.enabled);const auto saved=observe(main);
    CHECK(!f.dispatch(w,nullptr,r,e)&&r.committed_commands==uint64_t(variant!=2)&&same(saved,observe(main)));REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(same_state(before,after));
  }CHECK(!main.current()&&!parse.current());}
void native_scoring_boundary(const char* path){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::command_frontend f{parse};command_case c{};char source[2048]{};
    command(source,sizeof source,c);dispatch(f,w,source,1,e);status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));
    auto indexed=before.state.operation;indexed.drift.fanout.scoring=working_fitch_scoring::affected_ancestors;larch3::resident_merger_auto_chunk_report accepted{};
    REQUIRE(w.begin_merger_automatic(h,12,indexed,accepted,e));CHECK(accepted.admitted&&accepted.operation.drift.fanout.scoring==working_fitch_scoring::affected_ancestors);
    REQUIRE(w.inspect_merger_automatic(h,before,e));CHECK(before.state.operation.drift.fanout.scoring==working_fitch_scoring::affected_ancestors);
    const working_fitch_scoring denied[]{working_fitch_scoring(255)};
    for(auto mode:denied){auto p=before.state.operation;p.drift.fanout.scoring=mode;larch3::resident_merger_auto_chunk_report r{};const auto saved=observe(main);
      CHECK(!w.begin_merger_automatic(h,12,p,r,e)&&!r.admitted&&!r.work.public_add_attempts&&!r.work.rounds.initial.snapshot.attempted);
      REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(same_state(before,after)&&before.current_revision==after.current_revision&&same(saved,observe(main)));dispatch(f,w,"merger_optimize_status(builder);",0,e);}
    auto disabled=before.state.operation;disabled.drift.enabled=false;disabled.drift.fanout.scoring=working_fitch_scoring(255);larch3::resident_merger_auto_chunk_report r{};
    REQUIRE(w.begin_merger_automatic(h,12,disabled,r,e));CHECK(r.admitted&&r.after.next_iteration==1&&!r.operation.drift.enabled);
  }CHECK(!main.current()&&!parse.current());}
void copied_writer(){using chunk=larch3::resident_merger_auto_chunk_report;chunk r{};r.count=1;r.operation.total_iterations=9;r.operation.rounds.max_iterations=4;r.operation.drift.enabled=true;r.operation.drift.max_attempts=4;
  r.operation.drift.walk.initial_temperature=.125;r.operation.drift.walk.cooling_rate=.5;r.first_iteration=3;r.before.next_iteration=3;r.after.next_iteration=7;
  auto& n=r.work.rounds;n.attempted_iterations=n.completed_iterations=4;n.public_add_attempts=11;n.baseline_added=7;n.alternatives_added=4;n.total_ns=123;
  n.last.last.common.rows[0].whole=true;n.last.last.common.rows[0].selection.selected_leaves=37;r.work.total_ns=999;
  for(unsigned i=0;i<4;++i){auto& t=n.iterations[i];t.attempted=t.completed=true;t.iteration=3+i;t.start=50+i;
    r.work.attempted_per_trigger[i]=r.work.completed_per_trigger[i]=4;for(unsigned j=0;j<4;++j){auto& a=r.work.attempts[i][j];a.iteration=3+i;a.attempt=j;a.start=100+i*4+j;a.count=1;
      a.attempted=a.completed=true;a.public_add_attempts=4;a.baseline_added=1;a.endpoint_added=1;a.checkpoint_added=1;a.alternatives_added=1;}}
  r.work.attempted_drifts=r.work.completed_drifts=16;r.work.public_add_attempts=75;
  // LAST copies deliberately disagree with unique work: they must never be summed.
  for(unsigned i=0;i<4;++i){r.work.drift[i].public_add_attempts=__UINT64_MAX__;r.work.last[i].fanout_added=__UINT64_MAX__;}
  FILE* out=tmpfile();REQUIRE(out);CHECK(larch3::write_merger_optimize_chunk_response(out,"copied",true,r));rewind(out);char bytes[32768]{};const auto size=fread(bytes,1,sizeof(bytes)-1,out);unsigned rows{};
  for(size_t i=0;i<size;++i)rows+=bytes[i]=='\n';CHECK(rows==24&&!strncmp(bytes,"merger_optimize_drift_begin copied ",34)&&strstr(bytes,"baseline_added=23 alternatives_added=20 public_add_attempts=75")&&
    strstr(bytes,"normal_last_whole=1 normal_last_proper=0 normal_last_no_eligible=0 normal_last_selected_leaves=37 total_ns=999")&&
    strstr(bytes,"normal_public_add_attempts=11 drift_public_add_attempts=64 public_add_attempts=75")&&strstr(bytes,"initial_temperature=0.125 cooling_rate=0.5")&&strstr(bytes,"iteration=6 attempt=3 start=115 count=1"));fclose(out);
  const auto reject=[&](const chunk& value){FILE* sink=tmpfile();CHECK(sink);if(!sink)return;CHECK(!larch3::write_merger_optimize_chunk_response(sink,"copied",true,value)&&ftell(sink)==0);fclose(sink);};
  auto bad=r;bad.work.attempted_per_trigger[0]=5;reject(bad);bad=r;bad.work.attempts[3][3].iteration=7;reject(bad);bad=r;bad.work.attempts[0][0].count=2;reject(bad);
  bad=r;bad.work.completed_per_trigger[0]=3;reject(bad);bad=r;bad.work.attempted_drifts=15;reject(bad);bad=r;bad.work.public_add_attempts=74;reject(bad);
  bad=r;bad.work.attempts[0][0].public_add_attempts=__UINT64_MAX__;reject(bad);bad=r;bad.work.rounds.baseline_added=__UINT64_MAX__;reject(bad);
  status s{};s.handle.owner=reinterpret_cast<const larch3::workspace*>(&r);s.initialized=s.state.progress.initialized=true;s.state.count=1;s.state.operation=r.operation;s.state.progress.next_iteration=7;
  out=tmpfile();REQUIRE(out);CHECK(larch3::write_merger_optimize_status_response(out,"copied",s));rewind(out);memset(bytes,0,sizeof bytes);CHECK(fread(bytes,1,sizeof(bytes)-1,out)>0&&strstr(bytes,"optimizer_drift_policy copied enabled=1")&&!strstr(bytes,"optimizer_drift_summary"));fclose(out);
  r.operation.drift.enabled=false;out=tmpfile();REQUIRE(out);CHECK(larch3::write_merger_optimize_chunk_response(out,"copied",true,r));rewind(out);memset(bytes,0,sizeof bytes);
  CHECK(fread(bytes,1,sizeof(bytes)-1,out)>0&&strstr(bytes,"merger_optimize_begin copied ")&&strstr(bytes,"baseline_added=7 alternatives_added=4 public_add_attempts=11")&&!strstr(bytes,"optimizer_drift_"));fclose(out);
}
} // namespace
int main(){numeric_priority();copied_writer();char directory[]="/tmp/ogi-optimize-drift-guards-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget source{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?all_collect_test::ct::emit(g,{.memory=&source},e):fc::emit(constant(),g,{.memory=&source},e))||!save_native(g,paths[i],writer,e))return 1;}
  policy_and_stale(paths[0]);admitted_failure(paths[0]);pending_stale(paths[1]);native_scoring_boundary(paths[0]);for(unsigned i=0;i<3;++i){admission(paths[0],i);input_and_io(paths[0],i);}
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("drift command guards pass: numeric-before-name/source-order folds, minimum policy/MAX domain, cheap0/admitted1/status0, stale pending/restart, NeedInput/sticky EPIPE, unique-attempt copied response accounting and 24-row bounds");return failures?1:0;}
