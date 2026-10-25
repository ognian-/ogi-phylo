#include "final_context_fixture.hpp"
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
namespace gd=larch3::grammar_detail;
namespace grammar=ckit::grammar;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using status=larch3::resident_merger_optimize_status_report;
using chunk=larch3::resident_merger_auto_chunk_report;
int failures{};
void check(bool good,int line) { if(!good) { fprintf(stderr,"walk-only script guard at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if(!(v)) { check(false,__LINE__); return; } } while(false)
template<class T> struct saved {
  unsigned char bytes[sizeof(T)]{};explicit saved(const T& value) { memcpy(bytes,&value,sizeof value); }
  bool matches(const T& value) const { return !memcmp(bytes,&value,sizeof value); }
};
struct ledger { uint64_t current,peak,allocations,copies,scratch,scratch_peak; };
ledger observe(const memory_budget& m) { return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()}; }
bool same(ledger a,ledger b) { return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak; }
byte_view text(const char* s) { return {reinterpret_cast<const uint8_t*>(s),strlen(s)}; }
larch3::workspace_options options() {
  larch3::workspace_options o{};o.storage=storage_backend::chain;o.workers=1;o.aggregate_bytes=512*mib;o.max_nodes=128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=8*mib;o.score_bytes=0;
  o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;
}
fc::model constant() {
  fc::model m{};m.nodes=6;for(unsigned n=1;n<6;++n)m.state[n][0]=1;m.name[3]='c';m.name[4]='a';m.name[5]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;
}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e) {
  larch3::object_handle g{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,r,e)&&w.drop_graph(g,e);
}
bool ready(larch3::command_frontend& f,const char* source,error& e,unsigned workers=4) {
  return f.begin(text(source),e)&&f.refine(workers,e)==larch3::parse_status::ready;
}
constexpr char pure_begin[]="merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(6,1,1,64,0),drift(walk_only,uniform,final,1,0,0,1250,500000,1));";
bool command(char* out,size_t capacity,const char* name,const char* mode,const char* select,const char* emit,const char* const v[16]) {
  const int n=snprintf(out,capacity,"merger_optimize_drift_begin(%s,%s,%s,%s,sampling(minimum_uniform,%s,%s),rounds(%s,%s,%s,%s,%s),drift(%s%s%s,%s,%s,%s,%s,%s,%s,%s));",
    name,v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],v[8],v[9],mode?mode:"",mode?",":"",select,emit,
    v[10],v[11],v[12],v[13],v[14],v[15]);return n>0&&size_t(n)<capacity;
}
struct syntax_probe {
  grammar::status outer{},sampling{},rounds{},drift{},wrong_parent{};
  gd::optimize_session_command_syntax command{};gd::optimize_sampling_syntax source{};
  gd::optimize_rounds_syntax ladder{};gd::optimize_drift_syntax policy{};
};
ckit::options grammar_options() {
  ckit::options o{};o.budget.source_bytes=4096;o.budget.regions=16;o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;return o;
}
void syntax_rule(ckit::context& c,ckit::delta&,void* opaque) noexcept {
  auto& p=*static_cast<syntax_probe*>(opaque);size_t end=c.token_count();
  while(end&&c.token_at(end-1).kind==ckit::token_kind::newline)--end;
  if(end&&ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;
  p.outer=gd::recognize_optimize_session_command(c,0,end,p.command);if(p.outer!=grammar::status::matched)return;
  p.sampling=gd::recognize_optimize_sampling(c,p.command.sampling_range,p.command.outer.wrapper,p.source);
  p.rounds=gd::recognize_optimize_rounds(c,p.command.rounds_range,p.command.outer.wrapper,p.ladder);
  p.drift=gd::recognize_optimize_drift(c,p.command.drift_range,p.command.outer.wrapper,p.policy);
  gd::optimize_drift_syntax invalid{};
  p.wrong_parent=gd::recognize_optimize_drift(c,p.command.drift_range,p.ladder.inner.wrapper,invalid);
}
void authored_modes_and_ranges() {
  constexpr const char* selects[]{"uniform","weighted"},*emits[]{"final","checkpoints"};
  const char* v[16]{"1979","12","0","16777216","16777216","6","1","1","64","0","1","0","0","1250","500000","1"};
  for(unsigned pure=0;pure<2;++pure)for(unsigned select=0;select<2;++select)for(unsigned emit=0;emit<2;++emit) {
    char source[2048]{};REQUIRE(command(source,sizeof source,"builder",pure?"walk_only":nullptr,selects[select],emits[emit],v));
    syntax_probe p{};ckit::graph graph{grammar_options()};uint32_t id{};
    REQUIRE(graph.valid()&&graph.add_rule({0x77616c6b73637267ULL,syntax_rule,&p},&id)==ckit::result::ok&&
      graph.set_source(ckit::literal(source))==ckit::result::ok);
    ckit::delta d;REQUIRE(graph.prepare(id,graph.region(0).handle,d)==ckit::result::ok&&graph.commit(d)==ckit::result::ok);
    CHECK(p.outer==grammar::status::matched&&p.sampling==grammar::status::matched&&p.rounds==grammar::status::matched&&
      p.drift==grammar::status::matched&&p.wrong_parent==grammar::status::native_error&&p.command.kind==62&&
      p.command.candidates==(uint64_t{1}<<61)&&p.command.outer.count==7&&p.policy.inner.count==8+pure&&
      uint64_t(p.policy.mode)==pure&&uint64_t(p.policy.selection)==select&&uint64_t(p.policy.emission)==emit);
    constexpr size_t starts[]{4,6,8,14,16,21,23,25,27,29,38,40,42,44,46,48};
    constexpr uint8_t words[]{6,7,8,9,10,11,12,3,4,5,3,4,5,6,7,8};
    for(unsigned i=0;i<16;++i) {
      const auto range=i<3?p.command.expressions[i]:i<5?p.source.expressions[i-3]:i<10?p.ladder.expressions[i-5]:p.policy.expressions[i-10];
      const auto rule=i<10?gd::optimize_session_numeric_rule(i):gd::optimize_drift_numeric_rule(i-10);
      const auto begin=starts[i]+uint64_t(i>=10?2*pure:0);
      CHECK(range.present&&range.begin==begin&&range.end==begin+1&&rule.word==words[i]);
    }
  }
}

void numeric_order_and_literals(unsigned workers) {
  memory_budget main{32*mib},parse{16*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::command_frontend f{parse};char source[2048]{};
    const char* v[16]{"1979","12","0","16777216","16777216","6","1","1","64","0","1","0","0","1250","500000","1"};
    const auto reject=[&](const char* input,const char* message) {
      const auto before=observe(main);CHECK(f.begin(text(input),e)&&f.refine(workers,e)==larch3::parse_status::invalid&&
        (!message||strstr(e.message,message)));larch3::dispatch_result d{};
      CHECK(!f.dispatch(w,nullptr,d,e)&&!d.committed_commands&&same(before,observe(main))&&!w.object_count());
    };
    for(unsigned i=0;i<16;++i) { const auto prior=v[i];v[i]="1+";
      REQUIRE(command(source,sizeof source,"builder","walk_only","uniform","final",v));reject(source,"expected unsigned integer");v[i]=prior;
    }
    char name[65]{};memset(name,'x',64);v[0]="1-2";
    REQUIRE(command(source,sizeof source,name,"walk_only","uniform","final",v));reject(source,"object name exceeds 63 bytes");
    v[15]="1+";REQUIRE(command(source,sizeof source,name,"walk_only","uniform","final",v));reject(source,"expected unsigned integer");
    v[15]="1";v[0]="missing_seed";v[10]="missing_steps";
    REQUIRE(command(source,sizeof source,"builder","walk_only","uniform","final",v));
    CHECK(f.begin(text(source),e)&&f.refine(workers,e)==larch3::parse_status::invalid&&strstr(e.message,"unknown constant name")&&
      e.offset==size_t(strstr(source,"missing_seed")-source));
    v[0]="1979";v[11]="missing_threshold";REQUIRE(command(source,sizeof source,"builder","walk_only","uniform","final",v));
    CHECK(f.begin(text(source),e)&&f.refine(workers,e)==larch3::parse_status::invalid&&strstr(e.message,"unknown constant name")&&
      e.offset==size_t(strstr(source,"missing_steps")-source));
    v[10]="0";REQUIRE(command(source,sizeof source,"builder","walk_only","uniform","final",v));reject(source,"STEPS");
    v[10]="1";v[11]="0";
    constexpr const char* invalid_modes[]{"walk_only+0","(walk_only)","walk_only_suffix","walk_fanout"};
    for(auto mode:invalid_modes) { REQUIRE(command(source,sizeof source,"builder",mode,"uniform","final",v));reject(source,nullptr); }
    REQUIRE(command(source,sizeof source,"builder","uniform","walk_only","final",v));reject(source,nullptr);
    REQUIRE(command(source,sizeof source,"builder","walk_only","uniform+0","final",v));reject(source,nullptr);
    REQUIRE(command(source,sizeof source,"builder","walk_only","uniform","(final)",v));reject(source,nullptr);
    REQUIRE(ready(f,"const walk_only=0;merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(6,1,1,64,0),drift(walk_only,uniform,final,1,0,0,1250,500000,1));",e,workers));
    REQUIRE(f.begin(text("merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(6,1,1,64,0),drift(walk_only,uniform,final,1,"),e));
    CHECK(f.refine(workers,e)==larch3::parse_status::need_input);
    REQUIRE(f.append(text("0,0,1250,500000,1));"),e)&&f.refine(workers,e)==larch3::parse_status::ready);
  }
  CHECK(!main.current()&&!parse.current());
}
bool read(FILE* file,char* output,size_t capacity) {
  if(fflush(file)||fseek(file,0,SEEK_SET))return false;const auto n=fread(output,1,capacity-1,file);output[n]=0;
  return !ferror(file)&&n<capacity-1;
}
void legacy_bytes_and_modes() {
  status r{};r.handle={7,reinterpret_cast<const larch3::workspace*>(&r)};r.initialized=r.ready=r.usable=true;
  r.state.start=12;r.state.count=1;r.state.operation.total_iterations=6;r.state.operation.rounds.patience=10;
  auto& p=r.state.progress;p.initialized=p.objective_observed=true;p.next_iteration=p.attempted_iterations=p.completed_iterations=1;
  p.best_observed_objective=p.public_add_attempts=1;
  auto& d=r.state.operation.drift;d.enabled=true;d.sample_seed=1979;d.objective_source_bytes=16*mib;d.walk={2,16,1,2718,0,0};
  d.walk.initial_temperature=1.25;d.walk.cooling_rate=.5;d.fanout={2,16,1};d.fanout_radius=larch3::fanout_radius_policy::endpoint_depth;
  constexpr char legacy[]=
    "merger_optimize_status copied builder_generation=7 initialized=1 stale=0 ready=1 usable=1 start=12 count=1\n"
    "optimizer_progress copied initialized=1 next_iteration=1 total_iterations=6 terminal=0 failed=0 objective_observed=1 best_objective=1 idle_iterations=0 patience=10 patience_triggered=0 iteration_limit_reached=0 pending_resume=0 attempted_iterations=1 completed_iterations=1 public_add_attempts=1 scan_lanes=1\n"
    "optimizer_drift_policy copied enabled=1 every_step=0 selection=0 sample_seed=1979 move_seed=2718 radius=2 pair_cap=16 max_steps=1 accept_threshold=0 worsening_budget=0 max_attempts=1 objective_source_bytes=16777216 fanout_radius_policy=1 fanout_radius=2 fanout_pair_cap=16 fanout_max_moves=1 fanout_acceptance=0 fanout_mode=0 initial_temperature=1.25 cooling_rate=0.5\n";
  FILE* file=tmpfile();REQUIRE(file);char bytes[8192]{};
  CHECK(larch3::write_merger_optimize_status_response(file,"copied",r)&&read(file,bytes,sizeof bytes)&&!strcmp(bytes,legacy));fclose(file);
  d.mode=larch3::automatic_drift_mode::walk_only;d.fanout={0,__UINT64_MAX__,0,radius_spr_collect_acceptance(255),radius_spr_collect_mode(255),working_fitch_scoring(255)};
  d.fanout_radius=larch3::fanout_radius_policy(255);file=tmpfile();REQUIRE(file);
  CHECK(larch3::write_merger_optimize_status_response(file,"copied",r)&&read(file,bytes,sizeof bytes)&&
    strstr(bytes,"objective_source_bytes=16777216 drift_mode=1 baseline_emitted=0 fanout_enabled=0 initial_temperature=1.25 cooling_rate=0.5\n")&&
    !strstr(bytes," fanout_radius_policy=")&&!strstr(bytes," fanout_max_moves="));fclose(file);
  d.mode=larch3::automatic_drift_mode(255);file=tmpfile();REQUIRE(file);
  CHECK(!larch3::write_merger_optimize_status_response(file,"copied",r)&&ftell(file)==0);fclose(file);
  d.enabled=false;file=tmpfile();REQUIRE(file);const auto length=size_t(strstr(legacy,"optimizer_drift_policy")-legacy);
  CHECK(larch3::write_merger_optimize_status_response(file,"copied",r)&&read(file,bytes,sizeof bytes)&&strlen(bytes)==length&&!memcmp(bytes,legacy,length));fclose(file);
}

void copied_count_guards() {
  // Copied response invariants, separate from native topology/science evidence.
  chunk r{};r.count=1;r.first_iteration=1;r.before.next_iteration=1;r.after.next_iteration=2;r.operation.total_iterations=6;
  auto& d=r.operation.drift;d.enabled=true;d.mode=larch3::automatic_drift_mode::walk_only;d.walk.max_steps=1;
  auto& n=r.work.rounds;n.attempted_iterations=n.completed_iterations=1;n.public_add_attempts=n.baseline_added=1;
  n.iterations[0].attempted=n.iterations[0].completed=true;n.iterations[0].iteration=1;
  r.work.attempted_per_trigger[0]=r.work.completed_per_trigger[0]=1;
  r.work.attempted_drifts=r.work.completed_drifts=1;r.work.public_add_attempts=2;
  auto& t=r.work.attempts[0][0];t.attempted=t.completed=true;t.iteration=1;t.count=1;t.public_add_attempts=t.endpoint_added=1;
  FILE* file=tmpfile();REQUIRE(file);char bytes[8192]{};
  CHECK(larch3::write_merger_optimize_chunk_response(file,"copied",true,r)&&read(file,bytes,sizeof bytes)&&
    strstr(bytes,"normal_baseline_added=1")&&strstr(bytes,"drift_baseline_added=0"));fclose(file);
  for(unsigned variant=0;variant<10;++variant) {
    auto bad=r;auto& a=bad.work.attempts[0][0];
    if(variant==0)bad.operation.drift.mode=larch3::automatic_drift_mode(255);
    if(variant==1) { a.baseline_added=1;a.public_add_attempts=2;bad.work.public_add_attempts=3; }
    if(variant==2) { a.alternatives_added=1;a.public_add_attempts=2;bad.work.public_add_attempts=3; }
    if(variant==3) { a.checkpoint_added=1;a.public_add_attempts=2;bad.work.public_add_attempts=3; }
    if(variant==4)bad.work.last[0].fanout_ranked=1;
    if(variant==5)bad.work.last[0].fanout_added=1;
    if(variant==6)bad.work.last[0].fanout_status=sampling_job_status::succeeded;
    if(variant==7)a.count=2;
    if(variant==8)bad.work.public_add_attempts=3;
    if(variant==9)bad.operation.drift.every_step=true;
    file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_optimize_chunk_response(file,"copied",true,bad)&&ftell(file)==0);fclose(file);
  }
}
void unchanged(const status& a,const status& b) {
  const saved cursor{a.state};CHECK(cursor.matches(b.state)&&a.current_revision==b.current_revision&&
    a.status.phase==b.status.phase&&a.status.nodes==b.status.nodes&&a.status.edges==b.status.edges);
}
void sticky(larch3::command_frontend& f,larch3::workspace& w,memory_budget& main,larch3::merger_handle h,uint64_t count,error& e) {
  status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));const auto memory=observe(main);larch3::dispatch_result d{};
  CHECK(!f.dispatch(w,nullptr,d,e)&&d.committed_commands==count&&same(memory,observe(main)));
  REQUIRE(w.inspect_merger_automatic(h,after,e));unchanged(before,after);
}
void mode_bridge_and_cursor(const char* path) {
  memory_budget main{64*mib},parse{16*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle held{};
    REQUIRE(w.load("held",path,held,e));larch3::command_frontend f{parse};larch3::dispatch_result d{};status before{},after{};
    constexpr char source[]="const bytes=16777216;merger_optimize_drift_begin(builder,1900+79,3*4,0,sampling(minimum_uniform,bytes,bytes),rounds(6,1,1,64,0),drift(walk_only,weighted,checkpoints,1,0,0,1250,500000,1));";
    REQUIRE(ready(f,source,e)&&f.dispatch(w,nullptr,d,e)&&w.inspect_merger_automatic(h,before,e));const auto& p=before.state.operation.drift;
    CHECK(d.committed_commands==1&&before.state.progress.next_iteration==1&&p.enabled&&p.mode==larch3::automatic_drift_mode::walk_only&&
      p.every_step&&p.sample_seed==1979&&p.objective_source_bytes==16*mib&&p.walk.move_seed==1979&&p.walk.max_steps==1&&
      !p.walk.accept_threshold&&!p.walk.worsening_budget&&p.walk.selection==radius_spr_walk_selection::random_weighted&&
      p.walk.initial_temperature==1.25&&p.walk.cooling_rate==.5&&p.max_attempts==1&&
      before.state.operation.rounds.sampling_policy==minimum_sampling_policy::full_minimum_trees);
    const auto memory=observe(main);const auto rules=f.metrics().rule_runs;
    CHECK(f.refine(4,e)==larch3::parse_status::ready&&f.dispatch(w,nullptr,d,e)&&d.committed_commands==1&&
      f.metrics().rule_runs==rules&&same(memory,observe(main)));
    REQUIRE(w.inspect_merger_automatic(h,after,e));unchanged(before,after);
    FILE* file=tmpfile();REQUIRE(file);char bytes[16384]{};
    REQUIRE(ready(f,"merger_optimize_step(builder,1);merger_optimize_status(builder);",e)&&f.dispatch(w,file,d,e)&&w.inspect_merger_automatic(h,after,e));
    CHECK(d.committed_commands==1&&after.state.progress.next_iteration==2&&after.state.progress.patience_triggered&&!after.state.progress.failed&&
      after.state.operation.drift.mode==larch3::automatic_drift_mode::walk_only&&read(file,bytes,sizeof bytes)&&
      strstr(bytes,"drift_mode=1 baseline_emitted=0 fanout_enabled=0")&&
      strstr(bytes,"drift_baseline_added=0 drift_endpoint_added=0 drift_checkpoint_added=1 drift_alternatives_added=0"));fclose(file);
    constexpr char old[]="merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(6,1,1,64,0),drift(uniform,final,1,0,0,1250,500000,1));";
    REQUIRE(ready(f,old,e)&&f.dispatch(w,nullptr,d,e)&&w.inspect_merger_automatic(h,before,e));
    CHECK(before.state.operation.drift.mode==larch3::automatic_drift_mode::walk_fanout);
    // The combined policy is admitted in general; this SOURCE limit overflows before replacing the cursor.
    constexpr char denied[]="merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum,18446744073709551615,16777216),rounds(all_profitable,6,1,1,64,0),drift(walk_only,uniform,final,1,0,0,1250,500000,1));drop(held);";
    REQUIRE(ready(f,denied,e));const auto saved_memory=observe(main);
    CHECK(!f.dispatch(w,nullptr,d,e)&&!d.committed_commands&&e.code==errc::overflow&&
      strstr(e.message,"automatic phase LIMIT plan overflows")&&same(saved_memory,observe(main))&&w.graph_view(held,e));
    REQUIRE(w.inspect_merger_automatic(h,after,e));unchanged(before,after);sticky(f,w,main,h,0,e);
  }
  CHECK(!main.current()&&!parse.current());
}

void admitted_failure(const char* path) {
  memory_budget main{64*mib},parse{16*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle held{};
    REQUIRE(w.load("held",path,held,e));larch3::command_frontend f{parse};larch3::dispatch_result d{};
    REQUIRE(ready(f,pure_begin,e)&&f.dispatch(w,nullptr,d,e));
    constexpr char source[]="merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum,1,16777216),rounds(6,1,1,64,0),drift(walk_only,uniform,final,1,0,0,1250,500000,1));drop(held);";
    REQUIRE(ready(f,source,e));const auto live=main.current(),held_bytes=w.reserved_bytes();
    CHECK(!f.dispatch(w,nullptr,d,e)&&d.committed_commands==1&&e.code==errc::resource_limit&&main.current()==live&&
      w.reserved_bytes()==held_bytes&&w.graph_view(held,e));status s{};REQUIRE(w.inspect_merger_automatic(h,s,e));
    CHECK(s.initialized&&s.ready&&s.usable&&!s.stale&&s.state.operation.drift.mode==larch3::automatic_drift_mode::walk_only&&
      s.state.progress.failed&&s.state.progress.terminal&&s.state.progress.attempted_iterations==1&&
      !s.state.progress.completed_iterations&&!s.state.progress.next_iteration&&!s.state.progress.public_add_attempts);
    sticky(f,w,main,h,1,e);REQUIRE(ready(f,pure_begin,e)&&f.dispatch(w,nullptr,d,e)&&w.inspect_merger_automatic(h,s,e));
    CHECK(s.state.progress.next_iteration==1&&!s.state.progress.failed&&!s.state.progress.terminal);
  }
  CHECK(!main.current()&&!parse.current());
}
void epipe(const char* path,unsigned variant) {
  memory_budget main{64*mib},parse{16*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle held{};
    REQUIRE(w.load("held",path,held,e));larch3::command_frontend f{parse};larch3::dispatch_result d{};
    if(variant)REQUIRE(ready(f,pure_begin,e)&&f.dispatch(w,nullptr,d,e));char source[1024]{};
    const char* first=variant==0?pure_begin:variant==1?"merger_optimize_step(builder,1);":"merger_optimize_status(builder);";
    REQUIRE(snprintf(source,sizeof source,"%sdrop(held);",first)>0&&ready(f,source,e));int descriptors[2]{};
    REQUIRE(!pipe(descriptors)&&!close(descriptors[0]));const auto previous=signal(SIGPIPE,SIG_IGN);REQUIRE(previous!=SIG_ERR);
    FILE* sink=fdopen(descriptors[1],"w");REQUIRE(sink&&!setvbuf(sink,nullptr,_IONBF,0));
    CHECK(!f.dispatch(w,sink,d,e)&&e.code==errc::io&&d.committed_commands==uint64_t(variant!=2));fclose(sink);signal(SIGPIPE,previous);
    status s{};REQUIRE(w.inspect_merger_automatic(h,s,e));CHECK(s.state.progress.next_iteration==(variant==1?2u:1u)&&
      s.state.operation.drift.mode==larch3::automatic_drift_mode::walk_only&&w.graph_view(held,e));sticky(f,w,main,h,variant!=2,e);
  }
  CHECK(!main.current()&&!parse.current());
}
} // namespace

int main() {
  authored_modes_and_ranges();numeric_order_and_literals(1);numeric_order_and_literals(4);legacy_bytes_and_modes();copied_count_guards();
  char directory[]="/tmp/ogi-walk-only-script-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};
  snprintf(path,sizeof path,"%s/source.pb",directory);
  { memory_budget source{32*mib},writer{8*mib};graph g{};error e{};
    if(!fc::emit(constant(),g,{.memory=&source},e)||!save_native(g,path,writer,e))return 1; }
  mode_bridge_and_cursor(path);admitted_failure(path);for(unsigned variant=0;variant<3;++variant)epipe(path,variant);
  CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("walk-only script guards pass: authored mode/captures, sixteen original numeric roles, legacy bytes, copied pure counts, native cursor bridge and sticky once-only failures");
  return failures?1:0;
}
