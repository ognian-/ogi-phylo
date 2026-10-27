#include "final_context_fixture.hpp"
#include "../src/radius_spr_internal.hpp"
#include <ogi_phylo/compact_snapshot.hpp>
#include <ogi_phylo/radius_spr_walk.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <stdio.h>
#include <string.h>
using namespace ogi_phylo;
namespace fc=final_context_test;using policy=radius_spr_source_policy;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"source condensation guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
load_options options(memory_budget* memory=nullptr){return {.memory=memory,.storage=storage_backend::cdra,.genomes=genome_mode::copied,.force_hash_collisions=true,.workers=1,.max_nodes=64,.max_edges=256};}
// The first sibling is5, although4 has the smaller node ID. Leaf3 has the
// same A genome under another parent. No names or destinations are removed.
fc::model tiny(unsigned genomes=0){fc::model m{};m.nodes=6;m.state[0][0]=1;m.name[3]='c';m.name[4]='a';m.name[5]='b';if(genomes){m.state[4][0]=1;m.state[5][genomes==1?1:0]=1;}
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,2,5,0,5);fc::add(m,2,4,1,4);return m;}
struct bank{memory_budget work[4]{memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib}},score[4]{memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib}};
  working_tree trees[4]{};radius_spr_parallel_lane lanes[4]{};radius_spr_candidate candidates[9]{};radius_spr_rank ranks[3]{};radius_spr_walk_step steps[2]{};
  bank(){for(unsigned i=0;i<4;++i)lanes[i]={.working=trees+i,.working_memory=work+i,.memory=score+i};candidates[8].src=917;ranks[2].src=918;steps[1].chosen_index=919;}
  radius_spr_parallel_job job(const graph& source,uint64_t cap=6){radius_spr_parallel_job p{};p.id=16;p.source=&source;p.options=options();p.options.root_boundary={&source.genome_storage,source.nodes[source.root].genome};p.algorithm={2,8,1000000};p.operation={2,cap};p.max_moves=2;p.lanes=lanes;p.lane_count=4;
    p.candidates=candidates;p.candidate_capacity=8;p.ranks=ranks;p.rank_capacity=3;p.trial_history=spr_trial_history::reuse_scratch;p.source_policy=policy::identical_sibling_leaves;return p;}
};
void closed(const bank& b,bool retired=false){for(unsigned i=0;i<4;++i){CHECK(!b.score[i].current()&&!b.score[i].scratch_current()&&!b.trees[i].trial_pending());if(retired)CHECK(!b.trees[i].memory()&&!b.work[i].current());else if(b.lanes[i].initialized)CHECK(b.trees[i].node_slots()==6&&b.trees[i].edge_slots()==5&&!b.trees[i].metrics.trial_committed&&b.trees[i].metrics.trial_started==b.trees[i].metrics.trial_rolled_back);}
  CHECK(b.candidates[8].src==917&&b.ranks[2].src==918&&b.steps[1].chosen_index==919);}
void direct(){memory_budget memory{16*mib},controller{16*mib};graph source{};error e{};REQUIRE(fc::emit(tiny(),source,options(&memory),e));fitch_test::frozen frozen{source};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));
    {bank b{};auto p=b.job(source);p.source_policy=policy(255);sampling_spr_batch_metrics batch{};batch.submitted=77;const saved old{p};const saved old_batch{batch};const saved lanes{b.lanes};const saved candidates{b.candidates};const saved ranks{b.ranks};const auto allocations=controller.allocation_count();
      CHECK(!executor.run_radius_spr_parallel(p,batch,e)&&e.code==errc::invalid_graph&&old.matches(p)&&old_batch.matches(batch)&&lanes.matches(b.lanes)&&candidates.matches(b.candidates)&&ranks.matches(b.ranks)&&controller.allocation_count()==allocations&&frozen.unchanged(source));}
    {bank b{};auto p=b.job(source);sampling_spr_batch_metrics batch{};REQUIRE(executor.run_radius_spr_parallel(p,batch,e));const auto& n=p.report;const auto& s=n.scan;const auto& f=n.sources;
      CHECK(p.source_policy==policy::identical_sibling_leaves&&n.source_policy==p.source_policy&&f.prepared&&f.leaf_sources==3&&f.representative_sources==2&&f.condensed_sources==1&&f.workspace_bytes&&s.complete&&s.baseline_score==1&&s.baseline_ua_score==1&&s.pairs==6&&s.invalid_pairs==3&&s.scored_pairs==3&&s.query_count==4&&!s.ranked_moves&&n.journal_complete&&batch.submitted==4&&batch.succeeded==4&&!batch.failed&&frozen.unchanged(source));
      constexpr uint64_t src[]{2,3,3,3,5,5},dst[]{3,2,5,4,4,3};for(unsigned i=0;i<6;++i)CHECK(b.candidates[i].src==src[i]&&b.candidates[i].dst==dst[i]&&b.candidates[i].attempted&&b.candidates[i].scored==(i==2||i==3||i==5));
      CHECK(fc::name(source,3)=='c'&&fc::name(source,4)=='a'&&fc::name(source,5)=='b'&&source.nodes.size()==6&&source.edges.size()==5);closed(b);}
    // SCORE1 cannot reach descriptor allocation: the mandatory baseline fails first.
    {memory_budget tiny_score{1};bank b{};b.lanes[0].memory=&tiny_score;auto p=b.job(source);sampling_spr_batch_metrics batch{};CHECK(!executor.run_radius_spr_parallel(p,batch,e)&&e.code==errc::resource_limit&&p.report.scan.attempted&&!p.report.scan.baseline_scored&&p.report.scan.query_count==1&&!p.report.sources.prepared&&!p.report.sources.leaf_sources&&!batch.submitted&&!tiny_score.current()&&frozen.unchanged(source));closed(b);}
  }CHECK(!controller.current());}
void filter_unit(){for(unsigned variant=0;variant<3;++variant){memory_budget source_memory{16*mib};graph source{};error e{};REQUIRE(fc::emit(tiny(variant),source,options(&source_memory),e));fitch_test::frozen frozen{source};bank b{};auto p=b.job(source);auto o=options(&b.work[0]);o.root_boundary=p.options.root_boundary;REQUIRE(b.trees[0].initialize(source,o,e,{1}));
    if(!variant){memory_budget tiny_score{1};p.lanes[0].memory=&tiny_score;radius_spr_source_metrics report{};{radius_spr_detail::source_filter filter{tiny_score};CHECK(!filter.prepare(p,report,{},e)&&e.code==errc::resource_limit&&!report.prepared&&report.leaf_sources==3&&!report.workspace_bytes&&!tiny_score.current());size_t at{};CHECK(!filter.excluded(4,at));filter.release();}CHECK(!tiny_score.current()&&!tiny_score.scratch_current());}
    else{const auto a=source.nodes[4].genome,c=source.nodes[5].genome;CHECK(a.count==1&&c.count==1&&a.id!=c.id);int order{};REQUIRE(source.genome_storage.compare(a,c,order,e));CHECK((order==0)==(variant==2));radius_spr_source_metrics report{};
      {radius_spr_detail::source_filter filter{b.score[0]};REQUIRE(filter.prepare(p,report,{},e));CHECK(report.prepared&&report.leaf_sources==3&&report.representative_sources==(variant==2?2u:3u)&&report.condensed_sources==uint64_t(variant==2)&&report.workspace_bytes&&b.score[0].current());
        size_t at{};CHECK(!filter.excluded(2,at)&&!filter.excluded(3,at)&&filter.excluded(4,at)==(variant==2)&&!filter.excluded(5,at));filter.release();CHECK(!b.score[0].current()&&!b.score[0].scratch_current());}}
    CHECK(frozen.unchanged(source)&&b.trees[0].node_slots()==6&&b.trees[0].edge_slots()==5&&!b.trees[0].trial_pending()&&!b.trees[0].metrics.trial_started);}}
void warm_and_cap(){memory_budget source_memory{16*mib},main_memory{16*mib},current_memory{16*mib},query{8*mib},controller{16*mib};graph source{},current{};working_tree main{};error e{};REQUIRE(fc::emit(tiny(),source,options(&source_memory),e));auto o=options(&main_memory);o.root_boundary={&source.genome_storage,source.nodes[source.root].genome};compact_snapshot_metrics compact{};
  REQUIRE(main.initialize(source,o,e,{2})&&snapshot_working_tree_compact(main,current,options(&current_memory),compact,e));fitch_test::frozen frozen{source},scratch{current};const saved main_before{main.metrics};radius_spr_walk_continuation progress{};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));
    {bank b{};radius_spr_ranked_packet_job p{};p.scan=b.job(current,5);p.scan.logical_work=&main;p.scan.logical_score=p.scan.logical_ua_score=1;p.scan.max_moves=1;p.scan.candidate_capacity=2;
      radius_spr_walk_job w{};w.id=16;w.working=&main;w.memory=&query;w.options=options(&query);w.options.root_boundary=o.root_boundary;w.algorithm={2,8,1000000};w.operation={2,5,1,1979,0,0};w.candidates=b.candidates;w.candidate_capacity=2;w.steps=b.steps;w.step_capacity=2;w.continuation.enabled=true;w.main_history=radius_spr_walk_main_history::commits_only;radius_spr_walk_uniform_packet_metrics metrics{};const saved candidates{b.candidates};
      CHECK(!executor.run_radius_spr_walk_uniform_packets(w,p,current,options(&current_memory),metrics,e)&&e.code==errc::resource_limit&&w.report.last.scan.incomplete&&w.report.last.scan.pairs==5&&w.report.query_count==1&&!w.report.rng_draws&&!w.report.accepted_steps&&!metrics.lookup_attempted&&!metrics.trajectory.submitted&&!p.packets.enumeration_complete&&!p.packets.attempted_packets&&
        p.scan.report.source_policy==policy::identical_sibling_leaves&&p.scan.report.sources.prepared&&p.scan.report.sources.leaf_sources==3&&p.scan.report.sources.representative_sources==2&&p.scan.report.sources.condensed_sources==1&&candidates.matches(b.candidates)&&main_before.matches(main.metrics)&&frozen.unchanged(source)&&scratch.unchanged(current)&&!query.allocation_count());
      CHECK(w.continuation.initialized&&w.continuation.source_policy==policy::identical_sibling_leaves&&w.continuation.score_known&&w.continuation.score==1&&w.continuation.ua_score==1);progress=w.continuation;closed(b,true);
      bank fresh{};auto changed=p;changed.scan=fresh.job(current,5);changed.scan.logical_work=&main;changed.scan.logical_score=changed.scan.logical_ua_score=1;changed.scan.max_moves=1;changed.scan.candidate_capacity=2;changed.scan.source_policy=policy::all_nodes;
      auto next=w;next.status=sampling_job_status::pending;next.candidates=fresh.candidates;next.steps=fresh.steps;const saved old_next{next};const saved old_changed{changed};const saved old_candidates{fresh.candidates};const saved old_steps{fresh.steps};const saved old_metrics{metrics};const auto allocations=controller.allocation_count();
      CHECK(!executor.run_radius_spr_walk_uniform_packets(next,changed,current,options(&current_memory),metrics,e)&&e.code==errc::invalid_graph&&old_next.matches(next)&&old_changed.matches(changed)&&old_candidates.matches(fresh.candidates)&&old_steps.matches(fresh.steps)&&old_metrics.matches(metrics)&&controller.allocation_count()==allocations&&main_before.matches(main.metrics));}
    // Normalize the independent MAIN-history binding so only the initialized
    // condensed source policy makes these otherwise-valid legacy jobs invalid.
    {bank b{};radius_spr_walk_job legacy{};legacy.id=16;legacy.working=&main;legacy.memory=&query;legacy.options=options(&query);legacy.options.root_boundary=o.root_boundary;legacy.algorithm={2,8,1000000};legacy.operation={2,8,1,1979,0,0};legacy.candidates=b.candidates;legacy.candidate_capacity=8;legacy.steps=b.steps;legacy.step_capacity=2;legacy.continuation=progress;legacy.continuation.main_history=radius_spr_walk_main_history::all_trials;
      const saved continuation{legacy.continuation};const saved candidates{b.candidates};const saved steps{b.steps};CHECK(!run_radius_spr_walk(legacy)&&legacy.problem.code==errc::invalid_graph&&!legacy.report.attempted&&continuation.matches(legacy.continuation)&&candidates.matches(b.candidates)&&steps.matches(b.steps)&&main_before.matches(main.metrics));
      legacy.status=sampling_job_status::pending;const saved old{legacy};sampling_spr_batch_metrics batch{};CHECK(!executor.run_radius_spr_walk(&legacy,1,batch,e)&&e.code==errc::invalid_graph&&!batch.submitted&&old.matches(legacy)&&continuation.matches(legacy.continuation)&&main_before.matches(main.metrics));}
    CHECK(frozen.unchanged(source)&&scratch.unchanged(current)&&!main.trial_pending());
  }CHECK(!controller.current()&&!query.current());}
} // namespace
int main(){direct();filter_unit();warm_and_cap();if(!failures)puts("source condensation identity/cap/quota/binding guards pass");return failures?1:0;}
