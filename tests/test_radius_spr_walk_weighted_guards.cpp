#include "merger_checkpoints_fixture.hpp"
#include <ogi_phylo/sampling_spr.hpp>
#include <stdio.h>
#include <string.h>

using namespace ogi_phylo;
namespace cp=checkpoint_test;
namespace wt=radius_walk_test;
namespace {
int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"weighted walk guard assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr auto weighted=radius_spr_walk_selection::random_weighted;
constexpr auto uniform=radius_spr_walk_selection::random_uniform;
constexpr radius_spr_walk_options old_options{3,64,1,2718,1,1};
static_assert(old_options.selection==uniform);
template<class T> struct frozen_bytes {
  uint8_t value[sizeof(T)]{};
  explicit frozen_bytes(const T& x){memcpy(value,&x,sizeof x);}
  bool matches(const T& x)const{return !memcmp(value,&x,sizeof x);}
};
struct ledger{uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&
  a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
double floating(uint64_t bits){double out{};memcpy(&out,&bits,sizeof out);return out;}
double nan(){return floating(0x7ff8000000000000ULL);}
double inf(){return floating(0x7ff0000000000000ULL);}
uint64_t live_signature(const working_tree& tree){
  uint64_t h=1469598103934665603ULL;const auto add=[&](uint64_t v){h=(h^v)*1099511628211ULL;};
  add(tree.live_node_count());add(tree.live_edge_count());
  // Failed scans may retain inactive stable slots, never a different ACTIVE
  // topology/genome/weight or a pending trial at the caller boundary.
  for(uint64_t n=0;n<tree.node_slots();++n){const auto& v=tree.node_at(n);if(!v.active)continue;
    add(n);add(v.source_node);add(v.parent_edge);add(v.first_child);add(v.last_child);
    add(v.child_count);add(v.genome.id);add(v.genome.count);add(uint64_t(v.kind));}
  for(uint64_t e=0;e<tree.edge_slots();++e){const auto& v=tree.edge_at(e);if(!v.active)continue;
    add(e);add(v.parent);add(v.child);add(v.previous);add(v.next);add(final_context_test::bits(v.weight));}
  return h;
}
struct fixture {
  memory_budget source_memory{32*wt::mib},work{32*wt::mib},score{16*wt::mib};
  graph source{};working_tree tree{};
  radius_spr_candidate candidates[64]{};radius_spr_walk_step steps[3]{};
  radius_spr_walk_job job{};
  bool initialize(storage_backend backing,bool six=false,uint64_t id=12,double temperature=1,double rate=.5){
    error e{};load_options o{.memory=&source_memory,.storage=backing,.genomes=genome_mode::shared,
      .workers=1,.max_nodes=160,.max_edges=640};
    if(!(six?budgeted_command_test::source(source,o,e):cp::tiny_source(source,o,e)))return false;
    o.memory=&work;if(!tree.initialize(source,o,e,{512}))return false;o.memory=&score;
    job={.id=id,.working=&tree,.memory=&score,.options=o,.algorithm={2,8,1000000},
      .operation={six?3u:2u,six?64u:8u,1,2718,six?1u:0u,six?1u:0u,weighted,temperature,rate},
      .candidates=candidates,.candidate_capacity=64,.steps=steps,.step_capacity=3};
    job.continuation.enabled=true;return true;
  }
};
void pure_and_native_policy_guards(){
  fixture f{};REQUIRE(f.initialize(storage_backend::chain));
  const auto source=observe(f.source_memory),work=observe(f.work),score=observe(f.score);
  const auto live=live_signature(f.tree);const auto valid=f.job;
  struct bad{radius_spr_walk_selection selection;double temperature,rate;};
  const bad cases[]{{static_cast<radius_spr_walk_selection>(255),1,.5},
    {weighted,nan(),.5},{weighted,inf(),.5},{weighted,-inf(),.5},{weighted,-1,.5},
    {weighted,1,nan()},{weighted,1,inf()},{weighted,1,-inf()},{weighted,1,-.1},{weighted,1,1.1}};
  for(const auto& b:cases){f.job=valid;f.job.operation.selection=b.selection;
    f.job.operation.initial_temperature=b.temperature;f.job.operation.cooling_rate=b.rate;
    const frozen_bytes options{f.job.operation};const frozen_bytes progress{f.job.continuation};
    const frozen_bytes candidates{f.candidates};const frozen_bytes steps{f.steps};
    error e{};CHECK(!validate_radius_spr_walk_selection(f.job.operation,e,91)&&e.code!=errc::none&&e.offset==91&&options.matches(f.job.operation));
    CHECK(!run_radius_spr_walk(f.job)&&!f.job.report.attempted&&progress.matches(f.job.continuation)&&
      candidates.matches(f.candidates)&&steps.matches(f.steps)&&live==live_signature(f.tree)&&
      same(source,observe(f.source_memory))&&same(work,observe(f.work))&&same(score,observe(f.score)));
  }
  const double temperatures[]{0,-0.0,1e-320,1,1e30};const double rates[]{0,1};
  for(auto t:temperatures)for(auto rate:rates){auto o=valid.operation;o.initial_temperature=t;o.cooling_rate=rate;
    error e{};CHECK(validate_radius_spr_walk_selection(o,e));}
}
void uniform_ignores_weighted_payload(){
  fixture f{};REQUIRE(f.initialize(storage_backend::chain));f.job.operation.selection=uniform;
  f.job.operation.initial_temperature=nan();f.job.operation.cooling_rate=inf();error e{};
  REQUIRE(validate_radius_spr_walk_selection(f.job.operation,e)&&run_radius_spr_walk(f.job));
  CHECK(f.job.report.accepted_steps==1&&f.job.report.neutral_commits==1&&f.job.report.last.chosen_index==3&&
    f.job.report.rng_draws==1&&f.job.report.final_rng_state==5102300842184318010ULL&&
    !f.job.report.temperature_before&&!f.job.report.temperature_after&&!f.job.report.cooling_step_before&&
    !f.job.report.cooling_step_after&&!f.job.report.last.temperature&&!f.job.report.last.cooling_step);
  // Uniform neither validates nor binds unused weighted payload/index. These
  // are NOT a request to switch an initialized trajectory to weighted mode.
  f.job.status=sampling_job_status::pending;f.job.operation.initial_temperature=-7;f.job.operation.cooling_rate=-99;
  f.job.continuation.temperature=nan();f.job.continuation.cooling_step=__UINT64_MAX__;
  CHECK(run_radius_spr_walk(f.job)&&f.job.report.accepted_steps==1&&f.job.report.last.chosen_index==1&&
    !f.job.report.temperature_before&&!f.job.report.temperature_after&&!f.job.report.cooling_step_before&&
    !f.job.report.cooling_step_after&&!f.tree.trial_pending()&&!f.score.current());
}
void binding_overflow_reset_and_allowed_changes(){
  fixture f{};REQUIRE(f.initialize(storage_backend::chain)&&run_radius_spr_walk(f.job));
  CHECK(f.job.continuation.cooling_step==1&&f.job.continuation.temperature==.5);
  f.job.status=sampling_job_status::pending;const auto valid=f.job;
  const auto source=observe(f.source_memory),work=observe(f.work),score=observe(f.score);
  const auto live=live_signature(f.tree);
  for(unsigned variant=0;variant<18;++variant){f.job=valid;
    switch(variant){
      case 0:f.job.operation.selection=uniform;break;
      case 1:f.job.operation.initial_temperature=2;break;
      case 2:f.job.operation.cooling_rate=.25;break;
      case 3:f.job.continuation.initial_temperature=2;break;
      case 4:f.job.continuation.cooling_rate=.25;break;
      case 5:f.job.continuation.temperature=nan();break;
      case 6:f.job.continuation.temperature=inf();break;
      case 7:f.job.continuation.temperature=-1;break;
      case 8:f.job.continuation.cooling_step=__UINT64_MAX__;break;
      case 9:f.job.continuation.cooling_step=__UINT64_MAX__-1;f.job.operation.max_steps=2;break;
      case 10:f.job.operation.cooling_rate=1.1;break;
      case 11:f.job.continuation.selection=uniform;break;
      case 12:f.job.continuation.owner=reinterpret_cast<working_tree*>(uintptr_t{1});break;
      case 13:f.job.continuation.source=reinterpret_cast<graph*>(uintptr_t{1});break;
      case 14:++f.job.id;break;
      case 15:++f.job.operation.move_seed;break;
      case 16:++f.job.operation.worsening_budget;break;
      case 17:f.job.continuation.worsening_spent=1;break;
    }
    const frozen_bytes progress{f.job.continuation};const frozen_bytes candidates{f.candidates};const frozen_bytes steps{f.steps};
    CHECK(!run_radius_spr_walk(f.job)&&!f.job.report.attempted&&progress.matches(f.job.continuation)&&
      candidates.matches(f.candidates)&&steps.matches(f.steps)&&live==live_signature(f.tree)&&
      same(source,observe(f.source_memory))&&same(work,observe(f.work))&&same(score,observe(f.score)));
  }
  f.job=valid;f.job.operation.radius=3;f.job.operation.pair_cap=16;f.job.operation.accept_threshold=1;
  REQUIRE(run_radius_spr_walk(f.job));
  CHECK(f.job.report.accepted_steps==1&&f.job.report.temperature_before==.5&&f.job.report.temperature_after==.25&&
    f.job.report.cooling_step_before==1&&f.job.report.cooling_step_after==2);
  // Explicit reset starts a NEW trajectory on the actual current tree and
  // permits a new fixed T0/rate; it does not rewind or reconstruct topology.
  f.job.status=sampling_job_status::pending;f.job.continuation={};f.job.continuation.enabled=true;
  f.job.operation.initial_temperature=4;f.job.operation.cooling_rate=0;
  CHECK(run_radius_spr_walk(f.job)&&f.job.report.accepted_steps==1&&f.job.report.initial_rng_state==wt::keyed(2718,12)&&
    f.job.report.temperature_before==4&&!f.job.report.temperature_after&&!f.job.report.cooling_step_before&&
    f.job.report.cooling_step_after==1&&f.job.report.last.temperature==4&&!f.job.report.last.cooling_step&&
    !f.tree.trial_pending()&&!f.score.current());
}
void direct_prestops(storage_backend backing){
  fixture f{};REQUIRE(f.initialize(backing));ogi::stop_source stop{};REQUIRE(stop.request_stop());
  const auto source=observe(f.source_memory),work=observe(f.work),score=observe(f.score);const auto live=live_signature(f.tree);
  CHECK(!run_radius_spr_walk(f.job,stop.get_token())&&f.job.status==sampling_job_status::cancelled&&
    f.job.continuation.initialized&&!f.job.continuation.score_known&&f.job.continuation.temperature==1&&
    !f.job.continuation.cooling_step&&f.job.continuation.rng_state==wt::keyed(2718,12)&&
    !f.job.report.query_count&&!f.job.report.rng_draws&&f.job.report.temperature_before==1&&f.job.report.temperature_after==1&&
    !f.job.report.cooling_step_before&&!f.job.report.cooling_step_after&&live==live_signature(f.tree)&&
    same(source,observe(f.source_memory))&&same(work,observe(f.work))&&same(score,observe(f.score)));
  f.job.status=sampling_job_status::pending;REQUIRE(run_radius_spr_walk(f.job));
  const frozen_bytes progress{f.job.continuation};f.job.status=sampling_job_status::pending;
  CHECK(!run_radius_spr_walk(f.job,stop.get_token())&&progress.matches(f.job.continuation)&&
    f.job.report.score_known&&!f.job.report.score&&!f.job.report.ua_score&&!f.job.report.query_count&&!f.job.report.rng_draws&&
    f.job.report.temperature_before==.5&&f.job.report.temperature_after==.5&&
    f.job.report.cooling_step_before==1&&f.job.report.cooling_step_after==1&&!f.tree.trial_pending()&&!f.score.current());
}
void block_and_later_failures(storage_backend backing){
  // Initial six-taxon costs are0 or1. At T=1e30 weights differ from1 by <1e-29.
  // ID12's top53 draw .3835530362888093 is well inside(16/42,17/42), so the
  // selected ordinal16 is literal index18,5->8,score3/UA1. No native exp bits
  // or observed-output calibration determine this safely separated witness.
  fixture blocked{};REQUIRE(blocked.initialize(backing,true,12,1e30,.5));blocked.job.operation.worsening_budget=0;
  const auto original=live_signature(blocked.tree);
  REQUIRE(run_radius_spr_walk(blocked.job));const auto& b=blocked.job.report;
  CHECK(b.worsening_budget_exhausted&&!b.no_eligible&&!b.step_limit_reached&&!b.accepted_steps&&
    b.last.selected&&!b.last.committed&&b.last.budget_blocked&&b.last.chosen_index==18&&b.last.src==5&&b.last.dst==8&&
    b.last.chosen_score==3&&b.last.chosen_ua_score==1&&b.rng_draws==1&&b.final_rng_state==5102300842184318010ULL&&
    b.score_known&&b.score==2&&b.ua_score==1&&!b.worsening_spent&&!b.trajectory_spent_after&&
    b.temperature_before==1e30&&b.temperature_after==1e30&&!b.cooling_step_before&&!b.cooling_step_after&&
    b.last.temperature==1e30&&!b.last.cooling_step&&blocked.job.continuation.temperature==1e30&&
    !blocked.job.continuation.cooling_step&&original==live_signature(blocked.tree)&&
    !blocked.tree.trial_pending()&&!blocked.score.current());
  fixture f{};REQUIRE(f.initialize(backing,true,12,1e30,.5));fitch_test::frozen frozen{f.source};
  REQUIRE(run_radius_spr_walk(f.job));
  CHECK(f.job.report.accepted_steps==1&&f.job.report.last.chosen_index==18&&f.job.report.score==3&&f.job.report.ua_score==1&&
    f.job.continuation.worsening_spent==1&&f.job.continuation.temperature==5e29&&f.job.continuation.cooling_step==1);
  const auto live=live_signature(f.tree);const frozen_bytes progress{f.job.continuation};
  f.job.status=sampling_job_status::pending;f.job.operation.pair_cap=1;
  CHECK(!run_radius_spr_walk(f.job)&&f.job.report.score_known&&f.job.report.score==3&&f.job.report.ua_score==1&&
    f.job.report.last.scan.incomplete&&!f.job.report.rng_draws&&!f.job.report.accepted_steps&&progress.matches(f.job.continuation)&&
    f.job.report.temperature_before==5e29&&f.job.report.temperature_after==5e29&&
    f.job.report.cooling_step_before==1&&f.job.report.cooling_step_after==1&&live==live_signature(f.tree)&&
    !f.tree.trial_pending()&&!f.score.current());
  memory_budget tiny{1};f.job.status=sampling_job_status::pending;f.job.operation.pair_cap=64;
  f.job.memory=f.job.options.memory=&tiny;
  CHECK(!run_radius_spr_walk(f.job)&&f.job.problem.code==errc::resource_limit&&f.job.report.query_count==1&&
    f.job.report.score_known&&f.job.report.score==3&&f.job.report.ua_score==1&&!f.job.report.rng_draws&&
    progress.matches(f.job.continuation)&&live==live_signature(f.tree)&&!tiny.current()&&!f.tree.trial_pending());
  f.job.status=sampling_job_status::pending;f.job.memory=f.job.options.memory=&f.score;f.job.operation.accept_threshold=0;
  CHECK(run_radius_spr_walk(f.job)&&f.job.report.accepted_steps==1&&!f.job.report.worsening_spent&&
    f.job.report.trajectory_spent_before==1&&f.job.report.trajectory_spent_after==1&&
    f.job.report.temperature_before==5e29&&f.job.report.temperature_after==2.5e29&&
    f.job.report.cooling_step_before==1&&f.job.report.cooling_step_after==2&&
    f.job.report.last.temperature==5e29&&f.job.report.last.cooling_step==1&&
    !f.tree.trial_pending()&&!f.score.current()&&frozen.unchanged(f.source));
}
void batch_guards_and_queued_cancel(storage_backend backing,uint32_t workers){
  fixture a{},b{};REQUIRE(a.initialize(backing)&&b.initialize(backing,false,4));
  radius_spr_walk_job jobs[2]{a.job,b.job};memory_budget controller{16*wt::mib};ogi::stop_source stop{};error e{};
  {
    sampling_executor executor{};REQUIRE(executor.initialize(2,{.memory=&controller,.workers=workers,
      .aggregate_owned_bytes=uint64_t{1}<<30,.cancellation=stop.get_token()},e));
    sampling_spr_batch_metrics r{};const auto control=observe(controller);
    const auto as=observe(a.source_memory),aw=observe(a.work),am=observe(a.score),
      bs=observe(b.source_memory),bw=observe(b.work),bm=observe(b.score);
    const auto alive=live_signature(a.tree),blive=live_signature(b.tree);const radius_spr_walk_job valid[2]{jobs[0],jobs[1]};
    for(unsigned variant=0;variant<6;++variant){jobs[0]=valid[0];jobs[1]=valid[1];
      if(variant==0)jobs[1].operation.selection=static_cast<radius_spr_walk_selection>(255);
      if(variant==1)jobs[1].operation.initial_temperature=nan();
      if(variant==2)jobs[1].operation.cooling_rate=1.1;
      if(variant==3)jobs[1].candidates=reinterpret_cast<radius_spr_candidate*>(&jobs[0].continuation);
      if(variant==4)jobs[1].steps=reinterpret_cast<radius_spr_walk_step*>(&jobs[0].continuation);
      if(variant==5)jobs[1].step_capacity=__SIZE_MAX__;
      const frozen_bytes j{jobs};const frozen_bytes ac{a.candidates};const frozen_bytes bc{b.candidates};
      const frozen_bytes at{a.steps};const frozen_bytes bt{b.steps};
      CHECK(!executor.run_radius_spr_walk(jobs,2,r,e)&&!r.started&&j.matches(jobs)&&ac.matches(a.candidates)&&bc.matches(b.candidates)&&
        at.matches(a.steps)&&bt.matches(b.steps)&&same(control,observe(controller))&&
        same(as,observe(a.source_memory))&&same(aw,observe(a.work))&&same(am,observe(a.score))&&
        same(bs,observe(b.source_memory))&&same(bw,observe(b.work))&&same(bm,observe(b.score))&&
        alive==live_signature(a.tree)&&blive==live_signature(b.tree));
    }
    jobs[0]=valid[0];jobs[1]=valid[1];REQUIRE(executor.run_radius_spr_walk(jobs,2,r,e));
    CHECK(r.succeeded==2&&jobs[0].continuation.cooling_step==1&&jobs[1].continuation.cooling_step==1&&
      jobs[0].continuation.temperature==.5&&jobs[1].continuation.temperature==.5);
    for(auto& job:jobs)job.status=sampling_job_status::pending;
    const frozen_bytes ap{jobs[0].continuation};const frozen_bytes bp{jobs[1].continuation};
    const frozen_bytes ac{a.candidates};const frozen_bytes bc{b.candidates};const frozen_bytes at{a.steps};const frozen_bytes bt{b.steps};
    const auto a_live=live_signature(a.tree),b_live=live_signature(b.tree);REQUIRE(stop.request_stop());
    CHECK(!executor.run_radius_spr_walk(jobs,2,r,e)&&r.started&&r.cancelled==2&&!r.succeeded&&!r.failed&&
      !jobs[0].report.attempted&&!jobs[1].report.attempted&&ap.matches(jobs[0].continuation)&&bp.matches(jobs[1].continuation)&&
      ac.matches(a.candidates)&&bc.matches(b.candidates)&&at.matches(a.steps)&&bt.matches(b.steps)&&
      a_live==live_signature(a.tree)&&b_live==live_signature(b.tree)&&!a.tree.trial_pending()&&!b.tree.trial_pending()&&
      !a.score.current()&&!b.score.current());
  }
  CHECK(!controller.current()&&!controller.scratch_current());
}
}
int main(){
  pure_and_native_policy_guards();uniform_ignores_weighted_payload();binding_overflow_reset_and_allowed_changes();
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};
  for(auto backing:backings){direct_prestops(backing);block_and_later_failures(backing);
    batch_guards_and_queued_cancel(backing,backing==storage_backend::chain?1:4);}
  if(!failures)puts("weighted selection preflight, continuation binding, cooling and failure guards passed");
  return failures?1:0;
}
