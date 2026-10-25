#include "radius_spr_fixture.hpp"
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <stdio.h>
using namespace ogi_phylo;
namespace rt=radius_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};void check(bool value,int line){if(!value){fprintf(stderr,"parallel index guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget* memory=nullptr,const graph* source=nullptr){load_options o{.memory=memory,.storage=storage_backend::cdra,
  .genomes=genome_mode::shared,.force_hash_collisions=true,.workers=1,.max_nodes=64,.max_edges=256};
  if(source)o.root_boundary={&source->genome_storage,source->nodes[source->root].genome};return o;}
struct owners{memory_budget work[8]{memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib}};
  memory_budget score[8]{memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib}};
  working_tree trees[8]{};radius_spr_parallel_lane lanes[8]{};radius_spr_candidate candidates[16]{};radius_spr_rank ranks[16]{};
  owners(){for(unsigned i=0;i<8;++i)lanes[i]={.working=trees+i,.working_memory=work+i,.memory=score+i};candidates[15].src=876;ranks[15].src=987;}
  radius_spr_parallel_job job(const graph& source,size_t count=4,uint64_t radius=2,uint64_t cap=8,bool all=false){return {.id=12,.source=&source,.options=options(nullptr,&source),
    .algorithm={2,8,1000000},.operation={radius,cap,working_fitch_scoring::affected_ancestors},.max_moves=all?0u:2u,
    .mode=all?radius_spr_collect_mode::all_profitable:radius_spr_collect_mode::ranked,.lanes=lanes,.lane_count=count,
    .candidates=candidates,.candidate_capacity=16,.ranks=ranks,.rank_capacity=16};}};
bool restored(const working_tree& tree,const graph& source){if(!tree.usable()||tree.trial_pending()||tree.source()!=&source||tree.root()!=source.root||
    tree.live_node_count()!=source.nodes.size()||tree.live_edge_count()!=source.edges.size()||tree.metrics.trial_committed||tree.metrics.trial_started!=tree.metrics.trial_rolled_back)return false;
  for(uint64_t n=0;n<source.nodes.size();++n){const auto& a=tree.node_at(n);const auto& b=source.nodes[n];if(!a.active||a.source_node!=n||a.kind!=b.kind||a.genome.id!=b.genome.id||
      a.genome.count!=b.genome.count||a.child_count!=b.outgoing_count)return false;auto edge=a.first_child;
    for(uint64_t j=0;j<b.outgoing_count;++j){if(edge!=source.outgoing[b.outgoing_begin+j])return false;edge=tree.edge_at(edge).next;}if(edge!=spr_no_id)return false;}
  for(uint64_t i=0;i<source.edges.size();++i){const auto& a=tree.edge_at(i);const auto& b=source.edges[i];uint32_t x{},y{};memcpy(&x,&a.weight,4);memcpy(&y,&b.weight,4);
    if(!a.active||a.parent!=b.parent||a.child!=b.child||x!=y)return false;}
  for(uint64_t n=source.nodes.size();n<tree.node_slots();++n)if(tree.node_at(n).active)return false;
  for(uint64_t e=source.edges.size();e<tree.edge_slots();++e)if(tree.edge_at(e).active)return false;return true;}
void joined(const owners& o,const graph& source,size_t count){for(size_t i=0;i<count;++i){CHECK(o.lanes[i].status!=sampling_job_status::running&&!o.score[i].current()&&!o.score[i].scratch_current());
  if(o.lanes[i].initialized)CHECK(restored(o.trees[i],source));CHECK(!o.trees[i].trial_pending()&&!o.trees[i].metrics.trial_committed);}}
void success_and_unused(uint32_t workers,size_t count,bool all,bool empty_ranges){memory_budget source_memory{16*mib},controller{16*mib};graph source{};error e{};
  REQUIRE(rt::fixture(source,options(&source_memory),e));fitch_test::frozen frozen{source};
  {sampling_executor executor{};REQUIRE(executor.initialize(8,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=128*mib},e));owners o{};auto job=o.job(source,count,empty_ranges?1:2,empty_ranges?4:8,all);sampling_spr_batch_metrics m{};
    REQUIRE(executor.run_radius_spr_parallel(job,m,e));const auto& scan=job.report.scan;CHECK(scan.complete&&job.report.journal_complete&&scan.index.prepared&&scan.index.mask_cells==6&&scan.index.mask_bytes==6&&
      scan.index.active_nodes==6&&scan.index.active_sites==1&&scan.index.queries==scan.scored_pairs&&scan.index.query_attempts==scan.scored_pairs&&scan.query_count==scan.scored_pairs+1);
    uint64_t attempts{},queries{},cells{},query_work{};for(size_t i=0;i<count;++i){const auto& index=o.lanes[i].report.index;attempts+=index.query_attempts;queries+=index.queries;cells+=index.node_site_cells;query_work+=index.query_workspace_bytes;
      CHECK(!index.prepared&&!index.mask_bytes&&!index.mask_cells&&!index.baseline_node_site_cells);}
    CHECK(attempts==scan.index.query_attempts&&queries==scan.index.queries&&cells==scan.index.node_site_cells&&query_work==scan.index.query_workspace_bytes&&
      scan.index.baseline_node_site_cells==6&&scan.index.baseline_edge_site_cells==5&&scan.index.workspace_bytes>=scan.index.mask_bytes&&
      o.candidates[15].src==876&&o.ranks[15].src==987&&frozen.unchanged(source));
    if(!empty_ranges)CHECK(scan.ranked_moves==2&&scan.scored_pairs==4&&query_work>0&&o.score[0].peak()>scan.index.mask_bytes);
    else{CHECK(job.report.active_lanes==4&&!scan.ranked_moves&&!scan.scored_pairs&&!query_work);for(size_t i=4;i<count;++i)CHECK(!o.lanes[i].initialized&&!o.trees[i].memory()&&!o.work[i].current()&&!o.score[i].current());}
    joined(o,source,count);owners next{};auto again=next.job(source,count);REQUIRE(executor.run_radius_spr_parallel(again,m,e));CHECK(again.report.scan.index.prepared&&again.report.scan.ranked_moves==2&&frozen.unchanged(source));joined(next,source,count);
  }CHECK(!controller.current()&&!controller.scratch_current());}
void failure_prefixes(uint32_t workers,unsigned variant){memory_budget source_memory{16*mib},controller{16*mib},tiny{1};graph source{};error e{};
  REQUIRE(rt::fixture(source,options(&source_memory),e));fitch_test::frozen frozen{source};ogi::stop_source stop{};if(variant==5)REQUIRE(stop.request_stop());
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=128*mib,.cancellation=stop.get_token()},e));
    owners o{};auto job=o.job(source);if(variant==0)job.operation.pair_cap=7;if(variant==1)o.lanes[0].memory=&tiny;
    if(variant==2)o.lanes[1].working_memory=&tiny;if(variant==3)o.lanes[1].memory=&tiny;if(variant==4)job.algorithm.max_node_site_work=5;
    sampling_spr_batch_metrics m{};CHECK(!executor.run_radius_spr_parallel(job,m,e)&&!job.report.scan.complete&&!job.report.scan.ranked_moves&&frozen.unchanged(source));
    CHECK(o.ranks[0].candidate_index==spr_no_id&&o.ranks[1].candidate_index==spr_no_id&&o.ranks[15].src==987&&!tiny.current()&&!tiny.scratch_current());
    if(variant==0){CHECK(job.report.scan.incomplete&&job.report.scan.pairs==7&&!job.report.journal_complete&&job.report.scan.index.prepared&&job.report.scan.query_count==1&&!m.submitted);
      for(unsigned i=1;i<4;++i)CHECK(!o.lanes[i].initialized&&!o.trees[i].memory());}
    if(variant==1||variant==4)CHECK(!job.report.scan.baseline_scored&&!job.report.scan.index.prepared&&!m.submitted&&job.report.scan.query_count==1);
    if(variant==2)CHECK(job.report.journal_complete&&job.report.scan.index.prepared&&!m.submitted&&o.lanes[1].problem.code==errc::resource_limit);
    if(variant==3)CHECK(job.report.journal_complete&&job.report.scan.index.prepared&&m.submitted==4&&m.failed&&o.lanes[1].problem.code==errc::resource_limit&&o.lanes[1].report.index.query_attempts);
    if(variant==5)CHECK(job.report.scan.cancelled&&!job.report.scan.query_count&&!m.submitted&&!job.report.scan.index.prepared);
    joined(o,source,4);if(variant<5){owners fresh{};auto retry=fresh.job(source);REQUIRE(executor.run_radius_spr_parallel(retry,m,e));CHECK(m.succeeded==4&&retry.report.scan.index.prepared&&retry.report.scan.ranked_moves==2);joined(fresh,source,4);}
  }CHECK(!controller.current()&&!controller.scratch_current()&&frozen.unchanged(source));}
void admission(bool short_by_one,bool source_is_controller){memory_budget source_memory{16*mib},controller{16*mib};graph source{};error e{};
  REQUIRE(rt::fixture(source,options(&source_memory),e));auto* control=source_is_controller?&source_memory:&controller;
  sampling_batch_options request{.memory=control,.workers=4,.aggregate_owned_bytes=128*mib};sampling_executor_plan plan{};REQUIRE(sampling_executor::requirements(8,request,plan,e));
  // Every advertised LIMIT counts, including unused lanes. Cache is inside SCORE0.
  const auto current=source_memory.current(),control_current=control->current(),exact=current+plan.owned_bytes+8*(8*mib+4*mib);request.aggregate_owned_bytes=exact-uint64_t(short_by_one);
  {sampling_executor executor{};REQUIRE(executor.initialize(8,request,e));CHECK(control->current()==control_current+plan.owned_bytes);fitch_test::frozen frozen{source};owners o{};auto job=o.job(source,8,1,4);sampling_spr_batch_metrics m{};
    uint8_t saved[sizeof job]{};memcpy(saved,&job,sizeof job);CHECK(executor.run_radius_spr_parallel(job,m,e)==!short_by_one&&frozen.unchanged(source));
    if(short_by_one)CHECK(e.code==errc::resource_limit&&!memcmp(saved,&job,sizeof job)&&!o.trees[0].memory());
    else CHECK(job.report.reserved_bytes==exact&&m.aggregate_reserved_bytes==exact&&job.report.scan.index.prepared&&job.report.active_lanes==4&&m.submitted==4&&
      job.report.source_current_bytes==source_memory.current()&&job.report.controller_current_bytes==control->current());
    joined(o,source,8);
  }CHECK(!controller.current()&&source_memory.current()==current);}
void raw_roles(unsigned variant){memory_budget source_memory{16*mib},controller{16*mib};graph source{};error e{};
  REQUIRE(rt::fixture(source,options(&source_memory),e));fitch_test::frozen frozen{source};owners o{};auto job=o.job(source);sampling_spr_batch_metrics m{};
  if(variant==0)o.lanes[1].memory=o.lanes[0].memory;if(variant==1)o.lanes[0].memory=o.lanes[1].working_memory;
  if(variant==2)o.lanes[0].memory=&source_memory;if(variant==3)o.lanes[0].memory=&controller;if(variant==4)job.ranks=reinterpret_cast<radius_spr_rank*>(o.candidates);
  if(variant==5)o.lanes[1].working=reinterpret_cast<working_tree*>(&m);if(variant==6)job.candidate_capacity=__SIZE_MAX__;
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=128*mib},e));
    uint8_t a[sizeof job]{},b[sizeof o.lanes]{},c[sizeof o.candidates]{},d[sizeof o.ranks]{},observed[sizeof m]{};memcpy(a,&job,sizeof job);memcpy(b,o.lanes,sizeof b);memcpy(c,o.candidates,sizeof c);memcpy(d,o.ranks,sizeof d);memcpy(observed,&m,sizeof m);
    const auto allocations=controller.allocation_count();CHECK(!executor.run_radius_spr_parallel(job,m,e)&&!memcmp(a,&job,sizeof job)&&!memcmp(b,o.lanes,sizeof b)&&
      !memcmp(c,o.candidates,sizeof c)&&!memcmp(d,o.ranks,sizeof d)&&!memcmp(observed,&m,sizeof m)&&allocations==controller.allocation_count()&&frozen.unchanged(source));
    for(unsigned i=0;i<8;++i)CHECK(!o.trees[i].memory()&&!o.work[i].current()&&!o.score[i].current());
  }CHECK(!controller.current());}
} // namespace
int main(){constexpr uint32_t workers[]{1,4};constexpr size_t counts[]{1,3,4};for(auto count:workers){for(auto lanes:counts){success_and_unused(count,lanes,false,false);success_and_unused(count,lanes,true,false);}
    success_and_unused(count,8,false,true);for(unsigned variant=0;variant<6;++variant)failure_prefixes(count,variant);}
  admission(false,false);admission(true,false);admission(false,true);admission(true,true);for(unsigned variant=0;variant<7;++variant)raw_roles(variant);
  if(!failures)puts("parallel shared-index guards pass: one cache/private queries, whole baseline before dispatch, caps/failure prefixes/empty ranges, advertised LIMITs/source CURRENT once, raw aliases, full drain/reuse and no partial ranks");return failures?1:0;}
