#include "merger_checkpoints_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace cp=checkpoint_test;
namespace wt=radius_walk_test;
namespace {
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"checkpoint command assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* p){return {reinterpret_cast<const uint8_t*>(p),strlen(p)};}
bool ready(larch3::command_frontend& f,const char* s,uint32_t workers,error& e){
  return f.begin(text(s),e)&&f.refine(workers,e)==larch3::parse_status::ready;
}
struct ledger{uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&
  a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same(const larch3::merger_stats& a,const larch3::merger_stats& b){return a.handle.owner==b.handle.owner&&
  a.handle.generation==b.handle.generation&&a.phase==b.phase&&a.nodes==b.nodes&&a.edges==b.edges&&
  a.problem==b.problem&&a.problem_offset==b.problem_offset&&a.retained.dirty==b.retained.dirty&&
  a.retained.intent_count==b.retained.intent_count&&a.merger.current_bytes==b.merger.current_bytes&&
  a.merger.peak_bytes==b.merger.peak_bytes&&a.merger.allocations==b.merger.allocations&&
  a.merger.tracked_copy_bytes==b.merger.tracked_copy_bytes;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){
  larch3::object_handle source{};larch3::resident_merger_begin_report begin{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,begin,e)&&w.drop_graph(source,e);
}
struct expected {
  cp::union_model all{};cp::step steps[4][4]{};bool active[4][4]{},ended[4]{};
  uint64_t rows[4]{},eligible[4]{},rng[4]{},spent[4]{},accepted[4]{},last[4]{},levels{},added{},active_total{};
  uint64_t baseline_score{},baseline_ua{},baseline_nodes{};
  bool initialize(const graph& source,bool six,uint64_t start,size_t count,const radius_spr_walk_options& o,uint64_t bound=4){
    wt::model initial{},models[4]{};int32_t bases[wt::capacity][3]{};
    if(!initial.initialize(source)||!initial.score(baseline_score,baseline_ua,bases)||!all.add(initial,six))return false;
    baseline_nodes=initial.count;
    for(size_t i=0;i<count;++i){models[i]=initial;rng[i]=wt::keyed(o.move_seed,start+i);if(!all.add(initial,six))return false;}
    for(uint64_t s=0;s<o.max_steps&&s<bound;++s){
      for(size_t i=0;i<count;++i)if(!ended[i]){active[s][i]=true;++rows[s];++active_total;last[i]=s;
        auto& p=steps[s][i];if(!cp::advance(models[i],rng[i],spent[i],o,p)||!p.scan.complete)return false;
        ended[i]=p.blocked||!p.scan.eligible;
        if(p.scan.committed){++accepted[i];++eligible[s];++added;if(!all.add(models[i],six))return false;}}
      if(!rows[s])break;++levels;
    }
    return true;
  }
};
bool number(const char* row,const char* key,uint64_t& value){
  char needle[96]{};snprintf(needle,sizeof needle," %s=",key);const auto* p=strstr(row,needle);
  if(!p)return false;p+=strlen(needle);char* end{};value=strtoull(p,&end,10);
  return end>p&&(*end==' '||*end=='\n'||!*end);
}
bool field(const char* row,const char* key,uint64_t want){uint64_t got{};return number(row,key,got)&&got==want;}
void response(FILE* file,const expected& e,uint64_t start,size_t count,const radius_spr_walk_options& o,uint32_t workers){
  REQUIRE(!fflush(file)&&!fseek(file,0,SEEK_SET));
  char row[8192]{};uint64_t lines{},summary{},baselines{},levels{},jobs{},lasts{},assignments{},finals{};
  bool baseline_seen[4]{},level_seen[4]{},job_seen[4][4]{},last_seen[4][4]{},assignment_seen[4][4]{},final_seen[4]{};
  while(fgets(row,sizeof row,file)){++lines;CHECK(strchr(row,'\n'));char tag[64]{},builder[64]{};
    REQUIRE(sscanf(row,"%63s %63s",tag,builder)==2);CHECK(!strcmp(builder,"builder"));
    uint64_t keys{};for(const char* p=row;*p;++p)keys+=*p=='=';
    if(!strcmp(tag,"merger_walk_checkpoints")){++summary;CHECK(keys==48&&field(row,"count",count)&&
        field(row,"sample_seed",1979)&&field(row,"move_seed",2718)&&field(row,"start",start)&&
        field(row,"radius",o.radius)&&field(row,"pair_cap",o.pair_cap)&&field(row,"max_steps",o.max_steps)&&
        field(row,"accept_threshold",o.accept_threshold)&&field(row,"worsening_budget",o.worsening_budget)&&
        field(row,"completed",1)&&field(row,"baseline_added",count)&&field(row,"checkpoint_added",e.added)&&
        field(row,"attempted_levels",e.levels)&&field(row,"completed_levels",e.levels)&&
        field(row,"after_nodes",e.all.nodes)&&field(row,"after_edges",e.all.edges)&&
        field(row,"cumulative_graphs_added",e.all.inputs)&&field(row,"cumulative_source_nodes",e.all.source_nodes)&&
        field(row,"cumulative_source_edges",e.all.source_edges)&&field(row,"source_current_bytes",0)&&
        field(row,"controller_current_bytes",0)&&field(row,"copied_report_bytes",sizeof(larch3::resident_merger_walk_checkpoints_report{}.level)));continue;}
    uint64_t index{},level{};
    if(!strcmp(tag,"merger_walk_checkpoints_level")){REQUIRE(number(row,"level",level)&&level<e.levels);++levels;
      CHECK(!level_seen[level]);level_seen[level]=true;CHECK(keys==32&&field(row,"active_rows",e.rows[level])&&
        field(row,"eligible",e.eligible[level])&&field(row,"added",e.eligible[level])&&field(row,"completed",1)&&
        field(row,"verified",bool(e.eligible[level]))&&field(row,"search_submitted",e.rows[level])&&
        field(row,"search_workers_used",workers<e.rows[level]?workers:e.rows[level])&&
        field(row,"assignment_started",bool(e.eligible[level])));continue;}
    REQUIRE(number(row,"index",index)&&index<count);CHECK(field(row,"id",start+index));
    if(!strcmp(tag,"merger_walk_checkpoints_baseline")){++baselines;CHECK(!baseline_seen[index]);baseline_seen[index]=true;
      CHECK(keys==18&&field(row,"attempted",1)&&field(row,"verified",1)&&field(row,"add_attempted",1)&&field(row,"added",1)&&
        field(row,"score",e.baseline_score)&&field(row,"ua_score",e.baseline_ua)&&field(row,"nodes",e.baseline_nodes));continue;}
    if(!strcmp(tag,"merger_walk_checkpoints_final")){++finals;CHECK(!final_seen[index]);final_seen[index]=true;
      const auto& p=e.steps[e.last[index]][index];CHECK(keys==16&&field(row,"initialized",1)&&field(row,"score_known",1)&&
        field(row,"stopped",e.ended[index])&&field(row,"rng_state",e.rng[index])&&field(row,"worsening_spent",e.spent[index])&&
        field(row,"score",p.score)&&field(row,"ua_score",p.ua)&&field(row,"accepted_steps",e.accepted[index])&&
        field(row,"checkpoint_added",e.accepted[index])&&field(row,"working_current_bytes",0)&&field(row,"assigned_current_bytes",0));continue;}
    REQUIRE(number(row,"level",level)&&level<e.levels&&e.active[level][index]);const auto& p=e.steps[level][index];const auto& s=p.scan;
    if(!strcmp(tag,"merger_walk_checkpoints_job")){++jobs;CHECK(!job_seen[level][index]);job_seen[level][index]=true;
      CHECK(keys==37&&field(row,"active",1)&&field(row,"eligible",s.committed)&&field(row,"ended",p.blocked||!s.eligible)&&
        field(row,"accepted_steps",s.committed)&&field(row,"score",p.score)&&field(row,"ua_score",p.ua)&&
        field(row,"segment_step_limit_reached",s.committed)&&field(row,"worsening_budget_exhausted",p.blocked)&&
        field(row,"trajectory_spent_before",p.spent_before)&&field(row,"trajectory_spent_after",p.spent_after)&&
        field(row,"segment_worsening_spent",p.spent_after-p.spent_before)&&field(row,"pairs",s.count)&&
        field(row,"scored_pairs",s.scored)&&field(row,"query_count",1+s.scored)&&
        field(row,"initial_rng_state",s.initial_rng)&&field(row,"final_rng_state",s.final_rng));
    }else if(!strcmp(tag,"merger_walk_checkpoints_last")){++lasts;CHECK(!last_seen[level][index]);last_seen[level][index]=true;
      CHECK(keys==32&&field(row,"chosen_index",s.chosen)&&field(row,"chosen_ordinal",s.ordinal)&&
        field(row,"committed",s.committed)&&field(row,"budget_blocked",p.blocked)&&
        field(row,"scan_best_index",s.best)&&field(row,"scan_best_score",s.best_score));
      if(s.chosen!=wt::none){const auto& choice=s.pairs[s.chosen];CHECK(field(row,"src",choice.src)&&field(row,"dst",choice.dst)&&
          field(row,"chosen_score",choice.score)&&field(row,"chosen_ua_score",choice.ua));}
    }else if(!strcmp(tag,"merger_walk_checkpoints_assignment")){++assignments;CHECK(!assignment_seen[level][index]);assignment_seen[level][index]=true;
      CHECK(keys==19&&field(row,"attempted",s.committed)&&field(row,"verified",s.committed)&&
        field(row,"add_attempted",s.committed)&&field(row,"added",s.committed));
      if(s.committed)CHECK(field(row,"score",p.score)&&field(row,"ua_score",p.ua)&&field(row,"mutations",p.score));
    }else CHECK(false);
  }
  CHECK(!ferror(file)&&summary==1&&baselines==count&&finals==count&&levels==e.levels&&
    jobs==e.active_total&&lasts==e.active_total&&assignments==e.active_total&&lines==1+2*count+e.levels+3*e.active_total);
}
void science(const char* path,const graph& source,bool six,bool positive,uint64_t start,size_t count,
             radius_spr_walk_options o,storage_backend backing,uint32_t workers){
  expected want{};REQUIRE(want.initialize(source,six,start,count,o));
  if(!six)CHECK(want.all.nodes==10&&want.all.edges==15&&want.all.mutations()==(positive?3u:0u)&&want.all.rooted_tiny_topologies()==3);
  if(six&&start==4&&count==4)CHECK(want.all.nodes==38&&want.all.edges==78&&want.all.mutations()==24);
  if(six&&start==3)CHECK(want.levels==2&&want.rows[1]==3&&!want.active[1][0]&&want.all.nodes==17&&want.all.edges==26&&want.all.mutations()==6);
  auto options=larch3_test::options(backing,workers);memory_budget main{64*cp::mib},parse{16*cp::mib},scratch{16*cp::mib};error e{};
  {
    larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::object_handle old{},out{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("before",h,old,pub,e));const auto* prior=w.graph_view(old,e);REQUIRE(prior);fitch_test::frozen before{*prior};
    char command[1024]{};snprintf(command,sizeof command,
      "const s=1978;const m=2719;const first=%llu;const width=%zu;const r=%llu;const c=%llu;const n=%llu;const t=%llu;const b=%llu;"
      "merger_walk_checkpoints(builder,s+1,m-1,first+(1-1),width*(2-1),r+0,c*1,budget(n+0,t-0,b+0));",
      (unsigned long long)start,count,(unsigned long long)o.radius,(unsigned long long)o.pair_cap,
      (unsigned long long)o.max_steps,(unsigned long long)o.accept_threshold,(unsigned long long)o.worsening_budget);
    larch3::command_frontend front{parse};larch3::dispatch_result result{};REQUIRE(ready(front,command,workers,e));
    const auto objects=w.object_count();FILE* stream=tmpfile();REQUIRE(stream);REQUIRE(front.dispatch(w,stream,result,e));
    CHECK(result.committed_commands==1&&w.object_count()==objects&&before.unchanged(*prior));response(stream,want,start,count,o,workers);fclose(stream);
    larch3::merger_stats once{},again{};REQUIRE(w.inspect_merger(h,once,e));const auto history=observe(main);
    REQUIRE(front.refine(workers,e)==larch3::parse_status::ready&&front.dispatch(w,nullptr,result,e)&&w.inspect_merger(h,again,e));
    CHECK(result.committed_commands==1&&same(once,again)&&same(history,observe(main)));
    REQUIRE(w.publish_merger_prepared("after",h,out,pub,e));const auto* output=w.graph_view(out,e);REQUIRE(output);fitch_test::frozen survivor{*output};
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(!retired.released.current_bytes&&before.unchanged(*prior)&&survivor.unchanged(*output));
    CHECK(want.all.matches(*output)&&validate_semantics(*output,{.memory=&scratch},e));w.clear();
  }
  CHECK(!main.current()&&!parse.current());
}
void failed_effects(const char* path,const graph& source,unsigned kind){
  auto options=larch3_test::options(storage_backend::chain,1);
  if(kind==1)options.controller_bytes=1;if(kind==2)options.max_nodes=10;if(kind==5)options.max_nodes=13;
  if(kind==4){options.emission=fitch_emission::transition_journal;options.max_journal_entries=2;}
  memory_budget main{64*cp::mib},parse{16*cp::mib};error e{};
  {
    larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::merger_stats before{},after{},again{};REQUIRE(w.inspect_merger(h,before,e));const auto initial=observe(main);
    const char* command=kind==0?"merger_walk_checkpoints(missing,1979,2718,4,2,3,64,budget(3,1,1));merger_retire(builder);":
      kind==2?"merger_walk_checkpoints(builder,1979,2718,12,1,3,64,budget(1,1,1));merger_retire(builder);":
      kind==3?"merger_walk_checkpoints(builder,1979,2718,4,2,3,44,budget(3,1,1));merger_retire(builder);":
      "merger_walk_checkpoints(builder,1979,2718,4,2,3,64,budget(3,1,1));merger_retire(builder);";
    larch3::command_frontend front{parse};larch3::dispatch_result result{};REQUIRE(ready(front,command,1,e));
    CHECK(!front.dispatch(w,nullptr,result,e)&&result.committed_commands==uint64_t(kind>=2));
    const auto code=e.code;const auto offset=e.offset;REQUIRE(w.inspect_merger(h,after,e));
    if(!kind)CHECK(same(before,after)&&same(initial,observe(main)));
    if(kind==1)CHECK(after.phase==larch3::merger_phase::ready&&after.nodes==10&&after.edges==9);
    const auto once=observe(main);CHECK(!front.dispatch(w,nullptr,result,e)&&result.committed_commands==uint64_t(kind>=2)&&e.code==code&&e.offset==offset);
    REQUIRE(w.inspect_merger(h,again,e));CHECK(same(after,again)&&same(once,observe(main)));
    larch3::object_handle output{};larch3::resident_merger_publish_report pub{};
    if(kind==3||kind==4){expected prefix{};REQUIRE(prefix.initialize(source,true,4,2,{3,64,3,2718,1,1},kind==3?2:1));
      REQUIRE(w.publish_merger("prefix",h,output,pub,e));CHECK(pub.merge.graphs_added==prefix.all.inputs&&!pub.merge.add_failures);
      const auto* g=w.graph_view(output,e);REQUIRE(g);CHECK(prefix.all.matches(*g));}
    if(kind==2||kind==5){CHECK(after.phase==larch3::merger_phase::failed&&!w.publish_merger("never",h,output,pub,e)&&
        !output.owner&&pub.merge.add_failures==1&&pub.merge.graphs_added==(kind==2?1u:4u)&&pub.merge.add_calls==(kind==2?2u:5u));}
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));w.clear();
  }
  CHECK(!main.current()&&!parse.current());
}
void append_and_full_slots(const char* path){
  auto options=larch3_test::options(storage_backend::cdra,4);memory_budget main{64*cp::mib},parse{16*cp::mib};error e{};
  {
    larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::command_frontend front{parse};larch3::dispatch_result result{};
    REQUIRE(front.begin(text("const n=3;merger_walk_checkpoints(builder,1979,2718,12,1,2,8,budget(n,0,"),e));
    const auto untouched=observe(main);CHECK(front.refine(4,e)==larch3::parse_status::need_input&&same(untouched,observe(main)));
    REQUIRE(front.append(text("0));"),e));CHECK(front.refine(4,e)==larch3::parse_status::ready&&same(untouched,observe(main)));
    larch3::object_handle held[16]{};for(unsigned i=0;i<16;++i){char name[32]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e));}
    REQUIRE(front.dispatch(w,nullptr,result,e));CHECK(result.committed_commands==1&&w.object_count()==16);
    larch3::merger_stats state{};REQUIRE(w.inspect_merger(h,state,e));CHECK(state.nodes==10&&state.edges==15);
    REQUIRE(front.begin(text("merger_walk_checkpoints(builder,1979,2718,12,1,2,8,budget(n,0,0));"),e));
    const auto history=observe(main);CHECK(front.refine(4,e)==larch3::parse_status::invalid&&same(history,observe(main)));
    for(auto g:held)REQUIRE(w.drop_graph(g,e));larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));w.clear();
  }
  CHECK(!main.current()&&!parse.current());
}
void io_and_old_default(const char* path,const graph& source,bool broken){
  auto options=larch3_test::options(storage_backend::chain,1);memory_budget main{64*cp::mib},parse{16*cp::mib};error e{};
  {
    larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::command_frontend front{parse};larch3::dispatch_result result{};
    const char* command=broken?"merger_walk_checkpoints(builder,1979,2718,12,1,2,8,budget(3,0,0));merger_retire(builder);":
      "merger_walk_budgeted(builder,1979,2718,12,1,2,8,budget(3,0,0));";
    REQUIRE(ready(front,command,1,e));
    if(broken){int pipefd[2]{};REQUIRE(!pipe(pipefd));const auto old_signal=signal(SIGPIPE,SIG_IGN);REQUIRE(old_signal!=SIG_ERR);
      REQUIRE(!close(pipefd[0]));FILE* sink=fdopen(pipefd[1],"w");REQUIRE(sink);REQUIRE(!setvbuf(sink,nullptr,_IONBF,0));
      CHECK(!front.dispatch(w,sink,result,e)&&e.code==errc::io&&result.committed_commands==1);fclose(sink);signal(SIGPIPE,old_signal);
      larch3::merger_stats once{},again{};REQUIRE(w.inspect_merger(h,once,e));const auto history=observe(main);
      CHECK(!front.dispatch(w,nullptr,result,e)&&result.committed_commands==1);REQUIRE(w.inspect_merger(h,again,e));CHECK(same(once,again)&&same(history,observe(main)));
    }else{REQUIRE(front.dispatch(w,nullptr,result,e));CHECK(result.committed_commands==1);}
    larch3::object_handle output{};larch3::resident_merger_publish_report pub{};REQUIRE(w.publish_merger("survivor",h,output,pub,e));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    const auto* g=w.graph_view(output,e);REQUIRE(g);
    if(broken){expected full{};REQUIRE(full.initialize(source,false,12,1,{2,8,3,2718}));CHECK(full.all.matches(*g)&&pub.merge.graphs_added==5);}
    else{wt::model m{};cp::union_model final{};REQUIRE(m.initialize(source)&&final.add(m,false)&&final.add(m,false));uint64_t rng=wt::keyed(2718,12),spent{};
      for(unsigned i=0;i<3;++i){cp::step p{};REQUIRE(cp::advance(m,rng,spent,{2,8,3,2718},p));}
      REQUIRE(final.add(m,false));CHECK(final.nodes==6&&final.edges==5&&final.matches(*g)&&pub.merge.graphs_added==3);}
    w.clear();
  }
  CHECK(!main.current()&&!parse.current());
}
} // namespace
int main(){
  char directory[]="/tmp/larch3-checkpoint-command-XXXXXX";if(!mkdtemp(directory))return 1;
  char paths[4][256]{};for(unsigned i=0;i<4;++i)snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);
  memory_budget memory{32*cp::mib},writer{8*cp::mib};graph source[4]{};error e{};
  if(!cp::tiny_source(source[0],{.memory=&memory},e)||!cp::tiny_source(source[1],{.memory=&memory},e,true)||
     !budgeted_command_test::source(source[2],{.memory=&memory},e)||!budgeted_command_test::source(source[3],{.memory=&memory},e,true))return 1;
  for(unsigned i=0;i<4;++i)if(!save_native(source[i],paths[i],writer,e))return 1;
  science(paths[0],source[0],false,false,12,1,{2,8,3,2718},storage_backend::chain,1);
  science(paths[1],source[1],false,true,12,1,{2,8,3,2718},storage_backend::cdra,4);
  science(paths[2],source[2],true,false,12,1,{3,64,3,2718,1,1},storage_backend::cdra,4);
  science(paths[2],source[2],true,false,4,4,{3,64,3,2718,1,1},storage_backend::chain,1);
  science(paths[2],source[2],true,false,4,4,{3,64,3,2718,1,1},storage_backend::cdra,4);
  science(paths[2],source[2],true,false,3,4,{3,64,3,2718,1,0},storage_backend::cdra,4);
  for(unsigned kind=0;kind<6;++kind)failed_effects(paths[kind==2?3:2],source[2],kind);
  append_and_full_slots(paths[0]);io_and_old_default(paths[0],source[0],true);io_and_old_default(paths[0],source[0],false);
  for(const auto& path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("checkpoint command expressions, exact science and durable public prefixes passed");return failures?1:0;
}
