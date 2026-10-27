#include "weighted_radii_fixture.hpp"
#include "budgeted_command_fixture.hpp"
#include <ogi_phylo/compact_snapshot.hpp>
#include <ogi_phylo/radius_spr_walk.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <stdio.h>
#include <string.h>
using namespace ogi_phylo;
namespace fc=final_context_test;using history=radius_spr_walk_main_history;using summary=radius_spr_walk_uniform_packet_metrics;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"uniform packet WALK guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
struct ledger{uint64_t current,peak,allocations,copies;};ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies;}
load_options options(memory_budget* memory=nullptr){return {.memory=memory,.storage=storage_backend::cdra,.genomes=genome_mode::shared,.force_hash_collisions=true,.workers=1,.max_nodes=128,.max_edges=512};}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
struct fixture{memory_budget source_memory{16*mib},main_memory{16*mib},current_memory{16*mib},query{8*mib};graph source{},current{};working_tree main{};uint64_t score{6},ua{};
  bool initialize(error& e,uint64_t extra=2,bool budget=false){if(!(budget?budgeted_command_test::source(source,options(&source_memory),e):fc::emit(star(),source,options(&source_memory),e)))return false;score=budget?2:6;ua=budget?1:0;
    auto o=options(&main_memory);o.root_boundary={&source.genome_storage,source.nodes[source.root].genome};compact_snapshot_metrics compact{};return main.initialize(source,o,e,{extra})&&snapshot_working_tree_compact(main,current,options(&current_memory),compact,e);}
};
struct shape{spr_node nodes[16]{};spr_edge edges[20]{};const spr_node* addresses[16]{};uint64_t n{},e{};
  explicit shape(const working_tree& w):n(w.node_slots()),e(w.edge_slots()){CHECK(n<=16&&e<=20);for(uint64_t i=0;i<n&&i<16;++i){addresses[i]=&w.node_at(i);memcpy(nodes+i,addresses[i],sizeof(spr_node));}for(uint64_t i=0;i<e&&i<20;++i)memcpy(edges+i,&w.edge_at(i),sizeof(spr_edge));}
  bool matches(const working_tree& w)const{if(n>16||e>20||w.node_slots()!=n||w.edge_slots()!=e||w.live_node_count()!=n||w.live_edge_count()!=e)return false;for(uint64_t i=0;i<n;++i)if(addresses[i]!=&w.node_at(i)||memcmp(nodes+i,&w.node_at(i),sizeof(spr_node)))return false;for(uint64_t i=0;i<e;++i)if(memcmp(edges+i,&w.edge_at(i),sizeof(spr_edge)))return false;return true;}
};
struct bank{memory_budget work[4]{memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib}},score[4]{memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib}};
  working_tree trees[4]{};radius_spr_parallel_lane lanes[4]{};radius_spr_candidate candidates[6]{};radius_spr_rank ranks[2]{};radius_spr_walk_step steps[4]{};
  bank(){for(unsigned i=0;i<4;++i)lanes[i]={.working=trees+i,.working_memory=work+i,.memory=score+i};candidates[5].src=917;ranks[1].src=918;steps[3].chosen_index=919;}
  radius_spr_walk_job walk(fixture& f,uint64_t count=2,uint64_t cap=68){auto o=options(&f.query);o.root_boundary={&f.source.genome_storage,f.source.nodes[f.source.root].genome};radius_spr_walk_job w{};w.id=16;w.working=&f.main;w.memory=&f.query;w.options=o;w.algorithm={2,8,1000000};w.operation={2,cap,count,1979,0,0};
    w.candidates=candidates;w.candidate_capacity=5;w.steps=steps;w.step_capacity=4;w.continuation.enabled=true;w.main_history=history::commits_only;return w;}
  radius_spr_ranked_packet_job packet(fixture& f,uint64_t cap=68){radius_spr_ranked_packet_job p{};auto& s=p.scan;s.id=16;s.source=&f.current;s.logical_work=&f.main;s.logical_score=f.score;s.logical_ua_score=f.ua;s.options=options();s.options.root_boundary={&f.current.genome_storage,f.current.nodes[f.current.root].genome};s.algorithm={2,8,1000000};
    s.operation={2,cap};s.max_moves=1;s.lanes=lanes;s.lane_count=4;s.candidates=candidates;s.candidate_capacity=5;s.ranks=ranks;s.rank_capacity=2;s.trial_history=spr_trial_history::reuse_scratch;return p;}
};
void retired(const bank& b){for(unsigned i=0;i<4;++i)CHECK(!b.trees[i].memory()&&!b.trees[i].source()&&!b.work[i].current()&&!b.score[i].current()&&!b.score[i].scratch_current());CHECK(b.candidates[5].src==917&&b.ranks[1].src==918&&b.steps[3].chosen_index==919);}
void no_history(const radius_spr_walk_report& r){CHECK(r.last.main_history==history::commits_only&&!r.last.history_attempted&&!r.last.history_completed&&!r.last.history_complete&&!r.last.history_ns);}
void reject(sampling_executor& executor,fixture& f,bank& b,radius_spr_walk_job& w,radius_spr_ranked_packet_job& p,const load_options& refresh,summary& metrics,summary* output,memory_budget& controller,error& e,bool raw=false){
  const saved walk{w};const saved packet{p};const saved lanes{b.lanes};const saved candidates{b.candidates};const saved ranks{b.ranks};const saved steps{b.steps};const saved counters{metrics};const saved current{f.current};const saved main{f.main.metrics};shape before{f.main};
  const auto control=observe(controller),work=observe(f.main_memory),query=observe(f.query),scratch=observe(f.current_memory);e={errc::io,777,"pre-proof sentinel"};const saved diagnostic{e};
  CHECK(!executor.run_radius_spr_walk_uniform_packets(w,p,f.current,refresh,*output,e)&&(raw?diagnostic.matches(e):e.code==errc::invalid_graph)&&walk.matches(w)&&packet.matches(p)&&lanes.matches(b.lanes)&&candidates.matches(b.candidates)&&ranks.matches(b.ranks)&&steps.matches(b.steps)&&counters.matches(metrics)&&current.matches(f.current)&&main.matches(f.main.metrics)&&before.matches(f.main)&&
    same(control,observe(controller))&&same(work,observe(f.main_memory))&&same(query,observe(f.query))&&same(scratch,observe(f.current_memory))&&!f.main.trial_pending());for(unsigned i=0;i<4;++i)CHECK(!b.work[i].allocation_count()&&!b.score[i].allocation_count());}
void admission(){fixture f{};error e{};REQUIRE(f.initialize(e));memory_budget controller{16*mib};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));
    for(unsigned i=0;i<11;++i){bank b{};auto w=b.walk(f);auto p=b.packet(f);auto refresh=options(&f.current_memory);summary metrics{};metrics.scan_packets=77;summary* output=&metrics;
      if(i==0)w.operation.selection=radius_spr_walk_selection::random_weighted;if(i==1)w.main_history=history::all_trials;if(i==2)p.scan.trial_history=spr_trial_history::retain_history;
      if(i==3)w.candidate_capacity=p.scan.candidate_capacity=0;if(i==4)p.scan.candidate_capacity=4;if(i==5)w.step_capacity=1;if(i==6)p.scan.max_moves=2;
      if(i==7)w.candidates=p.scan.candidates=reinterpret_cast<radius_spr_candidate*>(&p.packets);if(i==8)output=reinterpret_cast<summary*>(b.steps+3);if(i==9)refresh.memory=&f.query;if(i==10){metrics.trajectory.scan_calls=1;p.scan.logical_work=reinterpret_cast<working_tree*>(&metrics);}
      reject(executor,f,b,w,p,refresh,metrics,output,controller,e,i==4||i==7||i==8||i==10);}
  }CHECK(!controller.current());}
void early(unsigned kind){fixture f{};error e{};REQUIRE(f.initialize(e));shape before{f.main};const saved main{f.main.metrics};fitch_test::frozen source{f.source},current{f.current};memory_budget controller{16*mib},tiny{1};ogi::stop_source stop{};if(kind==2)REQUIRE(stop.request_stop());
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib,.cancellation=stop.get_token()},e));bank b{};if(kind==1)b.lanes[1].memory=&tiny;auto w=b.walk(f,2,kind?68:55);auto p=b.packet(f,kind?68:55);summary metrics{};
    CHECK(!executor.run_radius_spr_walk_uniform_packets(w,p,f.current,options(&f.current_memory),metrics,e)&&e.code==(kind==2?errc::unsupported:errc::resource_limit));const auto& r=w.report;const auto& t=metrics.trajectory;
    CHECK(r.attempted&&!r.accepted_steps&&!r.rng_draws&&!r.last.selected&&!r.last.committed&&!r.last.rng_draws&&r.final_rng_state==r.initial_rng_state&&!r.worsening_spent&&before.matches(f.main)&&main.matches(f.main.metrics)&&!f.main.trial_pending()&&
      !metrics.lookup_attempted&&!metrics.lookup_completed&&!metrics.lookup_packets&&!metrics.lookup_queries&&!metrics.last_lookup&&metrics.physical_queries==r.query_count&&!t.refresh_attempted&&source.unchanged(f.source)&&current.unchanged(f.current)&&!f.query.allocation_count());
    if(kind==1)CHECK(t.submitted==4&&t.failed==1&&t.succeeded==3&&p.packets.enumeration_complete&&p.packets.attempted_packets==1&&!p.packets.completed_packets);else CHECK(!t.submitted&&!t.failed&&!t.succeeded);
    if(!kind)CHECK(r.last.scan.incomplete&&r.last.scan.pairs==55&&r.last.scan.query_count==1&&!p.packets.attempted_packets);no_history(r);retired(b);
  }CHECK(!controller.current()&&!tiny.current());}
void replay_failure(){fixture f{};error e{};REQUIRE(f.initialize(e,0));shape before{f.main};fitch_test::frozen source{f.source},current{f.current};const auto headroom=f.main_memory.limit()-f.main_memory.current();REQUIRE(f.main_memory.charge(headroom,e));memory_budget controller{16*mib};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));bank b{};auto w=b.walk(f,1);auto p=b.packet(f);summary metrics{};
    CHECK(!executor.run_radius_spr_walk_uniform_packets(w,p,f.current,options(&f.current_memory),metrics,e)&&e.code==errc::resource_limit);const auto& r=w.report;const auto& s=r.last;const auto& t=metrics.trajectory;
    CHECK(w.status==sampling_job_status::failed&&r.attempted_steps==1&&!r.completed_steps&&!r.accepted_steps&&r.rng_draws==1&&r.final_rng_state==1164400668813283478ULL&&s.selected&&!s.committed&&!s.budget_blocked&&s.eligible==56&&s.chosen_ordinal==28&&s.chosen_index==28&&s.src==6&&s.dst==2&&s.chosen_score==6&&!s.chosen_ua_score&&
      s.scan.complete&&s.scan.pairs==56&&s.scan.scored_pairs==56&&r.query_count==57&&r.score_known&&r.score==6&&!r.ua_score&&!r.worsening_spent&&w.continuation.initialized&&w.continuation.score_known&&w.continuation.rng_state==r.final_rng_state&&
      metrics.scan_packets==12&&metrics.lookup_attempted==1&&metrics.lookup_completed==1&&metrics.lookup_packets==6&&metrics.lookup_pairs==30&&metrics.lookup_scored_pairs==30&&metrics.lookup_queries==30&&metrics.physical_queries==87&&metrics.last_lookup&&
      t.scan_calls==1&&t.submitted==69&&t.succeeded==69&&!t.failed&&!t.cancelled&&!t.refresh_attempted&&p.packets.last_begin==25&&p.packets.last_end==30&&!p.scan.report.journal_complete&&
      before.matches(f.main)&&!f.main.trial_pending()&&!f.main.metrics.trial_started&&!f.main.metrics.trial_committed&&f.main.metrics.budget_failures==1&&source.unchanged(f.source)&&current.unchanged(f.current)&&!f.query.allocation_count());no_history(r);retired(b);
  }f.main_memory.uncharge(headroom);CHECK(f.main.validate(e)&&!controller.current());}
void blocked_and_binding(){fixture f{};error e{};REQUIRE(f.initialize(e,2,true));shape before{f.main};fitch_test::frozen source{f.source},current{f.current};memory_budget controller{16*mib};radius_spr_walk_continuation continuation{};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));
    {bank b{};auto w=b.walk(f,3,64);auto p=b.packet(f,64);w.id=p.scan.id=12;w.operation.radius=p.scan.operation.radius=3;w.operation.move_seed=2718;w.operation.accept_threshold=1;summary metrics{};
      REQUIRE(executor.run_radius_spr_walk_uniform_packets(w,p,f.current,options(&f.current_memory),metrics,e));const auto& r=w.report;const auto& s=r.last;
      CHECK(w.status==sampling_job_status::succeeded&&r.worsening_budget_exhausted&&s.budget_blocked&&s.completed&&s.selected&&!s.committed&&!r.accepted_steps&&r.completed_steps==1&&r.rng_draws==1&&r.final_rng_state==5102300842184318010ULL&&
        s.eligible==42&&s.chosen_ordinal==15&&s.chosen_index==17&&s.src==5&&s.dst==7&&s.chosen_score==3&&s.chosen_ua_score==1&&s.worsening_delta==1&&!s.worsening_spent_before&&!s.worsening_spent_after&&!r.worsening_spent&&r.blocked_worsening==1&&
        r.score==2&&r.ua_score==1&&s.scan.pairs==44&&s.scan.scored_pairs==42&&r.query_count==43&&!r.no_eligible&&!r.step_limit_reached&&metrics.scan_packets==9&&metrics.lookup_completed==1&&metrics.lookup_packets==4&&metrics.lookup_pairs==20&&metrics.lookup_queries==18&&metrics.physical_queries==61&&metrics.last_lookup&&
        metrics.trajectory.scan_calls==1&&metrics.trajectory.submitted==52&&metrics.trajectory.succeeded==52&&!metrics.trajectory.failed&&!metrics.trajectory.refresh_attempted&&!f.main.metrics.attempted&&before.matches(f.main)&&!f.main.trial_pending()&&source.unchanged(f.source)&&current.unchanged(f.current)&&!f.query.allocation_count());
      CHECK(w.continuation.initialized&&w.continuation.rng_state==r.final_rng_state&&!w.continuation.worsening_spent&&w.continuation.main_history==history::commits_only);continuation=w.continuation;no_history(r);retired(b);}
    {bank b{};auto w=b.walk(f,1,64);auto p=b.packet(f,64);w.id=p.scan.id=12;w.operation.radius=p.scan.operation.radius=3;w.operation.move_seed=2719;w.operation.accept_threshold=1;w.continuation=continuation;summary metrics{};
      reject(executor,f,b,w,p,options(&f.current_memory),metrics,&metrics,controller,e);}
  }CHECK(!controller.current());}
} // namespace
int main(){admission();early(0);early(1);early(2);replay_failure();blocked_and_binding();if(!failures)puts("uniform packet WALK admission/failure/budget/binding guards pass");return failures?1:0;}
