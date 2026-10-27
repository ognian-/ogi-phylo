#include "weighted_radii_fixture.hpp"
#include "budgeted_command_fixture.hpp"
#include <ogi_phylo/compact_snapshot.hpp>
#include <ogi_phylo/radius_spr_walk.hpp>
#include <ogi_phylo/sampling.hpp>
#include <stdio.h>
#include <string.h>
using namespace ogi_phylo;
namespace fc=final_context_test;using history=radius_spr_walk_main_history;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"commits-only WALK guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
struct ledger{uint64_t current,peak,allocations,copies;};ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies;}
load_options options(memory_budget* m=nullptr){return {.memory=m,.storage=storage_backend::chain,.workers=1,.max_nodes=128,.max_edges=512};}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
struct fixture{memory_budget base_memory{16*mib},main_memory{16*mib},current_memory{16*mib},query{8*mib};graph base{},current{};working_tree main{};uint64_t score{6},ua{};
  bool refresh(error& e){current.~graph();::new(static_cast<void*>(&current))graph{};compact_snapshot_metrics metrics{};return snapshot_working_tree_compact(main,current,options(&current_memory),metrics,e);}
  bool initialize(error& e,uint64_t extra=2,bool six=false){if(!(six?budgeted_command_test::source(base,options(&base_memory),e):fc::emit(star(),base,options(&base_memory),e)))return false;
    score=six?2:6;ua=six?1:0;auto o=options(&main_memory);o.root_boundary={&base.genome_storage,base.nodes[base.root].genome};return main.initialize(base,o,e,{extra})&&refresh(e);}
};
struct shape{spr_node nodes[16]{};spr_edge edges[20]{};uint64_t n{},e{},root{},live_n{},live_e{};
  explicit shape(const working_tree& w):n(w.node_slots()),e(w.edge_slots()),root(w.tree_root()),live_n(w.live_node_count()),live_e(w.live_edge_count()){CHECK(n<=16&&e<=20);for(uint64_t i=0;i<n&&i<16;++i)memcpy(nodes+i,&w.node_at(i),sizeof(spr_node));for(uint64_t i=0;i<e&&i<20;++i)memcpy(edges+i,&w.edge_at(i),sizeof(spr_edge));}
  bool matches(const working_tree& w)const{if(n>16||e>20||w.node_slots()!=n||w.edge_slots()!=e||w.tree_root()!=root||w.live_node_count()!=live_n||w.live_edge_count()!=live_e)return false;
    for(uint64_t i=0;i<n;++i)if(memcmp(nodes+i,&w.node_at(i),sizeof(spr_node)))return false;for(uint64_t i=0;i<e;++i)if(memcmp(edges+i,&w.edge_at(i),sizeof(spr_edge)))return false;return true;}
};
struct bank{memory_budget work[4]{memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib}},score[4];working_tree trees[4]{};radius_spr_parallel_lane lanes[4]{};
  radius_spr_candidate candidates[129]{};radius_spr_rank ranks[1]{};radius_spr_walk_step steps[2]{};
  explicit bank(bool failure=false):score{memory_budget{8*mib},memory_budget{failure?1:8*mib},memory_budget{8*mib},memory_budget{8*mib}}{for(unsigned i=0;i<4;++i)lanes[i]={.working=trees+i,.working_memory=work+i,.memory=score+i};candidates[128].src=917;steps[1].chosen_index=918;}
  radius_spr_walk_job walk(fixture& f,uint64_t cap=64){auto o=options(&f.query);o.root_boundary={&f.base.genome_storage,f.base.nodes[f.base.root].genome};radius_spr_walk_job w{};CHECK(w.main_history==history::all_trials&&w.continuation.main_history==history::all_trials);
    w.id=16;w.working=&f.main;w.memory=&f.query;w.options=o;w.algorithm={2,8,1000000};w.operation={2,cap,1,1979,0,0};w.leaf_access=working_fitch_leaf_access::point;w.candidates=candidates;w.candidate_capacity=128;w.steps=steps;w.step_capacity=2;w.continuation.enabled=true;w.main_history=history::commits_only;return w;}
  radius_spr_parallel_job parallel(fixture& f,uint64_t cap=64){auto o=options();o.root_boundary={&f.current.genome_storage,f.current.nodes[f.current.root].genome};return {.id=16,.source=&f.current,.logical_work=&f.main,.logical_score=f.score,.logical_ua_score=f.ua,.options=o,.algorithm={2,8,1000000},
    .operation={2,cap,working_fitch_scoring::full_tree},.max_moves=1,.mode=radius_spr_collect_mode::ranked,.leaf_access=working_fitch_leaf_access::point,.lanes=lanes,.lane_count=4,.candidates=candidates,.candidate_capacity=128,.ranks=ranks,.rank_capacity=1};}
};
void skipped(const radius_spr_walk_report& r){CHECK(r.last.main_history==history::commits_only&&!r.last.history_attempted&&!r.last.history_completed&&!r.last.history_ns&&!r.last.history_complete);}
void release(bank& b){for(unsigned i=0;i<4;++i){CHECK(!b.score[i].current());b.trees[i].~working_tree();::new(static_cast<void*>(b.trees+i))working_tree{};CHECK(!b.work[i].current());}}
void reject(sampling_executor& executor,fixture& f,bank& b,radius_spr_walk_job& w,radius_spr_parallel_job& p,memory_budget& control,error& e){const saved old_w{w};const saved old_p{p};const saved candidates{b.candidates};const saved steps{b.steps};const saved continuation{w.continuation};const saved main{f.main.metrics};shape topology{f.main};
  const auto before=observe(f.main_memory),query=observe(f.query),controller=observe(control);sampling_spr_batch_metrics batch{};batch.submitted=77;const saved previous{batch};
  CHECK(!executor.run_radius_spr_walk_step(w,p,batch,e)&&e.code==errc::invalid_graph&&old_w.matches(w)&&old_p.matches(p)&&candidates.matches(b.candidates)&&steps.matches(b.steps)&&continuation.matches(w.continuation)&&main.matches(f.main.metrics)&&topology.matches(f.main)&&previous.matches(batch)&&
    same(before,observe(f.main_memory))&&same(query,observe(f.query))&&same(controller,observe(control)));for(unsigned i=0;i<4;++i)CHECK(!b.work[i].allocation_count()&&!b.score[i].allocation_count());release(b);}
void admission_and_warm(){fixture f{};error e{};REQUIRE(f.initialize(e));memory_budget controller{16*mib};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));
    constexpr unsigned codes[]{2,255};for(unsigned code:codes){bank b{};auto w=b.walk(f);auto p=b.parallel(f);w.main_history=history(code);reject(executor,f,b,w,p,controller,e);}
    {bank b{};auto w=b.walk(f);const saved candidates{b.candidates};const saved steps{b.steps};const saved continuation{w.continuation};shape before{f.main};const auto memory=observe(f.main_memory);
      CHECK(!run_radius_spr_walk(w)&&w.problem.code==errc::invalid_graph&&!w.report.attempted&&!w.continuation.initialized&&continuation.matches(w.continuation)&&candidates.matches(b.candidates)&&steps.matches(b.steps)&&before.matches(f.main)&&same(memory,observe(f.main_memory)));
      w=b.walk(f);const saved old{w};sampling_spr_batch_metrics batch{};CHECK(!executor.run_radius_spr_walk(&w,1,batch,e)&&e.code==errc::invalid_graph&&!batch.started&&!batch.submitted&&old.matches(w)&&candidates.matches(b.candidates)&&steps.matches(b.steps)&&before.matches(f.main)&&same(memory,observe(f.main_memory)));}
    radius_spr_walk_continuation continuation{};const auto* original=f.main.source();const auto* leaf=&f.main.node_at(2);
    {bank b{};auto w=b.walk(f);auto p=b.parallel(f);sampling_spr_batch_metrics batch{};REQUIRE(executor.run_radius_spr_walk_step(w,p,batch,e));skipped(w.report);
      CHECK(w.report.accepted_steps==1&&w.report.rng_draws==1&&w.report.last.chosen_index==28&&w.report.last.move.new_parent==10&&w.report.node_slots==11&&w.report.edge_slots==12&&w.report.last.scan.node_slots==10&&
        f.main.metrics.planned_additional_node_slots==2&&f.main.metrics.trial_started==1&&f.main.metrics.trial_committed==1&&!f.main.metrics.trial_rolled_back&&w.continuation.main_history==history::commits_only&&w.continuation.source==original&&f.main.source()==&f.base&& &f.main.node_at(2)==leaf&&
        batch.submitted==4&&batch.succeeded==4&&b.candidates[0].scored&&b.candidates[0].node_slots==11&&b.candidates[13].node_slots==24&&b.candidates[14].node_slots==11&&w.candidates==b.candidates&&w.steps==b.steps&&b.candidates[128].src==917&&b.steps[1].chosen_index==918&&!f.query.allocation_count());continuation=w.continuation;release(b);}
    REQUIRE(f.refresh(e));CHECK(f.current.nodes.size()==11&&f.current.nodes[10].source_id==10&&f.main.source()==original&& &f.main.node_at(2)==leaf);
    {bank b{};auto w=b.walk(f);w.continuation=continuation;w.main_history=history::all_trials;auto p=b.parallel(f);reject(executor,f,b,w,p,controller,e);w.main_history=history::commits_only;
      const saved before{w.continuation};shape topology{f.main};sampling_spr_batch_metrics batch{};CHECK(!executor.run_radius_spr_walk_step(w,p,batch,e)&&e.code==errc::resource_limit&&p.report.scan.pairs==64&&!p.report.journal_complete&&!batch.submitted&&
        !w.report.rng_draws&&!w.report.accepted_steps&&before.matches(w.continuation)&&topology.matches(f.main)&&f.main.source()==original&& &f.main.node_at(2)==leaf);skipped(w.report);release(b);}
  }CHECK(!controller.current());}
void early(unsigned kind){fixture f{};error e{};REQUIRE(f.initialize(e));shape original{f.main};const saved metrics{f.main.metrics};const auto memory=observe(f.main_memory);memory_budget controller{16*mib};ogi::stop_source stop{};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib,.cancellation=stop.get_token()},e));bank b{kind==1};auto w=b.walk(f,kind?64:55);auto p=b.parallel(f,kind?64:55);if(kind==2)REQUIRE(stop.request_stop());sampling_spr_batch_metrics batch{};
    CHECK(!executor.run_radius_spr_walk_step(w,p,batch,e)&&e.code==(kind==2?errc::unsupported:errc::resource_limit)&&!w.report.rng_draws&&!w.report.accepted_steps&&!w.report.last.selected&&!w.report.last.committed&&original.matches(f.main)&&metrics.matches(f.main.metrics)&&same(memory,observe(f.main_memory))&&!f.main.trial_pending());skipped(w.report);
    if(kind==1)CHECK(batch.submitted==4&&batch.failed==1&&batch.succeeded==3);else CHECK(!batch.started&&!batch.submitted);release(b);
  }CHECK(!controller.current());}
void replay_failure(){fixture f{};error e{};REQUIRE(f.initialize(e,0));shape original{f.main};fitch_test::frozen current{f.current};const auto headroom=f.main_memory.limit()-f.main_memory.current();REQUIRE(f.main_memory.charge(headroom,e));memory_budget controller{16*mib};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));
    {bank b{};auto w=b.walk(f);auto p=b.parallel(f);sampling_spr_batch_metrics batch{};CHECK(!executor.run_radius_spr_walk_step(w,p,batch,e)&&e.code==errc::resource_limit&&batch.submitted==4&&batch.succeeded==4&&p.report.scan.complete&&
        w.report.rng_draws==1&&w.report.last.selected&&!w.report.last.committed&&!w.report.accepted_steps&&w.report.last.chosen_index==28&&w.report.final_rng_state==1164400668813283478ULL&&w.continuation.rng_state==w.report.final_rng_state&&
        original.matches(f.main)&&!f.main.trial_pending()&&!f.main.metrics.trial_started&&!f.main.metrics.trial_committed&&f.main.metrics.budget_failures==1&&current.unchanged(f.current));skipped(w.report);release(b);}
    f.main_memory.uncharge(headroom);REQUIRE(f.main.validate(e));
    // A fresh job deliberately restarts the initial trajectory rather than
    // reusing the failed job's already advanced continuation RNG.
    {bank b{};auto w=b.walk(f);auto p=b.parallel(f);sampling_spr_batch_metrics batch{};REQUIRE(executor.run_radius_spr_walk_step(w,p,batch,e));CHECK(w.report.last.chosen_index==28&&w.report.last.move.new_parent==10&&w.report.rng_draws==1&&f.main.node_slots()==11&&f.main.edge_slots()==12&&f.main.metrics.trial_committed==1&&!f.main.trial_pending());skipped(w.report);release(b);}
  }CHECK(!controller.current());}
void blocked(){fixture f{};error e{};REQUIRE(f.initialize(e,2,true));shape original{f.main};memory_budget controller{16*mib};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));bank b{};auto w=b.walk(f);auto p=b.parallel(f);w.id=p.id=12;w.operation.radius=p.operation.radius=3;w.operation.move_seed=2718;
    w.operation.accept_threshold=1;w.operation.selection=radius_spr_walk_selection::random_weighted;w.operation.initial_temperature=1e30;w.operation.cooling_rate=.5;sampling_spr_batch_metrics batch{};REQUIRE(executor.run_radius_spr_walk_step(w,p,batch,e));
    CHECK(w.report.worsening_budget_exhausted&&w.report.last.budget_blocked&&!w.report.accepted_steps&&w.report.last.eligible==42&&w.report.last.chosen_index==18&&w.report.last.chosen_score==3&&w.report.last.chosen_ua_score==1&&w.report.rng_draws==1&&
      w.report.final_rng_state==5102300842184318010ULL&&!w.report.worsening_spent&&w.report.temperature_after==1e30&&!w.report.cooling_step_after&&!f.main.metrics.attempted&&original.matches(f.main)&&batch.submitted==4&&batch.succeeded==4);skipped(w.report);release(b);
  }CHECK(!controller.current());}
} // namespace
int main(){admission_and_warm();early(0);early(1);early(2);replay_failure();blocked();if(!failures)puts("commits-only coordinator WALK guards pass");return failures?1:0;}
