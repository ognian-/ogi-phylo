#include "weighted_refresh_fixture.hpp"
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
int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"optimizer session guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
using chunk=larch3::resident_merger_auto_chunk_report;
using status=larch3::resident_merger_optimize_status_report;
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
larch3::workspace_options options(uint32_t workers=1){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=workers;
  o.max_nodes=128;o.max_edges=512;o.aggregate_bytes=512*mib;o.merge_bytes=32*mib;o.output_bytes=16*mib;o.controller_bytes=16*mib;
  o.working_bytes=o.score_bytes=o.seed_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
larch3::automatic_run_options operation(){larch3::automatic_run_options p{};p.total_iterations=9;p.rounds.max_iterations=4;p.rounds.patience=10;
  p.rounds.selection.iteration=7;p.rounds.selection.switch_after=100;p.rounds.selection.min_leaves=2;p.rounds.selection.max_leaves=8;
  p.rounds.selection.selection_seed=1979;p.rounds.selection.radius=2;p.rounds.selection.pair_cap=64;
  p.rounds.radii.max_stages=1;p.rounds.radii.scoring.query_bytes=0;p.rounds.sample_seed=1979;
  p.rounds.source_bytes=p.rounds.initial_tree_bytes=16*mib;return p;}
fc::model constant(){fc::model m{};m.nodes=6;for(unsigned n=1;n<6;++n)m.state[n][0]=1;
  m.name[3]='c';m.name[4]='a';m.name[5]='b';fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);
  fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report r{};
  return w.load("base",path,source,e)&&w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e);}
bool state_equal(const status& a,const status& b){return !memcmp(&a.state,&b.state,sizeof(a.state));}
void released(const chunk& r){const auto& n=r.work.rounds;const auto& b=n.last.last;
  CHECK(!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&!b.common.controller.current_bytes&&
    !r.work.objective.source.current_bytes&&!r.work.objective.controller.current_bytes&&!b.parallel.working.current_bytes&&!b.parallel.scoring.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!n.initial_trees[i].current_bytes&&!b.common.extracted[i].current_bytes&&
    !b.common.working[i].current_bytes&&!b.common.assigned[i].current_bytes&&!b.query[i].current_bytes);}
void cheap(larch3::workspace& w,memory_budget& main,larch3::merger_handle h,const larch3::automatic_run_options& p,uint64_t start,bool begin){
  error e{};status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));const auto saved=observe(main);const auto held=w.reserved_bytes();chunk r{};
  CHECK(!(begin?w.begin_merger_automatic(h,start,p,r,e):w.step_merger_automatic(h,start,r,e))&&!r.admitted&&e.code!=errc::none);
  REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(state_equal(before,after)&&before.current_revision==after.current_revision&&
    before.status.nodes==after.status.nodes&&before.status.edges==after.status.edges&&same(saved,observe(main))&&w.reserved_bytes()==held);released(r);}
void lifecycle(const char* path,uint32_t workers){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options(workers)};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));status before{},after{};chunk r{};auto p=operation();
    REQUIRE(w.inspect_merger_automatic(h,before,e));CHECK(!before.initialized&&!before.stale&&before.ready&&before.usable&&!before.state.progress.initialized);
    cheap(w,main,h,p,1,false);
    p.rounds.max_iterations=0;p.rounds.radii.scoring.scan_lanes=0; // Begin owns these two wrapper fields.
    const auto live=main.current(),held=w.reserved_bytes();REQUIRE(w.begin_merger_automatic(h,12,p,r,e));released(r);
    CHECK(r.count==1&&r.operation.rounds.max_iterations==1&&r.operation.rounds.radii.scoring.scan_lanes==workers&&r.after.next_iteration==1&&
      r.after.public_add_attempts==1&&r.admitted&&r.completed&&!r.run_completed&&main.current()==live&&w.reserved_bytes()==held);
    REQUIRE(w.inspect_merger_automatic(h,before,e));CHECK(before.initialized&&!before.stale&&before.ready&&before.usable&&before.state.count==1&&
      before.state.start==12&&before.state.progress.mutation_revision==before.current_revision&&before.caller_report_bytes==sizeof(before));
    const auto saved=observe(main);REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(state_equal(before,after)&&same(saved,observe(main)));
    larch3::object_handle published{};larch3::resident_merger_prepared_publish_report publication{};
    REQUIRE(w.publish_merger_prepared("neutral",h,published,publication,e)&&w.drop_graph(published,e));
    REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(state_equal(before,after)&&!after.stale&&before.current_revision==after.current_revision);
    REQUIRE(w.step_merger_automatic(h,2,r,e));CHECK(r.first_iteration==1&&r.after.next_iteration==3&&r.after.public_add_attempts==3);released(r);
    cheap(w,main,h,p,0,false);cheap(w,main,h,p,5,false);auto bad=p;bad.total_iterations=0;cheap(w,main,h,bad,12,true);
    cheap(w,main,h,p,__UINT64_MAX__-7,true); // Nine IDs need START <= MAX-8.
    REQUIRE(w.begin_merger_automatic(h,12,r.operation,r,e));CHECK(r.first_iteration==0&&r.after.next_iteration==1);released(r);
    uint8_t bytes[sizeof r]{};memcpy(bytes,&r,sizeof r);auto& alias=*reinterpret_cast<error*>(&r);
    CHECK(!w.begin_merger_automatic(h,12,p,r,alias)&&!memcmp(bytes,&r,sizeof r));
    CHECK(!w.step_merger_automatic(h,1,r,alias)&&!memcmp(bytes,&r,sizeof r));
    uint8_t status_bytes[sizeof after]{};memcpy(status_bytes,&after,sizeof after);auto& status_error=*reinterpret_cast<error*>(&after);
    CHECK(!w.inspect_merger_automatic(h,after,status_error)&&!memcmp(status_bytes,&after,sizeof after));
    REQUIRE(w.step_merger_automatic(h,4,r,e));REQUIRE(w.step_merger_automatic(h,4,r,e));
    REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(after.state.progress.next_iteration==9&&after.state.progress.terminal&&!after.state.progress.failed&&
      after.state.progress.iteration_limit_reached&&after.ready&&after.usable&&!after.stale);cheap(w,main,h,p,1,false);
    REQUIRE(w.begin_merger_automatic(h,12,p,r,e));CHECK(r.after.next_iteration==1&&!r.after.terminal);released(r);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));larch3::merger_handle fresh{};REQUIRE(open(w,path,fresh,e));
    CHECK(fresh.owner==h.owner&&fresh.generation!=h.generation);REQUIRE(w.inspect_merger_automatic(fresh,after,e));CHECK(!after.initialized&&after.ready&&after.usable);
    CHECK(!w.inspect_merger_automatic(h,before,e));cheap(w,main,fresh,p,1,false);
  }CHECK(!main.current());}
void stale(const char* path,const char* mutation,bool lowered){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=operation();chunk r{};status before{},after{};
    REQUIRE(w.begin_merger_automatic(h,12,p,r,e)&&w.inspect_merger_automatic(h,before,e));larch3::object_handle duplicate{};larch3::resident_merger_add_report add{};
    REQUIRE(w.load("duplicate",mutation,duplicate,e)&&w.add_merger(h,duplicate,add,e)&&w.drop_graph(duplicate,e));
    REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(after.stale&&after.initialized&&after.ready&&after.usable&&state_equal(before,after)&&
      after.current_revision>before.current_revision&&after.status.nodes==before.status.nodes&&after.status.edges==before.status.edges);
    if(lowered){larch3::object_handle view{};larch3::resident_merger_prepared_publish_report publication{};REQUIRE(w.publish_merger_prepared("weight",h,view,publication,e));
      const auto* g=w.graph_view(view,e);REQUIRE(g);bool found{};for(uint64_t i=0;i<g->edges.size();++i)found=found||g->edges[i].weight==1.0f;CHECK(found);REQUIRE(w.drop_graph(view,e));}
    cheap(w,main,h,p,1,false);REQUIRE(w.begin_merger_automatic(h,12,p,r,e)&&w.inspect_merger_automatic(h,after,e));
    CHECK(!after.stale&&after.state.progress.next_iteration==1&&after.state.progress.mutation_revision==after.current_revision);released(r);
  }CHECK(!main.current());}
void admitted_failure(const char* path,bool prefix){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=operation();chunk r{};status s{};
    if(!prefix)REQUIRE(w.begin_merger_automatic(h,12,p,r,e)); // Failed admitted restart replaces this cursor.
    if(prefix){p.rounds.radii.max_stages=2;p.rounds.radii.refresh_whole=true;p.rounds.radii.refresh_seed=1979;p.rounds.radii.refresh_source_bytes=1;}
    else p.rounds.source_bytes=1;
    const auto live=main.current(),held=w.reserved_bytes();CHECK(!w.begin_merger_automatic(h,12,p,r,e)&&r.admitted&&!r.completed&&e.code==errc::resource_limit);
    REQUIRE(w.inspect_merger_automatic(h,s,e));CHECK(s.initialized&&!s.stale&&s.ready&&s.usable&&s.state.progress.terminal&&s.state.progress.failed&&
      !s.state.progress.next_iteration&&s.state.progress.attempted_iterations==1&&!s.state.progress.completed_iterations&&
      s.state.progress.public_add_attempts==r.work.public_add_attempts&&main.current()==live&&w.reserved_bytes()==held);
    if(prefix)CHECK(r.work.rounds.baseline_added==1&&r.work.rounds.alternatives_added==1&&r.work.public_add_attempts==2&&
      r.work.rounds.last.last_refresh.snapshot.attempted&&!r.work.rounds.last.last_refresh.snapshot.complete);
    else CHECK(!r.work.public_add_attempts&&r.work.rounds.initial.snapshot.attempted&&!r.work.rounds.initial.snapshot.complete);
    released(r);cheap(w,main,h,p,1,false);p=operation();REQUIRE(w.begin_merger_automatic(h,12,p,r,e));CHECK(r.after.next_iteration==1&&!r.after.terminal);released(r);
  }CHECK(!main.current());}
void admission(const char* path,bool enough,bool cancelled){auto o=options();o.aggregate_bytes=184*mib-uint64_t(!enough);ogi::stop_source stop{};o.cancellation=stop.get_token();
  memory_budget main{64*mib};error e{};{larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=operation();chunk r{};status before{},after{};
    REQUIRE(w.inspect_merger_automatic(h,before,e));if(cancelled)REQUIRE(stop.request_stop());const auto saved=observe(main);const auto held=w.reserved_bytes();
    const bool good=enough&&!cancelled;CHECK(w.begin_merger_automatic(h,12,p,r,e)==good&&r.work.rounds.reserved_bytes==184*mib);
    REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(main.current()==saved.current&&w.reserved_bytes()==held);
    if(good){CHECK(r.admitted&&after.state.progress.next_iteration==1);REQUIRE(stop.request_stop());cheap(w,main,h,p,1,false);}
    else CHECK(!r.admitted&&state_equal(before,after)&&same(saved,observe(main)));if(cancelled)CHECK(r.cancelled);released(r);
  }CHECK(!main.current());}
byte_view text(const char* value){return {reinterpret_cast<const uint8_t*>(value),strlen(value)};}
bool ready(larch3::command_frontend& f,const char* source,error& e){return f.begin(text(source),e)&&f.refine(4,e)==larch3::parse_status::ready;}
constexpr char begin_command[]="merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(9,10,1,64,0));";
void dispatch_failures(const char* path,unsigned variant){ogi::stop_source stop{};auto o=options();o.cancellation=stop.get_token();memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::command_frontend f{parse};larch3::dispatch_result result{};status before{},after{};
    const char* command=variant==0?"merger_optimize_begin(builder,1979,12,0,sampling(minimum,1,16777216),rounds(9,10,1,64,0));":variant==1?"merger_optimize_step(builder,1);":begin_command;
    REQUIRE(ready(f,command,e)&&w.inspect_merger_automatic(h,before,e));if(variant==2)REQUIRE(stop.request_stop());
    const auto live=main.current(),held=w.reserved_bytes();CHECK(!f.dispatch(w,nullptr,result,e)&&result.committed_commands==uint64_t(variant==0));
    REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(main.current()==live&&w.reserved_bytes()==held&&after.ready&&after.usable);
    if(variant==0)CHECK(after.initialized&&after.state.progress.failed&&after.state.progress.terminal&&!after.state.progress.public_add_attempts);
    else CHECK(state_equal(before,after)&&!after.initialized);
    before=after;const auto saved=observe(main);CHECK(!f.dispatch(w,nullptr,result,e)&&result.committed_commands==uint64_t(variant==0)&&same(saved,observe(main)));
    REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(state_equal(before,after));
  }CHECK(!main.current()&&!parse.current());}
void epipe(const char* path,unsigned variant){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));chunk r{};auto p=operation();
    if(variant)REQUIRE(w.begin_merger_automatic(h,12,p,r,e));larch3::command_frontend f{parse};larch3::dispatch_result result{};
    REQUIRE(ready(f,variant==0?begin_command:variant==1?"merger_optimize_step(builder,2);":"merger_optimize_status(builder);",e));
    int pipes[2]{};REQUIRE(!pipe(pipes)&&!close(pipes[0]));const auto previous=signal(SIGPIPE,SIG_IGN);REQUIRE(previous!=SIG_ERR);
    FILE* sink=fdopen(pipes[1],"w");REQUIRE(sink&&!setvbuf(sink,nullptr,_IONBF,0));
    CHECK(!f.dispatch(w,sink,result,e)&&e.code==errc::io&&result.committed_commands==uint64_t(variant!=2));fclose(sink);signal(SIGPIPE,previous);
    status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));CHECK(before.state.progress.next_iteration==(variant==1?3u:1u)&&!before.stale);
    const auto saved=observe(main);CHECK(!f.dispatch(w,nullptr,result,e)&&result.committed_commands==uint64_t(variant!=2)&&same(saved,observe(main)));
    REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(state_equal(before,after)&&before.current_revision==after.current_revision);
  }CHECK(!main.current()&&!parse.current());}
void copied_writer(){chunk r{};r.count=1;r.operation.total_iterations=9;r.operation.rounds.max_iterations=4;r.operation.rounds.patience=10;
  r.first_iteration=3;r.before.next_iteration=3;r.after.initialized=true;r.after.next_iteration=7;r.after.public_add_attempts=91;
  auto& n=r.work.rounds;n.status.handle.owner=reinterpret_cast<const larch3::workspace*>(&r);n.status.handle.generation=__UINT64_MAX__;n.attempted_iterations=n.completed_iterations=4;
  n.last.last.common.rows[0].whole=true;n.last.last.common.rows[0].selection.selected_leaves=37;
  for(unsigned i=0;i<4;++i){auto& t=n.iterations[i];t.attempted=t.completed=true;t.iteration=3+i;t.start=__UINT64_MAX__-3+i;t.selection_iteration=70+i;}
  FILE* out=tmpfile();REQUIRE(out);CHECK(larch3::write_merger_optimize_chunk_response(out,"copied",false,r));
  rewind(out);char bytes[8192]{};const auto read=fread(bytes,1,sizeof(bytes)-1,out);CHECK(read>0&&!ferror(out));unsigned rows{};for(size_t i=0;i<read;++i)rows+=bytes[i]=='\n';
  CHECK(rows==6&&!strncmp(bytes,"merger_optimize_step copied ",27)&&strstr(bytes,"builder_generation=18446744073709551615")&&
    strstr(bytes,"last_whole=1 last_proper=0 last_no_eligible=0 last_selected_leaves=37")&&strstr(bytes,"next_iteration=7")&&
    strstr(bytes,"public_add_attempts=91")&&strstr(bytes,"iteration=6 start=18446744073709551615 selection_iteration=73"));fclose(out);
  const auto reject=[&](const chunk& value,const char* label){FILE* sink=tmpfile();CHECK(sink);if(!sink)return;
    CHECK(!larch3::write_merger_optimize_chunk_response(sink,label,true,value)&&ftell(sink)==0);fclose(sink);};
  auto bad=r;bad.operation.rounds.max_iterations=5;reject(bad,"copied");bad=r;bad.work.rounds.attempted_iterations=5;reject(bad,"copied");
  bad=r;bad.work.rounds.iterations[3].iteration=99;reject(bad,"copied");bad=r;bad.before.next_iteration=10;reject(bad,"copied");
  bad=r;bad.count=5;reject(bad,"copied");bad=r;bad.operation.total_iterations=0;reject(bad,"copied");reject(r,"bad-name");
  char name[65]{};memset(name,'n',64);reject(r,name);name[63]=0;out=tmpfile();REQUIRE(out);CHECK(larch3::write_merger_optimize_chunk_response(out,name,true,r));fclose(out);
  CHECK(!larch3::write_merger_optimize_chunk_response(nullptr,"copied",true,r));
  status s{};s.handle.owner=reinterpret_cast<const larch3::workspace*>(&r);s.handle.generation=__UINT64_MAX__;s.ready=s.usable=true;out=tmpfile();REQUIRE(out);
  CHECK(larch3::write_merger_optimize_status_response(out,"copied",s));rewind(out);memset(bytes,0,sizeof bytes);CHECK(fread(bytes,1,sizeof(bytes)-1,out)>0&&
    strstr(bytes,"initialized=0 stale=0 ready=1 usable=1")&&!strstr(bytes,"optimizer_progress"));fclose(out);
  s.initialized=s.state.progress.initialized=true;s.state.count=1;s.state.operation=r.operation;s.state.progress.next_iteration=7;s.stale=true;
  out=tmpfile();REQUIRE(out);CHECK(larch3::write_merger_optimize_status_response(out,"copied",s));rewind(out);memset(bytes,0,sizeof bytes);
  CHECK(fread(bytes,1,sizeof(bytes)-1,out)>0&&strstr(bytes,"initialized=1 stale=1 ready=1 usable=1")&&strstr(bytes,"optimizer_progress copied initialized=1 next_iteration=7"));fclose(out);
  s.handle.owner=0;out=tmpfile();REQUIRE(out);CHECK(!larch3::write_merger_optimize_status_response(out,"copied",s)&&ftell(out)==0);fclose(out);
}
} // namespace
int main(){char directory[]="/tmp/ogi-optimizer-session-guards-XXXXXX";if(!mkdtemp(directory))return 1;char paths[3][512]{};
  for(unsigned i=0;i<3;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget source{32*mib},writer{8*mib};graph g{};error e{};
    if(i==2){if(!collect_test::emit(g,{.memory=&source},e))return 1;}else{auto model=constant();if(i==1)model.arcs[1].weight=1;if(!fc::emit(model,g,{.memory=&source},e))return 1;}
    if(!save_native(g,paths[i],writer,e))return 1;}
  lifecycle(paths[0],1);lifecycle(paths[0],4);stale(paths[0],paths[0],false);stale(paths[0],paths[1],true);
  admitted_failure(paths[0],false);admitted_failure(paths[2],true);admission(paths[0],false,false);admission(paths[0],true,false);admission(paths[0],true,true);
  for(unsigned i=0;i<3;++i){dispatch_failures(paths[0],i);epipe(paths[0],i);}
  copied_writer();
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)printf("optimizer session guards passed: retained cursors/cheap preservation/admitted terminal failures, stale revisions, READY neutrality, retirement/restart, quotas/cancel, committed1-before-IO/status0/sticky EPIPE; state=%zu status=%zu chunk=%zu bytes\n",sizeof(larch3::automatic_run_state),sizeof(status),sizeof(chunk));
  return failures?1:0;}
