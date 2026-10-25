#include "radius_spr_fixture.hpp"
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <stdio.h>
using namespace ogi_phylo;
namespace rt=radius_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};void check(bool value,int line){if(!value){fprintf(stderr,"radius index guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget* memory=nullptr,const graph* source=nullptr){load_options o{.memory=memory,.storage=storage_backend::cdra,
  .genomes=genome_mode::shared,.force_hash_collisions=true,.workers=1,.max_nodes=64,.max_edges=256};
  if(source)o.root_boundary={&source->genome_storage,source->nodes[source->root].genome};return o;}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return !memcmp(&a,&b,sizeof a);}
struct active_copy{spr_node nodes[rt::capacity]{};spr_edge edges[4*rt::capacity]{};uint64_t n{},e{},live{},root{};
  explicit active_copy(const working_tree& t):n{t.node_slots()},e{t.edge_slots()},live{t.live_node_count()},root{t.root()}{CHECK(n<=rt::capacity&&e<=4*rt::capacity);
    for(uint64_t i=0;i<n;++i)memcpy(nodes+i,&t.node_at(i),sizeof(spr_node));for(uint64_t i=0;i<e;++i)memcpy(edges+i,&t.edge_at(i),sizeof(spr_edge));}
  bool restored(const working_tree& t)const{if(!t.usable()||t.trial_pending()||t.live_node_count()!=live||t.root()!=root||t.node_slots()<n||t.edge_slots()<e)return false;
    for(uint64_t i=0;i<n;++i)if(memcmp(nodes+i,&t.node_at(i),sizeof(spr_node)))return false;
    for(uint64_t i=0;i<e;++i)if(memcmp(edges+i,&t.edge_at(i),sizeof(spr_edge)))return false;
    for(uint64_t i=n;i<t.node_slots();++i)if(t.node_at(i).active)return false;for(uint64_t i=e;i<t.edge_slots();++i)if(t.edge_at(i).active)return false;return true;}};
radius_spr_collect_job collect(working_tree& tree,memory_budget& score,radius_spr_candidate* records,radius_spr_rank* ranks,bool all=false,uint64_t cap=8,uint64_t id=12){
  radius_spr_collect_job j{};j.id=id;j.working=&tree;j.memory=&score;j.options=options(&score);j.algorithm={2,8,1000000};
  j.operation={2,cap,all?0u:2u,radius_spr_collect_acceptance::strict_profitable,all?radius_spr_collect_mode::all_profitable:radius_spr_collect_mode::ranked,working_fitch_scoring::affected_ancestors};
  j.candidates=records;j.candidate_capacity=16;j.ranks=ranks;j.rank_capacity=16;return j;}
radius_spr_job best(working_tree& tree,memory_budget& score,radius_spr_candidate* records,uint64_t cap=8){
  return {.id=12,.working=&tree,.memory=&score,.options=options(&score),.algorithm={2,8,1000000},
    .operation={2,cap,working_fitch_scoring::affected_ancestors},.candidates=records,.candidate_capacity=16};}
void serial_boundaries(bool all,unsigned variant){memory_budget source_memory{16*mib},work{16*mib},score{variant==2?1u:8*mib};graph source{};error e{};
  REQUIRE(rt::fixture(source,options(&source_memory),e));fitch_test::frozen frozen{source};working_tree tree{};REQUIRE(tree.initialize(source,options(&work,&source),e,{64}));
  active_copy original{tree};radius_spr_candidate records[16]{};radius_spr_rank ranks[16]{};ranks[15].src=987;auto j=collect(tree,score,records,ranks,all,variant<2?uint64_t(variant?7:1):8);
  if(variant==3)j.algorithm.max_node_site_work=5;ogi::stop_source stop{};if(variant==4)REQUIRE(stop.request_stop());
  const bool good=variant==5;CHECK(run_radius_spr_collect(j,stop.get_token())==good&&j.report.complete==good&&j.report.ranked_moves==(good?2u:0u));
  CHECK(!score.current()&&!score.scratch_current()&&frozen.unchanged(source)&&original.restored(tree)&&!tree.metrics.trial_committed&&ranks[15].src==987);
  if(variant<2)CHECK(j.report.incomplete&&j.report.pairs==(variant?7u:1u)&&j.problem.code==errc::resource_limit);
  if(variant==2||variant==3)CHECK(j.problem.code==errc::resource_limit&&!j.report.baseline_scored&&!j.report.pairs);
  if(variant==4)CHECK(j.report.cancelled&&j.status==sampling_job_status::cancelled&&!j.report.query_count&&!j.report.pairs);
  // A fresh request rebuilds from the restored owner; no cache survives failure.
  memory_budget next{8*mib};j=collect(tree,next,records,ranks,all);REQUIRE(run_radius_spr_collect(j));CHECK(j.report.complete&&j.report.ranked_moves==2&&!next.current()&&!next.scratch_current()&&original.restored(tree)&&frozen.unchanged(source));
}
void rejected_roles(unsigned variant,bool collection){memory_budget source_memory{16*mib},work{16*mib},score{8*mib},controller{8*mib};graph source{};error e{};
  REQUIRE(rt::fixture(source,options(&source_memory),e));working_tree tree{};REQUIRE(tree.initialize(source,options(&work,&source),e,{32}));
  active_copy saved{tree};fitch_test::frozen frozen{source};const auto own=observe(work),scratch=observe(score);radius_spr_candidate records[16]{};radius_spr_rank ranks[16]{};records[0].src=789;ranks[0].src=987;uint64_t admitted{};
  if(collection){auto j=collect(tree,score,records,ranks);if(variant==0)j.operation.scoring=working_fitch_scoring(255);
    if(variant==1)j.memory=j.options.memory=&source_memory;if(variant==2)j.memory=j.options.memory=&work;
    if(variant==3)j.working=reinterpret_cast<working_tree*>(&j);if(variant==4)j.ranks=reinterpret_cast<radius_spr_rank*>(records);
    if(variant==5)j.candidates=reinterpret_cast<radius_spr_candidate*>(&source);if(variant==6)j.rank_capacity=__SIZE_MAX__;
    if(variant==7)j.candidate_capacity=__SIZE_MAX__;uint8_t bytes[sizeof j]{};memcpy(bytes,&j,sizeof j);
    CHECK(!radius_spr_collect_detail::check_jobs(&j,1,&controller,128*mib,admitted,e)&&!memcmp(bytes,&j,sizeof j));
  }else{auto j=best(tree,score,records);if(variant==0)j.operation.scoring=working_fitch_scoring(255);
    if(variant==1)j.memory=j.options.memory=&source_memory;if(variant==2)j.memory=j.options.memory=&work;
    if(variant==3)j.working=reinterpret_cast<working_tree*>(&j);if(variant==4)j.candidates=reinterpret_cast<radius_spr_candidate*>(&j);
    if(variant==5)j.candidates=reinterpret_cast<radius_spr_candidate*>(&source);if(variant==6)j.candidate_capacity=__SIZE_MAX__;
    if(variant==7)j.operation.pair_cap=__UINT64_MAX__;uint8_t bytes[sizeof j]{};memcpy(bytes,&j,sizeof j);
    CHECK(!radius_spr_detail::check_jobs(&j,1,&controller,128*mib,admitted,e)&&!memcmp(bytes,&j,sizeof j));}
  CHECK(records[0].src==789&&ranks[0].src==987&&saved.restored(tree)&&same(own,observe(work))&&same(scratch,observe(score))&&frozen.unchanged(source));
}
void real_work_bounds(bool zero,bool enough){memory_budget source_memory{16*mib},work{16*mib},score{8*mib};graph source{};error e{};
  REQUIRE(rt::fixture(source,options(&source_memory),e,zero?1:3));working_tree tree{};REQUIRE(tree.initialize(source,options(&work,&source),e,{32}));
  active_copy saved{tree};fitch_test::frozen frozen{source};radius_spr_candidate records[16]{};radius_spr_rank ranks[16]{};auto j=collect(tree,score,records,ranks,false,12);
  j.operation.radius=1;j.algorithm.max_active_sites=zero?0:1;j.algorithm.max_node_site_work=zero?0:enough?7:6;
  CHECK(run_radius_spr_collect(j)==(zero||enough)&&saved.restored(tree)&&frozen.unchanged(source)&&!score.current()&&!score.scratch_current());
  CHECK(j.report.index.prepared&&j.report.index.active_nodes==6&&j.report.index.active_sites==uint64_t(!zero)&&j.report.index.mask_cells==uint64_t(zero?0:6)&&j.report.index.mask_bytes==j.report.index.mask_cells);
  if(!zero&&!enough)CHECK(j.problem.code==errc::resource_limit&&j.report.baseline_scored&&j.report.pairs==1&&j.report.query_count==2&&
    records[0].valid&&!records[0].scored&&j.report.index.query_attempts==1&&!j.report.index.queries&&!j.report.ranked_moves&&tree.metrics.trial_rolled_back==1);
  else CHECK(j.report.complete&&j.report.index.query_attempts==j.report.scored_pairs&&j.report.index.queries==j.report.scored_pairs);
}
void accepted_epoch_and_pending(working_fitch_leaf_access access){memory_budget source_memory{16*mib},work{16*mib},score{8*mib};graph source{};error e{};
  REQUIRE(rt::fixture(source,options(&source_memory),e));fitch_test::frozen frozen{source};working_tree tree{};REQUIRE(tree.initialize(source,options(&work,&source),e,{64}));
  active_copy original{tree};spr_result move{};spr_trial_token token{};REQUIRE(tree.begin_trial(3,5,move,token,e));radius_spr_candidate records[16]{};radius_spr_rank ranks[16]{};
  auto blocked=collect(tree,score,records,ranks);CHECK(!run_radius_spr_collect(blocked)&&tree.trial_pending()&&!blocked.report.attempted&&!blocked.report.index.prepared&&!blocked.report.ranked_moves&&!score.current());
  REQUIRE(tree.rollback_trial(token,e));CHECK(original.restored(tree));auto j=best(tree,score,records);j.leaf_access=access;REQUIRE(run_radius_spr(j));
  CHECK(j.report.complete&&j.report.selected&&j.report.committed&&j.report.baseline_score==2&&j.report.score==1&&j.report.index.prepared&&j.report.index.active_nodes==6&&
    j.report.index.mask_cells==6&&j.report.index.mask_bytes==6&&j.report.index.workspace_bytes>j.report.index.mask_bytes&&score.peak()>j.report.index.mask_bytes&&
    j.report.index.query_attempts==j.report.scored_pairs&&j.report.index.queries==j.report.scored_pairs&&
    !score.current()&&!score.scratch_current()&&!tree.trial_pending()&&tree.metrics.trial_committed==1&&frozen.unchanged(source));
  // Accepted WORK adjacency changed; a later request must prepare a fresh epoch.
  active_copy evolved{tree};auto next=collect(tree,score,records,ranks,true);next.leaf_access=access;REQUIRE(run_radius_spr_collect(next));
  CHECK(next.report.index.prepared&&next.report.baseline_score==1&&!next.report.ranked_moves&&evolved.restored(tree)&&!score.current()&&!score.scratch_current()&&frozen.unchanged(source));
  next=collect(tree,score,records,ranks);next.operation.scoring=working_fitch_scoring::full_tree;next.leaf_access=access;REQUIRE(run_radius_spr_collect(next));
  CHECK(!next.report.index.prepared&&!next.report.index.query_attempts&&!next.report.index.mask_bytes&&!next.report.index.workspace_bytes&&evolved.restored(tree));
}
void joined_batch(uint32_t workers,bool enough,bool mixed){memory_budget source_memory{16*mib},controller{8*mib};graph source{};error e{};
  REQUIRE(rt::fixture(source,options(&source_memory),e));fitch_test::frozen frozen{source};memory_budget work[2]{memory_budget{16*mib},memory_budget{16*mib}},score[2]{memory_budget{8*mib},memory_budget{8*mib}};
  working_tree trees[2]{};radius_spr_candidate records[2][16]{};radius_spr_rank ranks[2][16]{};radius_spr_collect_job jobs[2]{};
  for(unsigned i=0;i<2;++i){REQUIRE(trees[i].initialize(source,options(work+i,&source),e,{64}));jobs[i]=collect(trees[i],score[i],records[i],ranks[i],false,mixed&&i==1?7:8,20+i);}
  sampling_executor_plan plan{};REQUIRE(sampling_executor::requirements(2,{.memory=&controller,.workers=workers},plan,e));
  // SOURCE CURRENT once + executor CTRL CURRENT + each private WORK/SCORE LIMIT.
  const auto exact=source_memory.current()+plan.owned_bytes+48*mib;sampling_spr_batch_metrics metrics{};
  {sampling_executor executor{};REQUIRE(executor.initialize(2,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=exact-uint64_t(!enough)},e));CHECK(controller.current()==plan.owned_bytes);
    active_copy first{trees[0]},second{trees[1]};const auto before=observe(controller);uint8_t saved[sizeof jobs]{};memcpy(saved,jobs,sizeof jobs);
    CHECK(executor.run_radius_spr_collect(jobs,2,metrics,e)==(enough&&!mixed));
    if(!enough)CHECK(e.code==errc::resource_limit&&!memcmp(saved,jobs,sizeof jobs)&&same(before,observe(controller)));
    else{CHECK(metrics.submitted==2&&metrics.succeeded==(mixed?1u:2u)&&metrics.failed==uint64_t(mixed)&&metrics.aggregate_reserved_bytes==exact&&
      jobs[0].report.index.prepared&&jobs[1].report.index.prepared&&jobs[1].report.ranked_moves==(mixed?0u:2u));
      for(unsigned i=0;i<2;++i){CHECK(jobs[i].status!=sampling_job_status::running&&!score[i].current()&&!score[i].scratch_current());jobs[i]=collect(trees[i],score[i],records[i],ranks[i],false,8,20+i);}
      REQUIRE(executor.run_radius_spr_collect(jobs,2,metrics,e));CHECK(metrics.succeeded==2&&!metrics.failed);}
    CHECK(first.restored(trees[0])&&second.restored(trees[1])&&frozen.unchanged(source));
  }CHECK(!controller.current()&&!controller.scratch_current());
}
void parallel_scoring_modes(bool unknown){memory_budget source_memory{16*mib},controller{8*mib},work{16*mib},score{8*mib};graph source{};error e{};
  REQUIRE(rt::fixture(source,options(&source_memory),e));fitch_test::frozen frozen{source};working_tree tree{};radius_spr_parallel_lane lane{.working=&tree,.working_memory=&work,.memory=&score};
  radius_spr_candidate records[8]{};radius_spr_rank ranks[2]{};auto requested=options(nullptr,&source);radius_spr_parallel_job j{.id=12,.source=&source,.options=requested,.algorithm={2,8,1000000},
    .operation={2,8,working_fitch_scoring::affected_ancestors},.max_moves=2,.lanes=&lane,.lane_count=1,.candidates=records,.candidate_capacity=8,.ranks=ranks,.rank_capacity=2};
  sampling_spr_batch_metrics m{};{sampling_executor executor{};REQUIRE(executor.initialize(1,{.memory=&controller,.workers=1,.aggregate_owned_bytes=64*mib},e));
    if(!unknown){REQUIRE(executor.run_radius_spr_parallel(j,m,e));CHECK(j.report.scan.complete&&j.report.scan.ranked_moves==2&&j.report.scan.index.prepared&&
        j.report.scan.index.mask_bytes==6&&j.report.scan.index.queries==4&&m.succeeded==1&&tree.usable()&&!tree.trial_pending()&&
        !tree.metrics.trial_committed&&!score.current()&&!score.scratch_current()&&frozen.unchanged(source));}
    else {j.operation.scoring=working_fitch_scoring(255);
    uint8_t a[sizeof j]{},b[sizeof lane]{},c[sizeof m]{};memcpy(a,&j,sizeof j);memcpy(b,&lane,sizeof lane);memcpy(c,&m,sizeof m);const auto saved=observe(controller);
    CHECK(!executor.run_radius_spr_parallel(j,m,e)&&e.code!=errc::none&&!memcmp(a,&j,sizeof j)&&!memcmp(b,&lane,sizeof lane)&&!memcmp(c,&m,sizeof m)&&
      !tree.memory()&&!work.current()&&!score.current()&&same(saved,observe(controller))&&frozen.unchanged(source));}}
  CHECK(!controller.current());
}
} // namespace
int main(){constexpr bool modes[]{false,true};constexpr uint32_t workers[]{1,4};for(bool all:modes)for(unsigned variant=0;variant<6;++variant)serial_boundaries(all,variant);
  for(unsigned variant=0;variant<8;++variant){rejected_roles(variant,false);rejected_roles(variant,true);}real_work_bounds(false,false);real_work_bounds(false,true);real_work_bounds(true,true);
  accepted_epoch_and_pending(working_fitch_leaf_access::point);accepted_epoch_and_pending(working_fitch_leaf_access::stream);
  for(auto count:workers){joined_batch(count,false,false);joined_batch(count,true,false);joined_batch(count,true,true);}parallel_scoring_modes(false);parallel_scoring_modes(true);
  if(!failures)puts("scan-local index guards pass: enum/owner/span admission, real N*S/trial bounds, rollback/retired SCORE, accepted epoch rebuild/default full, CAP1/prefix ranks, exact batch LIMIT/shared-source charge, drain/reuse/parallel scoring modes");return failures?1:0;}
