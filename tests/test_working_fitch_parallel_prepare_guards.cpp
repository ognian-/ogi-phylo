#include "final_context_fixture.hpp"
#include "fitch_fixture.hpp"
#include "../src/working_fitch_internal.hpp"
#include <ogi_phylo/radius_spr_prefix.hpp>
#include <ogi_phylo/sampling.hpp>
#include <stdio.h>
#include <string.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace wd=working_fitch_detail;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"parallel index guard %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget* memory=nullptr){return {.memory=memory,.workers=1,.max_nodes=128,.max_edges=512};}
fitch_options algorithm(){fitch_options a{1,8,1000000};a.support_cache_rows=1;return a;}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);for(unsigned p=0;p<3;++p)m.state[2+i][p]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
struct fixture{memory_budget sm{16*mib},mm{16*mib};graph source{};working_tree main{};bool initialize(error& e){return fc::emit(star(),source,options(&sm),e)&&main.initialize(source,options(&mm),e,{3});}};
void stream_ranges(){fixture f{};error e{};REQUIRE(f.initialize(e));fitch_test::frozen frozen{f.source};memory_budget retained{8*mib},a{8*mib},b{8*mib},query{8*mib};
  {wd::scan_index index{retained};working_fitch_index_metrics observed{};REQUIRE(index.prepare_begin(f.main,algorithm(),working_fitch_leaf_access::stream,observed,e));CHECK(!index.prepared()&&index.preparation_sites()==3);wd::scan_index::query_lane unbound{};CHECK(!index.bind_lane(f.main,query,unbound,e)&&e.code==errc::invalid_graph&&!query.current());
    wd::scan_index::preparation_lane lanes[2]{};lanes[0].memory=&a;lanes[0].begin=0;lanes[0].end=1;lanes[1].memory=&b;lanes[1].begin=1;lanes[1].end=3;
    REQUIRE(index.prepare_range(lanes[0],e)&&index.prepare_range(lanes[1],e));CHECK(lanes[0].completed&&lanes[1].completed&&lanes[1].work.leaf_cursor_initializations==8&&lanes[1].work.leaf_cursor_entries==18&&lanes[1].work.leaf_cursor_advances==26);
    REQUIRE(index.prepare_finish(lanes,2,observed,e));CHECK(index.prepared()&&observed.prepared&&index.baseline_score()==18&&!index.baseline_ua_score()&&observed.baseline_node_site_cells==30&&observed.baseline_edge_site_cells==27&&observed.support_cache_rows==1&&observed.support_cache_build_cells==3&&!a.current()&&!b.current());
    spr_result move{};spr_trial_token token{};REQUIRE(f.main.begin_trial(4,5,move,token,e));uint64_t score{},ua{};working_fitch_index_metrics trial{};REQUIRE(index.score_trial(f.main,move,algorithm(),trial,score,ua,e));CHECK(score==15&&!ua);REQUIRE(f.main.rollback_scratch_trial(token,e));index.release();CHECK(!retained.current()&&!query.current()&&frozen.unchanged(f.source));
  }CHECK(!retained.current()&&!a.current()&&!b.current());
}
// Overlap/gap inputs are private finish-contract negatives, run sequentially.
// The quota case is a real failed worker allocation after another range filled.
void rejected_ranges(unsigned mode){fixture f{};error e{};REQUIRE(f.initialize(e));fitch_test::frozen frozen{f.source};memory_budget retained{8*mib},a{8*mib},b{8*mib},tiny{1},query{8*mib};
  {wd::scan_index index{retained};working_fitch_index_metrics observed{};REQUIRE(index.prepare_begin(f.main,algorithm(),working_fitch_leaf_access::stream,observed,e));
    {wd::scan_index::preparation_lane lanes[2]{};lanes[0].memory=&a;lanes[0].begin=0;lanes[0].end=mode==1?2:1;lanes[1].memory=mode==2?&tiny:mode==3?&f.sm:&b;lanes[1].begin=mode==0?2:1;lanes[1].end=3;
      REQUIRE(index.prepare_range(lanes[0],e));const bool second=index.prepare_range(lanes[1],e);CHECK(second==(mode<2));if(mode>=2)CHECK(e.code==(mode==2?errc::resource_limit:errc::invalid_graph)&&!lanes[1].completed);
      CHECK(!index.prepare_finish(lanes,2,observed,e)&&!index.prepared());wd::scan_index::query_lane binding{};CHECK(!index.bind_lane(f.main,query,binding,e)&&e.code==errc::invalid_graph&&!query.current());index.release();
    }CHECK(!retained.current()&&!a.current()&&!b.current()&&!tiny.current()&&frozen.unchanged(f.source));
  }
}
struct bank{memory_budget work[4]{memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib}},score[4]{memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib}};working_tree trees[4]{};radius_spr_parallel_lane lanes[4]{};radius_spr_candidate candidates[36]{};radius_spr_rank ranks[2]{};
  bank(){for(unsigned i=0;i<4;++i)lanes[i]={.working=trees+i,.working_memory=work+i,.memory=score+i};for(unsigned i=0;i<36;++i)candidates[i].src=901+i;ranks[1].src=977;}
  radius_spr_ranked_packet_job job(fixture& f,uint64_t cap){radius_spr_ranked_packet_job p{};auto& j=p.scan;j.source=&f.source;j.logical_work=&f.main;j.logical_score=701;j.logical_ua_score=702;j.options=options();j.options.root_boundary=f.main.boundary();j.algorithm=algorithm();j.operation={2,cap,working_fitch_scoring::affected_ancestors};j.max_moves=1;j.lanes=lanes;j.lane_count=4;j.candidates=candidates;j.candidate_capacity=35;j.ranks=ranks;j.rank_capacity=1;j.trial_history=spr_trial_history::reuse_scratch;return p;}
};
void coordinator(unsigned mode){fixture f{};error e{};REQUIRE(f.initialize(e));fitch_test::frozen frozen{f.source};memory_budget controller{16*mib},tiny{1};ogi::stop_source stop{};if(mode==2)REQUIRE(stop.request_stop());spr_node nodes[10]{};spr_edge edges[9]{};const spr_node* pointers[10]{};for(unsigned i=0;i<10;++i){pointers[i]=&f.main.node_at(i);memcpy(nodes+i,pointers[i],sizeof(spr_node));}for(unsigned i=0;i<9;++i)memcpy(edges+i,&f.main.edge_at(i),sizeof(spr_edge));
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib,.cancellation=stop.get_token()},e));const auto held=controller.current();bank b{};if(mode==1)b.lanes[1].memory=&tiny;auto p=b.job(f,mode?56:55);radius_spr_candidate previous[35]{};memcpy(previous,b.candidates,sizeof previous);radius_spr_retained_prefix_report r{};
    CHECK(!executor.run_radius_spr_retained_prefix(f.main,p,{2,1},r,e)&&e.code==(mode==2?errc::unsupported:errc::resource_limit));
    CHECK(!r.score_known&&!r.committed_moves&&!r.attempted_packets&&!r.completed_packets&&!r.last_checkpoint.available&&!p.checkpoint.available&&!p.scan.report.scan.ranked_moves&&p.scan.logical_score==701&&p.scan.logical_ua_score==702&&!f.main.trial_pending()&&!f.main.metrics.trial_started&&f.main.node_slots()==10&&f.main.edge_slots()==9&&!memcmp(previous,b.candidates,sizeof previous)&&b.candidates[35].src==936&&b.ranks[1].src==977&&controller.current()==held&&!tiny.current()&&frozen.unchanged(f.source));
    if(!mode)CHECK(r.last_checkpoint.counted_pairs==55&&r.cohort.cache_builds==1&&r.cohort.cache_preparation.prepared&&r.cohort.cache_preparation.baseline_node_site_cells==30&&r.cohort.cache_preparation.baseline_edge_site_cells==27&&p.scan.report.scan.query_count==1);
    if(mode==1)CHECK(r.cohort.cache_build_attempts==1&&!r.cohort.cache_builds&&!r.cohort.cache_preparation.prepared);
    if(mode==2)CHECK(r.cancelled&&!r.cohort.forks_attempted&&!r.cohort.cache_build_attempts);
    for(unsigned i=0;i<4;++i)CHECK(b.lanes[i].status!=sampling_job_status::running&&!b.trees[i].memory()&&!b.trees[i].source()&&!b.work[i].current()&&!b.score[i].current()&&!b.score[i].scratch_current());for(unsigned i=0;i<10;++i)CHECK(pointers[i]==&f.main.node_at(i)&&!memcmp(nodes+i,pointers[i],sizeof(spr_node)));for(unsigned i=0;i<9;++i)CHECK(!memcmp(edges+i,&f.main.edge_at(i),sizeof(spr_edge)));
  }CHECK(!controller.current());
}
}
int main(){stream_ranges();for(unsigned mode=0;mode<4;++mode)rejected_ranges(mode);for(unsigned mode=0;mode<3;++mode)coordinator(mode);return failures?1:0;}
