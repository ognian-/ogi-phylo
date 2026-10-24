#include "selected_dag_prepared_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;namespace ps=selected_dag_prepared_test;
namespace {
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"prepared command science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
load_options options(memory_budget& m){return {.memory=&m,.force_hash_collisions=true,.max_nodes=64,.max_edges=128};}
bool unchanged(const fitch_test::frozen& f,const graph& g){bool same=f.count==fitch_test::frozen::size(g);if(same)f.transfer(g,nullptr,same);
  return same&&!memcmp(&f.metrics,&g.metrics,sizeof f.metrics)&&!memcmp(&f.genomes,&g.genome_storage.metrics(),sizeof f.genomes);}
bool field(const char* row,const char* key,uint64_t expected){char pattern[96]{};snprintf(pattern,sizeof pattern," %s=",key);const auto* p=strstr(row,pattern);
  if(!p)return false;p+=strlen(pattern);char* end{};const auto value=strtoull(p,&end,10);return *p>='0'&&*p<='9'&&end>p&&(*end==' '||*end=='\n'||!*end)&&value==expected;}
void response(FILE* file,bool shared,unsigned scenario,unsigned workers,uint64_t reserved){
  const bool late=scenario==2,distinct=scenario!=0;const unsigned donors=shared?(distinct?2:1):0;REQUIRE(!fflush(file)&&!fseek(file,0,SEEK_SET));
  const char* tags[]{"merge_subdags_final_prepared","merge_subdags_final_prepared_input","merge_subdags_final_prepared_donor",
    "merge_subdags_final_prepared_preparation","merge_subdags_final_prepared_stage","merge_subdags_final_prepared_transfer"};
  const unsigned sizes[]{64,10,36,50,32,20},counts[]{1,4,donors,2,3,1};char line[16384]{};
  for(unsigned group=0;group<6;++group)for(unsigned i=0;i<counts[group];++i){REQUIRE(fgets(line,sizeof line,file)&&strchr(line,'\n'));char tag[96]{},name[64]{};
    REQUIRE(sscanf(line,"%95s %63s",tag,name)==2);unsigned fields{};for(const auto* p=line;*p;++p)fields+=*p=='=';
    CHECK(!strcmp(tag,tags[group])&&!strcmp(name,"owned")&&fields==sizes[group]);
    if(!group)CHECK(field(line,"count",3)&&field(line,"input_count",4)&&field(line,"added",4)&&field(line,"published",1)&&field(line,"unique_preparations",2)&&
      field(line,"unique_donors",donors)&&field(line,"shared_donors",shared)&&field(line,"workers_requested",workers)&&field(line,"integration_workers",1)&&
      field(line,"preparation_workers_used",workers==1?1:2)&&field(line,"preparation_submitted",2)&&field(line,"preparation_succeeded",2)&&field(line,"reserved_bytes",reserved)&&
      field(line,"output_nodes",late?15:14)&&field(line,"output_edges",late?23:21)&&field(line,"output_mutations",late?23:22)&&field(line,"output_alleles",late?23:22)&&
      field(line,"staged",3)&&field(line,"attached",3)&&field(line,"unique_transfer_sources",donors)&&field(line,"merge_graphs_added",1)&&
      field(line,"merge_source_nodes",11)&&field(line,"merge_source_edges",12)&&field(line,"merge_duplicate_nodes",late?8:21)&&field(line,"merge_duplicate_edges",late?3:24)&&
      field(line,"merger_current_bytes",0)&&field(line,"controller_current_bytes",0));
    if(group==1)CHECK(field(line,"index",i)&&field(line,"has_preparation",i!=0)&&field(line,"preparation_index",i==2?1:0)&&field(line,"attempted",1)&&field(line,"added",1));
    if(group==2)CHECK(field(line,"index",i)&&field(line,"prepared",1)&&field(line,"validation_nodes",late?(i?12:11):12)&&field(line,"owner_current_bytes",0));
    if(group==3)CHECK(field(line,"index",i)&&field(line,"input_index",i+1)&&field(line,"source_edge",late?(i?6:8):(i?4:1))&&field(line,"borrowed_donor",shared)&&
      field(line,"donor_index",shared&&distinct?i:0)&&field(line,"selected_nodes",late?(i?6:3):8)&&field(line,"selected_edges",late?(i?8:3):10)&&field(line,"owner_current_bytes",0));
    if(group==4)CHECK(field(line,"index",i)&&field(line,"preparation_index",i==1?1:0)&&field(line,"source_edge",late?(i==1?6:8):(i==1?4:1))&&
      field(line,"source_parent",late?(i==1?3:4):(i==1?2:1))&&field(line,"source_root",late?(i==1?4:5):3)&&field(line,"staged",1)&&field(line,"attached",1)&&
      field(line,"reused_transfer",shared&&(!distinct||i!=1))&&field(line,"transfer_roots",late?(i==1?6:3):8));
    if(group==5)CHECK(field(line,"attempted",shared)&&field(line,"released",shared)&&field(line,"calls",shared?1:0)&&field(line,"uses",shared?(distinct?2:3):0)&&
      field(line,"roots",shared?(late?6:distinct?16:24):0)&&field(line,"branches",shared&&!late?1:0)&&field(line,"memo_hits",shared&&!late?(distinct?1:2):0));
  }CHECK(!fgets(line,sizeof line,file)&&!ferror(file));
}
void scientific(const char* const* paths,const char* saved,storage_backend storage,unsigned workers,unsigned scenario,bool shared){
  memory_budget main{64*ps::mib},parse{16*ps::mib},scratch{32*ps::mib};error e{};const bool late=scenario==2;
  auto o=larch3_test::options(storage,workers);o.merge_preparation_bytes=16*ps::mib;o.merge_donor_bytes=shared?16*ps::mib:0;
  {larch3::workspace w{main,o};larch3::object_handle held[15]{};const char* labels[]{"base","d","copy","a","b"};const unsigned files[]{0,1,1,2,3};
    for(unsigned i=0;i<5;++i)REQUIRE(w.load(labels[i],paths[files[i]],held[i],e));
    const auto first=late?held[3]:held[1],second=late?held[4]:scenario?held[2]:held[1];
    const larch3::resident_subdag_request requests[]{{first,late?8u:1u},{second,late?6u:4u},{first,late?8u:1u}};
    larch3::resident_subdag_final_report raw{};REQUIRE(w.merge_subdags_final("raw",held[0],requests,3,held[5],raw,e));const auto* reference=w.graph_view(held[5],e);REQUIRE(reference);
    const auto expected=late?ps::sf::expected():ps::sd::expected(-3.5f);CHECK(ps::sd::science(*reference,expected,scratch,e));fitch_test::frozen frozen_raw{*reference};
    for(unsigned i=6;i<15;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,paths[0],held[i],e));}
    const auto* a=w.graph_view(first,e);const auto* b=w.graph_view(second,e);const auto* base=w.graph_view(held[0],e);REQUIRE(a&&b&&base);CHECK(a->memory==&main&&b->memory==&main&&base->memory==&main);
    fitch_test::frozen fa{*a},fb{*b},fbase{*base};const auto before=ps::observe(main);const auto reservation=w.reserved_bytes()+o.merge_bytes+o.output_bytes+o.controller_bytes+
      2*o.merge_preparation_bytes+(shared?(scenario?2:1)*o.merge_donor_bytes:0);larch3::command_frontend front{parse};larch3::dispatch_result dispatch{};char initial[512]{},rest[512]{};
    const char* first_name=late?"a":"d",*second_name=late?"b":scenario?"copy":"d";
    snprintf(initial,sizeof initial,"const one=1;merge_subdags_final_prepared(owned,base,%s,((one+%u)*one)",first_name,late?7:0);
    snprintf(rest,sizeof rest,",%s,(one+%u),%s,(one+%u));",second_name,late?5:3,first_name,late?7:0);
    REQUIRE(front.begin(text(initial),e));CHECK(front.refine(workers,e)==larch3::parse_status::need_input&&w.object_count()==15&&ps::same(before,ps::observe(main)));
    REQUIRE(front.append(text(rest),e));CHECK(front.refine(workers,e)==larch3::parse_status::ready&&ps::same(before,ps::observe(main)));
    FILE* output=tmpfile();REQUIRE(output);REQUIRE(front.dispatch(w,output,dispatch,e));CHECK(dispatch.committed_commands==1&&w.object_count()==16);response(output,shared,scenario,workers,reservation);fclose(output);
    CHECK(unchanged(fa,*a)&&unchanged(fb,*b)&&unchanged(fbase,*base)&&frozen_raw.unchanged(*reference)&&main.allocation_count()>before.allocations&&main.tracked_copy_bytes()>=before.copies);
    larch3::object_handle result{};REQUIRE(w.lookup("owned",result,e));const auto* owned=w.graph_view(result,e);REQUIRE(owned);CHECK(ps::sd::science(*owned,expected,scratch,e));
    const auto once=ps::observe(main);REQUIRE(front.refine(workers,e)==larch3::parse_status::ready&&front.dispatch(w,nullptr,dispatch,e));CHECK(dispatch.committed_commands==1&&ps::same(once,ps::observe(main)));
    for(auto h:held)REQUIRE(w.drop_graph(h,e));CHECK(w.object_count()==1&&ps::sd::science(*owned,expected,scratch,e));fitch_test::frozen kept{*owned};
    char submission[2048]{};snprintf(submission,sizeof submission,"save(owned,\"%s\");load(reloaded,\"%s\");",saved,saved);
    REQUIRE(front.begin(text(submission),e)&&front.refine(workers,e)==larch3::parse_status::ready&&front.dispatch(w,nullptr,dispatch,e));CHECK(dispatch.committed_commands==2);
    larch3::object_handle restored{};REQUIRE(w.lookup("reloaded",restored,e));const auto* loaded=w.graph_view(restored,e);REQUIRE(loaded);CHECK(kept.unchanged(*owned)&&ps::sd::science(*loaded,expected,scratch,e));
    REQUIRE(w.drop_graph(result,e));CHECK(ps::sd::science(*loaded,expected,scratch,e)&&!unlink(saved));
  }CHECK(!main.current()&&!parse.current()&&!scratch.current());
}
} // namespace
int main(){char directory[]="/tmp/ogi-prepared-command-XXXXXX";if(!mkdtemp(directory))return 1;char paths[4][512]{},saved[512]{};const char* names[4]{};
  const ps::sd::model literals[]{ps::sd::base(),ps::sd::donor(),ps::sf::first(),ps::sf::second()};
  for(unsigned i=0;i<4;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);names[i]=paths[i];memory_budget m{32*ps::mib},writer{ps::mib};graph g{};error e{};
    if(!ps::fc::emit(literals[i],g,options(m),e)||!save_native(g,paths[i],writer,e))return 1;}snprintf(saved,sizeof saved,"%s/owned.pb",directory);
  for(unsigned shared=0;shared<2;++shared)for(unsigned scenario=0;scenario<3;++scenario){scientific(names,saved,storage_backend::chain,1,scenario,shared);scientific(names,saved,storage_backend::cdra,4,scenario,shared);}
  for(auto p:names)CHECK(!unlink(p));CHECK(!rmdir(directory));if(!failures)puts("prepared DAG command exact D/U/N payload, copied rows, original expressions, once and source-free P1P4 pass");return failures?1:0;
}
