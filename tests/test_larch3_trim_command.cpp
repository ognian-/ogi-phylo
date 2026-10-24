#include "final_context_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"trim command science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
load_options options(memory_budget& m){return {.memory=&m,.max_nodes=64,.max_edges=128};}
fc::model full(){fc::model m{};m.nodes=8;m.state[2][0]=1;m.state[3][0]=2;m.state[4][0]=3;m.state[4][1]=m.state[4][2]=1;
  m.name[5]='a';m.name[6]='b';m.name[7]='c';fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,7);fc::add(m,1,3,0,-3.5f);fc::add(m,1,4,0,-9);fc::add(m,1,7,1,0.0f);
  fc::add(m,2,5,0,11);fc::add(m,2,6,1,13);fc::add(m,3,5,0,17);fc::add(m,3,6,1,19);fc::add(m,4,5,0,23);fc::add(m,4,6,1,29);return m;}
fc::model best(){fc::model m{};m.nodes=7;m.state[2][0]=1;m.state[3][0]=2;m.name[4]='a';m.name[5]='b';m.name[6]='c';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,7);fc::add(m,1,3,0,-3.5f);fc::add(m,1,6,1,0.0f);
  fc::add(m,2,4,0,11);fc::add(m,2,5,1,13);fc::add(m,3,4,0,17);fc::add(m,3,5,1,19);return m;}
bool payload(const graph& g,const fc::model& m,memory_budget& scratch,error& e){
  if(g.samples.size()!=3||g.annotations.size()||g.newick.size||g.reference_id.size)return false;
  for(uint64_t n=0;n<g.nodes.size();++n){const auto& a=g.nodes[n];const bool leaf=a.kind==node_kind::leaf;
    if(a.label.size||a.annotation_count||a.sample_count!=uint64_t(leaf)||a.compat_sample_present!=leaf)return false;
    if(leaf&&(a.samples_begin>=g.samples.size()||g.samples[a.samples_begin].size!=1||g.strings[g.samples[a.samples_begin].offset]!=fc::name(g,n)))return false;}
  return fc::science(g,m,scratch,e);}
bool field(const char* row,const char* key,uint64_t expected){char pattern[96]{};snprintf(pattern,sizeof pattern," %s=",key);const auto* at=strstr(row,pattern);
  if(!at)return false;at+=strlen(pattern);char* end{};const auto value=strtoull(at,&end,10);return *at>='0'&&*at<='9'&&end>at&&(*end==' '||*end=='\n'||!*end)&&value==expected;}
void response(FILE* file,uint64_t reserved){REQUIRE(!fflush(file)&&!fseek(file,0,SEEK_SET));char line[8192]{};
  const char* tags[]{"merger_publish_trimmed","merger_publish_trimmed_source","merger_publish_trimmed_plan","merger_publish_trimmed_trim","merger_publish_trimmed_verify","merger_publish_trimmed_budget"};
  constexpr unsigned fields[]{26,12,14,14,11,24};
  for(unsigned i=0;i<6;++i){REQUIRE(fgets(line,sizeof line,file)&&strchr(line,'\n'));char tag[96]{},destination[64]{};REQUIRE(sscanf(line,"%95s %63s",tag,destination)==2);
    unsigned count{};for(const auto* p=line;*p;++p)count+=*p=='=';CHECK(!strcmp(tag,tags[i])&&!strcmp(destination,"best")&&count==fields[i]);
    if(i==0)CHECK(strstr(line," builder=builder result=")&&field(line,"published",1)&&field(line,"output_nodes",7)&&field(line,"output_edges",8)&&field(line,"output_mutations",6)&&
      field(line,"reserved_bytes",reserved)&&field(line,"cumulative_graphs_added",2)&&field(line,"cumulative_source_nodes",16)&&field(line,"cumulative_source_edges",22)&&field(line,"cumulative_snapshot_calls",2));
    if(i==1)CHECK(field(line,"complete",1)&&field(line,"validated",1)&&field(line,"nodes",8)&&field(line,"edges",11)&&field(line,"mutations",15));
    if(i==2)CHECK(field(line,"prepared",1)&&field(line,"minimum_mutations",3)&&field(line,"policy",0)&&field(line,"dp_nodes",8)&&field(line,"dp_edges",11));
    if(i==3)CHECK(field(line,"complete",1)&&field(line,"minimum_mutations",3)&&field(line,"nodes",7)&&field(line,"edges",8)&&field(line,"mutations",6)&&field(line,"source_edges_examined",9));
    if(i==4)CHECK(field(line,"complete",1)&&field(line,"nodes",7)&&field(line,"edges",8)&&field(line,"minimum_mutations",3));
    if(i==5)CHECK(field(line,"source_limit_bytes",32*fc::mib)&&field(line,"source_current_bytes",0)&&field(line,"controller_current_bytes",0)&&field(line,"score_current_bytes",0));}
  CHECK(!fgets(line,sizeof line,file)&&!ferror(file));}
struct ledger{uint64_t current,peak,allocations,copies;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies;}
void scientific(const char* path,const char* saved,storage_backend backing,unsigned workers){memory_budget main{64*fc::mib},parse{16*fc::mib},scratch{16*fc::mib};error e{};
  auto o=larch3_test::options(backing,workers);
  {
    larch3::workspace w{main,o};larch3::object_handle input{},whole{};larch3::merger_handle merger{};larch3::resident_merger_begin_report begin{};larch3::resident_merger_add_report add{};
    REQUIRE(w.load("source",path,input,e)&&w.begin_merger("builder",input,merger,begin,e)&&w.add_merger(merger,input,add,e)&&w.drop_graph(input,e));
    larch3::resident_merger_publish_report normal{};REQUIRE(w.publish_merger("full",merger,whole,normal,e));const auto* full_graph=w.graph_view(whole,e);REQUIRE(full_graph);
    CHECK(payload(*full_graph,full(),scratch,e));fitch_test::frozen sibling{*full_graph};larch3::object_handle held[14]{};
    for(unsigned i=0;i<14;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e));}
    larch3::command_frontend front{parse};larch3::dispatch_result dispatch{};const auto before=observe(main);const auto held_limits=w.reserved_bytes();
    REQUIRE(front.begin(text("const unit=1048576;const factor=2;merger_publish_trimmed(best,builder,((factor+2)"),e));
    CHECK(front.refine(workers,e)==larch3::parse_status::need_input&&w.object_count()==15&&same(before,observe(main)));
    REQUIRE(front.append(text("*8)*unit);"),e));CHECK(front.refine(workers,e)==larch3::parse_status::ready&&same(before,observe(main)));
    FILE* output=tmpfile();REQUIRE(output);REQUIRE(front.dispatch(w,output,dispatch,e));CHECK(dispatch.committed_commands==1&&w.object_count()==16);
    response(output,held_limits+32*fc::mib+o.controller_bytes+o.score_bytes+o.output_bytes);fclose(output);
    larch3::object_handle best_handle{};REQUIRE(w.lookup("best",best_handle,e));const auto* best_graph=w.graph_view(best_handle,e);REQUIRE(best_graph);
    CHECK(payload(*best_graph,best(),scratch,e)&&sibling.unchanged(*full_graph));fitch_test::frozen owned{*best_graph};const auto once=observe(main);
    REQUIRE(front.refine(workers,e)==larch3::parse_status::ready&&front.dispatch(w,nullptr,dispatch,e));CHECK(dispatch.committed_commands==1&&w.object_count()==16&&same(once,observe(main)));
    REQUIRE(w.drop_graph(held[0],e));larch3::object_handle again{};larch3::resident_merger_publish_report after{};REQUIRE(w.publish_merger("after",merger,again,after,e));
    CHECK(after.output_nodes==8&&after.output_edges==11&&after.output_mutations==15&&after.merge.snapshot_calls==3&&after.merge.graphs_added==2&&after.merge.duplicate_nodes==7&&after.merge.duplicate_edges==11);
    for(unsigned i=1;i<14;++i)REQUIRE(w.drop_graph(held[i],e));char submission[2048]{};
    snprintf(submission,sizeof submission,"merger_retire(builder);save(best,\"%s\");load(reloaded,\"%s\");",saved,saved);
    REQUIRE(front.begin(text(submission),e)&&front.refine(workers,e)==larch3::parse_status::ready&&front.dispatch(w,nullptr,dispatch,e));CHECK(dispatch.committed_commands==3);
    larch3::object_handle reloaded{};REQUIRE(w.lookup("reloaded",reloaded,e));const auto* restored=w.graph_view(reloaded,e);const auto* after_graph=w.graph_view(again,e);REQUIRE(restored&&after_graph);
    CHECK(owned.unchanged(*best_graph)&&sibling.unchanged(*full_graph)&&payload(*restored,best(),scratch,e)&&payload(*after_graph,full(),scratch,e)&&
      payload(*best_graph,best(),scratch,e)&&payload(*full_graph,full(),scratch,e));CHECK(!unlink(saved));w.clear();
  }
  CHECK(!main.current()&&!parse.current()&&!scratch.current());
}
} // namespace
int main(){char directory[]="/tmp/ogi-trim-command-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{},saved[512]{};
  snprintf(path,sizeof path,"%s/input.pb",directory);snprintf(saved,sizeof saved,"%s/best.pb",directory);
  {memory_budget source{32*fc::mib},writer{fc::mib};graph g{};error e{};if(!fc::emit(full(),g,options(source),e)||!save_native(g,path,writer,e))return 1;}
  scientific(path,saved,storage_backend::chain,1);scientific(path,saved,storage_backend::cdra,4);CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("command ORIGINAL expression, six copied rows, NeedInput/once and source-free canonical trimmed save workflow pass");return failures?1:0;}
