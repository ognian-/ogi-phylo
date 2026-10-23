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
void check(bool good,int line){if(!good){fprintf(stderr,"ALL command assertion at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
#define REQUIRE(x) do{if(!(x)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* p){return {reinterpret_cast<const uint8_t*>(p),strlen(p)};}
bool ready(larch3::command_frontend& f,const char* p,uint32_t workers,error& e){
  return f.begin(text(p),e)&&f.refine(workers,e)==larch3::parse_status::ready;
}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same(const larch3::merger_stats& a,const larch3::merger_stats& b){return a.phase==b.phase&&a.nodes==b.nodes&&a.edges==b.edges&&
  a.problem==b.problem&&a.problem_offset==b.problem_offset&&a.retained.dirty==b.retained.dirty&&a.retained.intent_count==b.retained.intent_count&&
  a.merger.current_bytes==b.merger.current_bytes&&a.merger.peak_bytes==b.merger.peak_bytes&&
  a.merger.allocations==b.merger.allocations&&a.merger.tracked_copy_bytes==b.merger.tracked_copy_bytes;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){
  larch3::object_handle source{};larch3::resident_merger_begin_report b{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,b,e)&&w.drop_graph(source,e);
}
bool number(const char* row,const char* key,uint64_t& value){char name[96]{};snprintf(name,sizeof name," %s=",key);
  const auto* p=strstr(row,name);if(!p)return false;p+=strlen(name);char* end{};value=strtoull(p,&end,10);
  return end>p&&(*end==' '||*end=='\n'||!*end);
}
bool field(const char* row,const char* key,uint64_t value){uint64_t got{};return number(row,key,got)&&got==value;}
bool keys(const char* row,const char* fields){uint64_t actual{},expected{};for(const auto* p=row;*p;++p)actual+=*p=='=';
  const char* previous=row;for(const auto* p=fields;*p;){const auto* end=strchr(p,' ');const auto size=end?size_t(end-p):strlen(p);
    if(!size||size>90)return false;char name[96]{};name[0]=' ';memcpy(name+1,p,size);name[size+1]='=';
    const auto* at=strstr(row,name);if(!at||at<previous||strstr(at+strlen(name),name))return false;previous=at;++expected;
    if(!end)break;p=end+1;}return actual==expected;
}

// Literal ordered schemas from the frozen copied writer, not count-only
// acceptance or an assumed old rank[4] report. LAST is not a full journal.
constexpr const char* summary_keys=
  "builder_generation sample_seed start count radius pair_cap attempted completed cancelled problem problem_offset total_ns reserved_bytes caller_report_bytes baseline_added alternatives_added replay_batches_attempted replay_batches_verified replay_batches_completed before_phase before_nodes before_edges after_phase after_nodes after_edges after_dirty after_intent_count after_problem after_problem_offset cumulative_graphs_added cumulative_source_nodes cumulative_source_edges cumulative_duplicate_nodes cumulative_duplicate_edges cumulative_add_calls cumulative_add_failures source_current_bytes source_limit_bytes source_peak_bytes source_allocations source_copy_bytes controller_current_bytes controller_limit_bytes controller_peak_bytes controller_allocations controller_copy_bytes cumulative_merge_current_bytes cumulative_merge_peak_bytes initial_source_nodes initial_source_edges initial_source_mutations minimum_mutations";
constexpr const char* phase_keys=
  "max_moves runtime_workers_requested runtime_workers_used prepare_ns source_prepare_ns sampling_ns total_ns search_started search_workers_requested search_workers_used search_submitted search_succeeded search_failed search_cancelled search_reserved_bytes search_total_ns search_source_current_bytes search_controller_current_bytes baseline_started baseline_workers_requested baseline_workers_used baseline_submitted baseline_succeeded baseline_failed baseline_cancelled baseline_reserved_bytes baseline_total_ns baseline_source_current_bytes baseline_controller_current_bytes last_publication_started last_publication_submitted last_publication_succeeded last_publication_failed last_publication_cancelled last_publication_total_ns publication_source_current_bytes publication_controller_current_bytes";
constexpr const char* job_keys=
  "index id initialized status search_status publication_status problem problem_offset native_attempted baseline_scored complete incomplete native_cancelled baseline_score baseline_ua_score pairs invalid_pairs scored_pairs profitable_pairs ties worse query_count selected_moves alternatives_added working_attempted working_trial_started working_trial_committed working_trial_rolled_back working_node_slots working_edge_slots working_current_bytes working_limit_bytes working_peak_bytes working_allocations working_copy_bytes assigned_current_bytes assigned_limit_bytes assigned_peak_bytes assigned_allocations assigned_copy_bytes last_reassignment_score last_reassignment_ua_score last_validation_score last_validation_ua_score prepare_ns search_ns last_publication_ns native_total_ns";
constexpr const char* baseline_keys="index id attempted verified add_attempted added status problem problem_offset nodes edges mutations alleles compact_mutations score ua_score assignment_ns add_ns";
constexpr const char* last_keys="ordinal eligible added assignment_started assignment_workers_requested assignment_workers_used assignment_submitted assignment_succeeded assignment_failed assignment_cancelled assignment_reserved_bytes assignment_total_ns source_current_bytes controller_current_bytes";
constexpr const char* move_keys="ordinal index id eligible begun rolled_back candidate_index src dst lca selected_score selected_ua_score problem problem_offset begin_ns rollback_ns assignment_attempted verified add_attempted added assignment_status assignment_problem assignment_problem_offset nodes edges mutations alleles compact_mutations score ua_score assignment_ns add_ns";
bool next(FILE* file,char (&row)[8192],const char* suffix,const char* names){
  char want[96]{},tag[96]{},builder[64]{};snprintf(want,sizeof want,"merger_collect_all%s",suffix);
  return fgets(row,sizeof row,file)&&strchr(row,'\n')&&sscanf(row,"%95s %63s",tag,builder)==2&&
    !strcmp(tag,want)&&!strcmp(builder,"builder")&&keys(row,names);
}
void response(FILE* file,size_t count,uint64_t radius,uint32_t workers,uint64_t reservation){
  REQUIRE(!fflush(file)&&!fseek(file,0,SEEK_SET));char row[8192]{};const bool any=radius==3;
  const uint64_t alternatives=any?6:0,used=workers<count?workers:count;
  const auto want=ac::prefix(any?6:0);const uint64_t inputs=1+count*(1+alternatives),
    source_nodes=11+10*count*(1+alternatives),source_edges=12+9*count*(1+alternatives);
  REQUIRE(next(file,row,"",summary_keys));CHECK(field(row,"sample_seed",1979)&&field(row,"start",12)&&
    field(row,"count",count)&&field(row,"radius",radius)&&field(row,"pair_cap",28)&&field(row,"attempted",1)&&
    field(row,"completed",1)&&field(row,"cancelled",0)&&field(row,"problem",0)&&field(row,"reserved_bytes",reservation)&&
    field(row,"caller_report_bytes",sizeof(larch3::resident_merger_collect_all_report))&&field(row,"baseline_added",count)&&
    field(row,"alternatives_added",count*alternatives)&&field(row,"replay_batches_attempted",alternatives)&&
    field(row,"replay_batches_verified",alternatives)&&field(row,"replay_batches_completed",alternatives)&&
    field(row,"before_nodes",11)&&field(row,"before_edges",12)&&field(row,"after_nodes",want.nodes)&&field(row,"after_edges",want.count)&&
    field(row,"after_dirty",0)&&field(row,"after_intent_count",0)&&field(row,"after_problem",0)&&
    field(row,"cumulative_graphs_added",inputs)&&field(row,"cumulative_source_nodes",source_nodes)&&field(row,"cumulative_source_edges",source_edges)&&
    field(row,"cumulative_duplicate_nodes",source_nodes-inputs-(want.nodes-1))&&field(row,"cumulative_duplicate_edges",source_edges-want.count)&&
    field(row,"cumulative_add_calls",inputs)&&field(row,"cumulative_add_failures",0)&&field(row,"source_current_bytes",0)&&
    field(row,"source_limit_bytes",32*ac::mib)&&field(row,"controller_current_bytes",0)&&field(row,"controller_limit_bytes",64*ac::mib)&&
    field(row,"initial_source_nodes",11)&&field(row,"initial_source_edges",12)&&field(row,"initial_source_mutations",11)&&field(row,"minimum_mutations",5));
  REQUIRE(next(file,row,"_phase",phase_keys));uint64_t source{},control{},admission{};
  REQUIRE(number(row,"search_source_current_bytes",source)&&number(row,"search_controller_current_bytes",control)&&
          number(row,"search_reserved_bytes",admission));
  // The prepared pool keeps all requested workers; only each active joined
  // batch clamps workers_used to COUNT.
  CHECK(field(row,"max_moves",0)&&field(row,"runtime_workers_requested",workers)&&field(row,"runtime_workers_used",workers)&&
    field(row,"search_started",1)&&field(row,"search_workers_requested",workers)&&field(row,"search_workers_used",used)&&
    field(row,"search_submitted",count)&&field(row,"search_succeeded",count)&&field(row,"search_failed",0)&&field(row,"search_cancelled",0)&&
    source&&control&&admission==source+control+count*40*ac::mib&&field(row,"baseline_started",1)&&
    field(row,"baseline_workers_used",used)&&field(row,"baseline_submitted",count)&&field(row,"baseline_succeeded",count)&&
    field(row,"baseline_source_current_bytes",source)&&field(row,"last_publication_started",any)&&
    field(row,"last_publication_submitted",any?count:0)&&field(row,"last_publication_succeeded",any?count:0)&&
    field(row,"publication_source_current_bytes",any?source:0));
  for(size_t i=0;i<count;++i){REQUIRE(next(file,row,"_job",job_keys));
    CHECK(field(row,"index",i)&&field(row,"id",12+i)&&field(row,"initialized",1)&&field(row,"native_attempted",1)&&
      field(row,"baseline_scored",1)&&field(row,"complete",1)&&field(row,"incomplete",0)&&field(row,"native_cancelled",0)&&
      field(row,"baseline_score",4)&&field(row,"baseline_ua_score",0)&&field(row,"pairs",any?28:8)&&field(row,"invalid_pairs",8)&&
      field(row,"scored_pairs",any?20:0)&&field(row,"profitable_pairs",alternatives)&&field(row,"ties",any?14:0)&&field(row,"worse",0)&&
      field(row,"query_count",any?21:1)&&field(row,"selected_moves",alternatives)&&field(row,"alternatives_added",alternatives)&&
      field(row,"working_trial_started",any?26:0)&&field(row,"working_trial_committed",0)&&field(row,"working_trial_rolled_back",any?26:0)&&
      field(row,"working_node_slots",any?36:10)&&field(row,"working_edge_slots",any?113:9)&&field(row,"working_current_bytes",0)&&
      field(row,"working_limit_bytes",8*ac::mib)&&field(row,"assigned_current_bytes",0)&&field(row,"assigned_limit_bytes",32*ac::mib)&&
      field(row,"last_reassignment_score",any?3:0)&&field(row,"last_reassignment_ua_score",0)&&
      field(row,"last_validation_score",any?3:0)&&field(row,"last_validation_ua_score",0));}
  for(size_t i=0;i<count;++i){REQUIRE(next(file,row,"_baseline",baseline_keys));
    CHECK(field(row,"index",i)&&field(row,"id",12+i)&&field(row,"attempted",1)&&field(row,"verified",1)&&field(row,"add_attempted",1)&&
      field(row,"added",1)&&field(row,"nodes",10)&&field(row,"edges",9)&&field(row,"mutations",4)&&field(row,"alleles",4)&&
      field(row,"compact_mutations",5)&&field(row,"score",4)&&field(row,"ua_score",0));}
  if(any){REQUIRE(next(file,row,"_last",last_keys));uint64_t sc{},cc{},reserved{};
    REQUIRE(number(row,"source_current_bytes",sc)&&number(row,"controller_current_bytes",cc)&&number(row,"assignment_reserved_bytes",reserved));
    CHECK(field(row,"ordinal",5)&&field(row,"eligible",count)&&field(row,"added",count)&&field(row,"assignment_started",1)&&
      field(row,"assignment_workers_requested",workers)&&field(row,"assignment_workers_used",used)&&field(row,"assignment_submitted",count)&&
      field(row,"assignment_succeeded",count)&&field(row,"assignment_failed",0)&&field(row,"assignment_cancelled",0)&&
      sc==source&&cc&&reserved==sc+cc+count*40*ac::mib);
    for(size_t i=0;i<count;++i){REQUIRE(next(file,row,"_last_move",move_keys));
      CHECK(field(row,"ordinal",5)&&field(row,"index",i)&&field(row,"id",12+i)&&field(row,"eligible",1)&&field(row,"begun",1)&&field(row,"rolled_back",1)&&
        field(row,"candidate_index",ac::order[5].index)&&field(row,"src",ac::order[5].src)&&field(row,"dst",ac::order[5].dst)&&field(row,"lca",ac::order[5].lca)&&
        field(row,"selected_score",3)&&field(row,"selected_ua_score",0)&&field(row,"assignment_attempted",1)&&field(row,"verified",1)&&
        field(row,"add_attempted",1)&&field(row,"added",1)&&field(row,"nodes",10)&&field(row,"edges",9)&&field(row,"mutations",3)&&field(row,"alleles",3)&&
        field(row,"compact_mutations",5)&&field(row,"score",3)&&field(row,"ua_score",0));}}
  // No fabricated skipped LAST row and no historical witness journal.
  CHECK(!fgets(row,sizeof row,file)&&!ferror(file));
}

void scientific(const char* path,storage_backend storage,uint32_t workers,size_t count,uint64_t radius=3){
  auto options=larch3_test::options(storage,workers);
  memory_budget main{64*ac::mib},parse{16*ac::mib},scratch{16*ac::mib};error e{};
  {larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::object_handle prior{},out{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);
    fitch_test::frozen frozen{*old};char command[512]{};
    snprintf(command,sizeof command,"const seed=1978;const first=11;const width=%zu;const radius=%llu;const cap=28;"
      "merger_collect_all(builder,seed+1,first+(2-1),width*(2-1),radius+0,cap*1);",count,(unsigned long long)radius);
    larch3::command_frontend front{parse};larch3::dispatch_result result{};REQUIRE(ready(front,command,workers,e));
    const auto held=w.reserved_bytes(),objects=w.object_count();FILE* stream=tmpfile();REQUIRE(stream);
    REQUIRE(front.dispatch(w,stream,result,e));CHECK(result.committed_commands==1&&w.object_count()==objects&&
      w.reserved_bytes()==held&&frozen.unchanged(*old));
    response(stream,count,radius,workers,held+options.output_bytes+options.controller_bytes+count*(options.working_bytes+options.output_bytes));fclose(stream);
    larch3::merger_stats once{},again{};REQUIRE(w.inspect_merger(h,once,e));const auto history=observe(main);
    REQUIRE(front.refine(workers,e)==larch3::parse_status::ready&&front.dispatch(w,nullptr,result,e)&&w.inspect_merger(h,again,e));
    CHECK(result.committed_commands==1&&same(once,again)&&same(history,observe(main)));
    REQUIRE(w.publish_merger_prepared("out",h,out,pub,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    const auto input_count=1+count*(radius==3?7:1);
    CHECK(pub.common.merge.graphs_added==input_count&&pub.common.merge.snapshot_calls==3&&frozen.unchanged(*old));
    fitch_test::frozen survivor{*g};larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(!retired.released.current_bytes&&frozen.unchanged(*old)&&survivor.unchanged(*g));
    // Dense genome comparison follows the frozen ownership/copy observations.
    CHECK(validate_semantics(*g,{.memory=&scratch},e)&&ac::science(*g,ac::prefix(radius==3?6:0)));w.clear();}
  CHECK(!main.current()&&!parse.current());
}
void old_ranked(const char* path){
  auto options=larch3_test::options(storage_backend::chain,1);memory_budget main{64*ac::mib},parse{16*ac::mib};error e{};
  {larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::command_frontend front{parse};larch3::dispatch_result result{};
    REQUIRE(ready(front,"merger_collect(builder,1979,12,1,3,28,4);",1,e));FILE* stream=tmpfile();REQUIRE(stream);
    REQUIRE(front.dispatch(w,stream,result,e));CHECK(result.committed_commands==1);
    REQUIRE(!fflush(stream)&&!fseek(stream,0,SEEK_SET));char row[8192]{};REQUIRE(fgets(row,sizeof row,stream));
    CHECK(!strncmp(row,"merger_collect builder ",23)&&field(row,"max_moves",4)&&field(row,"alternatives_added",4));fclose(stream);
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report pub{};REQUIRE(w.publish_merger_prepared("ranked",h,out,pub,e));
    const auto* g=w.graph_view(out,e);REQUIRE(g);larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(ct::science(*g,3,4)&&g->nodes.size()==23&&g->edges.size()==41&&g->mutations.size()==25&&
      !ac::science(*g,ac::prefix(6)));w.clear();}
  CHECK(!main.current()&&!parse.current());
}
void failed_effects(const char* path,unsigned kind){
  auto options=larch3_test::options(storage_backend::cdra,4);
  if(kind==1)options.controller_bytes=1;
  if(kind==2)options.max_nodes=14; // Baseline fits; FIRST alternative import is actually attempted/added0.
  if(kind==4)options.max_nodes=19; // Two ordinal prefixes fit; third native import poisons.
  memory_budget main{64*ac::mib},parse{16*ac::mib};error e{};
  {larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen frozen{*old};
    larch3::merger_stats before{},after{},again{};REQUIRE(w.inspect_merger(h,before,e));const auto initial=observe(main);
    char command[256]{};snprintf(command,sizeof command,"merger_collect_all(%s,1979,12,%u,3,%u);merger_retire(builder);",
      kind==0?"missing":"builder",kind==3?2u:1u,kind==3?27u:28u);
    larch3::command_frontend front{parse};larch3::dispatch_result result{};REQUIRE(ready(front,command,4,e));
    CHECK(!front.dispatch(w,nullptr,result,e)&&result.committed_commands==uint64_t(kind>=2));
    const auto code=e.code;const auto offset=e.offset;REQUIRE(w.inspect_merger(h,after,e));const auto history=observe(main);
    if(!kind)CHECK(same(before,after)&&same(initial,history));
    CHECK(!front.dispatch(w,nullptr,result,e)&&result.committed_commands==uint64_t(kind>=2)&&e.code==code&&e.offset==offset);
    REQUIRE(w.inspect_merger(h,again,e));CHECK(same(after,again)&&same(history,observe(main))&&frozen.unchanged(*old));
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report prefix{};
    if(kind==1||kind==3){REQUIRE(w.publish_merger_prepared("prefix",h,out,prefix,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
      CHECK(after.phase==larch3::merger_phase::ready&&prefix.common.merge.graphs_added==(kind==3?3u:1u));
      if(kind==3)CHECK(ac::science(*g,ac::prefix(0)));else CHECK(g->nodes.size()==11&&g->edges.size()==12&&g->mutations.size()==11);}
    if(kind==2||kind==4){CHECK(after.phase==larch3::merger_phase::failed&&!w.publish_merger_prepared("never",h,out,prefix,e)&&!out.owner&&
      prefix.common.merge.graphs_added==(kind==2?2u:4u)&&prefix.common.merge.add_calls==(kind==2?3u:5u)&&prefix.common.merge.add_failures==1);}
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(frozen.unchanged(*old));w.clear();}
  CHECK(!main.current()&&!parse.current());
}
void syntax_guards(const char* path){
  auto options=larch3_test::options(storage_backend::chain,1);memory_budget main{64*ac::mib},parse{16*ac::mib};error e{};
  {larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h,before,e));const auto untouched=observe(main);
    const char* commands[]{"merger_collect_all(builder,0-1,12,1,3);",
      "merger_collect_all(builder,0-1,12,1,3,missing+);",
      "merger_collect_all(builder,1979,12,0,missing,28);",
      "merger_collect_all(builder,1979,12,1,3,18446744073709551615);"};
    const char* messages[]{"expected merger_collect_all(M,SEED,START,COUNT,RADIUS,PAIR_CAP)",
      "expected unsigned integer or parenthesized expression","COUNT must be 1..4",
      "ALL collection history/journal plan exceeds supported range"};
    larch3::command_frontend front{parse};larch3::dispatch_result result{};
    for(unsigned i=0;i<4;++i){REQUIRE(front.begin(text(commands[i]),e));
      CHECK(front.refine(1,e)==larch3::parse_status::invalid&&!strcmp(e.message,messages[i])&&same(untouched,observe(main)));
      CHECK(!front.dispatch(w,nullptr,result,e)&&!result.committed_commands);REQUIRE(w.inspect_merger(h,after,e));CHECK(same(before,after));}
    char name[65]{},command[256]{};memset(name,'m',64);snprintf(command,sizeof command,"merger_collect_all(%s,0-1,12,1,3,28);",name);
    REQUIRE(front.begin(text(command),e));CHECK(front.refine(1,e)==larch3::parse_status::invalid&&
      !strcmp(e.message,"object name exceeds 63 bytes")&&same(untouched,observe(main)));w.clear();}
  CHECK(!main.current()&&!parse.current());
}
void append_and_slots(const char* path){
  auto options=larch3_test::options(storage_backend::cdra,4);memory_budget main{64*ac::mib},parse{16*ac::mib};error e{};
  {larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::command_frontend front{parse};larch3::dispatch_result result{};
    REQUIRE(front.begin(text("const cap=28;merger_collect_all(builder,1979,12,1,3,"),e));const auto before=observe(main);
    CHECK(front.refine(4,e)==larch3::parse_status::need_input&&same(before,observe(main)));
    REQUIRE(front.append(text("cap);"),e));CHECK(front.refine(4,e)==larch3::parse_status::ready&&same(before,observe(main)));
    larch3::object_handle held[16]{};for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e));}
    const auto reserved=w.reserved_bytes();REQUIRE(front.dispatch(w,nullptr,result,e));
    CHECK(result.committed_commands==1&&w.object_count()==16&&w.reserved_bytes()==reserved);
    REQUIRE(front.begin(text("merger_collect_all(builder,1979,12,1,3,cap);"),e));const auto unchanged=observe(main);
    CHECK(front.refine(4,e)==larch3::parse_status::invalid&&same(unchanged,observe(main)));
    REQUIRE(w.drop_graph(held[0],e));larch3::object_handle out{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("survivor",h,out,pub,e));for(unsigned i=1;i<16;++i)REQUIRE(w.drop_graph(held[i],e));
    const auto* g=w.graph_view(out,e);REQUIRE(g);larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(ac::science(*g,ac::prefix(6)));w.clear();}
  CHECK(!main.current()&&!parse.current());
}
void io_failure(const char* path){
  auto options=larch3_test::options(storage_backend::chain,1);memory_budget main{64*ac::mib},parse{16*ac::mib};error e{};
  {larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::command_frontend front{parse};larch3::dispatch_result result{};
    REQUIRE(ready(front,"merger_collect_all(builder,1979,12,1,3,28);merger_retire(builder);",1,e));
    int descriptors[2]{};REQUIRE(!pipe(descriptors));const auto previous=signal(SIGPIPE,SIG_IGN);REQUIRE(previous!=SIG_ERR);
    REQUIRE(!close(descriptors[0]));FILE* sink=fdopen(descriptors[1],"w");REQUIRE(sink);REQUIRE(!setvbuf(sink,nullptr,_IONBF,0));
    CHECK(!front.dispatch(w,sink,result,e)&&e.code==errc::io&&result.committed_commands==1);fclose(sink);signal(SIGPIPE,previous);
    larch3::merger_stats once{},again{};REQUIRE(w.inspect_merger(h,once,e));const auto history=observe(main);
    CHECK(!front.dispatch(w,nullptr,result,e)&&result.committed_commands==1);REQUIRE(w.inspect_merger(h,again,e));
    CHECK(same(once,again)&&same(history,observe(main)));
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report pub{};REQUIRE(w.publish_merger_prepared("survivor",h,out,pub,e));
    const auto* g=w.graph_view(out,e);REQUIRE(g);larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(ac::science(*g,ac::prefix(6))&&pub.common.merge.graphs_added==8);w.clear();}
  CHECK(!main.current()&&!parse.current());
}
} // namespace
int main(){
  char directory[]="/tmp/larch3-all-command-XXXXXX";if(!mkdtemp(directory))return 1;char path[256]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget source_memory{32*ac::mib},writer{8*ac::mib};graph source{};error e{};
    if(!ct::emit(source,{.memory=&source_memory},e)||!save_native(source,path,writer,e))return 1;}
  scientific(path,storage_backend::chain,1,1);scientific(path,storage_backend::chain,1,3);
  scientific(path,storage_backend::cdra,4,3);scientific(path,storage_backend::chain,1,1,1);
  old_ranked(path);for(unsigned kind=0;kind<5;++kind)failed_effects(path,kind);syntax_guards(path);append_and_slots(path);io_failure(path);
  CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("ALL command checked expressions, six directed imports, compact wire and durable prefix/lifetime tests passed");
  return failures?1:0;
}
