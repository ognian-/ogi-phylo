#include "optimize_command_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;namespace oc=optimize_command_test;
namespace {
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"optimize command science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20;
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
struct ledger{uint64_t current,peak,allocations,copies;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies;}
bool unchanged(const fitch_test::frozen& before,const graph& g){bool same=before.count==fitch_test::frozen::size(g);if(same)before.transfer(g,nullptr,same);
  return same&&before.live==g.memory->current()&&!memcmp(&before.metrics,&g.metrics,sizeof before.metrics)&&!memcmp(&before.genomes,&g.genome_storage.metrics(),sizeof before.genomes);}
bool field(const char* row,const char* key,uint64_t expected){char pattern[96]{};snprintf(pattern,sizeof pattern," %s=",key);const auto* at=strstr(row,pattern);
  if(!at)return false;at+=strlen(pattern);char* end{};const auto value=strtoull(at,&end,10);return *at>='0'&&*at<='9'&&end>at&&(*end==' '||*end=='\n'||!*end)&&value==expected;}
bool row(FILE* file,char (&line)[8192],const char* tag,unsigned fields){if(!fgets(line,sizeof line,file)||!strchr(line,'\n'))return false;
  char actual[96]{},builder[64]{};if(sscanf(line,"%95s %63s",actual,builder)!=2||strcmp(actual,tag)||strcmp(builder,"builder"))return false;
  unsigned count{};for(auto p=line;*p;++p)count+=*p=='=';return count==fields;}
void response(FILE* file,unsigned mode,bool positive,uint64_t reservation){REQUIRE(!fflush(file)&&!fseek(file,0,SEEK_SET));char line[8192]{};
  const uint64_t count=positive?1:4,iterations=positive?3:1,source_nodes=positive?91:mode==3?45:mode==2?41:37,source_edges=positive?84:mode==3?50:mode==2?46:42;
  const auto expected=positive?oc::positive(false):oc::family(mode,false);constexpr uint64_t domain[]{0,0,1,2},policy[]{0,1,0,0},scope[]{0,1,0,2};
  REQUIRE(row(file,line,"merger_optimize",63+2*count));CHECK(field(line,"sample_seed",1979)&&field(line,"start",positive?12:3)&&field(line,"count",count)&&
    field(line,"max_iterations",positive?4:1)&&field(line,"patience",1)&&field(line,"max_stages",positive?2:1)&&field(line,"pair_cap",64)&&field(line,"max_moves",positive?1:3)&&
    field(line,"sampling_domain",domain[mode])&&field(line,"sampling_policy",policy[mode])&&field(line,"initial_source_limit_bytes",32*mib)&&
    field(line,"refresh_source_limit_bytes",32*mib)&&field(line,"initial_tree_limit_bytes",32*mib)&&field(line,"refresh_enabled",1)&&field(line,"completed",1)&&field(line,"problem",0)&&
    field(line,"completed_iterations",iterations)&&field(line,"observed_pre_iteration_objective",positive?2:0)&&field(line,"patience_triggered",positive)&&
    field(line,"iteration_limit_reached",!positive)&&field(line,"public_add_attempts",positive?8:4)&&field(line,"baseline_added",positive?6:4)&&field(line,"alternatives_added",positive?2:0)&&
    field(line,"refresh_completed",positive)&&field(line,"completed_stages",positive?6:1)&&field(line,"reserved_bytes",reservation)&&field(line,"cumulative_graphs_added",positive?9:5)&&
    field(line,"cumulative_source_nodes",source_nodes)&&field(line,"cumulative_source_edges",source_edges)&&field(line,"cumulative_duplicate_nodes",source_nodes-(positive?9:5)-(expected.nodes-1))&&
    field(line,"cumulative_duplicate_edges",source_edges-expected.edges)&&field(line,"initial_source_current_bytes",0)&&field(line,"refresh_source_current_bytes",0)&&
    field(line,"last_initial_count_scope",scope[mode])&&field(line,"last_initial_minimum_trees",mode==1)&&field(line,"last_initial_all_trees",mode==3?4:0));
  for(uint64_t k=0;k<iterations;++k){REQUIRE(row(file,line,"merger_optimize_iteration",39));CHECK(field(line,"index",k)&&field(line,"start",positive?12+2*k:3)&&
      field(line,"observed_pre_iteration_objective",positive?(k?2:5):0)&&field(line,"idle_iterations",positive&&k==2)&&field(line,"completed",1)&&
      field(line,"public_add_attempts",positive?(k?2:4):4)&&field(line,"baseline_added",positive?2:4)&&field(line,"alternatives_added",positive&&!k?2:0)&&
      field(line,"refresh_completed",positive&&!k)&&field(line,"count_scope",scope[mode])&&field(line,"minimum_trees",mode==1)&&field(line,"all_trees",mode==3?4:0));
    for(uint64_t i=0;i<count;++i){char name[64]{};uint64_t sampled{},score{};
      if(positive){sampled=k?2:5;score=k?2:4;}else{minimum_test::tree t{};REQUIRE(oc::uf::oracle(3+i,oc::rule(mode),t));sampled=t.cost;}
      snprintf(name,sizeof name,"sampled_mutations_%llu",static_cast<unsigned long long>(i));CHECK(field(line,name,sampled));
      snprintf(name,sizeof name,"fitch_score_%llu",static_cast<unsigned long long>(i));CHECK(field(line,name,score));}}
  for(uint64_t i=0;i<count;++i){REQUIRE(row(file,line,"merger_optimize_initial",18));CHECK(field(line,"index",i)&&field(line,"id",positive?16:3+i)&&field(line,"assigned",1)&&field(line,"tree_current_bytes",0));
    if(positive)CHECK(field(line,"sampled_mutations",2)&&field(line,"fitch_score",2)&&field(line,"sample_rng_draws",0)&&field(line,"sampled_nodes",10));
    else{minimum_test::tree t{};REQUIRE(oc::uf::oracle(3+i,oc::rule(mode),t));CHECK(field(line,"sampled_mutations",t.cost)&&field(line,"fitch_score",0)&&
      field(line,"sample_rng_draws",t.draws)&&field(line,"sample_selection_signature",t.signature)&&field(line,"sampled_nodes",t.node_count));}}
  REQUIRE(row(file,line,"merger_optimize_refresh",22));CHECK(field(line,"attempted",0)&&field(line,"complete",0)&&field(line,"count",0)); // LAST iteration, not earlier refresh history.
  REQUIRE(row(file,line,"merger_optimize_stage",21));CHECK(field(line,"radius",positive?4:2)&&field(line,"baseline_added",count)&&field(line,"alternatives_added",0)&&
    field(line,"evaluated",0)&&field(line,"negative",0)&&field(line,"selected",0));CHECK(!fgets(line,sizeof line,file)&&!ferror(file));}
void science(const char* path,const char* saved,storage_backend storage,unsigned workers,unsigned mode,bool positive){
  memory_budget main{64*mib},parse{16*mib},scratch{16*mib};error e{};auto o=larch3_test::options(storage,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::object_handle input{},held[16]{};larch3::merger_handle h{};larch3::resident_merger_begin_report begin{};
    REQUIRE(w.load("source",path,input,e)&&w.begin_merger("builder",input,h,begin,e)&&w.drop_graph(input,e));
    for(unsigned n=0;n<16;++n){char name[24]{};snprintf(name,sizeof name,"held%u",n);REQUIRE(w.load(name,path,held[n],e));}
    const auto* original=w.graph_view(held[0],e);REQUIRE(original&&original->memory==&main);fitch_test::frozen frozen{*original};
    const auto before=observe(main);const auto held_limits=w.reserved_bytes();larch3::command_frontend front{parse};larch3::dispatch_result dispatch{};char command[2048]{};
    if(positive)snprintf(command,sizeof command,"const unit=1048576;merger_optimize(builder,(1900+79),3*4,2-1,sampling(minimum,(2+2)");
    else snprintf(command,sizeof command,"const unit=1048576;const radix=2;merger_optimize(builder,(1900+79),1+2,2*2,sampling(%s,(radix+2)",oc::modes[mode]);
    REQUIRE(front.begin(text(command),e));CHECK(front.refine(workers,e)==larch3::parse_status::need_input&&same(before,observe(main))&&w.object_count()==16);
    const auto* suffix=positive?"*8*unit,2*16*unit),rounds(2*2,3-2,4-2,8*(4+4),2-1));":"*8*unit,2*16*unit),rounds(2-1,3-2,4-3,8*(4+4),6-3));";
    REQUIRE(front.append(text(suffix),e));CHECK(front.refine(workers,e)==larch3::parse_status::ready&&same(before,observe(main)));
    FILE* out=tmpfile();REQUIRE(out);REQUIRE(front.dispatch(w,out,dispatch,e));CHECK(dispatch.committed_commands==1&&w.object_count()==16);
    const uint64_t count=positive?1:4,reservation=held_limits+o.controller_bytes+64*mib+count*(32*mib+o.working_bytes+2*o.output_bytes);
    response(out,mode,positive,reservation);fclose(out);
    CHECK(main.current()==before.current&&w.reserved_bytes()==held_limits&&unchanged(frozen,*original)&&main.allocation_count()>before.allocations&&main.tracked_copy_bytes()>=before.copies);
    const auto once=observe(main);REQUIRE(front.refine(workers,e)==larch3::parse_status::ready&&front.dispatch(w,nullptr,dispatch,e));CHECK(dispatch.committed_commands==1&&same(once,observe(main)));
    REQUIRE(w.drop_graph(held[0],e));larch3::object_handle whole{};larch3::resident_merger_publish_report publication{};REQUIRE(w.publish_merger("whole",h,whole,publication,e));
    const auto* full=w.graph_view(whole,e);REQUIRE(full);CHECK(weighted_radii_test::science(*full,positive?oc::positive(false):oc::family(mode,false),scratch,e));
    fitch_test::frozen sibling{*full};REQUIRE(w.drop_graph(held[1],e));
    REQUIRE(front.begin(text("const unit=1048576;merger_publish_trimmed(best,builder,32*unit);"),e)&&front.refine(workers,e)==larch3::parse_status::ready&&front.dispatch(w,nullptr,dispatch,e));
    CHECK(dispatch.committed_commands==1&&w.object_count()==16);larch3::object_handle best{};REQUIRE(w.lookup("best",best,e));const auto* trimmed=w.graph_view(best,e);REQUIRE(trimmed);
    CHECK(sibling.unchanged(*full)&&weighted_radii_test::science(*trimmed,positive?oc::positive(true):oc::family(mode,true),scratch,e));fitch_test::frozen kept{*trimmed};
    for(unsigned n=2;n<16;++n)REQUIRE(w.drop_graph(held[n],e));snprintf(command,sizeof command,"merger_retire(builder);save(best,\"%s\");load(restored,\"%s\");",saved,saved);
    REQUIRE(front.begin(text(command),e)&&front.refine(workers,e)==larch3::parse_status::ready&&front.dispatch(w,nullptr,dispatch,e));CHECK(dispatch.committed_commands==3);
    larch3::object_handle restored{};REQUIRE(w.lookup("restored",restored,e));const auto* again=w.graph_view(restored,e);REQUIRE(again);
    CHECK(sibling.unchanged(*full)&&kept.unchanged(*trimmed)&&weighted_radii_test::science(*again,positive?oc::positive(true):oc::family(mode,true),scratch,e));
    CHECK(!unlink(saved));w.clear();
  }CHECK(!main.current()&&!parse.current()&&!scratch.current());}
} // namespace
int main(){CHECK(oc::literals());char directory[]="/tmp/ogi-optimize-command-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{},saved[512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?all_collect_test::ct::emit(g,{.memory=&memory},e):oc::fc::emit(oc::uf::source(),g,{.memory=&memory},e))||!save_native(g,paths[i],writer,e))return 1;}
  snprintf(saved,sizeof saved,"%s/owned.pb",directory);
  for(unsigned mode=0;mode<4;++mode){science(paths[0],saved,storage_backend::chain,1,mode,false);science(paths[0],saved,storage_backend::cdra,4,mode,false);}
  science(paths[1],saved,storage_backend::chain,1,0,true);science(paths[1],saved,storage_backend::cdra,4,0,true);
  for(const auto* path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("scripted four-mode optimizer, original expressions/NeedInput, actual refresh/patience and owned trim/save/load P1P4 science passed");return failures?1:0;}
