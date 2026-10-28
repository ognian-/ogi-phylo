#include "final_context_fixture.hpp"
#include "fitch_fixture.hpp"
#include "radius_spr_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/radius_spr_prefix.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/working_fitch.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace rt=radius_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"retained prefix guard %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget* memory=nullptr){return {.memory=memory,.workers=1,.max_nodes=128,.max_edges=512};}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
struct bank{memory_budget work{8*mib},score{8*mib};working_tree tree{};radius_spr_parallel_lane lane{.working=&tree,.working_memory=&work,.memory=&score};radius_spr_candidate candidates[36]{};radius_spr_rank ranks[2]{};
  radius_spr_ranked_packet_job job(const graph& source,working_tree& main,uint64_t cap){radius_spr_ranked_packet_job p{};auto& j=p.scan;j.source=&source;j.logical_work=&main;j.logical_score=701;j.logical_ua_score=702;j.options=options();j.options.root_boundary=main.boundary();j.algorithm={2,8,1000000};j.algorithm.support_cache_rows=1;j.operation={2,cap,working_fitch_scoring::affected_ancestors};j.max_moves=1;j.lanes=&lane;j.lane_count=1;j.candidates=candidates;j.candidate_capacity=35;j.ranks=ranks;j.rank_capacity=1;j.trial_history=spr_trial_history::reuse_scratch;for(unsigned i=0;i<36;++i)candidates[i].src=901+i;ranks[1].src=977;return p;}
};
bool restored(const working_tree& w,const rt::model& m){if(w.node_slots()!=m.slots||w.edge_slots()!=m.edge_slots||w.live_node_count()!=m.count)return false;for(uint64_t n=0;n<m.slots;++n){const auto& a=w.node_at(n);const auto& b=m.nodes[n];if(a.active!=b.active)return false;if(!a.active)continue;if(a.kind!=b.kind||a.child_count!=b.degree)return false;auto edge=a.first_child;for(uint64_t c=0;c<b.degree;++c){if(edge==spr_no_id||w.edge_at(edge).child!=b.children[c])return false;edge=w.edge_at(edge).next;}if(edge!=spr_no_id)return false;}for(uint64_t e=0;e<m.edge_slots;++e){const auto& a=w.edge_at(e);const auto& b=m.edges[e];if(a.active!=b.active||(a.active&&(a.parent!=b.parent||a.child!=b.child||memcmp(&a.weight,&b.weight,4))))return false;}return true;}
void native(unsigned mode){memory_budget sm{16*mib},mm{16*mib},controller{16*mib},query{8*mib};graph source{};working_tree main{};error e{};REQUIRE(fc::emit(star(),source,options(&sm),e)&&main.initialize(source,options(&mm),e,{3}));fitch_test::frozen frozen{source};rt::model expected{};REQUIRE(expected.initialize(source));const spr_node* pointers[10]{};for(unsigned n=0;n<10;++n)pointers[n]=&main.node_at(n);ogi::stop_source stop{};if(mode==2)REQUIRE(stop.request_stop());
  {sampling_executor executor{};REQUIRE(executor.initialize(1,{.memory=&controller,.workers=1,.aggregate_owned_bytes=128*mib,.cancellation=stop.get_token()},e));const auto held=controller.current();bank b{};auto p=b.job(source,main,mode?60:55);radius_spr_candidate old[35]{};memcpy(old,b.candidates,sizeof old);radius_spr_retained_prefix_report r{};
    CHECK(!executor.run_radius_spr_retained_prefix(main,p,{2,1},r,e)&&e.code==(mode==2?errc::unsupported:errc::resource_limit));
    CHECK(!main.trial_pending()&&!p.checkpoint.available&&!r.last_checkpoint.available&&!r.converged&&!r.prefix_no_improvement&&!r.commit_limit_reached&&r.attempted_scans==(mode==1?2u:1u)&&!b.tree.memory()&&!b.tree.source()&&!b.work.current()&&!b.score.current()&&!b.score.scratch_current()&&controller.current()==held&&b.candidates[35].src==936&&b.ranks[1].src==977&&frozen.unchanged(source));for(unsigned n=0;n<10;++n)CHECK(pointers[n]==&main.node_at(n));
    if(mode!=1)CHECK(!r.score_known&&!r.committed_moves&&!r.completed_scans&&p.scan.logical_score==701&&p.scan.logical_ua_score==702&&!main.metrics.trial_started&&!main.metrics.trial_committed&&restored(main,expected)&&!memcmp(old,b.candidates,sizeof old));
    if(!mode)CHECK(r.last_checkpoint.counted_pairs==55&&!r.completed_packets&&!r.attempted_packets&&!r.cancelled);
    if(mode==2)CHECK(r.cancelled&&!r.cohort.forks_attempted&&!r.attempted_packets);
    if(mode==1){REQUIRE(expected.valid(4,5));const auto move=expected.apply(4,5);(void)move;uint64_t score{},ua{};int32_t assigned[rt::capacity][3]{};REQUIRE(expected.score(score,ua,assigned));CHECK(score==5&&!ua&&restored(main,expected)&&main.metrics.trial_committed==1&&main.metrics.trial_started==1&&r.score_known&&r.initial_score==6&&!r.initial_ua_score&&r.score==5&&!r.ua_score&&r.committed_moves==1&&r.completed_scans==1&&r.completed_packets==1&&r.last_checkpoint.counted_pairs==60&&r.last_move.src==4&&r.last_move.dst==5&&p.scan.logical_score==5&&!p.scan.logical_ua_score&&!r.cancelled&&!r.cohort.execution.lookup_attempted);
      working_fitch_metrics verified{};REQUIRE(score_working_tree(main,query,{2,8,1000000},working_fitch_leaf_access::stream,verified,e));CHECK(verified.score==5&&!verified.ua_score&&!query.current());}
  }CHECK(!controller.current());
}
bool payload(const fitch_test::frozen& f,const graph& g){bool equal=f.count==fitch_test::frozen::size(g);if(equal)f.transfer(g,nullptr,equal);return equal&&!memcmp(&f.metrics,&g.metrics,sizeof f.metrics)&&!memcmp(&f.genomes,&g.genome_storage.metrics(),sizeof f.genomes);}
bool drained(const larch3::resident_spr_checkpoint_report& r){if(r.controller.current_bytes||r.main_working.current_bytes||r.output.current_bytes)return false;for(unsigned i=0;i<4;++i)if(r.lane_working[i].current_bytes||r.lane_scoring[i].current_bytes)return false;return true;}
void resident(const char* path){memory_budget main{64*mib};error e{};larch3::workspace_options o{};o.workers=1;o.aggregate_bytes=512*mib;o.controller_bytes=16*mib;o.working_bytes=o.score_bytes=8*mib;o.output_bytes=16*mib;o.max_nodes=128;o.max_edges=512;o.max_search_nodes=64;o.max_search_leaves=16;o.tile_sites=2;o.max_active_sites=8;o.max_node_site_work=1000000;o.radius_scoring=working_fitch_scoring::affected_ancestors;
  {larch3::workspace w{main,o};larch3::object_handle source{};REQUIRE(w.load("source",path,source,e));const auto* g=w.graph_view(source,e);REQUIRE(g);fitch_test::frozen frozen{*g};const auto held=main.current();auto out=source;larch3::resident_spr_checkpoint_report r{};
    CHECK(!w.spr_checkpoint("failed",source,{2,60,35,1,1,0,2},out,r,e)&&e.code==errc::resource_limit);
    CHECK(r.attempted&&!r.scanned&&!r.published&&!r.verified&&r.retained.score_known&&r.retained.initial_score==6&&r.retained.score==5&&!r.retained.ua_score&&r.retained.committed_moves==1&&r.retained.completed_scans==1&&r.retained.attempted_scans==2&&r.retained.last_checkpoint.counted_pairs==60&&!r.retained.last_checkpoint.available&&drained(r)&&out.owner==source.owner&&out.slot==source.slot&&out.generation==source.generation&&w.object_count()==1&&w.graph_view(source,e)==g&&main.current()==held&&payload(frozen,*g));
  }CHECK(!main.current());
}
}
int main(){char directory[]="/tmp/ogi-retained-prefix-guard-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget sm{16*mib},writer{8*mib};graph source{};error e{};if(!fc::emit(star(),source,options(&sm),e)||!save_native(source,path,writer,e))return 1;}
  for(unsigned mode=0;mode<3;++mode)native(mode);resident(path);CHECK(!unlink(path)&&!rmdir(directory));return failures?1:0;
}
