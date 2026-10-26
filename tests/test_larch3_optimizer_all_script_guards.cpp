#include "collect_all_fixture.hpp"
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
namespace ac=all_collect_test;
namespace fc=final_context_test;
namespace gd=larch3::grammar_detail;
namespace grammar=ckit::grammar;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20,all_bit=uint64_t{1}<<32;
int failures{};
void check(bool good,int line) { if(!good) { fprintf(stderr,"ALL script guard at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if(!(v)) { check(false,__LINE__); return; } } while(false)
template<class T> struct saved {
  unsigned char bytes[sizeof(T)]{};
  explicit saved(const T& value) { memcpy(bytes,&value,sizeof value); }
  bool matches(const T& value) const { return !memcmp(bytes,&value,sizeof value); }
};
struct ledger { uint64_t current,peak,allocations,copies,scratch,scratch_peak; };
ledger observe(const memory_budget& m) { return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()}; }
bool same(ledger a,ledger b) { return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak; }
byte_view text(const char* value) { return {reinterpret_cast<const uint8_t*>(value),strlen(value)}; }
larch3::workspace_options options(unsigned workers=1) {
  larch3::workspace_options o{};o.workers=workers;o.storage=workers==1?storage_backend::chain:storage_backend::cdra;
  o.aggregate_bytes=512*mib;o.max_nodes=128;o.max_edges=512;o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;
  o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;
}
fc::model constant() {
  fc::model m{};m.nodes=6;for(unsigned n=1;n<6;++n)m.state[n][0]=1;m.name[3]='c';m.name[4]='a';m.name[5]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;
}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e) {
  larch3::object_handle base{};larch3::resident_merger_begin_report r{};
  return w.load("base",path,base,e)&&w.begin_merger("builder",base,h,r,e)&&w.drop_graph(base,e);
}
bool ready(larch3::command_frontend& f,const char* source,error& e,unsigned workers=4) {
  return f.begin(text(source),e)&&f.refine(workers,e)==larch3::parse_status::ready;
}
constexpr char begin_all[]="merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(all_profitable,6,10,1,64,0));";
constexpr char ordinary_all[]="merger_optimize(builder,1979,12,1,sampling(minimum,16777216,16777216),rounds(all_profitable,1,1,1,64,0));";
// A valid combined policy with an overflowing SOURCE limit still rejects before cursor replacement.
constexpr char drift_all[]="merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum,18446744073709551615,16777216),rounds(all_profitable,6,10,1,64,0),drift(uniform,final,1,0,0,1,1000000,1));drop(held);";
bool command(char* out,size_t capacity,bool session,const char* name,const char* mode,const char* selector,const char* const values[10]) {
  const int n=snprintf(out,capacity,"%s(%s,%s,%s,%s,sampling(%s,%s,%s),rounds(%s%s%s,%s,%s,%s,%s));",
    session?"merger_optimize_begin":"merger_optimize",name,values[0],values[1],values[2],mode,values[3],values[4],
    selector?selector:"",selector?",":"",values[5],values[6],values[7],values[8],values[9]);
  return n>0&&size_t(n)<capacity;
}

struct probe {
  uint64_t kind{57},calls{},action{};bool meaning{};
  grammar::status status{},rounds{},sampling{},wrong_parent{};
  gd::optimize_command_syntax ordinary{};gd::optimize_session_command_syntax session{};
  gd::optimize_rounds_syntax ladder{};gd::optimize_sampling_syntax source{};
};
ckit::options grammar_options() {
  ckit::options o{};o.budget.source_bytes=4096;o.budget.regions=16;o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;return o;
}
grammar::native_result leaf(ckit::context&,void* opaque,uint16_t action,const ckit::fact_value* inputs,size_t count,
                            ckit::fact_value& output,ckit::diagnostic&) noexcept {
  auto& p=*static_cast<probe*>(opaque);CHECK(action==p.action&&count==2&&inputs);++p.calls;output.words[14]=9;return grammar::native_result::ready;
}
void rule(ckit::context& c,ckit::delta& d,void* opaque) noexcept {
  auto& p=*static_cast<probe*>(opaque);
  if(p.meaning) {
    const grammar::input_binding inputs[]{{c.subject().handle,true},{{},false}};
    const auto& description=p.kind==57?gd::optimize_command_semantics():p.kind==62?gd::optimize_drift_command_semantics():gd::optimize_session_command_semantics();
    p.status=grammar::apply(description,{inputs,2,{},leaf,&p,p.kind==59||p.kind==60||p.kind==61?3u:1u},c,d);return;
  }
  size_t end=c.token_count();while(end&&c.token_at(end-1).kind==ckit::token_kind::newline)--end;
  if(end&&ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;
  ckit::grammarlet_handle parent{};grammar::token_range sampling{},rounds{};
  if(p.kind==57) {
    p.status=gd::recognize_optimize_command(c,0,end,p.ordinary);parent=p.ordinary.outer.wrapper;
    sampling=p.ordinary.sampling_range;rounds=p.ordinary.rounds_range;
  } else {
    p.status=gd::recognize_optimize_session_command(c,0,end,p.session);parent=p.session.outer.wrapper;
    sampling=p.session.sampling_range;rounds=p.session.rounds_range;
  }
  if(p.status!=grammar::status::matched)return;
  p.sampling=gd::recognize_optimize_sampling(c,sampling,parent,p.source);
  p.rounds=gd::recognize_optimize_rounds(c,rounds,parent,p.ladder);
  gd::optimize_rounds_syntax other{};
  p.wrong_parent=gd::recognize_optimize_rounds(c,rounds,p.source.inner.wrapper,other);
}
uint32_t install(ckit::graph& graph,probe& p,const char* source) {
  uint32_t id{};CHECK(graph.valid()&&graph.add_rule({0x616c6c7363726775ULL,rule,&p},&id)==ckit::result::ok&&
    graph.set_source(ckit::literal(source))==ckit::result::ok);return id;
}
void commit(ckit::graph& graph,uint32_t id,ckit::region_handle at) {
  ckit::delta d;CHECK(graph.prepare(id,at,d)==ckit::result::ok&&graph.commit(d)==ckit::result::ok);
}
ckit::fact_value fact(uint64_t kind,uint64_t mode) {
  ckit::fact_value v{};for(unsigned i=0;i<16;++i)v.words[i]=100+i;v.words[0]=kind;v.words[13]=mode;v.words[15]=1;return v;
}
void meaning_case(uint64_t kind,uint64_t mode,bool allowed) {
  probe p{};p.kind=kind;p.meaning=true;p.action=kind==60?1:kind==61?2:0;
  ckit::graph graph{grammar_options()};const auto id=install(graph,p,"use;");const auto at=graph.region(0).handle;
  const auto value=fact(kind,mode);REQUIRE(graph.publish_fact(at,gd::syntax_key,value,ckit::fact_domain::syntax)==ckit::result::ok);
  commit(graph,id,at);CHECK(p.status==(allowed?grammar::status::matched:grammar::status::no_match)&&p.calls==uint64_t(allowed));
  const auto output=graph.fact(at,gd::command_key);CHECK(output.present==allowed);
  if(output.present)for(unsigned i=0;i<16;++i)CHECK(output.value.words[i]==(i==14?9:value.words[i]));
}
void syntax_and_semantics() {
  CHECK(gd::optimize_move_policy_bit==all_bit);
  constexpr uint64_t kinds[]{57,59,62};
  for(auto kind:kinds)for(uint64_t mode=0;mode<12;++mode)for(uint64_t flag=0;flag<2;++flag)meaning_case(kind,mode|(flag?all_bit:0),true);
  constexpr uint64_t invalid[]{12,255,all_bit|12,uint64_t{1}<<31,uint64_t{1}<<33,uint64_t{1}<<63,all_bit|(uint64_t{1}<<33),all_bit|255};
  for(auto kind:kinds)for(auto mode:invalid)meaning_case(kind,mode,false);
  // Step/status have no source-mode role; retain their existing ignored word13 behavior.
  meaning_case(60,all_bit|(uint64_t{1}<<63)|255,true);meaning_case(61,all_bit|(uint64_t{1}<<63)|255,true);
  constexpr const char* sources[]{ordinary_all,begin_all,
    "merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(all_profitable,6,10,1,64,0),drift(uniform,final,1,0,0,1,1000000,1));"};
  for(unsigned k=0;k<3;++k) {
    probe p{};p.kind=kinds[k];ckit::graph graph{grammar_options()};const auto id=install(graph,p,sources[k]);
    commit(graph,id,graph.region(0).handle);
    CHECK(p.status==grammar::status::matched&&p.sampling==grammar::status::matched&&p.rounds==grammar::status::matched&&
      p.wrong_parent==grammar::status::native_error&&p.ladder.inner.count==6&&p.ladder.move_policy==gd::optimize_move_policy::all_profitable);
    constexpr size_t starts[]{23,25,27,29,31};constexpr uint8_t words[]{6,7,8,9,10,11,12,3,4,5};
    for(unsigned i=0;i<5;++i)CHECK(p.ladder.expressions[i].present&&p.ladder.expressions[i].begin==starts[i]&&p.ladder.expressions[i].end==starts[i]+1);
    for(unsigned i=0;i<10;++i)CHECK(gd::optimize_numeric_rule(i,gd::optimize_move_policy::all_profitable).word==words[i]);
    const auto all=gd::optimize_numeric_rule(9,gd::optimize_move_policy::all_profitable),old=gd::optimize_numeric_rule(9);
    CHECK(!all.minimum&&!all.maximum&&old.minimum==1&&old.maximum==50);
  }
}

void malformed_and_order(unsigned workers) {
  memory_budget main{32*mib},parse{16*mib};error e{};
  {
    larch3::workspace w{main,options(workers)};larch3::command_frontend f{parse};char source[2048]{};
    const auto reject=[&](const char* input,const char* message) {
      const auto before=observe(main);CHECK(f.begin(text(input),e)&&f.refine(workers,e)==larch3::parse_status::invalid&&
        (!message||strstr(e.message,message)));larch3::dispatch_result d{};
      CHECK(!f.dispatch(w,nullptr,d,e)&&!d.committed_commands&&!w.object_count()&&same(before,observe(main)));
    };
    for(unsigned saved=0;saved<2;++saved) {
      const bool session=saved!=0;
      const char* v[10]{"1979","12",session?"0":"1","16777216","16777216",session?"6":"1",session?"10":"1","1","64","0"};
      for(unsigned i=0;i<10;++i) { const auto prior=v[i];v[i]="1+";
        REQUIRE(command(source,sizeof source,session,"builder","minimum","all_profitable",v));reject(source,"expected unsigned integer");v[i]=prior;
      }
      char name[65]{};memset(name,'x',64);v[0]="1-2";
      REQUIRE(command(source,sizeof source,session,name,"minimum","all_profitable",v));reject(source,"object name exceeds 63 bytes");
      v[9]="1+";REQUIRE(command(source,sizeof source,session,name,"minimum","all_profitable",v));reject(source,"expected unsigned integer");
      v[0]="missing_a";v[3]="missing_b";v[9]="0";
      REQUIRE(command(source,sizeof source,session,"builder","minimum","all_profitable",v));
      CHECK(f.begin(text(source),e)&&f.refine(workers,e)==larch3::parse_status::invalid&&strstr(e.message,"unknown constant name"));
      CHECK(e.offset==size_t(strstr(source,"missing_a")-source));
      v[0]="1979";v[3]="16777216";
      constexpr const char* bad_selectors[]{"all_profitable+0","(all_profitable)","all_profitable_suffix","weighted_best"};
      for(auto selector:bad_selectors) { REQUIRE(command(source,sizeof source,session,"builder","minimum",selector,v));reject(source,nullptr); }
      v[9]=session?"8":"1-1";if(session)v[2]="2";
      REQUIRE(command(source,sizeof source,session,"builder","all_uniform","all_profitable",v)&&ready(f,source,e,workers));
      if(!session) {
        v[9]="1";REQUIRE(command(source,sizeof source,false,"builder","minimum","all_profitable",v));reject(source,"K");
        v[9]="0";REQUIRE(command(source,sizeof source,false,"builder","minimum",nullptr,v));reject(source,"K must be 1..50");
      } else {
        v[9]="1";REQUIRE(command(source,sizeof source,true,"builder","minimum","all_profitable",v));reject(source,"MIN/MAX");
        v[2]="0";v[9]="2";REQUIRE(command(source,sizeof source,true,"builder","minimum","all_profitable",v));reject(source,"MIN/MAX");
      }
    }
    REQUIRE(ready(f,"const all_profitable=0;merger_optimize(builder,1979,12,1,sampling(minimum,16777216,16777216),rounds(all_profitable,1,1,1,64,0));",e,workers));
    REQUIRE(f.begin(text("merger_optimize(builder,1979,12,1,sampling(minimum,16777216,16777216),rounds(all_profitable,1,1,"),e));
    CHECK(f.refine(workers,e)==larch3::parse_status::need_input);
    REQUIRE(f.append(text("1,64,0));"),e)&&f.refine(workers,e)==larch3::parse_status::ready);
  }
  CHECK(!main.current()&&!parse.current());
}

bool read(FILE* file,char* output,size_t capacity) {
  if(fflush(file)||fseek(file,0,SEEK_SET))return false;
  const auto size=fread(output,1,capacity-1,file);output[size]=0;return !ferror(file)&&size<capacity-1;
}
void copied_legacy_bytes() {
  larch3::resident_merger_optimize_status_report r{};
  r.handle={7,reinterpret_cast<const larch3::workspace*>(&r)};r.initialized=r.ready=r.usable=true;
  r.state.start=12;r.state.count=1;r.state.operation.total_iterations=6;
  r.state.operation.rounds.patience=10;r.state.operation.rounds.radii.scoring.scan_lanes=4;
  auto& p=r.state.progress;p.initialized=p.objective_observed=true;p.next_iteration=p.attempted_iterations=p.completed_iterations=3;
  p.best_observed_objective=1;p.idle_iterations=2;p.public_add_attempts=3;
  constexpr char legacy[]=
    "merger_optimize_status copied builder_generation=7 initialized=1 stale=0 ready=1 usable=1 start=12 count=1\n"
    "optimizer_progress copied initialized=1 next_iteration=3 total_iterations=6 terminal=0 failed=0 objective_observed=1 best_objective=1 idle_iterations=2 patience=10 patience_triggered=0 iteration_limit_reached=0 pending_resume=0 attempted_iterations=3 completed_iterations=3 public_add_attempts=3 scan_lanes=4\n";
  FILE* file=tmpfile();REQUIRE(file);char bytes[4096]{};
  CHECK(larch3::write_merger_optimize_status_response(file,"copied",r)&&read(file,bytes,sizeof bytes)&&!strcmp(bytes,legacy));fclose(file);
  r.state.operation.rounds.move_policy=larch3::automatic_move_policy::all_profitable;
  r.state.operation.rounds.radii.scoring.max_moves=0;r.state.operation.rounds.radii.scoring.delta_ceiling=-1;
  file=tmpfile();REQUIRE(file);
  CHECK(larch3::write_merger_optimize_status_response(file,"copied",r)&&read(file,bytes,sizeof bytes)&&
    strstr(bytes," move_policy=1")&&strstr(bytes," max_moves=0"));fclose(file);
  for(unsigned variant=0;variant<7;++variant) {
    auto bad=r;auto& n=bad.state.operation.rounds;
    if(variant==0)n.move_policy=larch3::automatic_move_policy(255);
    if(variant==1)n.radii.scoring.max_moves=1;
    if(variant==2)n.radii.scoring.parsimony_coefficient=0;
    if(variant==3)n.radii.scoring.novelty_coefficient=1;
    if(variant==4)n.radii.scoring.delta_ceiling=0;
    if(variant==5)n.radii.scoring.all_scored=true;
    if(variant==6) { bad.state.operation.drift.enabled=true;n.selection.novelty.novelty_penalty=1; }
    file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_optimize_status_response(file,"copied",bad)&&ftell(file)==0);fclose(file);
  }
}

void copied_all_last() {
  // Copied response arithmetic and optional fields, not fabricated graph science.
  larch3::resident_merger_auto_chunk_report r{};r.count=2;r.operation.total_iterations=6;
  auto& n=r.operation.rounds;n.move_policy=larch3::automatic_move_policy::all_profitable;
  n.radii.scoring.delta_ceiling=-1;n.radii.scoring.max_moves=0;
  auto& c=r.work.rounds.last.last.common;c.phase.jobs[0].search.profitable_pairs=3;c.phase.jobs[1].search.profitable_pairs=4;
  c.phase.jobs[0].search.ranked_moves=2;c.phase.jobs[1].search.ranked_moves=1;
  c.replay_batches_attempted=c.replay_batches_verified=2;c.replay_batches_completed=1;c.last.rank=1;
  FILE* file=tmpfile();REQUIRE(file);char bytes[8192]{};
  CHECK(larch3::write_merger_optimize_chunk_response(file,"copied",true,r)&&read(file,bytes,sizeof bytes)&&
    strstr(bytes,"last_all_profitable_pairs=7 last_all_selected_records=3 last_all_replay_batches_attempted=2 last_all_replay_batches_verified=2 last_all_replay_batches_completed=1 last_all_replay_ordinal=1"));fclose(file);
  auto empty=r;auto& z=empty.work.rounds.last.last.common;
  z.replay_batches_attempted=z.replay_batches_verified=z.replay_batches_completed=0;z.last.rank=37;
  file=tmpfile();REQUIRE(file);
  CHECK(larch3::write_merger_optimize_chunk_response(file,"copied",true,empty)&&read(file,bytes,sizeof bytes)&&
    strstr(bytes,"last_all_replay_batches_completed=0")&&!strstr(bytes,"last_all_replay_ordinal="));fclose(file);
  for(unsigned variant=0;variant<4;++variant) {
    auto bad=r;auto& b=bad.work.rounds.last.last.common;
    if(variant==0) { b.phase.jobs[0].search.profitable_pairs=__UINT64_MAX__;b.phase.jobs[1].search.profitable_pairs=1; }
    if(variant==1) { b.phase.jobs[0].search.ranked_moves=__UINT64_MAX__;b.phase.jobs[1].search.ranked_moves=1; }
    if(variant==2)b.replay_batches_completed=3;
    if(variant==3)b.replay_batches_verified=3;
    file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_optimize_chunk_response(file,"copied",true,bad)&&ftell(file)==0);fclose(file);
  }
  // A copied ALL normal prefix and pure drift remain separate in LAST and whole-call totals.
  auto combined=r;combined.count=1;combined.first_iteration=combined.before.next_iteration=1;
  combined.after.next_iteration=2;combined.after.public_add_attempts=9;
  combined.operation.drift.enabled=true;combined.operation.drift.mode=larch3::automatic_drift_mode::walk_only;
  auto& normal=combined.work.rounds;normal.count=1;normal.attempted_iterations=normal.completed_iterations=1;
  normal.iterations[0].attempted=normal.iterations[0].completed=true;normal.iterations[0].iteration=1;
  normal.public_add_attempts=7;normal.baseline_added=1;normal.alternatives_added=6;
  auto& last=normal.last.last.common;last.phase.jobs[0].search.profitable_pairs=last.phase.jobs[0].search.ranked_moves=6;
  last.replay_batches_attempted=last.replay_batches_verified=last.replay_batches_completed=6;last.last.rank=5;
  combined.work.attempted_drifts=combined.work.completed_drifts=1;
  combined.work.attempted_per_trigger[0]=combined.work.completed_per_trigger[0]=1;combined.work.public_add_attempts=8;
  auto& drift=combined.work.attempts[0][0];drift.attempted=drift.completed=true;drift.iteration=1;drift.count=1;
  drift.public_add_attempts=drift.endpoint_added=1;
  file=tmpfile();REQUIRE(file);
  CHECK(larch3::write_merger_optimize_chunk_response(file,"copied",true,combined)&&read(file,bytes,sizeof bytes)&&
    strstr(bytes,"baseline_added=1 alternatives_added=6 public_add_attempts=8")&&
    strstr(bytes,"last_all_selected_records=6 last_all_replay_batches_attempted=6 last_all_replay_batches_verified=6 last_all_replay_batches_completed=6 last_all_replay_ordinal=5")&&
    strstr(bytes,"normal_public_add_attempts=7 drift_public_add_attempts=1 public_add_attempts=8")&&
    strstr(bytes,"drift_mode=1 baseline_emitted=0 fanout_enabled=0"));fclose(file);
  for(unsigned variant=0;variant<2;++variant) { auto bad=combined;
    if(!variant)bad.operation.rounds.radii.scoring.max_moves=1;
    else { auto& t=bad.work.attempts[0][0];t.baseline_added=1;t.public_add_attempts=2;bad.work.public_add_attempts=9; }
    file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_optimize_chunk_response(file,"copied",true,bad)&&ftell(file)==0);fclose(file);
  }
}

using status=larch3::resident_merger_optimize_status_report;
void unchanged(const status& before,const status& after) {
  const saved cursor{before.state};CHECK(cursor.matches(after.state)&&before.current_revision==after.current_revision&&
    before.status.phase==after.status.phase&&before.status.nodes==after.status.nodes&&before.status.edges==after.status.edges);
}
void sticky(larch3::command_frontend& f,larch3::workspace& w,memory_budget& main,larch3::merger_handle h,
            uint64_t committed,error& e) {
  status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));const auto memory=observe(main);
  larch3::dispatch_result d{};CHECK(!f.dispatch(w,nullptr,d,e)&&d.committed_commands==committed&&same(memory,observe(main)));
  REQUIRE(w.inspect_merger_automatic(h,after,e));unchanged(before,after);
}
void source_and_move(const char* path,unsigned workers) {
  memory_budget main{64*mib},parse{16*mib};error e{};
  {
    larch3::workspace w{main,options(workers)};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::command_frontend f{parse};
    larch3::dispatch_result d{};status s{};
    const char* source="merger_optimize_begin(builder,1979,12,2,sampling(all_uniform,16777216,16777216),rounds(all_profitable,6,10,1,64,8));";
    REQUIRE(ready(f,source,e)&&f.dispatch(w,nullptr,d,e)&&w.inspect_merger_automatic(h,s,e));
    CHECK(d.committed_commands==1&&s.state.operation.rounds.move_policy==larch3::automatic_move_policy::all_profitable&&
      s.state.operation.rounds.sampling_domain==tree_sampling_domain::all_uniform&&s.state.operation.rounds.radii.scoring.max_moves==0&&
      s.state.operation.rounds.radii.scoring.scan_lanes==workers&&s.state.operation.rounds.selection.min_leaves==2&&
      s.state.operation.rounds.selection.max_leaves==8&&s.state.progress.next_iteration==1);
    REQUIRE(ready(f,"merger_optimize_step(builder,2);merger_optimize_status(builder);",e)&&f.dispatch(w,nullptr,d,e)&&w.inspect_merger_automatic(h,s,e));
    CHECK(d.committed_commands==1&&s.state.progress.next_iteration==3&&!s.state.progress.failed);
    const auto before=s;const auto memory=observe(main);const auto rules=f.metrics().rule_runs;
    CHECK(f.refine(4,e)==larch3::parse_status::ready&&f.dispatch(w,nullptr,d,e)&&d.committed_commands==1&&
      f.metrics().rule_runs==rules&&same(memory,observe(main)));
    REQUIRE(w.inspect_merger_automatic(h,s,e));unchanged(before,s);
    // Reusing the old spelling still chooses weighted K1, independently of ALL source selection.
    REQUIRE(ready(f,"merger_optimize_begin(builder,1979,12,0,sampling(all_uniform,16777216,16777216),rounds(6,10,1,64,0));",e)&&
      f.dispatch(w,nullptr,d,e)&&w.inspect_merger_automatic(h,s,e));
    CHECK(s.state.operation.rounds.move_policy==larch3::automatic_move_policy::weighted_best&&
      s.state.operation.rounds.sampling_domain==tree_sampling_domain::all_uniform&&s.state.operation.rounds.radii.scoring.max_moves==1);
  }
  CHECK(!main.current()&&!parse.current());
}
void cheap_drift_and_stop(const char* path,bool stopped) {
  ogi::stop_source stop{};auto o=options(4);o.cancellation=stop.get_token();memory_budget main{64*mib},parse{16*mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::object_handle held{};REQUIRE(w.load("held",path,held,e));larch3::command_frontend f{parse};larch3::dispatch_result d{};
    REQUIRE(ready(f,begin_all,e)&&f.dispatch(w,nullptr,d,e));status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));
    REQUIRE(ready(f,stopped?begin_all:drift_all,e));if(stopped)REQUIRE(stop.request_stop());const auto memory=observe(main);
    CHECK(!f.dispatch(w,nullptr,d,e)&&!d.committed_commands&&
      e.code==(stopped?errc::unsupported:errc::overflow)&&
      (stopped||strstr(e.message,"automatic phase LIMIT plan overflows"))&&same(memory,observe(main))&&w.graph_view(held,e));
    REQUIRE(w.inspect_merger_automatic(h,after,e));unchanged(before,after);sticky(f,w,main,h,0,e);
  }
  CHECK(!main.current()&&!parse.current());
}
void admitted_failure(const char* path,bool tree) {
  memory_budget main{64*mib},parse{16*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::object_handle held{};REQUIRE(w.load("held",path,held,e));larch3::command_frontend f{parse};larch3::dispatch_result d{};
    const char* source=tree?
      "merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,1),rounds(all_profitable,6,10,1,64,0));drop(held);":
      "merger_optimize_begin(builder,1979,12,0,sampling(minimum,1,16777216),rounds(all_profitable,6,10,1,64,0));drop(held);";
    REQUIRE(ready(f,source,e));const auto live=main.current(),held_bytes=w.reserved_bytes();
    CHECK(!f.dispatch(w,nullptr,d,e)&&e.code==errc::resource_limit&&d.committed_commands==1&&
      main.current()==live&&w.reserved_bytes()==held_bytes&&w.graph_view(held,e));
    status s{};REQUIRE(w.inspect_merger_automatic(h,s,e));
    CHECK(s.initialized&&s.ready&&s.usable&&!s.stale&&s.state.operation.rounds.move_policy==larch3::automatic_move_policy::all_profitable&&
      s.state.progress.failed&&s.state.progress.terminal&&!s.state.progress.next_iteration&&s.state.progress.attempted_iterations==1&&
      !s.state.progress.completed_iterations&&!s.state.progress.public_add_attempts);
    sticky(f,w,main,h,1,e);REQUIRE(ready(f,begin_all,e)&&f.dispatch(w,nullptr,d,e)&&w.inspect_merger_automatic(h,s,e));
    CHECK(d.committed_commands==1&&s.state.progress.next_iteration==1&&!s.state.progress.failed&&!s.state.progress.terminal);
  }
  CHECK(!main.current()&&!parse.current());
}
void ordinary_prefix(const char* path) {
  memory_budget main{64*mib},parse{16*mib},scratch{16*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::object_handle held{},prior{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.load("held",path,held,e)&&w.publish_merger_prepared("prior",h,prior,pub,e));
    const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen frozen{*old};
    larch3::command_frontend f{parse};larch3::dispatch_result d{};
    constexpr char source[]="merger_optimize(builder,1979,12,1,sampling(minimum,16777216,16777216),rounds(all_profitable,1,1,1,19,0));drop(held);";
    REQUIRE(ready(f,source,e));CHECK(!f.dispatch(w,nullptr,d,e)&&d.committed_commands==1&&w.graph_view(held,e));
    status s{};REQUIRE(w.inspect_merger_automatic(h,s,e));
    CHECK(!s.initialized&&s.ready&&s.usable&&s.status.nodes==14&&s.status.edges==19&&frozen.unchanged(*old));sticky(f,w,main,h,1,e);
    larch3::object_handle prefix{};REQUIRE(w.publish_merger_prepared("prefix",h,prefix,pub,e));const auto* g=w.graph_view(prefix,e);REQUIRE(g);
    CHECK(ac::science(*g,ac::prefix(0)));larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(frozen.unchanged(*old)&&ac::science(*g,ac::prefix(0))&&validate_semantics(*g,{.memory=&scratch},e));
  }
  CHECK(!main.current()&&!parse.current()&&!scratch.current());
}
void epipe(const char* path,unsigned variant) {
  memory_budget main{64*mib},parse{16*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::object_handle held{};REQUIRE(w.load("held",path,held,e));larch3::command_frontend f{parse};larch3::dispatch_result d{};
    if(variant)REQUIRE(ready(f,begin_all,e)&&f.dispatch(w,nullptr,d,e));
    char source[1024]{};const char* first=variant==0?begin_all:variant==1?"merger_optimize_step(builder,2);":"merger_optimize_status(builder);";
    REQUIRE(snprintf(source,sizeof source,"%sdrop(held);",first)>0&&ready(f,source,e));
    int descriptors[2]{};REQUIRE(!pipe(descriptors)&&!close(descriptors[0]));const auto previous=signal(SIGPIPE,SIG_IGN);REQUIRE(previous!=SIG_ERR);
    FILE* sink=fdopen(descriptors[1],"w");REQUIRE(sink&&!setvbuf(sink,nullptr,_IONBF,0));
    CHECK(!f.dispatch(w,sink,d,e)&&e.code==errc::io&&d.committed_commands==uint64_t(variant!=2));fclose(sink);signal(SIGPIPE,previous);
    status s{};REQUIRE(w.inspect_merger_automatic(h,s,e));CHECK(s.state.progress.next_iteration==(variant==1?3u:1u)&&
      s.state.operation.rounds.move_policy==larch3::automatic_move_policy::all_profitable&&w.graph_view(held,e));
    sticky(f,w,main,h,variant!=2,e);
  }
  CHECK(!main.current()&&!parse.current());
}
} // namespace

int main() {
  char directory[]="/tmp/ogi-all-script-guards-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i) {
    snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget source{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?ac::ct::emit(g,{.memory=&source},e):fc::emit(constant(),g,{.memory=&source},e))||!save_native(g,paths[i],writer,e))return 1;
  }
  syntax_and_semantics();malformed_and_order(1);malformed_and_order(4);copied_legacy_bytes();copied_all_last();
  source_and_move(paths[0],1);source_and_move(paths[0],4);cheap_drift_and_stop(paths[0],false);cheap_drift_and_stop(paths[0],true);
  admitted_failure(paths[0],false);admitted_failure(paths[0],true);ordinary_prefix(paths[1]);
  for(unsigned variant=0;variant<3;++variant)epipe(paths[0],variant);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("ALL script guards pass: authored selector/policy bits, original numeric roles, legacy bytes, source/move separation, cursor/failure prefixes and sticky response I/O");
  return failures?1:0;
}
