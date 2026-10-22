#include "budgeted_command_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace bt=budgeted_command_test;
namespace {
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"budgeted command assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* p){return {reinterpret_cast<const uint8_t*>(p),strlen(p)};}
struct ledger {uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&
  a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same(const larch3::merger_stats& a,const larch3::merger_stats& b){return a.handle.owner==b.handle.owner&&
  a.handle.generation==b.handle.generation&&a.phase==b.phase&&a.nodes==b.nodes&&a.edges==b.edges&&
  a.retained.dirty==b.retained.dirty&&a.retained.intent_count==b.retained.intent_count&&
  a.problem==b.problem&&a.problem_offset==b.problem_offset&&a.merger.current_bytes==b.merger.current_bytes&&
  a.merger.peak_bytes==b.merger.peak_bytes&&a.merger.allocations==b.merger.allocations&&
  a.merger.tracked_copy_bytes==b.merger.tracked_copy_bytes;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){
  larch3::object_handle g{};larch3::resident_merger_begin_report b{};
  return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,b,e)&&w.drop_graph(g,e);
}
bool prepare(larch3::command_frontend& f,const char* command,uint32_t workers,error& e){
  return f.begin(text(command),e)&&f.refine(workers,e)==larch3::parse_status::ready;
}
const char* line(const char* data,const char* tag,uint64_t index=__UINT64_MAX__,uint64_t role=__UINT64_MAX__){
  for(const char* p=data;*p;){const auto* end=strchr(p,'\n');if(!end)end=p+strlen(p);
    if(size_t(end-p)>strlen(tag)&&!strncmp(p,tag,strlen(tag))&&p[strlen(tag)]==' '){
      unsigned long long i{},r{};const auto* ip=strstr(p," index=");const auto* rp=strstr(p," role=");
      if((index==__UINT64_MAX__||(ip&&ip<end&&sscanf(ip," index=%llu",&i)==1&&i==index))&&
          (role==__UINT64_MAX__||(rp&&rp<end&&sscanf(rp," role=%llu",&r)==1&&r==role)))return p;
    }
    p=*end?end+1:end;
  }
  return nullptr;
}
bool field(const char* row,const char* key,uint64_t want){
  if(!row)return false;char needle[96]{};snprintf(needle,sizeof needle," %s=",key);
  const auto* end=strchr(row,'\n');if(!end)end=row+strlen(row);const auto* p=strstr(row,needle);
  if(!p||p>=end)return false;char* tail{};const auto got=strtoull(p+strlen(needle),&tail,10);
  return tail>p+strlen(needle)&&tail<=end&&(tail==end||*tail==' ')&&got==want;
}
bool read_output(FILE* file,char* bytes,size_t cap){
  if(fflush(file)||fseek(file,0,SEEK_SET))return false;
  const auto count=fread(bytes,1,cap-1,file);bytes[count]=0;return !ferror(file)&&count<cap-1;
}
void response(const char* bytes,bt::world world,size_t count,uint64_t start){
  const auto* summary=line(bytes,"merger_walk_budgeted");const auto expected=bt::expected(world);
  uint64_t rows{};for(const char* p=bytes;*p;++p)rows+=*p=='\n';
  CHECK(rows==1+4*count&&!strstr(bytes,"merger_walk_neutral")&&field(summary,"count",count)&&
    field(summary,"accept_threshold",1)&&field(summary,"worsening_budget",world==bt::world::blocked?0:1)&&
    field(summary,"baseline_added",count)&&field(summary,"endpoint_added",world==bt::world::blocked?0:count)&&
    field(summary,"after_nodes",expected.nodes)&&field(summary,"after_edges",expected.count)&&
    field(summary,"source_current_bytes",0)&&field(summary,"controller_current_bytes",0));
  for(size_t i=0;i<count;++i){const auto* job=line(bytes,"merger_walk_budgeted_job",i);
    const auto* baseline=line(bytes,"merger_walk_budgeted_assignment",i,0);
    const auto* endpoint=line(bytes,"merger_walk_budgeted_assignment",i,1);
    CHECK(field(job,"id",start+i)&&field(job,"score_known",1)&&field(job,"working_current_bytes",0)&&
      field(job,"assigned_current_bytes",0)&&field(baseline,"attempted",1)&&field(baseline,"verified",1)&&
      field(baseline,"add_attempted",1)&&field(baseline,"added",1)&&field(baseline,"score",2)&&field(baseline,"ua_score",1));
    const auto committed=world!=bt::world::blocked;
    CHECK(field(endpoint,"attempted",committed)&&field(endpoint,"verified",committed)&&
      field(endpoint,"add_attempted",committed)&&field(endpoint,"added",committed));
    if(committed)CHECK(field(job,"worsening_spent",1)&&field(job,"worsening_commits",1));
  }
  const auto* job=line(bytes,"merger_walk_budgeted_job",0);const auto* last=line(bytes,"merger_walk_budgeted_last",0);
  if(world==bt::world::paid||world==bt::world::blocked){const auto blocked=world==bt::world::blocked;
    CHECK(field(job,"pairs",44)&&field(job,"scored_pairs",42)&&field(job,"query_count",43)&&field(job,"rng_draws",1)&&
      field(job,"final_rng_state",5102300842184318010ULL)&&field(job,"worsening_budget_exhausted",blocked)&&
      field(job,"accepted_steps",!blocked)&&field(job,"worsening_spent",!blocked)&&field(job,"blocked_worsening",blocked)&&
      field(last,"chosen_index",17)&&field(last,"chosen_ordinal",15)&&field(last,"src",5)&&field(last,"dst",7)&&
      field(last,"chosen_score",3)&&field(last,"chosen_ua_score",1)&&field(last,"selected",1)&&field(last,"committed",!blocked));
  }
  if(world==bt::world::returned||world==bt::world::batch)CHECK(field(job,"pairs",134)&&field(job,"query_count",119)&&
    field(job,"accepted_steps",3)&&field(job,"profitable_commits",1)&&field(job,"neutral_commits",1)&&field(job,"worsening_spent",1)&&
    field(job,"score",2)&&field(job,"ua_score",1)&&field(job,"final_rng_state",4725082934196725272ULL)&&
    field(last,"chosen_index",25)&&field(last,"src",6)&&field(last,"dst",2)&&field(last,"worsening_spent_before",1)&&field(last,"worsening_spent_after",1));
}
void science(const char* path,storage_backend backing,uint32_t workers,bt::world world){
  auto o=larch3_test::options(backing,workers);memory_budget main{64*bt::mib},parse{16*bt::mib},scratch{16*bt::mib};error e{};
  const size_t count=world==bt::world::batch?4:1;const uint64_t start=world==bt::world::paid||world==bt::world::blocked?12:4;
  const unsigned steps=world==bt::world::paid||world==bt::world::blocked?1:3;const bool blocked=world==bt::world::blocked;
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::object_handle old{},out{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("old",h,old,pub,e));const auto* before=w.graph_view(old,e);REQUIRE(before);
    fitch_test::frozen frozen{*before};const auto objects=w.object_count();
    char command[512]{};snprintf(command,sizeof command,
      "const s=1978+1;const m=2719-1;merger_walk_budgeted(builder,s,m,%llu,%zu,1+2,8*8,budget(%u,2-1,%u));",
      (unsigned long long)start,count,steps,blocked?0:1);
    larch3::command_frontend front{parse};larch3::dispatch_result result{};REQUIRE(prepare(front,command,workers,e));
    FILE* output=tmpfile();REQUIRE(output);REQUIRE(front.dispatch(w,output,result,e));
    CHECK(result.committed_commands==1&&w.object_count()==objects&&frozen.unchanged(*before));
    char bytes[65536]{};REQUIRE(read_output(output,bytes,sizeof bytes));fclose(output);response(bytes,world,count,start);
    larch3::merger_stats once{},again{};REQUIRE(w.inspect_merger(h,once,e));const auto history=observe(main);
    REQUIRE(front.refine(workers,e)==larch3::parse_status::ready&&front.dispatch(w,nullptr,result,e)&&w.inspect_merger(h,again,e));
    CHECK(result.committed_commands==1&&same(once,again)&&same(history,observe(main)));
    REQUIRE(w.publish_merger_prepared("result",h,out,pub,e));
    const uint64_t graphs=blocked?2:count==4?9:3,source_nodes=blocked?20:count==4?97:world==bt::world::paid?31:32,
      source_edges=blocked?18:count==4?88:world==bt::world::paid?28:29;
    CHECK(pub.common.merge.graphs_added==graphs&&pub.common.merge.source_nodes==source_nodes&&pub.common.merge.source_edges==source_edges);
    const auto* final=w.graph_view(out,e);REQUIRE(final);fitch_test::frozen survivor{*final};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes&&frozen.unchanged(*before)&&survivor.unchanged(*final));
    CHECK(bt::science(*final,world)&&validate_semantics(*final,{.memory=&scratch},e));
    w.clear();
  }
  CHECK(!main.current()&&!parse.current());
}
void failed_effects(const char* path,unsigned kind){
  auto o=larch3_test::options(storage_backend::chain,1);
  if(kind==1)o.controller_bytes=1;
  if(kind==3)o.max_nodes=10;
  if(kind==4)o.max_nodes=17;
  memory_budget main{64*bt::mib},parse{16*bt::mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::merger_stats before{},after{},again{};REQUIRE(w.inspect_merger(h,before,e));const auto history=observe(main);
    const char* command=kind==0?"merger_walk_budgeted(missing,1979,2718,12,1,3,64,budget(1,1,1));merger_retire(builder);":
      kind==2?"merger_walk_budgeted(builder,1979,2718,4,2,3,44,budget(3,1,1));merger_retire(builder);":
      kind==4?"merger_walk_budgeted(builder,1979,2718,4,2,3,64,budget(3,1,1));merger_retire(builder);":
      "merger_walk_budgeted(builder,1979,2718,12,1,3,64,budget(1,1,1));merger_retire(builder);";
    larch3::command_frontend front{parse};larch3::dispatch_result result{};REQUIRE(prepare(front,command,1,e));
    CHECK(!front.dispatch(w,nullptr,result,e)&&result.committed_commands==uint64_t(kind>=2));
    REQUIRE(w.inspect_merger(h,after,e));
    if(!kind)CHECK(same(before,after)&&same(history,observe(main)));
    else if(kind==1)CHECK(after.phase==larch3::merger_phase::ready&&after.nodes==10&&after.edges==9);
    else if(kind==2)CHECK(after.phase==larch3::merger_phase::ready&&after.nodes==10&&after.edges==9);
    else CHECK(after.phase==larch3::merger_phase::failed&&after.nodes==(kind==3?10u:17u));
    const auto saved=observe(main);const auto code=e.code;const auto offset=e.offset;
    CHECK(!front.dispatch(w,nullptr,result,e)&&result.committed_commands==uint64_t(kind>=2)&&e.code==code&&e.offset==offset);
    REQUIRE(w.inspect_merger(h,again,e));CHECK(same(after,again)&&same(saved,observe(main)));
    larch3::object_handle out{};larch3::resident_merger_publish_report pub{};
    if(kind==2){REQUIRE(w.publish_merger("prefix",h,out,pub,e));
      CHECK(pub.merge.graphs_added==3&&!pub.merge.add_failures&&bt::science(*w.graph_view(out,e),bt::world::blocked));}
    if(kind==3||kind==4){CHECK(!w.publish_merger("never",h,out,pub,e));
      CHECK(pub.merge.graphs_added==(kind==3?1u:4u)&&pub.merge.add_calls==(kind==3?2u:5u)&&pub.merge.add_failures==1&&!out.owner);}
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));w.clear();
  }
  CHECK(!main.current()&&!parse.current());
}
void append_slots_and_io(const char* path){
  auto o=larch3_test::options(storage_backend::cdra,4);memory_budget main{64*bt::mib},parse{16*bt::mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::command_frontend front{parse};larch3::dispatch_result result{};
    REQUIRE(front.begin(text("const t=1;merger_walk_budgeted(builder,1979,2718,12,1,3,64,budget(1,t,"),e));
    const auto saved=observe(main);CHECK(front.refine(4,e)==larch3::parse_status::need_input&&same(saved,observe(main)));
    REQUIRE(front.append(text("0));"),e));CHECK(front.refine(4,e)==larch3::parse_status::ready&&same(saved,observe(main)));
    larch3::object_handle held[16]{};
    for(unsigned i=0;i<16;++i){char name[32]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e));}
    REQUIRE(front.dispatch(w,nullptr,result,e));CHECK(result.committed_commands==1&&w.object_count()==16);
    for(auto g:held)REQUIRE(w.drop_graph(g,e));
    // Constants are per SUBMISSION, not a persistent global environment.
    REQUIRE(front.begin(text("merger_walk_budgeted(builder,1979,2718,12,1,3,64,budget(1,t,1));"),e));
    const auto before=observe(main);CHECK(front.refine(4,e)==larch3::parse_status::invalid&&same(before,observe(main)));
    REQUIRE(prepare(front,"merger_walk_budgeted(builder,1979,2718,12,1,3,64,budget(1,1,1));merger_retire(builder);",4,e));
    FILE* full=fopen("/dev/full","w");REQUIRE(full);CHECK(!setvbuf(full,nullptr,_IONBF,0));
    CHECK(!front.dispatch(w,full,result,e)&&e.code==errc::io&&result.committed_commands==1);fclose(full);
    larch3::merger_stats a{},b{};REQUIRE(w.inspect_merger(h,a,e));const auto once=observe(main);
    CHECK(!front.dispatch(w,nullptr,result,e)&&result.committed_commands==1);REQUIRE(w.inspect_merger(h,b,e));
    CHECK(same(a,b)&&same(once,observe(main))&&a.phase==larch3::merger_phase::ready&&a.nodes==14&&a.edges==19);
    larch3::object_handle out{};larch3::resident_merger_publish_report pub{};REQUIRE(w.publish_merger("survivor",h,out,pub,e));
    CHECK(bt::science(*w.graph_view(out,e),bt::world::paid));larch3::resident_merger_retire_report retired{};
    REQUIRE(w.retire_merger(h,retired,e));w.clear();
  }
  CHECK(!main.current()&&!parse.current());
}
void neutral_equivalence(const char* path){
  auto o=larch3_test::options(storage_backend::chain,1);memory_budget a{64*bt::mib},b{64*bt::mib},parse{16*bt::mib};error e{};
  {
    larch3::workspace left{a,o},right{b,o};larch3::merger_handle lh{},rh{};REQUIRE(open(left,path,lh,e)&&open(right,path,rh,e));
    larch3::command_frontend front{parse};larch3::dispatch_result result{};
    REQUIRE(prepare(front,"merger_walk_budgeted(builder,1979,2718,4,1,3,64,budget(3,0,0));",1,e));
    REQUIRE(front.dispatch(left,nullptr,result,e));CHECK(result.committed_commands==1);
    REQUIRE(prepare(front,"merger_walk_neutral(builder,1979,2718,4,1,3,64,3);",1,e));
    REQUIRE(front.dispatch(right,nullptr,result,e));CHECK(result.committed_commands==1);
    larch3::object_handle lo{},ro{};larch3::resident_merger_publish_report lp{},rp{};
    REQUIRE(left.publish_merger("out",lh,lo,lp,e)&&right.publish_merger("out",rh,ro,rp,e));
    CHECK(lp.merge.graphs_added==rp.merge.graphs_added&&lp.merge.source_nodes==rp.merge.source_nodes&&
      lp.merge.source_edges==rp.merge.source_edges&&larch3_test::same_graph(*left.graph_view(lo,e),*right.graph_view(ro,e)));
    left.clear();right.clear();
  }
  CHECK(!a.current()&&!b.current()&&!parse.current());
}
} // namespace

int main(){
  char directory[]="/tmp/ogi-budget-command-XXXXXX";if(!mkdtemp(directory))return 1;
  char ordinary[512]{},biased[512]{};snprintf(ordinary,sizeof ordinary,"%s/source.pb",directory);snprintf(biased,sizeof biased,"%s/biased.pb",directory);
  {memory_budget memory{32*bt::mib};graph a{},b{};error e{};
    if(!bt::source(a,{.memory=&memory},e)||!save_native(a,ordinary,memory,e)||
       !bt::source(b,{.memory=&memory},e,true)||!save_native(b,biased,memory,e))return 1;}
  science(ordinary,storage_backend::chain,1,bt::world::blocked);
  science(ordinary,storage_backend::chain,1,bt::world::paid);
  science(ordinary,storage_backend::cdra,4,bt::world::returned);
  science(ordinary,storage_backend::chain,1,bt::world::batch);
  science(ordinary,storage_backend::cdra,4,bt::world::batch);
  for(unsigned kind=0;kind<5;++kind)failed_effects(kind==3?biased:ordinary,kind);
  append_slots_and_io(ordinary);neutral_equivalence(ordinary);
  CHECK(!unlink(ordinary)&&!unlink(biased)&&!rmdir(directory));
  if(!failures)puts("nested budgeted command science, durable prefixes and source-free outputs passed");
  return failures?1:0;
}
