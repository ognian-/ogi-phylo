#include "collect_all_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace ac=all_collect_test;
namespace ct=collect_test;
namespace {
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"ALL rounds command assertion at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
#define REQUIRE(x) do{if(!(x)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* p){return {reinterpret_cast<const uint8_t*>(p),strlen(p)};}
bool ready(larch3::command_frontend& f,const char* p,uint32_t workers,error& e){return f.begin(text(p),e)&&f.refine(workers,e)==larch3::parse_status::ready;}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same(const larch3::merger_stats& a,const larch3::merger_stats& b){return a.phase==b.phase&&a.nodes==b.nodes&&a.edges==b.edges&&
  a.problem==b.problem&&a.retained.dirty==b.retained.dirty&&a.retained.intent_count==b.retained.intent_count&&
  a.merger.current_bytes==b.merger.current_bytes&&a.merger.peak_bytes==b.merger.peak_bytes&&
  a.merger.allocations==b.merger.allocations&&a.merger.tracked_copy_bytes==b.merger.tracked_copy_bytes;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){
  larch3::object_handle source{};larch3::resident_merger_begin_report b{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,b,e)&&w.drop_graph(source,e);
}
// Independent manual25-role input, not an optimizer output or warm-up.
bool optimal_source(graph& g,memory_budget& memory,error& e){
  const auto p=ac::prefix(6);if(!g.initialize({.nodes=25,.edges=46,.mutations=28,.alleles=28,.strings=16,.samples=5},{.memory=&memory},e))return false;
  memcpy(&g.strings[0],"AAAref",6);memcpy(&g.strings[8],"abcde",5);g.reference_sequence={0,3};g.reference_id={3,3};
  for(unsigned i=0;i<5;++i)g.samples[i]={8+i,1};
  for(unsigned n=0;n<25;++n){auto& a=g.nodes[n];a.source_id=int64_t(9900+37*n);if(ac::roles[n].name){const uint64_t i=ac::roles[n].name-'a';
      a.samples_begin=i;a.sample_count=1;a.compat_sample_present=true;a.compat_sample=g.samples[i];}}
  uint64_t at{};for(unsigned i=0;i<46;++i){const auto& a=p.edges[i];uint64_t clade{};
    for(auto part:ac::roles[a.parent].parts)if(part&&ac::less(part,ac::mask(a.child)))++clade;
    auto& edge=g.edges[i];edge={.source_id=int64_t(17000+19*i),.parent=a.parent,.child=a.child,.clade=clade,.mutation_begin=at,.weight=a.weight};
    for(unsigned s=0;s<3;++s){const auto parent=ac::roles[a.parent].states[s],child=ac::roles[a.child].states[s];if(parent==child)continue;
      g.mutations[at]={.position=int32_t(s+1),.parent=parent,.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};
      g.alleles[at++]=child;++edge.mutation_count;}}
  return at==28&&finalize_graph(g,{.memory=&memory},e);
}
struct expected{
  uint64_t count,limit,patience,rounds,baselines,alternatives,inputs,nodes,edges,idle,objective;
  bool optimal,stopped,first_last;
  expected(size_t c,uint64_t l,uint64_t p,bool best):count(c),limit(l),patience(p),optimal(best){
    const auto stop=best?p+1:p+2;rounds=l<stop?l:stop;stopped=l>=stop;first_last=!best&&rounds==1;
    baselines=rounds*c;alternatives=best?0:6*c;inputs=1+baselines+alternatives;
    nodes=(best?25:11)+10*(inputs-1);edges=(best?46:12)+9*(inputs-1);
    idle=best?rounds-1:rounds>1?rounds-2:0;objective=first_last?5:2;
  }
};
bool number(const char* row,const char* key,uint64_t& value){char needle[96]{};snprintf(needle,sizeof needle," %s=",key);
  const auto* p=strstr(row,needle);if(!p)return false;p+=strlen(needle);char* end{};value=strtoull(p,&end,10);
  return end>p&&(*end==' '||*end=='\n'||!*end);}
bool field(const char* row,const char* key,uint64_t value){uint64_t actual{};return number(row,key,actual)&&actual==value;}
bool keys(const char* row,const char* names){uint64_t actual{},expected{};for(const auto* p=row;*p;++p)actual+=*p=='=';
  const char* previous=row;for(const auto* p=names;*p;){const auto* end=strchr(p,' ');const auto size=end?size_t(end-p):strlen(p);
    if(!size||size>90)return false;char name[96]{};name[0]=' ';memcpy(name+1,p,size);name[size+1]='=';
    const auto* at=strstr(row,name);if(!at||at<previous||strstr(at+strlen(name),name))return false;previous=at;++expected;if(!end)break;p=end+1;}
  return actual==expected;}
constexpr const char* summary_keys=
  "builder_generation sample_seed start count radius pair_cap max_rounds patience attempted completed cancelled problem problem_offset attempted_rounds completed_rounds objective_observed observed_pre_round_objective best_observed_objective idle_rounds patience_triggered round_limit_reached public_add_attempts baseline_added alternatives_added replay_batches_attempted replay_batches_verified replay_batches_completed reserved_bytes caller_report_bytes total_ns rounds_ns temporary_allocations temporary_copy_bytes last_report_present before_phase before_nodes before_edges after_phase after_nodes after_edges after_dirty after_intent_count after_problem after_problem_offset cumulative_graphs_added cumulative_source_nodes cumulative_source_edges cumulative_duplicate_nodes cumulative_duplicate_edges cumulative_add_calls cumulative_add_failures cumulative_merge_current_bytes cumulative_merge_peak_bytes";
constexpr const char* trace_keys="round start attempted completed cancelled problem problem_offset objective_observed observed_pre_round_objective best_observed_objective idle_rounds public_add_attempts baseline_added alternatives_added pairs scored_pairs query_count ranked_moves reserved_bytes total_ns temporary_allocations temporary_copy_bytes";
// The following schemas are the UNCHANGED94 suffix for ONE actual LAST call,
// not a second command or a reconstructed full four-round history.
constexpr const char* last_summary_keys=
  "builder_generation sample_seed start count radius pair_cap attempted completed cancelled problem problem_offset total_ns reserved_bytes caller_report_bytes baseline_added alternatives_added replay_batches_attempted replay_batches_verified replay_batches_completed before_phase before_nodes before_edges after_phase after_nodes after_edges after_dirty after_intent_count after_problem after_problem_offset cumulative_graphs_added cumulative_source_nodes cumulative_source_edges cumulative_duplicate_nodes cumulative_duplicate_edges cumulative_add_calls cumulative_add_failures source_current_bytes source_limit_bytes source_peak_bytes source_allocations source_copy_bytes controller_current_bytes controller_limit_bytes controller_peak_bytes controller_allocations controller_copy_bytes cumulative_merge_current_bytes cumulative_merge_peak_bytes initial_source_nodes initial_source_edges initial_source_mutations minimum_mutations";
constexpr const char* phase_keys=
  "max_moves runtime_workers_requested runtime_workers_used prepare_ns source_prepare_ns sampling_ns total_ns search_started search_workers_requested search_workers_used search_submitted search_succeeded search_failed search_cancelled search_reserved_bytes search_total_ns search_source_current_bytes search_controller_current_bytes baseline_started baseline_workers_requested baseline_workers_used baseline_submitted baseline_succeeded baseline_failed baseline_cancelled baseline_reserved_bytes baseline_total_ns baseline_source_current_bytes baseline_controller_current_bytes last_publication_started last_publication_submitted last_publication_succeeded last_publication_failed last_publication_cancelled last_publication_total_ns publication_source_current_bytes publication_controller_current_bytes";
constexpr const char* job_keys=
  "index id initialized status search_status publication_status problem problem_offset native_attempted baseline_scored complete incomplete native_cancelled baseline_score baseline_ua_score pairs invalid_pairs scored_pairs profitable_pairs ties worse query_count selected_moves alternatives_added working_attempted working_trial_started working_trial_committed working_trial_rolled_back working_node_slots working_edge_slots working_current_bytes working_limit_bytes working_peak_bytes working_allocations working_copy_bytes assigned_current_bytes assigned_limit_bytes assigned_peak_bytes assigned_allocations assigned_copy_bytes last_reassignment_score last_reassignment_ua_score last_validation_score last_validation_ua_score prepare_ns search_ns last_publication_ns native_total_ns";
constexpr const char* baseline_keys="index id attempted verified add_attempted added status problem problem_offset nodes edges mutations alleles compact_mutations score ua_score assignment_ns add_ns";
constexpr const char* last_keys="ordinal eligible added assignment_started assignment_workers_requested assignment_workers_used assignment_submitted assignment_succeeded assignment_failed assignment_cancelled assignment_reserved_bytes assignment_total_ns source_current_bytes controller_current_bytes";
constexpr const char* move_keys="ordinal index id eligible begun rolled_back candidate_index src dst lca selected_score selected_ua_score problem problem_offset begin_ns rollback_ns assignment_attempted verified add_attempted added assignment_status assignment_problem assignment_problem_offset nodes edges mutations alleles compact_mutations score ua_score assignment_ns add_ns";
bool next(FILE* file,char (&row)[8192],const char* tag,const char* names){char actual[96]{},builder[64]{};
  return fgets(row,sizeof row,file)&&strchr(row,'\n')&&sscanf(row,"%95s %63s",actual,builder)==2&&
    !strcmp(actual,tag)&&!strcmp(builder,"builder")&&keys(row,names);}
void response(FILE* file,const expected& p,uint32_t workers,uint64_t reservation){
  REQUIRE(!fflush(file)&&!fseek(file,0,SEEK_SET));char row[8192]{};
  REQUIRE(next(file,row,"merger_collect_all_rounds",summary_keys));uint64_t alloc{},copies{},duration{},total{};
  REQUIRE(number(row,"temporary_allocations",alloc)&&number(row,"temporary_copy_bytes",copies)&&number(row,"rounds_ns",duration)&&number(row,"total_ns",total));
  CHECK(field(row,"sample_seed",1979)&&field(row,"start",12)&&field(row,"count",p.count)&&field(row,"radius",3)&&field(row,"pair_cap",28)&&
    field(row,"max_rounds",p.limit)&&field(row,"patience",p.patience)&&field(row,"attempted",1)&&field(row,"completed",1)&&field(row,"cancelled",0)&&
    field(row,"problem",0)&&field(row,"attempted_rounds",p.rounds)&&field(row,"completed_rounds",p.rounds)&&field(row,"objective_observed",1)&&
    field(row,"observed_pre_round_objective",p.objective)&&field(row,"best_observed_objective",p.objective)&&field(row,"idle_rounds",p.idle)&&
    field(row,"patience_triggered",p.stopped)&&field(row,"round_limit_reached",!p.stopped)&&field(row,"public_add_attempts",p.baselines+p.alternatives)&&
    field(row,"baseline_added",p.baselines)&&field(row,"alternatives_added",p.alternatives)&&field(row,"replay_batches_attempted",p.optimal?0:6)&&
    field(row,"replay_batches_verified",p.optimal?0:6)&&field(row,"replay_batches_completed",p.optimal?0:6)&&field(row,"reserved_bytes",reservation)&&
    field(row,"caller_report_bytes",sizeof(larch3::resident_merger_collect_rounds_report))&&field(row,"last_report_present",1)&&
    field(row,"before_nodes",p.optimal?25:11)&&field(row,"before_edges",p.optimal?46:12)&&field(row,"after_nodes",25)&&field(row,"after_edges",46)&&
    field(row,"after_dirty",0)&&field(row,"after_problem",0)&&field(row,"cumulative_graphs_added",p.inputs)&&field(row,"cumulative_source_nodes",p.nodes)&&
    field(row,"cumulative_source_edges",p.edges)&&field(row,"cumulative_duplicate_nodes",p.nodes-p.inputs-24)&&field(row,"cumulative_duplicate_edges",p.edges-46)&&
    field(row,"cumulative_add_calls",p.inputs)&&field(row,"cumulative_add_failures",0)&&total>=duration);
  uint64_t alloc_sum{},copy_sum{},time_sum{},last_alloc{},last_copy{};
  for(uint64_t k=0;k<p.rounds;++k){REQUIRE(next(file,row,"merger_collect_all_round",trace_keys));const bool first=!p.optimal&&!k;uint64_t a{},b{},ns{};
    REQUIRE(number(row,"temporary_allocations",a)&&number(row,"temporary_copy_bytes",b)&&number(row,"total_ns",ns));alloc_sum+=a;copy_sum+=b;time_sum+=ns;
    if(k+1==p.rounds){last_alloc=a;last_copy=b;}
    CHECK(field(row,"round",k)&&field(row,"start",12+k*p.count)&&field(row,"attempted",1)&&field(row,"completed",1)&&field(row,"cancelled",0)&&
      field(row,"problem",0)&&field(row,"objective_observed",1)&&field(row,"observed_pre_round_objective",first?5:2)&&field(row,"best_observed_objective",first?5:2)&&
      field(row,"idle_rounds",p.optimal?k:k?k-1:0)&&field(row,"public_add_attempts",p.count+(first?6*p.count:0))&&field(row,"baseline_added",p.count)&&
      field(row,"alternatives_added",first?6*p.count:0)&&field(row,"pairs",28*p.count)&&field(row,"scored_pairs",20*p.count)&&
      field(row,"query_count",21*p.count)&&field(row,"ranked_moves",first?6*p.count:0)&&field(row,"reserved_bytes",reservation));}
  CHECK(alloc_sum==alloc&&copy_sum==copies&&time_sum==duration);
  REQUIRE(next(file,row,"merger_collect_all",last_summary_keys));const uint64_t start=12+(p.rounds-1)*p.count,used=workers<p.count?workers:p.count;
  uint64_t a{},b{},last_alloc_sum{},last_copy_sum{};
  REQUIRE(number(row,"source_allocations",a)&&number(row,"controller_allocations",b));last_alloc_sum=a+b;
  REQUIRE(number(row,"source_copy_bytes",a)&&number(row,"controller_copy_bytes",b));last_copy_sum=a+b;
  CHECK(field(row,"sample_seed",1979)&&field(row,"start",start)&&field(row,"count",p.count)&&field(row,"completed",1)&&
    field(row,"caller_report_bytes",sizeof(larch3::resident_merger_collect_all_report))&&field(row,"baseline_added",p.count)&&
    field(row,"alternatives_added",p.first_last?6*p.count:0)&&field(row,"minimum_mutations",p.first_last?5:2)&&
    field(row,"cumulative_graphs_added",p.inputs)&&field(row,"cumulative_source_nodes",p.nodes)&&field(row,"cumulative_source_edges",p.edges)&&
    field(row,"source_current_bytes",0)&&field(row,"controller_current_bytes",0)&&field(row,"reserved_bytes",reservation));
  REQUIRE(next(file,row,"merger_collect_all_phase",phase_keys));uint64_t sc{},cc{},admission{};
  REQUIRE(number(row,"search_source_current_bytes",sc)&&number(row,"search_controller_current_bytes",cc)&&number(row,"search_reserved_bytes",admission));
  CHECK(field(row,"max_moves",0)&&field(row,"runtime_workers_requested",workers)&&field(row,"runtime_workers_used",workers)&&
    field(row,"search_workers_used",used)&&field(row,"search_succeeded",p.count)&&field(row,"search_submitted",p.count)&&
    field(row,"last_publication_started",p.first_last)&&field(row,"last_publication_submitted",p.first_last?p.count:0)&&
    field(row,"last_publication_succeeded",p.first_last?p.count:0)&&sc&&cc&&admission==sc+cc+p.count*40*ac::mib);
  for(uint64_t i=0;i<p.count;++i){REQUIRE(next(file,row,"merger_collect_all_job",job_keys));
    REQUIRE(number(row,"working_allocations",a)&&number(row,"assigned_allocations",b));last_alloc_sum+=a+b;
    REQUIRE(number(row,"working_copy_bytes",a)&&number(row,"assigned_copy_bytes",b));last_copy_sum+=a+b;
    CHECK(field(row,"index",i)&&field(row,"id",start+i)&&field(row,"initialized",1)&&field(row,"complete",1)&&field(row,"incomplete",0)&&
      field(row,"baseline_score",p.first_last?4:2)&&field(row,"baseline_ua_score",0)&&field(row,"pairs",28)&&field(row,"invalid_pairs",8)&&
      field(row,"scored_pairs",20)&&field(row,"query_count",21)&&field(row,"selected_moves",p.first_last?6:0)&&
      field(row,"alternatives_added",p.first_last?6:0)&&field(row,"working_trial_committed",0)&&field(row,"working_trial_rolled_back",p.first_last?26:20)&&
      field(row,"working_node_slots",p.first_last?36:30)&&field(row,"working_edge_slots",p.first_last?113:89)&&
      field(row,"working_current_bytes",0)&&field(row,"assigned_current_bytes",0)&&field(row,"working_limit_bytes",8*ac::mib)&&field(row,"assigned_limit_bytes",32*ac::mib));}
  CHECK(last_alloc_sum==last_alloc&&last_copy_sum==last_copy);
  for(uint64_t i=0;i<p.count;++i){REQUIRE(next(file,row,"merger_collect_all_baseline",baseline_keys));
    CHECK(field(row,"index",i)&&field(row,"id",start+i)&&field(row,"attempted",1)&&field(row,"verified",1)&&field(row,"add_attempted",1)&&field(row,"added",1)&&
      field(row,"score",p.first_last?4:2)&&field(row,"ua_score",0)&&field(row,"compact_mutations",p.first_last?5:2));}
  if(p.first_last){REQUIRE(next(file,row,"merger_collect_all_last",last_keys));CHECK(field(row,"ordinal",5)&&field(row,"eligible",p.count)&&field(row,"added",p.count));
    for(uint64_t i=0;i<p.count;++i){REQUIRE(next(file,row,"merger_collect_all_last_move",move_keys));
      CHECK(field(row,"ordinal",5)&&field(row,"index",i)&&field(row,"id",start+i)&&field(row,"candidate_index",27)&&field(row,"src",9)&&field(row,"dst",4)&&
        field(row,"lca",3)&&field(row,"selected_score",3)&&field(row,"selected_ua_score",0)&&field(row,"begun",1)&&field(row,"rolled_back",1)&&
        field(row,"verified",1)&&field(row,"add_attempted",1)&&field(row,"added",1)&&field(row,"score",3)&&field(row,"compact_mutations",5));}}
  CHECK(!fgets(row,sizeof row,file)&&!ferror(file));
}

void scientific(const char* path,bool optimal,storage_backend backing,uint32_t workers,size_t count,
                uint64_t limit=4,uint64_t patience=1,bool full=false){
  expected want{count,limit,patience,optimal};auto options=larch3_test::options(backing,workers);
  memory_budget main{64*ac::mib},parse{16*ac::mib},scratch{16*ac::mib};error e{};
  {larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::object_handle held[16]{};if(full)for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e));}
    const auto reserved=w.reserved_bytes();const auto objects=w.object_count();char command[768]{};
    snprintf(command,sizeof command,"const seed=1978;const first=11;const width=%zu;const radius=3;const cap=28;const rounds=%llu;const idle=%llu;"
      "merger_collect_all_rounds(builder,seed+1,first+(2-1),width*(2-1),radius+0,cap*1,rounds+0,idle-0);",
      count,(unsigned long long)limit,(unsigned long long)patience);
    larch3::command_frontend front{parse};larch3::dispatch_result result{};REQUIRE(ready(front,command,workers,e));
    FILE* stream=tmpfile();REQUIRE(stream);REQUIRE(front.dispatch(w,stream,result,e));
    CHECK(result.committed_commands==1&&w.object_count()==objects&&w.reserved_bytes()==reserved);
    response(stream,want,workers,reserved+options.output_bytes+options.controller_bytes+count*(options.working_bytes+options.output_bytes));fclose(stream);
    larch3::merger_stats once{},again{};REQUIRE(w.inspect_merger(h,once,e));const auto history=observe(main);
    REQUIRE(front.refine(workers,e)==larch3::parse_status::ready&&front.dispatch(w,nullptr,result,e)&&w.inspect_merger(h,again,e));
    CHECK(result.committed_commands==1&&same(once,again)&&same(history,observe(main)));
    if(full)REQUIRE(w.drop_graph(held[0],e));larch3::object_handle out{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("out",h,out,pub,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    CHECK(pub.common.merge.graphs_added==want.inputs&&pub.common.merge.source_nodes==want.nodes&&
      pub.common.merge.source_edges==want.edges&&pub.common.merge.snapshot_calls==want.rounds+1);
    fitch_test::frozen survivor{*g};if(full)for(unsigned i=1;i<16;++i)REQUIRE(w.drop_graph(held[i],e));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(survivor.unchanged(*g)&&!retired.released.current_bytes);
    CHECK(ac::science(*g,ac::prefix(6))&&validate_semantics(*g,{.memory=&scratch},e));w.clear();}
  CHECK(!main.current()&&!parse.current());
}
void failed_effects(const char* path,unsigned kind){
  auto options=larch3_test::options(storage_backend::cdra,4);if(kind==1)options.controller_bytes=1;if(kind==3)options.max_nodes=14;
  memory_budget main{64*ac::mib},parse{16*ac::mib};error e{};
  {larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen frozen{*old};
    larch3::merger_stats before{},after{},again{};REQUIRE(w.inspect_merger(h,before,e));const auto initial=observe(main);
    char command[256]{};snprintf(command,sizeof command,"merger_collect_all_rounds(%s,1979,12,2,3,%u,4,1);merger_retire(builder);",
      kind==0?"missing":"builder",kind==2?27u:28u);
    larch3::command_frontend front{parse};larch3::dispatch_result result{};REQUIRE(ready(front,command,4,e));
    CHECK(!front.dispatch(w,nullptr,result,e)&&result.committed_commands==uint64_t(kind>=2));
    const auto code=e.code;const auto offset=e.offset;REQUIRE(w.inspect_merger(h,after,e));const auto history=observe(main);
    if(!kind)CHECK(same(before,after)&&same(initial,history));
    CHECK(!front.dispatch(w,nullptr,result,e)&&result.committed_commands==uint64_t(kind>=2)&&e.code==code&&e.offset==offset);
    REQUIRE(w.inspect_merger(h,again,e));CHECK(same(after,again)&&same(history,observe(main))&&frozen.unchanged(*old));
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report prefix{};
    if(kind==1||kind==2){REQUIRE(w.publish_merger_prepared("prefix",h,out,prefix,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
      CHECK(after.phase==larch3::merger_phase::ready&&prefix.common.merge.graphs_added==(kind==2?3u:1u));
      if(kind==2)CHECK(ac::science(*g,ac::prefix(0)));else CHECK(g->nodes.size()==11&&g->edges.size()==12);}
    if(kind==3)CHECK(after.phase==larch3::merger_phase::failed&&!w.publish_merger_prepared("never",h,out,prefix,e)&&!out.owner&&
      prefix.common.merge.graphs_added==3&&prefix.common.merge.add_calls==4&&prefix.common.merge.add_failures==1);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(frozen.unchanged(*old));w.clear();}
  CHECK(!main.current()&&!parse.current());
}
void syntax_guards(const char* path){
  auto options=larch3_test::options(storage_backend::chain,1);memory_budget main{64*ac::mib},parse{16*ac::mib};error e{};
  {larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h,before,e));const auto history=observe(main);
    const char* commands[]{"merger_collect_all_rounds(builder,0-1,12,1,3,28,4);",
      "merger_collect_all_rounds(builder,0-1,12,1,3,28,4,missing+);",
      "merger_collect_all_rounds(builder,1979,12,0,3,28,4,1);",
      "merger_collect_all_rounds(builder,1979,18446744073709551614,1,3,28,4,1);"};
    const char* messages[]{"expected merger_collect_all_rounds(M,S,I,N,R,C,ROUNDS,PATIENCE)",
      "expected unsigned integer or parenthesized expression","COUNT must be 1..4",
      "START + ROUNDS * COUNT - 1 exceeds uint64 range"};
    larch3::command_frontend front{parse};larch3::dispatch_result result{};
    for(unsigned i=0;i<4;++i){REQUIRE(front.begin(text(commands[i]),e));
      CHECK(front.refine(1,e)==larch3::parse_status::invalid&&!strcmp(e.message,messages[i])&&same(history,observe(main)));
      CHECK(!front.dispatch(w,nullptr,result,e)&&!result.committed_commands);REQUIRE(w.inspect_merger(h,after,e));CHECK(same(before,after));}w.clear();}
  CHECK(!main.current()&&!parse.current());
}
void pending_and_epipe(const char* path){
  auto options=larch3_test::options(storage_backend::chain,1);memory_budget main{64*ac::mib},parse{16*ac::mib};error e{};
  {larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::command_frontend front{parse};larch3::dispatch_result result{};
    REQUIRE(front.begin(text("const patience=1;merger_collect_all_rounds(builder,1979,12,1,3,28,4,"),e));const auto before=observe(main);
    CHECK(front.refine(1,e)==larch3::parse_status::need_input&&same(before,observe(main)));
    REQUIRE(front.append(text("patience);merger_retire(builder);"),e));CHECK(front.refine(1,e)==larch3::parse_status::ready&&same(before,observe(main)));
    int descriptors[2]{};REQUIRE(!pipe(descriptors));const auto previous=signal(SIGPIPE,SIG_IGN);REQUIRE(previous!=SIG_ERR);
    REQUIRE(!close(descriptors[0]));FILE* sink=fdopen(descriptors[1],"w");REQUIRE(sink);REQUIRE(!setvbuf(sink,nullptr,_IONBF,0));
    CHECK(!front.dispatch(w,sink,result,e)&&e.code==errc::io&&result.committed_commands==1);fclose(sink);signal(SIGPIPE,previous);
    larch3::merger_stats once{},again{};REQUIRE(w.inspect_merger(h,once,e));const auto history=observe(main);
    CHECK(!front.dispatch(w,nullptr,result,e)&&result.committed_commands==1);REQUIRE(w.inspect_merger(h,again,e));
    CHECK(same(once,again)&&same(history,observe(main)));
    // EPIPE follows THREE successful rounds, but this is still ONE command.
    // It is not an invented native failure after an earlier successful round.
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("survivor",h,out,pub,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    CHECK(pub.common.merge.graphs_added==10&&pub.common.merge.source_nodes==101&&pub.common.merge.source_edges==93);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(ac::science(*g,ac::prefix(6)));
    REQUIRE(front.begin(text("merger_collect_all_rounds(builder,1979,12,1,3,28,4,patience);"),e));
    CHECK(front.refine(1,e)==larch3::parse_status::invalid);w.clear();}
  CHECK(!main.current()&&!parse.current());
}
} // namespace
int main(){
  char directory[]="/tmp/larch3-rounds-command-XXXXXX";if(!mkdtemp(directory))return 1;char raw[256]{},optimal[256]{};
  snprintf(raw,sizeof raw,"%s/raw.pb",directory);snprintf(optimal,sizeof optimal,"%s/optimal.pb",directory);
  {memory_budget memory{32*ac::mib},writer{8*ac::mib};graph source{},best{};error e{};
    if(!ct::emit(source,{.memory=&memory},e)||!optimal_source(best,memory,e)||!save_native(source,raw,writer,e)||!save_native(best,optimal,writer,e))return 1;}
  scientific(raw,false,storage_backend::chain,1,1);scientific(raw,false,storage_backend::chain,1,3);
  scientific(raw,false,storage_backend::cdra,4,3,4,1,true);scientific(raw,false,storage_backend::chain,1,1,1,1);
  scientific(raw,false,storage_backend::cdra,4,1,3,1);scientific(optimal,true,storage_backend::cdra,4,1);
  for(unsigned kind=0;kind<4;++kind)failed_effects(raw,kind);syntax_guards(raw);pending_and_epipe(raw);
  CHECK(!unlink(raw)&&!unlink(optimal)&&!rmdir(directory));
  if(!failures)puts("ALL round command pre-objectives, bounded wire, physical effects and sticky once semantics passed");
  return failures?1:0;
}
