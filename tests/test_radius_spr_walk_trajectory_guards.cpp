#include "weighted_radii_fixture.hpp"
#include "radius_spr_fixture.hpp"
#include <ogi_phylo/compact_snapshot.hpp>
#include <ogi_phylo/radius_spr_walk.hpp>
#include <ogi_phylo/sampling.hpp>
#include <stdio.h>
#include <string.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using summary=radius_spr_walk_trajectory_metrics;
int failures{};void check(bool value,int line){if(!value){fprintf(stderr,"parallel walk trajectory guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
struct ledger{uint64_t current,peak,allocations,copies;};ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies;}
load_options options(memory_budget* m=nullptr){return {.memory=m,.storage=storage_backend::chain,.workers=1,.max_nodes=128,.max_edges=512};}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
fc::model optimal(){fc::model m{};m.nodes=6;m.state[2][0]=m.state[4][0]=m.state[5][0]=1;m.name[3]='a';m.name[4]='b';m.name[5]='c';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;}
struct fixture{memory_budget base_memory{16*mib},main_memory{16*mib},current_memory{16*mib},query{8*mib};graph base{},current{};working_tree main{};uint64_t score{},ua{};
  load_options refresh_options(){auto o=options(&current_memory);o.root_boundary={&current.genome_storage,current.nodes[current.root].genome};return o;}
  bool refresh(error& e){current.~graph();::new(static_cast<void*>(&current))graph{};compact_snapshot_metrics compact{};return snapshot_working_tree_compact(main,current,options(&current_memory),compact,e);}
  bool initialize(error& e,unsigned kind=0){if(!(kind==1?radius_test::fixture(base,options(&base_memory),e,1,true):fc::emit(kind==2?optimal():star(),base,options(&base_memory),e)))return false;
    score=kind?1:6;ua=kind==1?1:0;auto o=options(&main_memory);o.root_boundary={&base.genome_storage,base.nodes[base.root].genome};return main.initialize(base,o,e,{512})&&refresh(e);}
};
struct bank{memory_budget work[4]{memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib}},score[4]{memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib}};
  working_tree trees[4]{};radius_spr_parallel_lane lanes[4]{};radius_spr_candidate candidates[129]{};radius_spr_rank ranks[1]{};radius_spr_walk_step steps[4]{};
  bank(){for(unsigned i=0;i<4;++i)lanes[i]={.working=trees+i,.working_memory=work+i,.memory=score+i};candidates[128].src=917;steps[3].chosen_index=918;}
  radius_spr_walk_job walk(fixture& f,uint64_t count=2,uint64_t cap=64){auto o=options(&f.query);o.root_boundary={&f.base.genome_storage,f.base.nodes[f.base.root].genome};radius_spr_walk_job w{};
    w.id=16;w.working=&f.main;w.memory=&f.query;w.options=o;w.algorithm={2,8,1000000};w.operation={2,cap,count,1979,0,0};w.leaf_access=working_fitch_leaf_access::point;
    w.candidates=candidates;w.candidate_capacity=128;w.steps=steps;w.step_capacity=4;w.continuation.enabled=true;return w;}
  radius_spr_parallel_job parallel(fixture& f,uint64_t cap=64){auto o=options();o.root_boundary={&f.current.genome_storage,f.current.nodes[f.current.root].genome};
    return {.id=16,.source=&f.current,.logical_work=&f.main,.logical_score=f.score,.logical_ua_score=f.ua,.options=o,.algorithm={2,8,1000000},.operation={2,cap,working_fitch_scoring::full_tree},
      .max_moves=1,.mode=radius_spr_collect_mode::ranked,.leaf_access=working_fitch_leaf_access::point,.lanes=lanes,.lane_count=4,.candidates=candidates,.candidate_capacity=128,.ranks=ranks,.rank_capacity=1};}
};
void retired(const bank& b){for(unsigned i=0;i<4;++i)CHECK(!b.trees[i].usable()&&!b.trees[i].memory()&&!b.work[i].current()&&!b.score[i].current());}
void reject(sampling_executor& executor,fixture& f,bank& b,radius_spr_walk_job& w,radius_spr_parallel_job& p,graph& graph,const load_options& o,summary& metrics,memory_budget& controller,error& e,errc code){
  const saved walk{w};const saved parallel{p};const saved lanes{b.lanes};const saved candidates{b.candidates};const saved ranks{b.ranks};const saved steps{b.steps};const saved report{metrics};const saved source{f.current};const saved main{f.main.metrics};
  const auto control=observe(controller),work=observe(f.main_memory),query=observe(f.query),scratch=observe(f.current_memory);e={errc::io,777,"sentinel"};const saved problem{e};
  CHECK(!executor.run_radius_spr_walk_trajectory(w,p,graph,o,metrics,e)&&e.code==code&&(code!=errc::io||problem.matches(e))&&walk.matches(w)&&parallel.matches(p)&&lanes.matches(b.lanes)&&candidates.matches(b.candidates)&&ranks.matches(b.ranks)&&steps.matches(b.steps)&&report.matches(metrics)&&source.matches(f.current)&&main.matches(f.main.metrics)&&
    same(control,observe(controller))&&same(work,observe(f.main_memory))&&same(query,observe(f.query))&&same(scratch,observe(f.current_memory))&&!f.main.trial_pending());
  for(unsigned i=0;i<4;++i)CHECK(!b.trees[i].memory()&&!b.work[i].allocation_count()&&!b.score[i].allocation_count());}
void preflight(){fixture f{};error e{};REQUIRE(f.initialize(e));memory_budget controller{16*mib};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));
    for(unsigned i=0;i<9;++i){bank b{};auto w=b.walk(f);auto p=b.parallel(f);auto o=f.refresh_options();summary metrics{};metrics.scan_calls=77;graph* current=&f.current;summary* result=&metrics;const load_options* policy=&o;const auto memory=f.current.memory;
      if(i==0)current=&f.base;if(i==1)result=reinterpret_cast<summary*>(b.steps+3);if(i==2)policy=reinterpret_cast<const load_options*>(b.steps+3);if(i==3)o.memory=&f.query;
      if(i==4){current=&f.base;p.source=&f.base;o.memory=&f.base_memory;p.options.root_boundary={&f.base.genome_storage,f.base.nodes[f.base.root].genome};}
      if(i==5){f.current.memory=&f.base_memory;o.memory=f.current.memory;}if(i==6){f.current.memory=b.lanes[0].memory;o.memory=f.current.memory;}if(i==7)w.operation.max_steps=5;if(i==8)o.max_nodes=9;
      const bool raw=i<=2||i==6;
      if(i==1||i==2){const saved old_walk{w};const saved old_parallel{p};const saved old_steps{b.steps};const saved old_metrics{metrics};const auto memory=observe(controller);e={errc::io,777,"sentinel"};const saved old_error{e};
        CHECK(!executor.run_radius_spr_walk_trajectory(w,p,*current,*policy,*result,e)&&old_error.matches(e)&&old_walk.matches(w)&&old_parallel.matches(p)&&old_steps.matches(b.steps)&&old_metrics.matches(metrics)&&same(memory,observe(controller)));}
      else reject(executor,f,b,w,p,*current,*policy,*result,controller,e,raw?errc::io:i==8?errc::resource_limit:errc::invalid_graph);
      f.current.memory=memory;}}
  CHECK(!controller.current());
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=80*mib},e));bank b{};auto w=b.walk(f);auto p=b.parallel(f);const auto o=f.refresh_options();summary metrics{};
    const auto old=72*mib+controller.current()+f.base_memory.current()+f.current_memory.current();CHECK(old<=80*mib&&old-f.current_memory.current()+f.current_memory.limit()>80*mib);
    reject(executor,f,b,w,p,f.current,o,metrics,controller,e,errc::resource_limit);}
  CHECK(!controller.current());}
void later_failure(bool refresh_limit){fixture f{};error e{};REQUIRE(f.initialize(e));fitch_test::frozen original{f.base};memory_budget controller{16*mib};radius_spr_walk_report copy{};summary copied{};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));bank b{};auto w=b.walk(f);auto p=b.parallel(f);auto o=f.refresh_options();if(refresh_limit)o.max_nodes=10;summary metrics{};
    const auto admitted=88*mib+controller.current()+f.base_memory.current();CHECK(!executor.run_radius_spr_walk_trajectory(w,p,f.current,o,metrics,e)&&e.code==errc::resource_limit&&w.status==sampling_job_status::failed);
    const auto& r=w.report;CHECK(r.attempted_steps==2&&r.completed_steps==1&&r.accepted_steps==1&&r.neutral_commits==1&&r.score_known&&r.score==6&&!r.ua_score&&r.rng_draws==1&&r.final_rng_state==1164400668813283478ULL&&
      b.steps[0].committed&&b.steps[0].chosen_index==28&&b.steps[0].move.new_parent==66&&!b.steps[1].selected&&!b.steps[1].committed&&!b.steps[1].rng_draws&&!b.steps[1].history_attempted&&!f.main.trial_pending()&&
      f.main.live_node_count()==11&&f.main.live_edge_count()==10&&f.main.node_slots()==67&&f.main.edge_slots()==180&&f.main.metrics.trial_committed==1&&f.main.metrics.trial_rolled_back==56&&
      w.continuation.initialized&&w.continuation.score_known&&w.continuation.score==6&&w.continuation.rng_state==r.final_rng_state&&metrics.scan_calls==(refresh_limit?1u:2u)&&metrics.refresh_attempted==1&&
      metrics.refresh_completed==uint64_t(!refresh_limit)&&metrics.submitted==4&&metrics.succeeded==4&&!metrics.failed&&!metrics.cancelled&&metrics.workers_used==4&&metrics.aggregate_reserved_bytes==admitted&&original.unchanged(f.base)&&
      b.steps[3].chosen_index==918&&b.candidates[128].src==917&&!f.query.allocation_count());retired(b);
    if(refresh_limit)CHECK(!f.current.memory&&!f.current.finalized&&!f.current.nodes.size()&&!f.current_memory.current()&&!metrics.refresh_allocations&&!metrics.refresh_copy_bytes&&!metrics.refresh_remap_bytes&&p.report.scan.complete);
    else{CHECK(f.current.finalized&&f.current.nodes.size()==11&&f.current.edges.size()==10&&f.current.nodes[10].source_id==66&&metrics.refresh_allocations&&metrics.refresh_remap_bytes==536&&
        !p.report.journal_complete&&p.report.scan.incomplete&&p.report.scan.pairs==64&&p.report.scan.initial_node_slots==67&&p.options.root_boundary.storage==&f.current.genome_storage&&p.options.root_boundary.genome.id==f.current.nodes[f.current.root].genome.id);
      auto verify=options(&f.current_memory);verify.root_boundary=p.options.root_boundary;CHECK(validate_semantics(f.current,verify,e));}
    CHECK(f.main.validate(e));copy=r;copied=metrics;
  }CHECK(!controller.current()&&copy.accepted_steps==1&&copied.refresh_attempted==1);}
void warm(){radius_spr_walk_report copy{};summary copied{};{fixture f{};error e{};REQUIRE(f.initialize(e,1));memory_budget controller{16*mib};radius_spr_walk_continuation continuation{};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));
    {bank b{};auto w=b.walk(f,1,8);auto p=b.parallel(f,8);w.id=p.id=12;w.operation.move_seed=2718;w.operation.selection=radius_spr_walk_selection::random_weighted;w.operation.initial_temperature=2;w.operation.cooling_rate=.5;
      auto o=f.refresh_options();summary metrics{};fitch_test::frozen before{f.current};REQUIRE(executor.run_radius_spr_walk_trajectory(w,p,f.current,o,metrics,e));CHECK(w.report.accepted_steps==1&&w.report.last.chosen_index==3&&w.report.temperature_after==1&&w.report.cooling_step_after==1&&
        !metrics.refresh_attempted&&metrics.scan_calls==1&&before.unchanged(f.current)&&f.main.node_slots()==11&&f.main.edge_slots()==25);continuation=w.continuation;retired(b);}
    REQUIRE(f.refresh(e));CHECK(fitch_test::base(f.current,f.current.root,1)==1);
    {bank b{};auto w=b.walk(f,2,8);auto p=b.parallel(f,8);w.id=p.id=12;w.operation.move_seed=2718;w.operation.selection=radius_spr_walk_selection::random_weighted;w.operation.initial_temperature=2;w.operation.cooling_rate=.5;w.continuation=continuation;
      auto o=f.refresh_options();summary metrics{};REQUIRE(executor.run_radius_spr_walk_trajectory(w,p,f.current,o,metrics,e));CHECK(w.report.accepted_steps==2&&w.report.neutral_commits==2&&w.report.score==1&&w.report.ua_score==1&&
        b.steps[0].chosen_index==1&&b.steps[1].chosen_index==5&&w.report.temperature_before==1&&w.report.temperature_after==.25&&w.report.cooling_step_before==1&&w.report.cooling_step_after==3&&w.continuation.temperature==.25&&w.continuation.cooling_step==3&&
        metrics.scan_calls==2&&metrics.refresh_attempted==1&&metrics.refresh_completed==1&&metrics.submitted==8&&metrics.succeeded==8&&metrics.refresh_remap_bytes==128&&f.main.node_slots()==21&&f.main.edge_slots()==65&&
        f.current.nodes.size()==6&&f.current.edges.size()==5&&fitch_test::base(f.current,f.current.root,1)==1&&p.options.root_boundary.storage==&f.current.genome_storage&&p.options.root_boundary.genome.id==f.current.nodes[f.current.root].genome.id&&
        !f.main.trial_pending()&&!f.query.allocation_count());retired(b);auto verify=options(&f.current_memory);verify.root_boundary=p.options.root_boundary;CHECK(validate_semantics(f.current,verify,e));copy=w.report;copied=metrics;}
  }CHECK(!controller.current());}CHECK(copy.temperature_before==1&&copy.temperature_after==.25&&copied.refresh_completed==1);}
void blocked(){fixture f{};error e{};REQUIRE(f.initialize(e,2));memory_budget controller{16*mib};fitch_test::frozen original{f.current};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));bank b{};auto w=b.walk(f,3,8);auto p=b.parallel(f,8);w.id=p.id=12;w.operation.move_seed=2718;w.operation.accept_threshold=1;
    w.operation.selection=radius_spr_walk_selection::random_weighted;w.operation.initial_temperature=2;w.operation.cooling_rate=.5;auto o=f.refresh_options();summary metrics{};
    REQUIRE(executor.run_radius_spr_walk_trajectory(w,p,f.current,o,metrics,e));CHECK(w.report.worsening_budget_exhausted&&w.report.completed_steps==1&&!w.report.accepted_steps&&w.report.last.budget_blocked&&w.report.last.eligible==4&&w.report.last.chosen_score==2&&w.report.last.chosen_ua_score==1&&
      w.report.rng_draws==1&&w.report.score==1&&!w.report.ua_score&&w.report.temperature_after==2&&!w.report.cooling_step_after&&!w.report.worsening_spent&&metrics.scan_calls==1&&!metrics.refresh_attempted&&metrics.submitted==4&&metrics.succeeded==4&&
      original.unchanged(f.current)&&!f.main.metrics.trial_committed&&!f.main.trial_pending()&&f.main.node_slots()==10&&f.main.edge_slots()==21);retired(b);}
  CHECK(!controller.current());}
} // namespace
int main(){preflight();later_failure(true);later_failure(false);warm();blocked();if(!failures)puts("parallel walk trajectory guards pass");return failures?1:0;}
