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
void check(bool v,int line){if(!v){fprintf(stderr,"checkpoint fanout command assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
bool ready(larch3::command_frontend& f,const char* s,uint32_t workers,error& e){return f.begin(text(s),e)&&f.refine(workers,e)==larch3::parse_status::ready;}
struct ledger{uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same(const larch3::merger_stats& a,const larch3::merger_stats& b){return a.handle.owner==b.handle.owner&&a.handle.generation==b.handle.generation&&a.phase==b.phase&&a.nodes==b.nodes&&a.edges==b.edges&&a.problem==b.problem&&a.problem_offset==b.problem_offset&&a.retained.dirty==b.retained.dirty&&a.merger.current_bytes==b.merger.current_bytes&&a.merger.peak_bytes==b.merger.peak_bytes&&a.merger.allocations==b.merger.allocations&&a.merger.tracked_copy_bytes==b.merger.tracked_copy_bytes;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report b{};return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,b,e)&&w.drop_graph(source,e);}

// Only these independently enumerated strict witnesses are replayed. Ordered
// tree/Sankoff math checks every candidate score without production routines.
constexpr radius_spr_rank paid13[]{{9,3,7,1,2,1},{26,7,3,1,2,1},{27,7,8,1,2,1},{28,7,9,1,2,1}};
struct expected{
  wt::model models[2]{};cp::step steps[2][2]{};cp::union_model all{},checkpoints{};
  uint64_t rng[2]{},spent[2]{},pairs[2]{},scored[2]{},profits[2]{},ties[2]{},worse[2]{},ranked[2]{},rows[4]{};
  uint64_t scan_nodes[2]{},scan_edges[2]{},compact[4][2]{},alternatives{};
  radius_spr_rank ranks[4][2]{};
  bool initialize(const graph& source,uint64_t start,size_t count,uint64_t levels,uint64_t moves){
    wt::model initial{};if(count>2||levels>2||!initial.initialize(source)||!all.add(initial,true))return false;
    for(size_t i=0;i<count;++i){models[i]=initial;rng[i]=wt::keyed(2718,start+i);if(!all.add(initial,true))return false;}
    for(size_t k=0;k<levels;++k)for(size_t i=0;i<count;++i){if(!cp::advance(models[i],rng[i],spent[i],{3,64,1,2718,1,1},steps[k][i])||
        !steps[k][i].scan.committed||!all.add(models[i],true))return false;}
    checkpoints=all;
    for(size_t i=0;i<count;++i){wt::pair values[wt::pair_capacity]{};size_t total{};
      if(!models[i].enumerate(3,values,total)||total>64)return false;pairs[i]=total;
      const auto baseline=steps[levels-1][i].score;
      for(size_t p=0;p<total;++p)if(values[p].valid){const auto& v=values[p];++scored[i];
        if(v.score<baseline)++profits[i];else if(v.score==baseline)++ties[i];else ++worse[i];
        const auto before=models[i];models[i].apply(v.src,v.dst);const auto n=models[i].slots,e=models[i].edge_slots;
        models[i]=before;models[i].slots=n;models[i].edge_slots=e;}
      scan_nodes[i]=models[i].slots;scan_edges[i]=models[i].edge_slots;
      const auto id=start+i;const uint64_t available=levels==2?(id==12?1:0):id==13?4:1;
      if(profits[i]!=available)return false;ranked[i]=available<moves?available:moves;
      for(uint64_t k=0;k<ranked[i];++k){const radius_spr_rank r=levels==1&&id==13?paid13[k]:radius_spr_rank{17,5,2,1,2,1};
        if(r.candidate_index>=total||values[r.candidate_index].src!=r.src||values[r.candidate_index].dst!=r.dst||
           values[r.candidate_index].score!=r.score||values[r.candidate_index].ua!=r.ua_score)return false;
        ranks[k][i]=r;}}
    for(uint64_t k=0;k<moves;++k)for(size_t i=0;i<count;++i)if(k<ranked[i]){++rows[k];++alternatives;
      const auto before=models[i];models[i].apply(ranks[k][i].src,ranks[k][i].dst);compact[k][i]=models[i].endpoint();
      if(!all.add(models[i],true))return false;const auto n=models[i].slots,e=models[i].edge_slots;
      models[i]=before;models[i].slots=n;models[i].edge_slots=e;}
    return true;
  }
};
bool number(const char* row,const char* key,uint64_t& v){char needle[96]{};snprintf(needle,sizeof needle," %s=",key);const auto* p=strstr(row,needle);if(!p)return false;p+=strlen(needle);char* end{};v=strtoull(p,&end,10);return end>p&&(*end==' '||*end=='\n'||!*end);}
bool field(const char* row,const char* key,uint64_t v){uint64_t got{};return number(row,key,got)&&got==v;}
bool keys(const char* row,const char* names){
  uint64_t found{},count{};for(const auto* p=row;*p;++p)found+=*p=='=';
  const char* previous=row;
  for(const auto* p=names;*p;){const auto* end=strchr(p,' ');const auto n=end?size_t(end-p):strlen(p);if(!n||n>90)return false;
    char needle[96]{};needle[0]=' ';memcpy(needle+1,p,n);needle[n+1]='=';const auto* match=strstr(row,needle);
    if(!match||match<previous||strstr(match+strlen(needle),needle))return false;previous=match;++count;if(!end)break;p=end+1;}
  return found==count;
}
constexpr const char* summary_keys=
  "builder_generation sample_seed move_seed start count walk_radius walk_pair_cap max_steps accept_threshold worsening_budget attempted completed cancelled problem problem_offset total_ns reserved_bytes copied_report_bytes attempted_levels completed_levels baseline_added checkpoint_eligible checkpoint_added before_phase before_nodes before_edges after_phase after_nodes after_edges after_dirty after_intent_count after_problem after_problem_offset cumulative_graphs_added cumulative_source_nodes cumulative_source_edges cumulative_duplicate_nodes cumulative_duplicate_edges cumulative_add_calls cumulative_add_failures source_current_bytes controller_current_bytes initial_source_nodes initial_source_edges initial_source_mutations minimum_mutations cumulative_merge_current_bytes cumulative_merge_peak_bytes caller_report_bytes fanout_radius fanout_pair_cap max_moves selection_mode fanout_attempted fanout_completed fanout_cancelled fanout_ranked_moves alternatives_added fanout_total_ns factory_total_ns";
constexpr const char* baseline_keys="index id attempted verified add_attempted added status problem problem_offset nodes edges mutations alleles compact_mutations score ua_score assignment_ns add_ns";
constexpr const char* level_keys=
  "level active_rows eligible added attempted joined successful verified completed total_ns search_started search_workers_requested search_workers_used search_submitted search_succeeded search_failed search_cancelled search_reserved_bytes search_total_ns assignment_started assignment_workers_requested assignment_workers_used assignment_submitted assignment_succeeded assignment_failed assignment_cancelled assignment_reserved_bytes assignment_total_ns search_source_current_bytes search_controller_current_bytes assignment_source_current_bytes assignment_controller_current_bytes";
constexpr const char* job_keys=
  "level index id active eligible ended status problem problem_offset native_attempted score_known native_cancelled no_eligible segment_step_limit_reached worsening_budget_exhausted initial_score initial_ua_score score ua_score attempted_steps completed_steps accepted_steps profitable_commits neutral_commits worsening_commits segment_worsening_spent trajectory_spent_before trajectory_spent_after blocked_worsening pairs invalid_pairs scored_pairs query_count initial_rng_state final_rng_state rng_draws native_total_ns";
constexpr const char* last_keys=
  "level index id attempted completed selected committed cancelled problem problem_offset budget_blocked worsening_delta trajectory_spent_before trajectory_spent_after eligible chosen_ordinal chosen_index src dst lca chosen_score chosen_ua_score initial_rng_state final_rng_state rng_draws scan_complete scan_incomplete baseline_score baseline_ua_score scan_best_score scan_best_ua_score scan_best_index";
constexpr const char* assignment_keys="level index id attempted verified add_attempted added status problem problem_offset nodes edges mutations alleles compact_mutations score ua_score assignment_ns add_ns";
constexpr const char* final_keys=
  "index id initialized stopped score_known search_status problem problem_offset rng_state worsening_spent score ua_score accepted_steps checkpoint_added working_current_bytes assigned_current_bytes whole_working_attempted whole_working_trial_started whole_working_trial_committed whole_working_trial_rolled_back whole_working_node_slots whole_working_edge_slots whole_working_allocations whole_working_copy_bytes whole_assigned_allocations whole_assigned_copy_bytes whole_working_peak_bytes whole_assigned_peak_bytes";
constexpr const char* scan_keys=
  "index id status problem problem_offset attempted baseline_scored complete incomplete cancelled baseline_score baseline_ua_score pairs invalid_pairs scored_pairs profitable_pairs ties worse query_count ranked_moves initial_nodes initial_edges initial_node_slots initial_edge_slots live_nodes live_edges node_slots edge_slots total_ns";
constexpr const char* rank_keys="rank eligible added batch_started workers_requested workers_used submitted succeeded failed cancelled reserved_bytes total_ns source_current_bytes controller_current_bytes";
constexpr const char* move_keys=
  "rank index id eligible begun rolled_back problem problem_offset candidate_index src dst lca selected_score selected_ua_score assignment_attempted assignment_verified assignment_status assignment_problem assignment_problem_offset assignment_score assignment_ua_score compact_mutations assigned_nodes assigned_edges assigned_mutations assigned_alleles add_attempted added begin_ns rollback_ns assignment_ns add_ns";
bool next(FILE* f,char (&row)[8192],const char* suffix,const char* fields){
  if(!fgets(row,sizeof row,f)||!strchr(row,'\n'))return false;
  char tag[96]{},builder[64]{},want[96]{};snprintf(want,sizeof want,"merger_walk_checkpoints_fanout%s",suffix);
  return sscanf(row,"%95s %63s",tag,builder)==2&&!strcmp(tag,want)&&!strcmp(builder,"builder")&&keys(row,fields);
}
void response(FILE* f,const expected& e,uint64_t start,size_t count,uint64_t levels,uint64_t moves,uint32_t workers,uint64_t reservation){
  REQUIRE(!fflush(f)&&!fseek(f,0,SEEK_SET));char row[8192]{};
  REQUIRE(next(f,row,"",summary_keys));CHECK(field(row,"sample_seed",1979)&&field(row,"move_seed",2718)&&
    field(row,"start",start)&&field(row,"count",count)&&field(row,"walk_radius",3)&&field(row,"walk_pair_cap",64)&&
    field(row,"fanout_radius",3)&&field(row,"fanout_pair_cap",64)&&field(row,"max_steps",levels)&&
    field(row,"max_moves",moves)&&field(row,"selection_mode",0)&&field(row,"accept_threshold",1)&&field(row,"worsening_budget",1)&&
    field(row,"attempted",1)&&field(row,"completed",1)&&field(row,"problem",0)&&field(row,"cancelled",0)&&
    field(row,"attempted_levels",levels)&&field(row,"completed_levels",levels)&&field(row,"baseline_added",count)&&
    field(row,"checkpoint_eligible",levels*count)&&field(row,"checkpoint_added",levels*count)&&
    field(row,"after_nodes",e.all.nodes)&&field(row,"after_edges",e.all.edges)&&field(row,"after_dirty",0)&&
    field(row,"cumulative_graphs_added",e.all.inputs)&&field(row,"cumulative_add_calls",e.all.inputs)&&field(row,"cumulative_add_failures",0)&&
    field(row,"cumulative_source_nodes",e.all.source_nodes)&&field(row,"cumulative_source_edges",e.all.source_edges)&&
    field(row,"cumulative_duplicate_nodes",e.all.source_nodes-e.all.inputs-(e.all.nodes-1))&&
    field(row,"cumulative_duplicate_edges",e.all.source_edges-e.all.edges)&&field(row,"source_current_bytes",0)&&field(row,"controller_current_bytes",0)&&
    field(row,"reserved_bytes",reservation)&&field(row,"initial_source_nodes",10)&&field(row,"initial_source_edges",9)&&
    field(row,"initial_source_mutations",2)&&field(row,"minimum_mutations",2)&&
    field(row,"copied_report_bytes",sizeof(larch3::resident_merger_walk_checkpoints_report{}.level))&&
    field(row,"caller_report_bytes",sizeof(larch3::resident_merger_walk_checkpoints_fanout_report))&&
    field(row,"fanout_attempted",1)&&field(row,"fanout_completed",1)&&field(row,"fanout_cancelled",0)&&
    field(row,"fanout_ranked_moves",e.alternatives)&&field(row,"alternatives_added",e.alternatives));
  uint64_t total{},factory{},fanout{};REQUIRE(number(row,"total_ns",total)&&number(row,"factory_total_ns",factory)&&number(row,"fanout_total_ns",fanout));
  CHECK(fanout<=factory&&factory<=total);
  for(size_t i=0;i<count;++i){REQUIRE(next(f,row,"_baseline",baseline_keys));CHECK(field(row,"index",i)&&field(row,"id",start+i)&&
    field(row,"attempted",1)&&field(row,"verified",1)&&field(row,"add_attempted",1)&&field(row,"added",1)&&
    field(row,"nodes",10)&&field(row,"edges",9)&&field(row,"score",2)&&field(row,"ua_score",1)&&field(row,"mutations",2));}
  for(uint64_t k=0;k<levels;++k){REQUIRE(next(f,row,"_level",level_keys));
    CHECK(field(row,"level",k)&&field(row,"active_rows",count)&&field(row,"eligible",count)&&field(row,"added",count)&&
      field(row,"joined",1)&&field(row,"successful",1)&&field(row,"verified",1)&&field(row,"completed",1)&&
      field(row,"search_submitted",count)&&field(row,"search_succeeded",count)&&field(row,"search_workers_used",workers<count?workers:count)&&
      field(row,"assignment_started",1)&&field(row,"assignment_submitted",count)&&field(row,"assignment_succeeded",count));
    for(size_t i=0;i<count;++i){const auto& p=e.steps[k][i];const auto& s=p.scan;const auto& c=s.pairs[s.chosen];
      REQUIRE(next(f,row,"_job",job_keys));CHECK(field(row,"level",k)&&field(row,"index",i)&&field(row,"id",start+i)&&
        field(row,"active",1)&&field(row,"eligible",1)&&field(row,"ended",0)&&field(row,"score_known",1)&&
        field(row,"score",p.score)&&field(row,"ua_score",p.ua)&&field(row,"accepted_steps",1)&&field(row,"completed_steps",1)&&
        field(row,"segment_step_limit_reached",1)&&field(row,"trajectory_spent_before",p.spent_before)&&
        field(row,"trajectory_spent_after",p.spent_after)&&field(row,"segment_worsening_spent",p.delta)&&
        field(row,"pairs",s.count)&&field(row,"invalid_pairs",s.invalid)&&field(row,"scored_pairs",s.scored)&&
        field(row,"query_count",1+s.scored)&&field(row,"initial_rng_state",s.initial_rng)&&field(row,"final_rng_state",s.final_rng)&&field(row,"rng_draws",s.draws));
      REQUIRE(next(f,row,"_last",last_keys));CHECK(field(row,"level",k)&&field(row,"index",i)&&field(row,"id",start+i)&&
        field(row,"chosen_index",s.chosen)&&field(row,"chosen_ordinal",s.ordinal)&&field(row,"committed",1)&&field(row,"budget_blocked",0)&&
        field(row,"src",c.src)&&field(row,"dst",c.dst)&&field(row,"lca",c.lca)&&field(row,"chosen_score",c.score)&&field(row,"chosen_ua_score",c.ua)&&
        field(row,"trajectory_spent_before",p.spent_before)&&field(row,"trajectory_spent_after",p.spent_after)&&
        field(row,"final_rng_state",s.final_rng)&&field(row,"scan_complete",1)&&field(row,"scan_incomplete",0)&&
        field(row,"scan_best_index",s.best)&&field(row,"scan_best_score",s.best_score)&&field(row,"scan_best_ua_score",s.best_ua));
      REQUIRE(next(f,row,"_assignment",assignment_keys));CHECK(field(row,"level",k)&&field(row,"index",i)&&field(row,"id",start+i)&&
        field(row,"attempted",1)&&field(row,"verified",1)&&field(row,"add_attempted",1)&&field(row,"added",1)&&
        field(row,"score",p.score)&&field(row,"ua_score",p.ua)&&field(row,"mutations",p.score)&&field(row,"alleles",p.score));
    }
  }
  for(size_t i=0;i<count;++i){const auto& p=e.steps[levels-1][i];uint64_t rolled=e.scored[i]+e.ranked[i];
    for(uint64_t k=0;k<levels;++k)rolled+=e.steps[k][i].scan.scored;
    REQUIRE(next(f,row,"_final",final_keys));CHECK(field(row,"index",i)&&field(row,"id",start+i)&&field(row,"initialized",1)&&
      field(row,"score_known",1)&&field(row,"stopped",0)&&field(row,"rng_state",e.rng[i])&&field(row,"worsening_spent",e.spent[i])&&
      field(row,"score",p.score)&&field(row,"ua_score",p.ua)&&field(row,"accepted_steps",levels)&&field(row,"checkpoint_added",levels)&&
      field(row,"working_current_bytes",0)&&field(row,"assigned_current_bytes",0)&&field(row,"whole_working_trial_committed",levels)&&
      field(row,"whole_working_trial_rolled_back",rolled)&&field(row,"whole_working_node_slots",e.models[i].slots)&&
      field(row,"whole_working_edge_slots",e.models[i].edge_slots));
  }
  for(size_t i=0;i<count;++i){const auto& p=e.steps[levels-1][i];REQUIRE(next(f,row,"_scan",scan_keys));
    CHECK(field(row,"index",i)&&field(row,"id",start+i)&&field(row,"attempted",1)&&field(row,"baseline_scored",1)&&
      field(row,"complete",1)&&field(row,"incomplete",0)&&field(row,"baseline_score",p.score)&&field(row,"baseline_ua_score",p.ua)&&
      field(row,"pairs",e.pairs[i])&&field(row,"scored_pairs",e.scored[i])&&field(row,"invalid_pairs",e.pairs[i]-e.scored[i])&&
      field(row,"profitable_pairs",e.profits[i])&&field(row,"ties",e.ties[i])&&field(row,"worse",e.worse[i])&&
      field(row,"query_count",1+e.scored[i])&&field(row,"ranked_moves",e.ranked[i])&&field(row,"node_slots",e.scan_nodes[i])&&field(row,"edge_slots",e.scan_edges[i]));
  }
  for(uint64_t k=0;k<moves;++k){REQUIRE(next(f,row,"_rank",rank_keys));const auto used=workers<e.rows[k]?workers:e.rows[k];
    CHECK(field(row,"rank",k)&&field(row,"eligible",e.rows[k])&&field(row,"added",e.rows[k])&&field(row,"batch_started",bool(e.rows[k]))&&
      field(row,"submitted",e.rows[k])&&field(row,"succeeded",e.rows[k])&&field(row,"workers_used",used));
    if(!e.rows[k])CHECK(field(row,"reserved_bytes",0)&&field(row,"source_current_bytes",0)&&field(row,"controller_current_bytes",0));
    for(size_t i=0;i<count;++i){const bool active=k<e.ranked[i];REQUIRE(next(f,row,"_move",move_keys));
      CHECK(field(row,"rank",k)&&field(row,"index",i)&&field(row,"id",start+i)&&field(row,"eligible",active)&&field(row,"begun",active)&&
        field(row,"rolled_back",active)&&field(row,"assignment_attempted",active)&&field(row,"assignment_verified",active)&&
        field(row,"add_attempted",active)&&field(row,"added",active));
      if(active){const auto& r=e.ranks[k][i];CHECK(field(row,"candidate_index",r.candidate_index)&&field(row,"src",r.src)&&field(row,"dst",r.dst)&&
        field(row,"lca",r.lca)&&field(row,"selected_score",r.score)&&field(row,"selected_ua_score",r.ua_score)&&
        field(row,"assignment_score",r.score)&&field(row,"assignment_ua_score",r.ua_score)&&field(row,"assigned_mutations",r.score)&&
        field(row,"assigned_alleles",r.score)&&field(row,"compact_mutations",e.compact[k][i]));}
      else CHECK(field(row,"candidate_index",wt::none)&&field(row,"assigned_nodes",0)&&field(row,"assignment_ns",0));
    }
  }
  CHECK(!fgets(row,sizeof row,f)&&!ferror(f));
}
void science(const char* path,const graph& source,uint64_t start,size_t count,uint64_t levels,uint64_t moves,
             storage_backend backing,uint32_t workers,bool slots=false){
  expected want{};REQUIRE(want.initialize(source,start,count,levels,moves));
  if(start==12&&levels==2&&count==1)CHECK(want.checkpoints.nodes==16&&want.checkpoints.edges==25&&want.checkpoints.mutations()==7&&
    want.all.nodes==17&&want.all.edges==28&&want.all.mutations()==7&&want.all.inputs==5&&want.all.source_nodes==53&&want.all.source_edges==48&&
    want.rng[0]==16503015661507516495ULL&&want.spent[0]==1&&want.steps[0][0].scan.pairs[want.steps[0][0].scan.chosen].src==5&&
    want.steps[0][0].scan.pairs[want.steps[0][0].scan.chosen].dst==7&&want.steps[1][0].scan.pairs[want.steps[1][0].scan.chosen].dst==9);
  if(start==12&&count==2)CHECK(want.checkpoints.nodes==20&&want.checkpoints.edges==35&&want.checkpoints.mutations()==11&&
    want.all.nodes==21&&want.all.edges==38&&want.all.mutations()==11&&want.all.inputs==8&&want.all.source_nodes==85&&want.all.source_edges==77);
  // Two directed strict records produce the same topology, but remain TWO imports.
  if(start==13&&levels==1&&moves==2)CHECK(want.all.nodes==14&&want.all.edges==19&&want.all.mutations()==6&&want.all.inputs==5&&want.alternatives==2);
  auto o=larch3_test::options(backing,workers);memory_budget main{64*cp::mib},parse{16*cp::mib},scratch{16*cp::mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::object_handle old{},out{},held[15]{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("before",h,old,pub,e));const auto* prior=w.graph_view(old,e);REQUIRE(prior);fitch_test::frozen before{*prior};
    if(slots)for(unsigned i=0;i<15;++i){char name[32]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e));}
    const auto objects=w.object_count(),reservation=w.reserved_bytes();
    char command[1024]{};snprintf(command,sizeof command,
      "const s=1978;const m=2719;const first=%llu;const width=%zu;const r=3;const c=64;const n=%llu;const t=1;const b=1;const k=%llu;"
      "merger_walk_checkpoints_fanout(builder,s+1,m-1,first+(1-1),width*(2-1),r+0,c*1,search(n+0,t-0,b+0,k*(1+0)));",
      (unsigned long long)start,count,(unsigned long long)levels,(unsigned long long)moves);
    larch3::command_frontend front{parse};larch3::dispatch_result result{};REQUIRE(ready(front,command,workers,e));FILE* stream=tmpfile();REQUIRE(stream);
    REQUIRE(front.dispatch(w,stream,result,e));CHECK(result.committed_commands==1&&w.object_count()==objects&&w.reserved_bytes()==reservation&&before.unchanged(*prior));
    response(stream,want,start,count,levels,moves,workers,reservation+o.output_bytes+o.controller_bytes+count*(o.working_bytes+o.output_bytes));fclose(stream);
    larch3::merger_stats once{},again{};REQUIRE(w.inspect_merger(h,once,e));const auto history=observe(main);
    REQUIRE(front.refine(workers,e)==larch3::parse_status::ready&&front.dispatch(w,nullptr,result,e)&&w.inspect_merger(h,again,e));
    CHECK(result.committed_commands==1&&same(once,again)&&same(history,observe(main)));
    if(slots)REQUIRE(w.drop_graph(held[0],e));REQUIRE(w.publish_merger_prepared("after",h,out,pub,e));const auto* output=w.graph_view(out,e);REQUIRE(output);
    if(slots)for(unsigned i=1;i<15;++i)REQUIRE(w.drop_graph(held[i],e));fitch_test::frozen survivor{*output};
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(!retired.released.current_bytes&&before.unchanged(*prior)&&survivor.unchanged(*output)&&pub.common.merge.graphs_added==want.all.inputs);
    CHECK(want.all.matches(*output)&&validate_semantics(*output,{.memory=&scratch},e));w.clear();
  }
  CHECK(!main.current()&&!parse.current());
}
bool prefix(const graph& source,cp::union_model& unioned){
  wt::model initial{},models[2]{};uint64_t rng[2]{wt::keyed(2718,4),wt::keyed(2718,5)},spent[2]{};
  if(!initial.initialize(source)||!unioned.add(initial,true))return false;
  for(size_t i=0;i<2;++i){models[i]=initial;if(!unioned.add(initial,true))return false;}
  for(unsigned k=0;k<2;++k)for(size_t i=0;i<2;++i){cp::step s{};
    if(!cp::advance(models[i],rng[i],spent[i],{3,64,3,2718,1,1},s)||!s.scan.committed||!unioned.add(models[i],true))return false;}
  return unioned.nodes==21&&unioned.edges==35&&unioned.mutations()==10&&unioned.inputs==7;
}
void failures_and_once(const char* path,const graph& source,unsigned kind){
  auto o=larch3_test::options(storage_backend::chain,1);if(kind==1)o.controller_bytes=1;
  if(kind==2)o.max_nodes=10;if(kind==4)o.max_nodes=16;
  memory_budget main{64*cp::mib},parse{16*cp::mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::merger_stats before{},after{},again{};REQUIRE(w.inspect_merger(h,before,e));const auto initial=observe(main);
    const char* command=kind==0?"merger_walk_checkpoints_fanout(missing,1979,2718,12,1,3,64,search(2,1,1,4));merger_retire(builder);":
      kind==3?"merger_walk_checkpoints_fanout(builder,1979,2718,4,2,3,44,search(3,1,1,4));merger_retire(builder);":
      "merger_walk_checkpoints_fanout(builder,1979,2718,12,1,3,64,search(2,1,1,4));merger_retire(builder);";
    larch3::command_frontend front{parse};larch3::dispatch_result result{};REQUIRE(ready(front,command,1,e));
    const auto committed=uint64_t(kind>=2);CHECK(!front.dispatch(w,nullptr,result,e)&&result.committed_commands==committed);
    const auto code=e.code;const auto offset=e.offset;REQUIRE(w.inspect_merger(h,after,e));
    if(!kind)CHECK(same(before,after)&&same(initial,observe(main)));
    if(kind==1)CHECK(after.phase==larch3::merger_phase::ready&&after.nodes==10&&after.edges==9);
    const auto once=observe(main);CHECK(!front.dispatch(w,nullptr,result,e)&&result.committed_commands==committed&&e.code==code&&e.offset==offset);
    REQUIRE(w.inspect_merger(h,again,e));CHECK(same(after,again)&&same(once,observe(main)));
    larch3::object_handle out{};larch3::resident_merger_publish_report pub{};
    if(kind==2||kind==4){CHECK(after.phase==larch3::merger_phase::failed&&!w.publish_merger("never",h,out,pub,e)&&!out.owner&&
      pub.merge.add_failures==1&&pub.merge.graphs_added==(kind==2?1u:4u)&&pub.merge.add_calls==(kind==2?2u:5u));}
    if(kind==3){cp::union_model want{};REQUIRE(prefix(source,want)&&w.publish_merger("prefix",h,out,pub,e));
      const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(pub.merge.graphs_added==7&&!pub.merge.add_failures&&want.matches(*g));}
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));w.clear();
  }
  CHECK(!main.current()&&!parse.current());
}
void append_and_io(const char* path,const graph& source,bool broken){
  auto o=larch3_test::options(storage_backend::chain,1);memory_budget main{64*cp::mib},parse{16*cp::mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::command_frontend front{parse};larch3::dispatch_result result{};
    const char* start="const k=4;merger_walk_checkpoints_fanout(builder,1979,2718,12,1,3,64,search(2,1,1,";
    REQUIRE(front.begin(text(start),e));const auto unchanged=observe(main);
    CHECK(front.refine(1,e)==larch3::parse_status::need_input&&same(unchanged,observe(main)));
    REQUIRE(front.append(text(broken?"k));merger_retire(builder);":"k));"),e));
    CHECK(front.refine(1,e)==larch3::parse_status::ready&&same(unchanged,observe(main)));
    if(broken){int descriptors[2]{};REQUIRE(!pipe(descriptors));const auto prior_signal=signal(SIGPIPE,SIG_IGN);REQUIRE(prior_signal!=SIG_ERR);
      REQUIRE(!close(descriptors[0]));FILE* stream=fdopen(descriptors[1],"w");REQUIRE(stream);REQUIRE(!setvbuf(stream,nullptr,_IONBF,0));
      CHECK(!front.dispatch(w,stream,result,e)&&e.code==errc::io&&result.committed_commands==1);fclose(stream);signal(SIGPIPE,prior_signal);
      larch3::merger_stats once{},again{};REQUIRE(w.inspect_merger(h,once,e));const auto history=observe(main);
      CHECK(!front.dispatch(w,nullptr,result,e)&&result.committed_commands==1);REQUIRE(w.inspect_merger(h,again,e));CHECK(same(once,again)&&same(history,observe(main)));
    }else{REQUIRE(front.dispatch(w,nullptr,result,e));CHECK(result.committed_commands==1);}
    expected want{};REQUIRE(want.initialize(source,12,1,2,4));larch3::object_handle out{};larch3::resident_merger_publish_report pub{};
    REQUIRE(w.publish_merger("survivor",h,out,pub,e));larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(want.all.matches(*g)&&pub.merge.graphs_added==5);
    // Constants are not a persistent workspace namespace across begin().
    REQUIRE(front.begin(text("merger_walk_checkpoints_fanout(builder,1979,2718,12,1,3,64,search(2,1,1,k));"),e));
    const auto history=observe(main);CHECK(front.refine(1,e)==larch3::parse_status::invalid&&same(history,observe(main)));w.clear();
  }
  CHECK(!main.current()&&!parse.current());
}
void old_wires(const char* path,const graph& source,bool fanout){
  constexpr const char* old_checkpoint_summary=
    "builder_generation sample_seed move_seed start count radius pair_cap max_steps accept_threshold worsening_budget attempted completed cancelled problem problem_offset total_ns reserved_bytes copied_report_bytes attempted_levels completed_levels baseline_added checkpoint_eligible checkpoint_added before_phase before_nodes before_edges after_phase after_nodes after_edges after_dirty after_intent_count after_problem after_problem_offset cumulative_graphs_added cumulative_source_nodes cumulative_source_edges cumulative_duplicate_nodes cumulative_duplicate_edges cumulative_add_calls cumulative_add_failures source_current_bytes controller_current_bytes initial_source_nodes initial_source_edges initial_source_mutations minimum_mutations cumulative_merge_current_bytes cumulative_merge_peak_bytes";
  constexpr const char* old_fanout_summary=
    "builder_generation sample_seed move_seed start count walk_radius walk_pair_cap max_steps accept_threshold worsening_budget fanout_radius fanout_pair_cap max_moves selection_mode attempted completed cancelled problem problem_offset total_ns reserved_bytes caller_report_bytes baseline_added endpoint_eligible endpoint_added fanout_attempted fanout_completed fanout_cancelled fanout_ranked_moves alternatives_added fanout_total_ns before_phase before_nodes before_edges after_phase after_nodes after_edges after_dirty after_intent_count cumulative_graphs_added cumulative_source_nodes cumulative_source_edges cumulative_duplicate_nodes cumulative_duplicate_edges cumulative_add_calls cumulative_add_failures source_current_bytes controller_current_bytes cumulative_merge_current_bytes cumulative_merge_peak_bytes initial_source_nodes initial_source_edges initial_source_mutations minimum_mutations";
  constexpr const char* old_final="index id initialized stopped score_known search_status problem problem_offset rng_state worsening_spent score ua_score accepted_steps checkpoint_added working_current_bytes assigned_current_bytes";
  constexpr const char* old_walk=
    "index id initialized status search_status publication_status problem problem_offset score_known no_eligible step_limit_reached worsening_budget_exhausted initial_score initial_ua_score score ua_score accepted_steps profitable_commits neutral_commits worsening_commits worsening_spent trajectory_spent_before trajectory_spent_after blocked_worsening initial_rng_state final_rng_state rng_draws last_selected last_committed last_budget_blocked chosen_index src dst chosen_score chosen_ua_score scan_best_index scan_best_score baseline_attempted baseline_verified baseline_add_attempted baseline_added baseline_score baseline_ua_score endpoint_attempted endpoint_verified endpoint_add_attempted endpoint_added endpoint_score endpoint_ua_score endpoint_compact_mutations whole_working_attempted whole_working_trial_started whole_working_trial_committed whole_working_trial_rolled_back whole_working_node_slots whole_working_edge_slots working_current_bytes assigned_current_bytes whole_working_allocations whole_working_copy_bytes whole_assigned_allocations whole_assigned_copy_bytes native_total_ns";
  auto o=larch3_test::options(storage_backend::chain,1);memory_budget main{64*cp::mib},parse{16*cp::mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::command_frontend front{parse};larch3::dispatch_result result{};
    const char* command=fanout?"merger_walk_fanout(builder,1979,2718,12,1,3,64,search(2,1,1,4));":
      "merger_walk_checkpoints(builder,1979,2718,12,1,3,64,budget(2,1,1));";
    FILE* f=tmpfile();REQUIRE(f&&ready(front,command,1,e)&&front.dispatch(w,f,result,e));CHECK(result.committed_commands==1);
    REQUIRE(!fflush(f)&&!fseek(f,0,SEEK_SET));char row[8192]{};unsigned lines{},summaries{},finals{},walks{};
    while(fgets(row,sizeof row,f)){++lines;char tag[96]{},builder[64]{};REQUIRE(sscanf(row,"%95s %63s",tag,builder)==2);CHECK(!strcmp(builder,"builder"));
      const char* names{};
      if(!strcmp(tag,fanout?"merger_walk_fanout":"merger_walk_checkpoints")){names=fanout?old_fanout_summary:old_checkpoint_summary;++summaries;
        CHECK(field(row,"after_nodes",fanout?15:16)&&field(row,"after_edges",fanout?22:25)&&field(row,"cumulative_graphs_added",4));}
      else if(!strcmp(tag,"merger_walk_fanout_walk")){names=old_walk;++walks;CHECK(field(row,"final_rng_state",16503015661507516495ULL));}
      else if(!strcmp(tag,"merger_walk_checkpoints_baseline"))names=baseline_keys;
      else if(!strcmp(tag,"merger_walk_checkpoints_level"))names=level_keys;
      else if(!strcmp(tag,"merger_walk_checkpoints_job"))names=job_keys;
      else if(!strcmp(tag,"merger_walk_checkpoints_last"))names=last_keys;
      else if(!strcmp(tag,"merger_walk_checkpoints_assignment"))names=assignment_keys;
      else if(!strcmp(tag,"merger_walk_checkpoints_final")){names=old_final;++finals;}
      else if(!strcmp(tag,"merger_walk_fanout_scan"))names=scan_keys;
      else if(!strcmp(tag,"merger_walk_fanout_rank"))names=rank_keys;
      else if(!strcmp(tag,"merger_walk_fanout_move"))names=move_keys;
      CHECK(names&&keys(row,names));
    }
    CHECK(!ferror(f)&&lines==11&&summaries==1&&finals==unsigned(!fanout)&&walks==unsigned(fanout));fclose(f);
    expected wanted{};REQUIRE(wanted.initialize(source,12,1,2,4));cp::union_model final_only{};wt::model initial{};
    REQUIRE(initial.initialize(source)&&final_only.add(initial,true)&&final_only.add(initial,true)&&final_only.add(wanted.models[0],true));
    auto rank=wanted.models[0];rank.apply(5,2);REQUIRE(final_only.add(rank,true));
    CHECK(final_only.nodes==15&&final_only.edges==22&&final_only.mutations()==5&&final_only.inputs==4);
    larch3::object_handle out{};larch3::resident_merger_publish_report pub{};REQUIRE(w.publish_merger("old_survivor",h,out,pub,e));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    CHECK((fanout?final_only:wanted.checkpoints).matches(*g));w.clear();
  }
  CHECK(!main.current()&&!parse.current());
}
} // namespace
int main(){
  char directory[]="/tmp/larch3-checkpoints-fanout-command-XXXXXX";if(!mkdtemp(directory))return 1;
  char paths[2][256]{};for(unsigned i=0;i<2;++i)snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);
  memory_budget memory{32*cp::mib},writer{8*cp::mib};graph source[2]{};error e{};
  if(!budgeted_command_test::source(source[0],{.memory=&memory},e)||!budgeted_command_test::source(source[1],{.memory=&memory},e,true))return 1;
  for(unsigned i=0;i<2;++i)if(!save_native(source[i],paths[i],writer,e))return 1;
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};
  for(auto backing:backings){const uint32_t workers=backing==storage_backend::chain?1:4;
    science(paths[0],source[0],12,1,2,4,backing,workers);
    science(paths[0],source[0],12,2,2,4,backing,workers);}
  science(paths[0],source[0],13,1,1,2,storage_backend::cdra,4);
  science(paths[0],source[0],12,1,2,4,storage_backend::cdra,4,true);
  for(unsigned kind=0;kind<5;++kind)failures_and_once(paths[kind==2],source[0],kind);
  append_and_io(paths[0],source[0],false);append_and_io(paths[0],source[0],true);
  old_wires(paths[0],source[0],false);old_wires(paths[0],source[0],true);
  for(const auto& path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("checkpoint/fanout command exact wire, independent science and durable effects passed");
  return failures?1:0;
}
