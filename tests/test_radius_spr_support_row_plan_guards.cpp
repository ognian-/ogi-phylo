#include "final_context_fixture.hpp"
#include "fitch_fixture.hpp"
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <stdio.h>
#include <string.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"support row planning guard %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget* memory=nullptr){return {.memory=memory,.storage=storage_backend::chain,.workers=1,.max_nodes=128,.max_edges=512};}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);m.state[2+i][1]=1;m.state[2+i][2]=i==7;fc::add(m,1,2+i,i,float(i+2));}return m;}
struct bank{memory_budget working{8*mib},scoring{8*mib};working_tree tree{};radius_spr_parallel_lane lane{.working=&tree,.working_memory=&working,.memory=&scoring};radius_spr_candidate candidates[5]{};radius_spr_rank ranks[2]{};
  radius_spr_ranked_packet_job job(const graph& source,uint64_t rows){radius_spr_ranked_packet_job p{};auto& j=p.scan;j.source=&source;j.options=options();j.algorithm={2,8,1000000};j.algorithm.support_cache_rows=rows;j.operation={2,55,working_fitch_scoring::affected_ancestors};j.max_moves=1;j.lanes=&lane;j.lane_count=1;j.candidates=candidates;j.candidate_capacity=5;j.ranks=ranks;j.rank_capacity=1;j.trial_history=spr_trial_history::reuse_scratch;for(unsigned i=0;i<5;++i)candidates[i].src=701+i;ranks[1].src=917;return p;}
};
// Full CAP rejection still precedes caller packet writes. Private preview work
// is legitimate before that fence and must retire with its controller owner.
void fence(unsigned mode){memory_budget sm{16*mib},controller{16*mib};graph source{};error e{};
  REQUIRE(fc::emit(star(),source,options(&sm),e));fitch_test::frozen frozen{source};ogi::stop_source stop{};if(mode==1)REQUIRE(stop.request_stop());
  {sampling_executor executor{};REQUIRE(executor.initialize(1,{.memory=&controller,.workers=1,.aggregate_owned_bytes=128*mib,.cancellation=stop.get_token()},e));const auto held=controller.current();bank b{};auto p=b.job(source,mode==2?0:1);radius_spr_candidate previous[5]{};memcpy(previous,b.candidates,sizeof previous);sampling_spr_batch_metrics batch{};
    const bool okay=mode==3?executor.run_radius_spr_ranked_packets(p,batch,e):executor.run_radius_spr_ranked_prefix(p,2,batch,e);const auto& scan=p.scan.report.scan;const auto& index=scan.index;
    CHECK(!okay&&e.code==(mode==1?errc::unsupported:errc::resource_limit)&&!memcmp(previous,b.candidates,sizeof previous)&&b.ranks[0].candidate_index==spr_no_id&&b.ranks[1].src==917&&!scan.ranked_moves&&!p.checkpoint.available&&!batch.submitted&&!p.packets.attempted_packets&&!p.packets.completed_packets);
    CHECK(controller.current()==held&&!b.scoring.current()&&!b.scoring.scratch_current()&&!b.tree.trial_pending()&&frozen.unchanged(source));
    if(mode==1)CHECK(scan.cancelled&&!scan.baseline_scored&&!index.support_cache_request_planned&&!index.support_cache_plan_pairs&&!index.support_cache_plan_bytes&&!b.working.current());
    else{CHECK(scan.baseline_scored&&scan.baseline_score==8&&scan.baseline_ua_score==1&&scan.pairs==56&&b.tree.usable()&&!b.tree.metrics.trial_started&&!b.tree.metrics.trial_committed);
      if(mode==0)CHECK(index.support_cache_request_planned&&index.support_cache_plan_pairs==5&&index.support_cache_plan_bytes&&index.support_cache_plan_weight&&index.support_cache_rows==1);
      else CHECK(!index.support_cache_request_planned&&!index.support_cache_plan_pairs&&!index.support_cache_plan_bytes&&index.support_cache_rows==(mode==3?1u:0u));}
  }CHECK(!controller.current()&&!controller.scratch_current());
}
}
int main(){for(unsigned mode=0;mode<4;++mode)fence(mode);return failures?1:0;}
