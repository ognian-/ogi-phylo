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
void check(bool good,int line){if(!good){fprintf(stderr,"weighted command assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* p){return {reinterpret_cast<const uint8_t*>(p),strlen(p)};}
bool ready(larch3::command_frontend& f,const char* p,uint32_t workers,error& e){return f.begin(text(p),e)&&f.refine(workers,e)==larch3::parse_status::ready;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){
  larch3::object_handle source{};larch3::resident_merger_begin_report b{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,b,e)&&w.drop_graph(source,e);
}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same(const larch3::merger_stats& a,const larch3::merger_stats& b){return a.phase==b.phase&&a.nodes==b.nodes&&a.edges==b.edges&&
  a.problem==b.problem&&a.retained.dirty==b.retained.dirty&&a.retained.intent_count==b.retained.intent_count&&
  a.merger.current_bytes==b.merger.current_bytes&&a.merger.peak_bytes==b.merger.peak_bytes&&
  a.merger.allocations==b.merger.allocations&&a.merger.tracked_copy_bytes==b.merger.tracked_copy_bytes;}
struct step{cp::step value{};double temperature{},after{};uint64_t index{},index_after{};};
bool advance(wt::model& m,uint64_t& rng,uint64_t& spent,double& temperature,uint64_t& index,
             const radius_spr_walk_options& o,step& result){
  auto& p=result.value;auto& s=p.scan;result.temperature=temperature;result.index=index;
  int32_t bases[wt::capacity][3]{};if(!m.score(s.baseline,s.ua,bases))return false;
  s.initial_nodes=m.slots;s.initial_edges=m.edge_slots;s.initial_rng=rng;s.best_score=s.baseline;s.best_ua=s.ua;
  size_t count{};if(!m.enumerate(o.radius,s.pairs,count))return false;s.count=count<o.pair_cap?count:o.pair_cap;s.complete=count<=o.pair_cap;
  uint64_t eligible[wt::pair_capacity]{};
  for(uint64_t i=0;i<s.count;++i){const auto& c=s.pairs[i];if(!c.valid){++s.invalid;continue;}
    if(m.slots+1>=wt::capacity||m.edge_slots+4>=4*wt::capacity)return false;
    const auto saved=m;m.apply(c.src,c.dst);const auto nodes=m.slots,edges=m.edge_slots;m=saved;m.slots=nodes;m.edge_slots=edges;++s.scored;
    if(c.score<s.baseline)++s.improving;else if(c.score==s.baseline)++s.ties;else ++s.worse;
    if(c.score<=s.baseline||c.score-s.baseline<=o.accept_threshold)eligible[s.eligible++]=i;
    if(c.score<s.best_score||(s.best!=wt::none&&c.score==s.best_score&&
       (c.src<s.pairs[s.best].src||(c.src==s.pairs[s.best].src&&c.dst<s.pairs[s.best].dst)))){s.best=i;s.best_score=c.score;s.best_ua=c.ua;}}
  s.scan_nodes=m.slots;s.scan_edges=m.edge_slots;p.spent_before=p.spent_after=spent;p.score=s.baseline;p.ua=s.ua;
  const bool weighted=o.selection==radius_spr_walk_selection::random_weighted;
  if(s.complete&&s.eligible){
    if(weighted&&temperature<1e-10){s.ordinal=0;for(uint64_t i=1;i<s.eligible;++i){const auto& a=s.pairs[eligible[i]];const auto& b=s.pairs[eligible[s.ordinal]];
      if(a.score<b.score||(a.score==b.score&&(a.src<b.src||(a.src==b.src&&a.dst<b.dst))))s.ordinal=i;}}
    else{bool equal=true;const auto first=s.pairs[eligible[0]].score;const auto first_cost=first>s.baseline?first-s.baseline:0;
      for(uint64_t i=1;i<s.eligible;++i){const auto score=s.pairs[eligible[i]].score;equal&=(score>s.baseline?score-s.baseline:0)==first_cost;}
      if(!weighted||equal)s.ordinal=wt::choose(rng,s.eligible,s.draws);
      else{if(temperature!=double(1443)/1000.0)return false;
        // ln2 bounds imply .4999 < exp(-1/1.443) < .5003. These broad
        // analytic intervals, not native exp bits, must identify ONE bucket.
        double total_low{},total_high{};
        for(uint64_t i=0;i<s.eligible;++i){const auto score=s.pairs[eligible[i]].score;const auto cost=score>s.baseline?score-s.baseline:0;
          if(cost>1)return false;total_low+=cost?.4999:1;total_high+=cost?.5003:1;}
        rng+=0x9e3779b97f4a7c15ULL;++s.draws;const double u=double(wt::mix(rng)>>11)*0x1p-53;double low{},high{};
        for(uint64_t i=0;i<s.eligible;++i){const bool costly=s.pairs[eligible[i]].score>s.baseline;
          const auto next_low=low+(costly?.4999:1),next_high=high+(costly?.5003:1);
          if(u*total_low>high+1e-5&&u*total_high<next_low-1e-5){if(s.ordinal!=wt::none)return false;s.ordinal=i;}
          low=next_low;high=next_high;}
        if(s.ordinal==wt::none)return false;}}
    s.chosen=eligible[s.ordinal];const auto& c=s.pairs[s.chosen];p.delta=c.score>s.baseline?c.score-s.baseline:0;
    if(p.delta>o.worsening_budget-spent)p.blocked=true;
    else{if(m.slots+1>=wt::capacity||m.edge_slots+4>=4*wt::capacity)return false;
      s.move=m.apply(c.src,c.dst);s.committed=true;spent+=p.delta;p.spent_after=spent;p.score=c.score;p.ua=c.ua;
      if(weighted){temperature*=o.cooling_rate;++index;}}}
  s.final_rng=rng;s.final_nodes=m.slots;s.final_edges=m.edge_slots;result.after=temperature;result.index_after=index;return true;
}
struct expected{
  wt::model trees[2]{};step steps[3][2]{};cp::union_model all{};
  uint64_t attempted[2]{},accepted[2]{},rng[2]{},spent[2]{},cooling[2]{},draws[2]{},pairs[2]{},scored[2]{},queries[2]{};
  double temperature[2]{};
  bool initialize(const graph& source,uint64_t start,size_t count,const radius_spr_walk_options& o){
    if(count>2||o.max_steps>3)return false;wt::model initial{};if(!initial.initialize(source)||!all.add(initial,true))return false;
    for(size_t i=0;i<count;++i){trees[i]=initial;rng[i]=wt::keyed(o.move_seed,start+i);temperature[i]=o.selection==radius_spr_walk_selection::random_weighted?o.initial_temperature:0;
      if(!all.add(initial,true))return false;
      for(uint64_t k=0;k<o.max_steps;++k){auto& p=steps[k][i];if(!advance(trees[i],rng[i],spent[i],temperature[i],cooling[i],o,p)||!p.value.scan.complete)return false;
        ++attempted[i];const auto& s=p.value.scan;accepted[i]+=s.committed;draws[i]+=s.draws;pairs[i]+=s.count;scored[i]+=s.scored;queries[i]+=1+s.scored;
        if(p.value.blocked||!s.eligible)break;}}
    for(size_t i=0;i<count;++i)if(accepted[i]&&!all.add(trees[i],true))return false;return true;
  }
};
const char* find(const char* row,const char* key){char name[96]{};snprintf(name,sizeof name," %s=",key);const auto* p=strstr(row,name);return p?p+strlen(name):nullptr;}
bool field(const char* row,const char* key,uint64_t value){const auto* p=find(row,key);if(!p)return false;char* end{};
  const auto found=strtoull(p,&end,10);return end>p&&(*end==' '||*end=='\n'||!*end)&&found==value;}
bool real(const char* row,const char* key,double value){const auto* p=find(row,key);if(!p||strncmp(p,"0x",2))return false;char* end{};
  const auto found=strtod(p,&end);return end>p&&(*end==' '||*end=='\n'||!*end)&&found==value;}
bool keys(const char* row,const char* fields){uint64_t actual{},expected{};for(const auto* p=row;*p;++p)actual+=*p=='=';
  const char* previous=row;for(const auto* p=fields;*p;){const auto* end=strchr(p,' ');const auto size=end?size_t(end-p):strlen(p);if(!size||size>90)return false;
    char name[96]{};name[0]=' ';memcpy(name+1,p,size);name[size+1]='=';const auto* at=strstr(row,name);
    if(!at||at<previous||strstr(at+strlen(name),name))return false;previous=at;++expected;if(!end)break;p=end+1;}return actual==expected;}
constexpr const char* summary_keys=
  "builder_generation sample_seed move_seed start count radius pair_cap max_steps accept_threshold worsening_budget attempted completed cancelled problem problem_offset total_ns reserved_bytes baseline_added endpoint_eligible endpoint_added before_phase before_nodes before_edges after_phase after_nodes after_edges after_dirty after_intent_count after_problem after_problem_offset cumulative_graphs_added cumulative_source_nodes cumulative_source_edges cumulative_duplicate_nodes cumulative_duplicate_edges cumulative_add_calls cumulative_add_failures source_current_bytes controller_current_bytes workers_requested workers_used initial_source_nodes initial_source_edges initial_source_mutations minimum_mutations cumulative_merge_current_bytes cumulative_merge_peak_bytes selection_mode caller_report_bytes factory_total_ns initial_temperature cooling_rate";
constexpr const char* job_keys=
  "index id initialized status search_status publication_status problem problem_offset native_attempted score_known native_cancelled no_eligible step_limit_reached worsening_budget_exhausted initial_score initial_ua_score score ua_score attempted_steps completed_steps accepted_steps profitable_commits neutral_commits worsening_commits worsening_spent blocked_worsening pairs invalid_pairs scored_pairs query_count initial_rng_state final_rng_state rng_draws working_current_bytes assigned_current_bytes native_total_ns trajectory_spent_before trajectory_spent_after cooling_step_before cooling_step_after reassignment_score reassignment_ua_score validation_score validation_ua_score working_limit_bytes working_peak_bytes working_allocations working_copy_bytes assigned_limit_bytes assigned_peak_bytes assigned_allocations assigned_copy_bytes working_attempted working_trial_started working_trial_committed working_trial_rolled_back working_node_slots working_edge_slots temperature_before temperature_after";
constexpr const char* last_keys=
  "index id attempted completed selected committed cancelled problem problem_offset budget_blocked worsening_delta worsening_spent_before worsening_spent_after eligible chosen_ordinal chosen_index src dst lca chosen_score chosen_ua_score initial_rng_state final_rng_state rng_draws scan_complete scan_incomplete baseline_score baseline_ua_score scan_best_score scan_best_ua_score scan_best_index cooling_step temperature";
constexpr const char* assignment_keys="index id role attempted verified add_attempted added status problem problem_offset nodes edges mutations alleles compact_mutations score ua_score assignment_ns add_ns";
bool next(FILE* file,char (&row)[8192],const char* suffix,const char* names){
  char want[96]{},tag[96]{},builder[64]{};snprintf(want,sizeof want,"merger_walk_weighted%s",suffix);
  return fgets(row,sizeof row,file)&&strchr(row,'\n')&&sscanf(row,"%95s %63s",tag,builder)==2&&!strcmp(tag,want)&&!strcmp(builder,"builder")&&keys(row,names);
}
void response(FILE* file,const expected& p,uint64_t start,size_t count,const radius_spr_walk_options& o,uint32_t workers,
              uint64_t reservation,const larch3::resident_merger_walk_report& control){
  REQUIRE(!fflush(file)&&!fseek(file,0,SEEK_SET));char row[8192]{};uint64_t eligible{};for(size_t i=0;i<count;++i)eligible+=bool(p.accepted[i]);
  REQUIRE(next(file,row,"",summary_keys));CHECK(field(row,"sample_seed",1979)&&field(row,"move_seed",2718)&&field(row,"start",start)&&
    field(row,"count",count)&&field(row,"radius",o.radius)&&field(row,"pair_cap",o.pair_cap)&&field(row,"max_steps",o.max_steps)&&
    field(row,"accept_threshold",o.accept_threshold)&&field(row,"worsening_budget",o.worsening_budget)&&field(row,"selection_mode",1)&&
    real(row,"initial_temperature",o.initial_temperature)&&real(row,"cooling_rate",o.cooling_rate)&&field(row,"completed",1)&&field(row,"problem",0)&&
    field(row,"baseline_added",count)&&field(row,"endpoint_eligible",eligible)&&field(row,"endpoint_added",eligible)&&
    field(row,"after_nodes",p.all.nodes)&&field(row,"after_edges",p.all.edges)&&field(row,"cumulative_graphs_added",p.all.inputs)&&
    field(row,"cumulative_source_nodes",p.all.source_nodes)&&field(row,"cumulative_source_edges",p.all.source_edges)&&
    field(row,"cumulative_duplicate_nodes",p.all.source_nodes-p.all.inputs-(p.all.nodes-1))&&field(row,"cumulative_duplicate_edges",p.all.source_edges-p.all.edges)&&
    field(row,"cumulative_add_calls",p.all.inputs)&&field(row,"cumulative_add_failures",0)&&field(row,"source_current_bytes",0)&&field(row,"controller_current_bytes",0)&&
    field(row,"workers_requested",workers)&&field(row,"workers_used",workers<count?workers:count)&&field(row,"reserved_bytes",reservation)&&
    field(row,"initial_source_nodes",10)&&field(row,"initial_source_edges",9)&&field(row,"initial_source_mutations",2)&&field(row,"minimum_mutations",2)&&
    field(row,"caller_report_bytes",sizeof(larch3::resident_merger_walk_report)));
  for(size_t i=0;i<count;++i){const auto k=p.attempted[i]-1;const auto& end=p.steps[k][i];const auto& v=end.value;const auto& s=v.scan;
    const auto& typed=control.phase.jobs[i].search;const bool assigned=p.accepted[i];
    CHECK(typed.score==v.score&&typed.ua_score==v.ua&&typed.final_rng_state==p.rng[i]&&typed.worsening_spent==p.spent[i]&&
      typed.temperature_after==p.temperature[i]&&typed.cooling_step_after==p.cooling[i]&&typed.last.chosen_index==s.chosen);
    REQUIRE(next(file,row,"_job",job_keys));CHECK(field(row,"index",i)&&field(row,"id",start+i)&&field(row,"initialized",1)&&field(row,"score_known",1)&&
      field(row,"score",v.score)&&field(row,"ua_score",v.ua)&&field(row,"attempted_steps",p.attempted[i])&&field(row,"completed_steps",p.attempted[i])&&
      field(row,"accepted_steps",p.accepted[i])&&field(row,"worsening_spent",p.spent[i])&&field(row,"trajectory_spent_after",p.spent[i])&&
      field(row,"initial_rng_state",wt::keyed(2718,start+i))&&field(row,"final_rng_state",p.rng[i])&&field(row,"rng_draws",p.draws[i])&&
      field(row,"pairs",p.pairs[i])&&field(row,"scored_pairs",p.scored[i])&&field(row,"invalid_pairs",p.pairs[i]-p.scored[i])&&field(row,"query_count",p.queries[i])&&
      field(row,"cooling_step_before",0)&&field(row,"cooling_step_after",p.cooling[i])&&real(row,"temperature_before",o.initial_temperature)&&real(row,"temperature_after",p.temperature[i])&&
      field(row,"working_current_bytes",0)&&field(row,"assigned_current_bytes",0)&&field(row,"working_trial_committed",p.accepted[i])&&field(row,"working_trial_rolled_back",p.scored[i])&&
      field(row,"working_limit_bytes",8*cp::mib)&&field(row,"assigned_limit_bytes",32*cp::mib)&&
      field(row,"working_node_slots",p.trees[i].slots)&&field(row,"working_edge_slots",p.trees[i].edge_slots)&&
      field(row,"reassignment_score",assigned?v.score:0)&&field(row,"reassignment_ua_score",assigned?v.ua:0)&&
      field(row,"validation_score",assigned?v.score:0)&&field(row,"validation_ua_score",assigned?v.ua:0));
    REQUIRE(next(file,row,"_last",last_keys));CHECK(field(row,"index",i)&&field(row,"id",start+i)&&field(row,"chosen_index",s.chosen)&&
      field(row,"chosen_ordinal",s.ordinal)&&field(row,"committed",s.committed)&&field(row,"budget_blocked",v.blocked)&&
      field(row,"worsening_delta",v.delta)&&field(row,"worsening_spent_before",v.spent_before)&&field(row,"worsening_spent_after",v.spent_after)&&
      field(row,"eligible",s.eligible)&&field(row,"initial_rng_state",s.initial_rng)&&field(row,"final_rng_state",s.final_rng)&&field(row,"rng_draws",s.draws)&&
      field(row,"scan_complete",1)&&field(row,"scan_incomplete",0)&&field(row,"baseline_score",s.baseline)&&field(row,"baseline_ua_score",s.ua)&&
      field(row,"scan_best_score",s.best_score)&&field(row,"scan_best_ua_score",s.best_ua)&&field(row,"scan_best_index",s.best)&&
      field(row,"cooling_step",end.index)&&real(row,"temperature",end.temperature));
    if(s.chosen!=wt::none){const auto& c=s.pairs[s.chosen];CHECK(field(row,"src",c.src)&&field(row,"dst",c.dst)&&field(row,"lca",c.lca)&&field(row,"chosen_score",c.score)&&field(row,"chosen_ua_score",c.ua));}
    for(unsigned role=0;role<2;++role){const bool active=!role||assigned;REQUIRE(next(file,row,"_assignment",assignment_keys));
      CHECK(field(row,"index",i)&&field(row,"id",start+i)&&field(row,"role",role)&&field(row,"attempted",active)&&field(row,"verified",active)&&field(row,"add_attempted",active)&&field(row,"added",active));
      if(active)CHECK(field(row,"score",role?v.score:2)&&field(row,"ua_score",role?v.ua:1)&&field(row,"mutations",role?v.score:2)&&field(row,"alleles",role?v.score:2));
      else CHECK(field(row,"nodes",0)&&field(row,"edges",0)&&field(row,"assignment_ns",0)&&field(row,"add_ns",0));}
  }
  CHECK(!fgets(row,sizeof row,file)&&!ferror(file));
}
void science(const char* path,const graph& source,uint64_t start,size_t count,uint64_t bound,uint64_t budget,
             uint64_t milli,uint64_t ppm,storage_backend backing,uint32_t workers,bool full=false){
  radius_spr_walk_options o{3,64,bound,2718,1,budget};o.selection=radius_spr_walk_selection::random_weighted;
  o.initial_temperature=double(milli)/1000.0;o.cooling_rate=double(ppm)/1000000.0;expected p{};REQUIRE(p.initialize(source,start,count,o));
  if(count==1&&bound==3&&milli==1443){CHECK(p.all.nodes==13&&p.all.edges==16&&p.all.mutations()==4&&p.all.inputs==3&&p.all.source_nodes==31&&p.all.source_edges==28);
    if(start==12&&ppm==1000000){constexpr uint64_t indices[]{16,19,18};for(unsigned k=0;k<3;++k)CHECK(p.steps[k][0].value.scan.chosen==indices[k]);
      CHECK(p.trees[0].slots==125&&p.trees[0].edge_slots==405&&!p.spent[0]&&p.draws[0]==3&&p.cooling[0]==3);}
    if(start==9&&!ppm){constexpr uint64_t indices[]{13,12,1};for(unsigned k=0;k<3;++k)CHECK(p.steps[k][0].value.scan.chosen==indices[k]);
      CHECK(p.trees[0].slots==131&&p.trees[0].edge_slots==422&&p.spent[0]==1&&p.draws[0]==1&&p.cooling[0]==3);}}
  if(!milli&&start==12){const auto& s=p.steps[0][0].value.scan;CHECK(s.chosen==5&&s.pairs[s.chosen].src==3&&s.pairs[s.chosen].dst==4&&!s.draws);}
  auto options=larch3_test::options(backing,workers);memory_budget main{64*cp::mib},native_main{64*cp::mib},parse{16*cp::mib},scratch{16*cp::mib};error e{};
  {
    larch3::workspace w{main,options},native{native_main,options};larch3::merger_handle h{},nh{};REQUIRE(open(w,path,h,e)&&open(native,path,nh,e));
    larch3::object_handle prior{},out{},native_out{},held[15]{};larch3::resident_merger_prepared_publish_report publication{};
    REQUIRE(w.publish_merger_prepared("before",h,prior,publication,e));const auto* before=w.graph_view(prior,e);REQUIRE(before);fitch_test::frozen immutable{*before};
    if(full)for(unsigned i=0;i<15;++i){char name[32]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e));}
    const auto objects=w.object_count(),reserved=w.reserved_bytes();
    char command[1200]{};snprintf(command,sizeof command,
      "const s=1978;const m=2719;const first=%llu;const width=%zu;const r=3;const c=64;const n=%llu;const t=1;const b=%llu;const temp=%llu;const cool=%llu;"
      "merger_walk_weighted(builder,s+1,m-1,first+(1-1),width*(2-1),r+0,c*1,anneal(n+0,t-0,b+0,temp*(1+0),cool+0));",
      (unsigned long long)start,count,(unsigned long long)bound,(unsigned long long)budget,(unsigned long long)milli,(unsigned long long)ppm);
    larch3::command_frontend front{parse};larch3::dispatch_result result{};REQUIRE(ready(front,command,workers,e));
    larch3::resident_merger_walk_report control{};REQUIRE(native.walk_merger(nh,1979,start,count,o,control,e));
    CHECK(control.operation.selection==radius_spr_walk_selection::random_weighted&&control.operation.initial_temperature==o.initial_temperature&&
      control.operation.cooling_rate==o.cooling_rate&&control.merge.graphs_added==p.all.inputs&&control.status.nodes==p.all.nodes&&control.status.edges==p.all.edges);
    FILE* stream=tmpfile();REQUIRE(stream&&front.dispatch(w,stream,result,e));
    CHECK(result.committed_commands==1&&w.object_count()==objects&&w.reserved_bytes()==reserved&&immutable.unchanged(*before));
    response(stream,p,start,count,o,workers,reserved+options.output_bytes+options.controller_bytes+count*(options.working_bytes+options.output_bytes),control);fclose(stream);
    larch3::merger_stats once{},again{};REQUIRE(w.inspect_merger(h,once,e));const auto history=observe(main);
    REQUIRE(front.refine(workers,e)==larch3::parse_status::ready&&front.dispatch(w,nullptr,result,e)&&w.inspect_merger(h,again,e));
    CHECK(result.committed_commands==1&&same(once,again)&&same(history,observe(main)));
    if(full)REQUIRE(w.drop_graph(held[0],e));REQUIRE(w.publish_merger_prepared("after",h,out,publication,e));
    CHECK(publication.common.merge.graphs_added==p.all.inputs);const auto* output=w.graph_view(out,e);REQUIRE(output);fitch_test::frozen survivor{*output};
    REQUIRE(native.publish_merger_prepared("typed",nh,native_out,publication,e));const auto* typed=native.graph_view(native_out,e);REQUIRE(typed);
    if(full)for(unsigned i=1;i<15;++i)REQUIRE(w.drop_graph(held[i],e));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e)&&native.retire_merger(nh,retired,e));
    CHECK(survivor.unchanged(*output)&&immutable.unchanged(*before)&&p.all.matches(*output)&&p.all.matches(*typed)&&
      validate_semantics(*output,{.memory=&scratch},e)&&validate_semantics(*typed,{.memory=&scratch},e));w.clear();native.clear();
  }
  CHECK(!main.current()&&!native_main.current()&&!parse.current());
}
void failures_and_once(const char* path,unsigned kind){
  auto options=larch3_test::options(storage_backend::chain,1);if(kind==1)options.controller_bytes=1;if(kind==2)options.max_nodes=10;if(kind==4)options.max_nodes=12;
  memory_budget main{64*cp::mib},parse{16*cp::mib};error e{};
  {
    larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::merger_stats before{},after{},again{};REQUIRE(w.inspect_merger(h,before,e));const auto initial=observe(main);
    const char* command=kind==0?"merger_walk_weighted(missing,1979,2718,9,1,3,64,anneal(3,1,1,1443,0));merger_retire(builder);":
      kind==3?"merger_walk_weighted(builder,1979,2718,9,1,3,44,anneal(3,1,1,1443,0));merger_retire(builder);":
      "merger_walk_weighted(builder,1979,2718,9,1,3,64,anneal(3,1,1,1443,0));merger_retire(builder);";
    larch3::command_frontend front{parse};larch3::dispatch_result result{};REQUIRE(ready(front,command,1,e));
    const auto committed=uint64_t(kind>=2);CHECK(!front.dispatch(w,nullptr,result,e)&&result.committed_commands==committed);const auto code=e.code;const auto offset=e.offset;
    REQUIRE(w.inspect_merger(h,after,e));if(!kind)CHECK(same(before,after)&&same(initial,observe(main)));
    if(kind==1)CHECK(after.phase==larch3::merger_phase::ready&&after.nodes==10&&after.edges==9);
    const auto once=observe(main);CHECK(!front.dispatch(w,nullptr,result,e)&&result.committed_commands==committed&&e.code==code&&e.offset==offset);
    REQUIRE(w.inspect_merger(h,again,e));CHECK(same(after,again)&&same(once,observe(main)));
    larch3::object_handle out{};larch3::resident_merger_publish_report publication{};
    if(kind==2||kind==4)CHECK(after.phase==larch3::merger_phase::failed&&!w.publish_merger("never",h,out,publication,e)&&!out.owner&&
      publication.merge.add_failures==1&&publication.merge.graphs_added==(kind==2?1u:2u)&&publication.merge.add_calls==(kind==2?2u:3u));
    if(kind==3){REQUIRE(w.publish_merger("prefix",h,out,publication,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
      // Final-only ALL-walk barrier: prior baseline is durable, no private
      // accepted intermediate or endpoint from the failing trajectory is added.
      CHECK(publication.merge.graphs_added==2&&!publication.merge.add_failures&&g->nodes.size()==10&&g->edges.size()==9&&g->mutations.size()==2);}
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));w.clear();
  }
  CHECK(!main.current()&&!parse.current());
}
void append_and_io(const char* path,const graph& source,bool broken){
  auto options=larch3_test::options(storage_backend::chain,1);memory_budget main{64*cp::mib},parse{16*cp::mib};error e{};
  {
    larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::command_frontend front{parse};larch3::dispatch_result result{};
    REQUIRE(front.begin(text("const temp=1443;merger_walk_weighted(builder,1979,2718,9,1,3,64,anneal(3,1,1,"),e));
    const auto untouched=observe(main);CHECK(front.refine(1,e)==larch3::parse_status::need_input&&same(untouched,observe(main)));
    REQUIRE(front.append(text(broken?"temp+0,0));merger_retire(builder);":"temp+0,0));"),e));
    CHECK(front.refine(1,e)==larch3::parse_status::ready&&same(untouched,observe(main)));
    if(broken){int pipefd[2]{};REQUIRE(!pipe(pipefd));const auto saved_signal=signal(SIGPIPE,SIG_IGN);REQUIRE(saved_signal!=SIG_ERR);
      REQUIRE(!close(pipefd[0]));FILE* sink=fdopen(pipefd[1],"w");REQUIRE(sink);REQUIRE(!setvbuf(sink,nullptr,_IONBF,0));
      CHECK(!front.dispatch(w,sink,result,e)&&e.code==errc::io&&result.committed_commands==1);fclose(sink);signal(SIGPIPE,saved_signal);
      larch3::merger_stats once{},again{};REQUIRE(w.inspect_merger(h,once,e));const auto history=observe(main);
      CHECK(!front.dispatch(w,nullptr,result,e)&&result.committed_commands==1);REQUIRE(w.inspect_merger(h,again,e));CHECK(same(once,again)&&same(history,observe(main)));
    }else{REQUIRE(front.dispatch(w,nullptr,result,e));CHECK(result.committed_commands==1);}
    radius_spr_walk_options o{3,64,3,2718,1,1};o.selection=radius_spr_walk_selection::random_weighted;o.initial_temperature=double(1443)/1000;o.cooling_rate=0;
    expected want{};REQUIRE(want.initialize(source,9,1,o));larch3::object_handle out{};larch3::resident_merger_publish_report publication{};
    REQUIRE(w.publish_merger("survivor",h,out,publication,e));larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(publication.merge.graphs_added==3&&want.all.matches(*g));
    // begin() changes the real environment, not a persistent name dictionary.
    REQUIRE(front.begin(text("merger_walk_weighted(builder,1979,2718,9,1,3,64,anneal(3,1,1,temp,0));"),e));
    const auto history=observe(main);CHECK(front.refine(1,e)==larch3::parse_status::invalid&&same(history,observe(main)));
    REQUIRE(ready(front,"const temp=0;merger_walk_weighted(builder,1979,2718,9,1,3,64,anneal(3,1,1,temp,1000000));",1,e));
    CHECK(same(history,observe(main)));w.clear();
  }
  CHECK(!main.current()&&!parse.current());
}
void old_uniform(const char* path,const graph& source){
  auto options=larch3_test::options(storage_backend::chain,1);memory_budget main{64*cp::mib},parse{16*cp::mib};error e{};
  {
    larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::command_frontend front{parse};larch3::dispatch_result result{};
    REQUIRE(ready(front,"merger_walk_budgeted(builder,1979,2718,12,1,3,64,budget(1,1,1));",1,e));FILE* file=tmpfile();REQUIRE(file&&front.dispatch(w,file,result,e));
    REQUIRE(!fflush(file)&&!fseek(file,0,SEEK_SET));char row[8192]{};unsigned rows{},lasts{};
    while(fgets(row,sizeof row,file)){++rows;CHECK(!strstr(row,"temperature=")&&!strstr(row,"cooling_")&&!strstr(row,"selection_mode="));
      if(!strncmp(row,"merger_walk_budgeted_last ",25)){++lasts;CHECK(field(row,"chosen_index",17)&&field(row,"src",5)&&field(row,"dst",7)&&
        field(row,"chosen_score",3)&&field(row,"chosen_ua_score",1)&&field(row,"rng_draws",1));}}
    CHECK(!ferror(file)&&rows==5&&lasts==1&&result.committed_commands==1);fclose(file);
    expected want{};REQUIRE(want.initialize(source,12,1,{3,64,1,2718,1,1}));CHECK(want.all.nodes==14&&want.all.edges==19&&want.all.mutations()==5);
    larch3::object_handle out{};larch3::resident_merger_publish_report publication{};REQUIRE(w.publish_merger("uniform",h,out,publication,e));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(want.all.matches(*g));w.clear();
  }
  CHECK(!main.current()&&!parse.current());
}
} // namespace
int main(){
  char directory[]="/tmp/larch3-weighted-command-XXXXXX";if(!mkdtemp(directory))return 1;
  char paths[2][256]{};for(unsigned i=0;i<2;++i)snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);
  memory_budget memory{32*cp::mib},writer{8*cp::mib};graph source[2]{};error e{};
  if(!budgeted_command_test::source(source[0],{.memory=&memory},e)||!budgeted_command_test::source(source[1],{.memory=&memory},e,true))return 1;
  for(unsigned i=0;i<2;++i)if(!save_native(source[i],paths[i],writer,e))return 1;
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};
  for(auto backing:backings){const uint32_t workers=backing==storage_backend::chain?1:4;
    science(paths[0],source[0],12,1,3,1,1443,1000000,backing,workers);
    science(paths[0],source[0],9,1,3,1,1443,0,backing,workers);
    science(paths[0],source[0],9,2,1,1,1443,1000000,backing,workers);
    science(paths[0],source[0],12,1,1,1,0,1000000,backing,workers);
    science(paths[0],source[0],4,1,1,0,1443,1000000,backing,workers);}
  science(paths[0],source[0],9,1,3,1,1443,0,storage_backend::cdra,4,true);
  for(unsigned kind=0;kind<5;++kind)failures_and_once(paths[kind==2],kind);
  append_and_io(paths[0],source[0],false);append_and_io(paths[0],source[0],true);old_uniform(paths[0],source[0]);
  for(const auto& path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("weighted command fixedpoint, independent CDF and typed science/ownership passed");
  return failures?1:0;
}
