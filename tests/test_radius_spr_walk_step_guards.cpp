#include "weighted_radii_fixture.hpp"
#include "budgeted_command_fixture.hpp"
#include <ogi_phylo/radius_spr_walk.hpp>
#include <ogi_phylo/sampling.hpp>
#include <stdio.h>
#include <string.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};void check(bool good,int line){if(!good){fprintf(stderr,"parallel walk step guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
struct ledger{uint64_t current,peak,allocations,copies;};ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies;}
load_options options(memory_budget* m=nullptr){return {.memory=m,.storage=storage_backend::chain,.workers=1,.max_nodes=128,.max_edges=512};}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
struct fixture{memory_budget base_memory{16*mib},main_memory{16*mib},projection_memory{16*mib},current_memory{16*mib},query{8*mib};graph base{},projection{},current{};working_tree main{};uint64_t score{},ua{};
  bool refresh(error& e){current.~graph();::new(static_cast<void*>(&current))graph{};projection.~graph();::new(static_cast<void*>(&projection))graph{};
    auto po=options(&projection_memory);po.root_boundary={&base.genome_storage,base.nodes[base.root].genome};if(!main.snapshot(projection,po,e))return false;
    bool good{};{tree_fitch owner{};po.root_boundary={&projection.genome_storage,projection.nodes[projection.root].genome};auto out=options(&current_memory);out.root_boundary=po.root_boundary;fitch_metrics r{};
      good=owner.initialize(projection,po,e)&&owner.reassign(current,out,{2,8,1000000},r,e);score=r.score;ua=r.ua_score;}
    projection.~graph();::new(static_cast<void*>(&projection))graph{};return good;}
  bool initialize(error& e,uint64_t extra=129,bool six=false){if(!(six?budgeted_command_test::source(base,options(&base_memory),e):fc::emit(star(),base,options(&base_memory),e)))return false;auto o=options(&main_memory);o.root_boundary={&base.genome_storage,base.nodes[base.root].genome};return main.initialize(base,o,e,{extra})&&refresh(e);}
};
struct frozen{spr_node nodes[80]{};spr_edge edges[256]{};uint64_t n{},e{},real{},live_n{},live_e{};
  explicit frozen(const working_tree& w):n(w.node_slots()),e(w.edge_slots()),real(w.tree_root()),live_n(w.live_node_count()),live_e(w.live_edge_count()){
    CHECK(n<=80&&e<=256);for(uint64_t i=0;i<n&&i<80;++i)memcpy(nodes+i,&w.node_at(i),sizeof(spr_node));for(uint64_t i=0;i<e&&i<256;++i)memcpy(edges+i,&w.edge_at(i),sizeof(spr_edge));}
  bool same(const working_tree& w)const{if(n>80||e>256||w.tree_root()!=real||w.live_node_count()!=live_n||w.live_edge_count()!=live_e||w.node_slots()<n||w.edge_slots()<e)return false;
    for(uint64_t i=0;i<n;++i)if(memcmp(nodes+i,&w.node_at(i),sizeof(spr_node)))return false;for(uint64_t i=0;i<e;++i)if(memcmp(edges+i,&w.edge_at(i),sizeof(spr_edge)))return false;
    for(uint64_t i=n;i<w.node_slots();++i)if(w.node_at(i).active)return false;for(uint64_t i=e;i<w.edge_slots();++i)if(w.edge_at(i).active)return false;return true;}};
struct bank{memory_budget work[4]{memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib}},score[4];working_tree trees[4]{};radius_spr_parallel_lane lanes[4]{};
  radius_spr_candidate candidates[129]{};radius_spr_rank ranks[1]{};radius_spr_walk_step steps[2]{};
  explicit bank(bool failure=false):score{memory_budget{8*mib},memory_budget{failure?1:8*mib},memory_budget{8*mib},memory_budget{8*mib}}{
    for(unsigned i=0;i<4;++i)lanes[i]={.working=trees+i,.working_memory=work+i,.memory=score+i};candidates[128].src=917;steps[1].chosen_index=918;}
  radius_spr_walk_job walk(fixture& f,uint64_t cap=64){auto o=options(&f.query);o.root_boundary={&f.base.genome_storage,f.base.nodes[f.base.root].genome};radius_spr_walk_job j{};
    j.id=16;j.working=&f.main;j.memory=&f.query;j.options=o;j.algorithm={2,8,1000000};j.operation={2,cap,1,1979,0,0};j.leaf_access=working_fitch_leaf_access::point;
    j.candidates=candidates;j.candidate_capacity=128;j.steps=steps;j.step_capacity=2;j.continuation.enabled=true;return j;}
  radius_spr_parallel_job parallel(fixture& f,uint64_t cap=64){auto o=options();o.root_boundary={&f.current.genome_storage,f.current.nodes[f.current.root].genome};
    return {.id=16,.source=&f.current,.logical_work=&f.main,.logical_score=f.score,.logical_ua_score=f.ua,.options=o,.algorithm={2,8,1000000},.operation={2,cap,working_fitch_scoring::full_tree},
      .max_moves=1,.mode=radius_spr_collect_mode::ranked,.leaf_access=working_fitch_leaf_access::point,.lanes=lanes,.lane_count=4,.candidates=candidates,.candidate_capacity=128,.ranks=ranks,.rank_capacity=1};}
};
void rejected(sampling_executor& executor,fixture& f,bank& b,radius_spr_walk_job& w,radius_spr_parallel_job& p,memory_budget& controller,error& e,errc code=errc::invalid_graph){
  const saved walk{w};const saved parallel{p};const saved lanes{b.lanes};const saved candidates{b.candidates};const saved ranks{b.ranks};const saved steps{b.steps};frozen main{f.main};const auto metrics=f.main.metrics;
  const auto control=observe(controller),work=observe(f.main_memory),query=observe(f.query);sampling_spr_batch_metrics batch{};batch.submitted=77;const saved previous{batch};
  e={errc::io,777,"sentinel"};const saved old_error{e};
  CHECK(!executor.run_radius_spr_walk_step(w,p,batch,e)&&e.code==code&&(code!=errc::io||old_error.matches(e))&&walk.matches(w)&&parallel.matches(p)&&lanes.matches(b.lanes)&&candidates.matches(b.candidates)&&ranks.matches(b.ranks)&&steps.matches(b.steps)&&previous.matches(batch)&&
    same(control,observe(controller))&&same(work,observe(f.main_memory))&&same(query,observe(f.query))&&main.same(f.main)&&!memcmp(&metrics,&f.main.metrics,sizeof metrics)&&!f.main.trial_pending());
  for(unsigned i=0;i<4;++i)CHECK(!b.trees[i].memory()&&!b.work[i].current()&&!b.score[i].current()&&!b.work[i].allocation_count()&&!b.score[i].allocation_count());}
void preflight(){fixture f{};error e{};REQUIRE(f.initialize(e));CHECK(f.score==6&&!f.ua);memory_budget controller{16*mib};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));
    for(unsigned i=0;i<9;++i){bank b{};auto w=b.walk(f);auto p=b.parallel(f);const auto id=f.current.nodes[2].source_id;const auto leaf=f.current.nodes[2].genome;const auto ua=f.current.nodes[0].genome;
      if(i==0)w.operation.max_steps=2;if(i==1)p.candidates=b.candidates+1;if(i==2)p.ranks=reinterpret_cast<radius_spr_rank*>(b.steps+1);if(i==3)b.lanes[1].working=&f.main;
      if(i==4)w.memory=b.lanes[0].working_memory;if(i==5)p.operation.radius=3;if(i==6)f.current.nodes[2].source_id=1;if(i==7)f.current.nodes[2].genome=f.current.nodes[4].genome;if(i==8)f.current.nodes[0].genome=f.current.nodes[4].genome;
      rejected(executor,f,b,w,p,controller,e,i>=1&&i<=4?errc::io:errc::invalid_graph);f.current.nodes[2].source_id=id;f.current.nodes[2].genome=leaf;f.current.nodes[0].genome=ua;}}
  CHECK(!controller.current());
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=64*mib},e));bank b{};auto w=b.walk(f);auto p=b.parallel(f);
    const auto common=controller.current();const auto a=common+f.base_memory.current()+f.main_memory.limit()+f.query.limit(),c=common+f.current_memory.current()+48*mib;
    CHECK(a<=64*mib&&c<=64*mib&&a+c-common>64*mib);rejected(executor,f,b,w,p,controller,e,errc::resource_limit);}
  CHECK(!controller.current());
  {sampling_executor executor{};REQUIRE(executor.initialize(2,{.memory=&controller,.workers=2,.aggregate_owned_bytes=256*mib},e));bank b{};auto w=b.walk(f);auto p=b.parallel(f);rejected(executor,f,b,w,p,controller,e,errc::io);}
  CHECK(!controller.current());}
void early_failure(bool cap){fixture f{};error e{};REQUIRE(f.initialize(e));frozen original{f.main};fitch_test::frozen current{f.current};const auto metrics=f.main.metrics;const auto memory=observe(f.main_memory);memory_budget controller{16*mib};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));bank b{!cap};auto w=b.walk(f,cap?55:64);auto p=b.parallel(f,cap?55:64);sampling_spr_batch_metrics batch{};
    CHECK(!executor.run_radius_spr_walk_step(w,p,batch,e)&&e.code==errc::resource_limit&&w.status==sampling_job_status::failed&&!w.report.accepted_steps&&!w.report.rng_draws&&!w.report.last.selected&&!w.report.last.committed&&
      w.report.initial_rng_state==w.report.final_rng_state&&!w.report.last.history_attempted&&!w.report.last.history_complete&&original.same(f.main)&&same(memory,observe(f.main_memory))&&
      !memcmp(&metrics,&f.main.metrics,sizeof metrics)&&!f.main.trial_pending()&&current.unchanged(f.current)&&!f.query.current());
    if(cap)CHECK(!p.report.journal_complete&&p.report.scan.pairs==55&&!p.report.scan.complete&&!batch.started&&!batch.submitted);
    else{CHECK(p.report.journal_complete&&!p.report.scan.complete&&batch.started&&batch.submitted==4&&batch.failed==1&&batch.succeeded==3&&!batch.cancelled);
      for(unsigned i=0;i<4;++i)CHECK(b.lanes[i].initialized&&!b.trees[i].trial_pending()&&!b.trees[i].metrics.trial_committed&&b.trees[i].metrics.trial_started==b.trees[i].metrics.trial_rolled_back&&!b.score[i].current());}
  }CHECK(!controller.current());}
void blocked(){fixture f{};error e{};REQUIRE(f.initialize(e,129,true));CHECK(f.score==2&&f.ua==1);frozen original{f.main};memory_budget controller{16*mib};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));bank b{};auto w=b.walk(f);auto p=b.parallel(f);
    w.id=p.id=12;w.operation.radius=p.operation.radius=3;w.operation.move_seed=2718;w.operation.accept_threshold=1;w.operation.selection=radius_spr_walk_selection::random_weighted;w.operation.initial_temperature=1e30;w.operation.cooling_rate=.5;
    sampling_spr_batch_metrics batch{};REQUIRE(executor.run_radius_spr_walk_step(w,p,batch,e));const auto& r=w.report;
    // Existing six-taxon weights differ from one by <1e-29; ID12's top53 draw lies strictly inside (16/42,17/42).
    CHECK(r.worsening_budget_exhausted&&!r.no_eligible&&!r.step_limit_reached&&!r.accepted_steps&&r.completed_steps==1&&r.last.selected&&!r.last.committed&&r.last.budget_blocked&&r.last.eligible==42&&
      r.last.chosen_index==18&&r.last.src==5&&r.last.dst==8&&r.last.chosen_score==3&&r.last.chosen_ua_score==1&&r.rng_draws==1&&r.final_rng_state==5102300842184318010ULL&&r.score==2&&r.ua_score==1&&
      !r.worsening_spent&&!r.trajectory_spent_after&&r.temperature_before==1e30&&r.temperature_after==1e30&&!r.cooling_step_after&&w.continuation.temperature==1e30&&!w.continuation.cooling_step&&
      r.last.history_complete&&r.last.history_attempted==p.report.scan.pairs&&r.last.history_completed==p.report.scan.pairs&&original.same(f.main)&&!f.main.trial_pending()&&!f.main.metrics.trial_committed&&
      !f.query.current()&&!f.query.allocation_count()&&batch.submitted==4&&batch.succeeded==4&&!batch.failed);}
  CHECK(!controller.current());}
void history_failure(){fixture f{};error e{};REQUIRE(f.initialize(e,1));frozen original{f.main};fitch_test::frozen current{f.current};const auto headroom=f.main_memory.limit()-f.main_memory.current();REQUIRE(f.main_memory.charge(headroom,e));memory_budget controller{16*mib};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));bank b{};auto w=b.walk(f);auto p=b.parallel(f);sampling_spr_batch_metrics batch{};
    CHECK(!executor.run_radius_spr_walk_step(w,p,batch,e)&&e.code==errc::resource_limit&&w.status==sampling_job_status::failed&&p.report.journal_complete&&p.report.scan.complete&&batch.submitted==4&&batch.succeeded==4&&!batch.failed&&
      w.report.last.history_attempted==2&&w.report.last.history_completed==1&&!w.report.last.history_complete&&!w.report.rng_draws&&!w.report.last.selected&&!w.report.accepted_steps&&w.report.initial_rng_state==w.report.final_rng_state&&
      f.main.node_slots()==11&&f.main.edge_slots()==12&&f.main.metrics.trial_started==1&&f.main.metrics.trial_rolled_back==1&&!f.main.metrics.trial_committed&&!f.main.trial_pending()&&original.same(f.main)&&current.unchanged(f.current)&&
      b.candidates[0].attempted&&b.candidates[0].valid&&b.candidates[0].node_slots==11&&b.candidates[0].edge_slots==12&&b.candidates[1].attempted&&!b.candidates[1].valid&&b.candidates[1].problem==errc::resource_limit&&!f.query.current());
  }f.main_memory.uncharge(headroom);CHECK(!controller.current()&&f.main.validate(e));}
void cancelled(){fixture f{};error e{};REQUIRE(f.initialize(e));frozen original{f.main};const auto metrics=f.main.metrics;const auto memory=observe(f.main_memory);memory_budget controller{16*mib};ogi::stop_source stop{};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib,.cancellation=stop.get_token()},e));bank b{};auto w=b.walk(f);auto p=b.parallel(f);sampling_spr_batch_metrics batch{};REQUIRE(stop.request_stop());
    CHECK(!executor.run_radius_spr_walk_step(w,p,batch,e)&&e.code==errc::unsupported&&w.status==sampling_job_status::cancelled&&w.report.cancelled&&!w.report.accepted_steps&&!w.report.rng_draws&&!w.report.last.history_attempted&&!w.report.last.selected&&
      !batch.started&&!batch.submitted&&!p.report.initialized_lanes&&original.same(f.main)&&same(memory,observe(f.main_memory))&&!memcmp(&metrics,&f.main.metrics,sizeof metrics)&&!f.main.trial_pending());
    for(unsigned i=0;i<4;++i)CHECK(!b.trees[i].memory()&&!b.work[i].allocation_count()&&!b.score[i].allocation_count());}
  CHECK(!controller.current());}
void weighted_and_binding(){radius_spr_walk_report copy{};{fixture f{};error e{};REQUIRE(f.initialize(e));memory_budget controller{16*mib};radius_spr_walk_continuation continuation{};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));
    {bank b{};auto w=b.walk(f);w.operation.selection=radius_spr_walk_selection::random_weighted;w.operation.initial_temperature=0;w.operation.cooling_rate=.5;auto p=b.parallel(f);sampling_spr_batch_metrics batch{};
      REQUIRE(executor.run_radius_spr_walk_step(w,p,batch,e));const auto& r=w.report;CHECK(r.accepted_steps==1&&r.profitable_commits==1&&r.score==5&&!r.ua_score&&!r.rng_draws&&r.last.selected&&r.last.committed&&r.last.chosen_index==16&&r.last.src==4&&r.last.dst==5&&
        r.last.history_attempted==56&&r.last.history_completed==56&&r.last.history_complete&&r.last.move.new_parent==66&&f.main.node_slots()==67&&f.main.edge_slots()==180&&f.main.metrics.trial_started==57&&f.main.metrics.trial_rolled_back==56&&f.main.metrics.trial_committed==1&&
        r.cooling_step_after==1&&!r.temperature_after&&r.query_count==57&&p.report.scan.query_count==57&&batch.workers_used==4&&batch.submitted==4&&batch.succeeded==4&&!f.main.trial_pending()&&!f.query.current()&&!f.query.allocation_count()&&b.steps[1].chosen_index==918);
      for(unsigned i=0;i<56;++i)CHECK(b.candidates[i].attempted&&b.candidates[i].valid&&b.candidates[i].node_slots==11+i&&b.candidates[i].edge_slots==12+3*i);continuation=w.continuation;copy=r;}
    REQUIRE(f.refresh(e));CHECK(f.score==5&&!f.ua&&f.current.nodes.size()==11&&f.current.nodes[10].source_id==66);
    for(unsigned i=0;i<4;++i){bank b{};auto w=b.walk(f,128);w.continuation=continuation;w.operation.selection=radius_spr_walk_selection::random_weighted;w.operation.initial_temperature=0;w.operation.cooling_rate=.5;auto p=b.parallel(f,128);
      if(i==0)p.logical_score=6;if(i==1)p.logical_ua_score=1;if(i==2)++w.operation.move_seed;if(i==3)w.operation.cooling_rate=.75;rejected(executor,f,b,w,p,controller,e);}
  }CHECK(!controller.current());}CHECK(copy.last.move.new_parent==66&&copy.last.history_complete&&copy.last.history_completed==56&&copy.score==5);}
} // namespace
int main(){preflight();early_failure(true);early_failure(false);history_failure();cancelled();blocked();weighted_and_binding();if(!failures)puts("parallel walk step guards pass");return failures?1:0;}
