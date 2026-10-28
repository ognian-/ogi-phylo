#include "final_context_fixture.hpp"
#include "fitch_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/radius_spr_prefix.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"grouped retained budget guard %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{uint8_t bytes[sizeof(T)]{};explicit saved(const T& value){memcpy(bytes,&value,sizeof value);}bool matches(const T& value)const{return !memcmp(bytes,&value,sizeof value);}};
load_options options(memory_budget* memory=nullptr){return {.memory=memory,.workers=1,.max_nodes=128,.max_edges=512};}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
struct bank{memory_budget work{8*mib},score{8*mib};working_tree tree{};radius_spr_parallel_lane lane{.working=&tree,.working_memory=&work,.memory=&score};radius_spr_candidate candidates[35]{};radius_spr_rank rank{};
  radius_spr_ranked_packet_job job(const graph& source,working_tree& main){radius_spr_ranked_packet_job p{};auto& j=p.scan;j.source=&source;j.logical_work=&main;j.logical_score=701;j.logical_ua_score=702;j.options=options();j.options.root_boundary=main.boundary();j.algorithm={2,8,1000000};j.operation={2,128,working_fitch_scoring::affected_ancestors};j.max_moves=1;j.lanes=&lane;j.lane_count=1;j.candidates=candidates;j.candidate_capacity=35;j.ranks=&rank;j.rank_capacity=1;j.trial_history=spr_trial_history::reuse_scratch;return p;}
};
void native(unsigned mode){memory_budget sm{16*mib},mm{16*mib},controller{16*mib},tiny{1};graph source{};working_tree main{};error e{};REQUIRE(fc::emit(star(),source,options(&sm),e)&&main.initialize(source,options(&mm),e,{3}));fitch_test::frozen frozen{source};spr_node before_nodes[10]{};spr_edge before_edges[9]{};for(unsigned i=0;i<10;++i)memcpy(before_nodes+i,&main.node_at(i),sizeof(spr_node));for(unsigned i=0;i<9;++i)memcpy(before_edges+i,&main.edge_at(i),sizeof(spr_edge));ogi::stop_source stop{};if(mode==1)REQUIRE(stop.request_stop());
  {sampling_executor executor{};REQUIRE(executor.initialize(1,{.memory=&controller,.workers=1,.aggregate_owned_bytes=128*mib,.cancellation=stop.get_token()},e));const auto held=controller.current();bank b{};if(mode==2)b.lane.memory=&tiny;auto p=b.job(source,main);radius_spr_retained_prefix_report r{};r.initial_score=811;const saved old_packet{p};const saved old_report{r};const saved old_lane{b.lane};const saved old_candidates{b.candidates};const saved old_rank{b.rank};
    CHECK(!executor.run_radius_spr_retained_prefix(main,p,{2,0,mode?__UINT64_MAX__:0},r,e));
    if(!mode)CHECK(e.code==errc::invalid_graph&&old_packet.matches(p)&&old_report.matches(r)&&old_lane.matches(b.lane)&&old_candidates.matches(b.candidates)&&old_rank.matches(b.rank)&&!b.work.current());
    else CHECK(e.code==(mode==1?errc::unsupported:errc::resource_limit)&&r.attempted&&r.max_scan_ns==__UINT64_MAX__&&!r.budget_exhausted&&r.cancelled==(mode==1)&&!r.score_known&&!r.committed_moves&&!r.completed_packets&&!r.last_checkpoint.available&&!p.checkpoint.available&&old_candidates.matches(b.candidates));
    CHECK(p.scan.logical_score==701&&p.scan.logical_ua_score==702&&main.node_slots()==10&&main.edge_slots()==9&&!main.trial_pending()&&!main.metrics.trial_started&&!b.tree.memory()&&!b.work.current()&&!b.score.current()&&!tiny.current()&&controller.current()==held&&frozen.unchanged(source));for(unsigned i=0;i<10;++i)CHECK(!memcmp(before_nodes+i,&main.node_at(i),sizeof(spr_node)));for(unsigned i=0;i<9;++i)CHECK(!memcmp(before_edges+i,&main.edge_at(i),sizeof(spr_edge)));
  }CHECK(!controller.current());
}
bool payload(const fitch_test::frozen& f,const graph& g){bool equal=f.count==fitch_test::frozen::size(g);if(equal)f.transfer(g,nullptr,equal);return equal&&!memcmp(&f.metrics,&g.metrics,sizeof f.metrics)&&!memcmp(&f.genomes,&g.genome_storage.metrics(),sizeof f.genomes);}
bool drained(const larch3::resident_spr_checkpoint_report& r){if(r.controller.current_bytes||r.main_working.current_bytes||r.output.current_bytes)return false;for(unsigned i=0;i<4;++i)if(r.lane_working[i].current_bytes||r.lane_scoring[i].current_bytes)return false;return true;}
void resident(const char* path){memory_budget main{64*mib};error e{};larch3::workspace_options o{};o.workers=1;o.aggregate_bytes=512*mib;o.controller_bytes=16*mib;o.working_bytes=8*mib;o.score_bytes=1;o.output_bytes=16*mib;o.max_nodes=128;o.max_edges=512;o.max_search_nodes=64;o.max_search_leaves=16;o.tile_sites=2;o.max_active_sites=8;o.max_node_site_work=1000000;o.radius_scoring=working_fitch_scoring::affected_ancestors;
  {larch3::workspace w{main,o};larch3::object_handle source{};REQUIRE(w.load("source",path,source,e));const auto* g=w.graph_view(source,e);REQUIRE(g);fitch_test::frozen frozen{*g};const auto held=main.current();auto out=source;larch3::resident_spr_checkpoint_report r{};
    CHECK(!w.spr_checkpoint("failed",source,{2,128,35,0,0,__UINT64_MAX__,2},out,r,e)&&e.code==errc::resource_limit);
    CHECK(r.attempted&&!r.scanned&&!r.published&&!r.retained.budget_exhausted&&!r.retained.committed_moves&&r.retained.max_scan_ns==__UINT64_MAX__&&drained(r)&&out.owner==source.owner&&out.slot==source.slot&&out.generation==source.generation&&w.object_count()==1&&w.graph_view(source,e)==g&&main.current()==held&&payload(frozen,*g));
  }CHECK(!main.current());
}
void authored(){memory_budget main{64*mib},parser{16*mib};error e{};
  {larch3::workspace w{main,{}};larch3::command_frontend f{parser};const auto held=main.current(),allocations=main.allocation_count();
    const struct {const char* command;const char* diagnostic;} bad[]{
      {"spr_checkpoint(bad,missing,scan(2,128,35),retain(2,0));","scan("},
      {"spr_checkpoint(bad,missing,scan(2,128,35,1),retain(2));","retain("},
      {"spr_checkpoint(bad,missing,scan(2,128,35,1),retain(0,0));","COMMITS"},
      {"spr_checkpoint(bad,missing,scan(2,128,35,1),retain(2,17));","ROWS"},
      {"spr_checkpoint(bad,missing,scan(2,128,35,1),retain(2,0,18446744073709551615));","MS"},
      {"spr_checkpoint(bad,missing,scan(2,128,35,1),retain(2,0,1+1));","MS"},
      {"spr_checkpoint(bad,missing,scan(2,128,35,0),retain(2,0,0));","PACKETS"}};
    for(const auto& c:bad){larch3::dispatch_result result{};const byte_view input{reinterpret_cast<const uint8_t*>(c.command),strlen(c.command)};const bool okay=f.begin(input,e)&&f.refine(1,e)==larch3::parse_status::ready&&f.dispatch(w,nullptr,result,e);CHECK(!okay&&strstr(e.message,c.diagnostic)&&!result.committed_commands&&!w.object_count()&&main.current()==held&&main.allocation_count()==allocations);}
    constexpr const char* valid[]{"spr_checkpoint(bad,missing,2,128,35,1);","spr_checkpoint(bad,missing,2,128,35,1,0);","spr_checkpoint(bad,missing,2,128,35,1,0,0);","spr_checkpoint(bad,missing,scan(2,128,35,1),retain(2,0));","spr_checkpoint(bad,missing,scan(2,128,35,0),retain(2,0,1));"};
    for(const auto command:valid){larch3::dispatch_result result{};const byte_view input{reinterpret_cast<const uint8_t*>(command),strlen(command)};REQUIRE(f.begin(input,e)&&f.refine(1,e)==larch3::parse_status::ready);CHECK(!f.dispatch(w,nullptr,result,e)&&strstr(e.message,"unknown workspace object")&&!result.committed_commands&&!w.object_count()&&main.current()==held&&main.allocation_count()==allocations);}
  }CHECK(!main.current()&&!parser.current());
}
}
int main(){char directory[]="/tmp/ogi-grouped-budget-guard-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget sm{16*mib},writer{8*mib};graph source{};error e{};if(!fc::emit(star(),source,options(&sm),e)||!save_native(source,path,writer,e))return 1;}
  for(unsigned mode=0;mode<3;++mode)native(mode);resident(path);authored();CHECK(!unlink(path)&&!rmdir(directory));return failures?1:0;
}
