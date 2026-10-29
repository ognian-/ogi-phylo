#include "final_context_fixture.hpp"
#include "fitch_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"cached checkpoint guard %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& m){return {.memory=&m,.max_nodes=128,.max_edges=512};}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);m.state[2+i][1]=1;m.state[2+i][2]=i==7;fc::add(m,1,2+i,i,float(i+2));}return m;}
larch3::workspace_options settings(bool indexed,uint64_t output=32*mib){larch3::workspace_options o{};o.storage=storage_backend::chain;o.workers=1;o.aggregate_bytes=512*mib;o.controller_bytes=16*mib;o.working_bytes=o.score_bytes=8*mib;o.output_bytes=output;o.max_nodes=128;o.max_edges=512;o.max_search_nodes=64;o.max_search_leaves=16;o.tile_sites=2;o.max_active_sites=8;o.max_node_site_work=1000000;o.radius_scoring=indexed?working_fitch_scoring::affected_ancestors:working_fitch_scoring::full_tree;return o;}
bool handle(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
bool payload(const fitch_test::frozen& f,const graph& g){bool equal=f.count==fitch_test::frozen::size(g);if(equal)f.transfer(g,nullptr,equal);return equal&&!memcmp(&f.metrics,&g.metrics,sizeof f.metrics)&&!memcmp(&f.genomes,&g.genome_storage.metrics(),sizeof f.genomes);}
bool drained(const larch3::resident_spr_checkpoint_report& r){if(r.controller.current_bytes||r.main_working.current_bytes||r.extra_scoring.current_bytes)return false;for(unsigned i=0;i<4;++i)if(r.lane_working[i].current_bytes||r.lane_scoring[i].current_bytes)return false;return true;}
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* s,error& e){larch3::dispatch_result r{};return f.begin(text(s),e)&&f.refine(1,e)==larch3::parse_status::ready&&f.dispatch(w,nullptr,r,e)&&r.committed_commands==1;}
void typed(const char* path,bool indexed){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,settings(indexed)};larch3::object_handle source{},prior{};
    REQUIRE(w.load("source",path,source,e));const auto* g=w.graph_view(source,e);REQUIRE(g);fitch_test::frozen frozen{*g};
    larch3::resident_spr_checkpoint_report r{};REQUIRE(w.spr_checkpoint("prior",source,{2,56,5,4},prior,r,e));
    REQUIRE(r.published&&r.score==7);const auto before=main.current();
    constexpr uint64_t invalid[]{17,~uint64_t{0}};
    for(const auto rows:invalid){auto out=prior;CHECK(!w.spr_checkpoint("bad",source,{2,56,5,4,rows},out,r,e)&&e.code==errc::invalid_graph);
      CHECK(handle(out,prior)&&r.operation.support_cache_rows==rows&&!r.attempted&&!r.published&&drained(r)&&w.object_count()==2&&main.current()==before&&payload(frozen,*g));}
    auto out=prior;
    if(!indexed){CHECK(!w.spr_checkpoint("bad",source,{2,56,5,4,1},out,r,e)&&e.code==errc::invalid_graph&&!r.attempted&&handle(out,prior)&&w.object_count()==2);}
    else {REQUIRE(w.spr_checkpoint("empty",source,{2,56,5,1,1},out,r,e));
      CHECK(r.scanned&&!r.checkpoint.available&&!r.published&&r.scan.scan.index.support_cache_rows==1&&drained(r)&&handle(out,prior)&&w.object_count()==2&&payload(frozen,*g));}
    REQUIRE(w.graph_view(prior,e));CHECK(payload(frozen,*g));
  }CHECK(!main.current());
}
void late_output(const char* path,bool parallel=false){memory_budget main{64*mib};error e{};auto o=settings(true,1);
  if(parallel){o.fitch_generate_lanes=o.fitch_verify_lanes=4;o.emission=fitch_emission::transition_journal;}
  {larch3::workspace w{main,o};larch3::object_handle source{};REQUIRE(w.load("source",path,source,e));
    const auto* g=w.graph_view(source,e);REQUIRE(g);fitch_test::frozen frozen{*g};auto out=source;
    larch3::resident_spr_checkpoint_report r{};CHECK(!w.spr_checkpoint("bad",source,{2,56,5,4,1},out,r,e)&&e.code==errc::resource_limit);
    CHECK(r.scanned&&r.checkpoint.available&&!r.published&&!r.output.current_bytes&&drained(r)&&handle(out,source)&&w.object_count()==1&&payload(frozen,*g));
    CHECK(r.scan.scan.index.support_cache_rows==1&&r.scan.scan.index.edge_site_cells==360&&r.support_cache_copy_bytes==2016);
  }CHECK(!main.current());
}
void final_plan_guards(const char* path){
  for(unsigned variant=0;variant<5;++variant){memory_budget main{64*mib};error e{};auto o=settings(true);
    if(variant<2)o.fitch_generate_lanes=variant?65:0;
    else if(variant<4)o.fitch_verify_lanes=variant==3?65:0;
    else o.fitch_generate_lanes=4; // The default two-pass emitter cannot generate in parallel.
    {larch3::workspace w{main,o};larch3::object_handle source{};REQUIRE(w.load("source",path,source,e));
      const auto* g=w.graph_view(source,e);REQUIRE(g);fitch_test::frozen frozen{*g};const auto current=main.current();auto out=source;
      larch3::resident_spr_checkpoint_report r{};CHECK(!w.spr_checkpoint("bad",source,{2,56,5,4,1},out,r,e)&&e.code==errc::invalid_graph);
      CHECK(!r.attempted&&!r.scanned&&!r.published&&drained(r)&&handle(out,source)&&w.object_count()==1&&main.current()==current&&payload(frozen,*g));
    }CHECK(!main.current());
  }
}
void final_reservation(const char* path){memory_budget main{64*mib};error e{};auto o=settings(true);o.fitch_generate_lanes=o.fitch_verify_lanes=8;
  o.emission=fitch_emission::transition_journal;o.aggregate_bytes=191*mib;
  {larch3::workspace w{main,o};larch3::object_handle source{};REQUIRE(w.load("source",path,source,e));
    const auto* g=w.graph_view(source,e);REQUIRE(g);fitch_test::frozen frozen{*g};const auto current=main.current();auto out=source;
    larch3::resident_spr_checkpoint_report r{};CHECK(!w.spr_checkpoint("bad",source,{2,56,5,4,1},out,r,e)&&e.code==errc::resource_limit);
    // Main64 + CTRL16 + scan WORK8/SCORE8 + private MAIN8/OUTPUT32 + seven extra SCORE8 limits.
    CHECK(r.reserved_bytes==192*mib&&!r.attempted&&!r.published&&drained(r)&&handle(out,source)&&w.object_count()==1&&main.current()==current&&payload(frozen,*g));
  }CHECK(!main.current());
}
void final_journal_limit(const char* path){memory_budget main{64*mib};error e{};auto o=settings(true);o.fitch_generate_lanes=o.fitch_verify_lanes=4;
  o.emission=fitch_emission::transition_journal;o.max_journal_entries=0;
  {larch3::workspace w{main,o};larch3::object_handle source{};REQUIRE(w.load("source",path,source,e));
    const auto* g=w.graph_view(source,e);REQUIRE(g);fitch_test::frozen frozen{*g};auto out=source;
    larch3::resident_spr_checkpoint_report r{};CHECK(!w.spr_checkpoint("bad",source,{2,56,5,4,1},out,r,e)&&e.code==errc::resource_limit);
    CHECK(r.scanned&&r.checkpoint.available&&r.parallel_generation.started&&!r.parallel_generation.completed&&!r.parallel_verification.started&&
      !r.verified&&!r.published&&!r.output.current_bytes&&drained(r)&&handle(out,source)&&w.object_count()==1&&payload(frozen,*g));
  }CHECK(!main.current());
}
void authored_bounds(){memory_budget main{64*mib},parser{16*mib};error e{};
  {larch3::workspace w{main,settings(true)};larch3::command_frontend f{parser};
    constexpr const char* commands[]{"spr_checkpoint(bad,missing,2,56,5,4,17);","spr_checkpoint(bad,missing,2,56,5,4,18446744073709551616);"};
    for(const auto command:commands)CHECK(!submit(f,w,command,e)&&strstr(e.message,"ROWS")&&!w.object_count());
  }CHECK(!main.current()&&!parser.current());
}
}
int main(){char directory[]="/tmp/ogi-cached-checkpoint-guard-XXXXXX";if(!mkdtemp(directory))return 1;
  char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget sm{32*mib},writer{8*mib};graph source{};error e{};
    if(!fc::emit(star(),source,options(sm),e)||!save_native(source,path,writer,e))return 1;}
  typed(path,true);typed(path,false);late_output(path);late_output(path,true);final_plan_guards(path);final_reservation(path);final_journal_limit(path);authored_bounds();CHECK(!unlink(path)&&!rmdir(directory));
  return failures?1:0;
}
