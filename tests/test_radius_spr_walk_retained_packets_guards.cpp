#include "final_context_fixture.hpp"
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/radius_spr_walk.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <stdio.h>
#include <string.h>
using namespace ogi_phylo;
namespace fc=final_context_test;using summary=radius_spr_walk_retained_packet_metrics;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"retained packet WALK guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
struct ledger{uint64_t current,peak,allocations,copies;};ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies;}
load_options options(memory_budget* memory=nullptr){return {.memory=memory,.storage=storage_backend::cdra,.genomes=genome_mode::shared,.force_hash_collisions=true,.workers=1,.max_nodes=128,.max_edges=512};}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
struct fixture{memory_budget source_memory{16*mib},main_memory{16*mib},query{8*mib};graph source{};working_tree main{};
  bool initialize(error& e){if(!fc::emit(star(),source,options(&source_memory),e))return false;auto o=options(&main_memory);o.root_boundary={&source.genome_storage,source.nodes[source.root].genome};return main.initialize(source,o,e,{2});}
};
struct shape{spr_node nodes[16]{};spr_edge edges[32]{};const spr_node* addresses[16]{};uint64_t n{},e{},live_n{},live_e{};
  explicit shape(const working_tree& w):n(w.node_slots()),e(w.edge_slots()),live_n(w.live_node_count()),live_e(w.live_edge_count()){CHECK(n<=16&&e<=32);for(uint64_t i=0;i<n&&i<16;++i){addresses[i]=&w.node_at(i);memcpy(nodes+i,addresses[i],sizeof(spr_node));}for(uint64_t i=0;i<e&&i<32;++i)memcpy(edges+i,&w.edge_at(i),sizeof(spr_edge));}
  bool matches(const working_tree& w)const{if(n>16||e>32||w.node_slots()!=n||w.edge_slots()!=e||w.live_node_count()!=live_n||w.live_edge_count()!=live_e)return false;for(uint64_t i=0;i<n;++i)if(addresses[i]!=&w.node_at(i)||memcmp(nodes+i,&w.node_at(i),sizeof(spr_node)))return false;for(uint64_t i=0;i<e;++i)if(memcmp(edges+i,&w.edge_at(i),sizeof(spr_edge)))return false;return true;}
};
struct bank{memory_budget work[4]{memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib}},score[4]{memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib}};
  working_tree trees[4]{};radius_spr_parallel_lane lanes[4]{};radius_spr_candidate candidates[6]{};radius_spr_rank ranks[2]{};radius_spr_walk_step steps[3]{};
  bank(){for(unsigned i=0;i<4;++i)lanes[i]={.working=trees+i,.working_memory=work+i,.memory=score+i};candidates[5].src=917;ranks[1].src=918;steps[2].chosen_index=919;}
  radius_spr_walk_job walk(fixture& f,uint64_t count=2,uint64_t cap=68){auto o=options(&f.query);o.root_boundary={&f.source.genome_storage,f.source.nodes[f.source.root].genome};radius_spr_walk_job w{};w.id=16;w.working=&f.main;w.memory=&f.query;w.options=o;w.algorithm={2,8,1000000};w.operation={2,cap,count,1979,0,0};w.candidates=candidates;w.candidate_capacity=5;w.steps=steps;w.step_capacity=3;w.main_history=radius_spr_walk_main_history::commits_only;w.continuation.enabled=true;return w;}
  radius_spr_ranked_packet_job packet(fixture& f,uint64_t cap=68){radius_spr_ranked_packet_job p{};auto& s=p.scan;s.id=16;s.source=&f.source;s.logical_work=&f.main;s.logical_score=6;s.options=options();s.options.root_boundary=f.main.boundary();s.algorithm={2,8,1000000};s.operation={2,cap};s.max_moves=1;s.lanes=lanes;s.lane_count=4;s.candidates=candidates;s.candidate_capacity=5;s.ranks=ranks;s.rank_capacity=2;s.trial_history=spr_trial_history::reuse_scratch;return p;}
};
void retired(const bank& b){for(unsigned i=0;i<4;++i)CHECK(!b.trees[i].memory()&&!b.trees[i].source()&&!b.work[i].current()&&!b.score[i].current()&&!b.score[i].scratch_current());CHECK(b.candidates[5].src==917&&b.ranks[1].src==918&&b.steps[2].chosen_index==919);}
void no_refresh(const summary& m){const auto& e=m.execution.trajectory;CHECK(!e.refresh_attempted&&!e.refresh_completed&&!e.refresh_ns&&!e.refresh_allocations&&!e.refresh_copy_bytes&&!e.refresh_remap_bytes&&!m.promotion_failed&&!m.failure_live_nodes&&!m.failure_live_edges&&!m.failure_node_slots&&!m.failure_edge_slots);}
void forks(){fixture f{};error e{};REQUIRE(f.initialize(e));fitch_test::frozen frozen{f.source};
  {working_tree empty{},target{};memory_budget destination{16*mib};const saved metrics{target.metrics};CHECK(!target.initialize(empty,options(&destination),e)&&e.code==errc::invalid_graph&&!target.memory()&&metrics.matches(target.metrics)&&!destination.allocation_count());}
  for(unsigned which=0;which<4;++which){memory_budget destination{16*mib};working_tree target{};target.metrics.snapshot_calls=77;const saved metrics{target.metrics};auto o=options(&destination);spr_capacity_plan plan{};if(!which)o.memory=&f.main_memory;if(which==1)o.root_boundary={&f.source.genome_storage,f.source.nodes[4].genome};if(which==2)plan.additional_node_slots=__UINT64_MAX__;if(which==3)o.max_nodes=1;shape before{f.main};const saved source_metrics{f.main.metrics};const auto memory=observe(f.main_memory);
    CHECK(!target.initialize(f.main,o,e,plan)&&e.code==(which==2?errc::overflow:which==3?errc::resource_limit:errc::invalid_graph)&&!target.memory()&&!target.usable()&&metrics.matches(target.metrics)&&!destination.allocation_count()&&before.matches(f.main)&&source_metrics.matches(f.main.metrics)&&same(memory,observe(f.main_memory))&&frozen.unchanged(f.source));}
  {shape before{f.main};const saved metrics{f.main.metrics};const auto memory=observe(f.main_memory);CHECK(!f.main.initialize(f.main,options(&f.main_memory),e)&&e.code==errc::invalid_graph&&before.matches(f.main)&&metrics.matches(f.main.metrics)&&same(memory,observe(f.main_memory)));}
  {spr_result move{};spr_trial_token token{};REQUIRE(f.main.begin_trial(6,2,move,token,e));shape before{f.main};const saved metrics{f.main.metrics};memory_budget destination{16*mib};working_tree target{};CHECK(!target.initialize(f.main,options(&destination),e)&&e.code==errc::invalid_graph&&!target.memory()&&!destination.allocation_count()&&before.matches(f.main)&&metrics.matches(f.main.metrics)&&f.main.trial_pending());REQUIRE(f.main.rollback_scratch_trial(token,e));}
  {memory_budget tiny{1};working_tree target{};shape before{f.main};const saved metrics{f.main.metrics};CHECK(!target.initialize(f.main,options(&tiny),e)&&e.code==errc::resource_limit&&!target.usable()&&target.memory()==&tiny&&!tiny.current()&&before.matches(f.main)&&metrics.matches(f.main.metrics)&&frozen.unchanged(f.source));}
}
void admission(){fixture f{};error e{};REQUIRE(f.initialize(e));memory_budget controller{16*mib};fitch_test::frozen frozen{f.source};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));
    for(unsigned which=0;which<5;++which){bank b{};auto w=b.walk(f);auto p=b.packet(f);summary metrics{};metrics.forks_attempted=77;summary* output=&metrics;if(!which)w.operation.selection=radius_spr_walk_selection::random_weighted;if(which==1)w.main_history=radius_spr_walk_main_history::all_trials;if(which==2)p.scan.source_policy=radius_spr_source_policy(255);if(which==3)p.scan.logical_work=reinterpret_cast<working_tree*>(&metrics);if(which==4)output=reinterpret_cast<summary*>(b.steps+2);
      const saved walk{w};const saved packet{p};const saved lanes{b.lanes};const saved candidates{b.candidates};const saved ranks{b.ranks};const saved steps{b.steps};const saved counters{metrics};const saved main{f.main.metrics};shape before{f.main};const auto memory=observe(controller),work=observe(f.main_memory),query=observe(f.query);e={errc::io,777,"pre-proof sentinel"};const saved diagnostic{e};
      CHECK(!executor.run_radius_spr_walk_retained_uniform_packets(w,p,*output,e)&&(which>=3?diagnostic.matches(e):e.code==errc::invalid_graph)&&walk.matches(w)&&packet.matches(p)&&lanes.matches(b.lanes)&&candidates.matches(b.candidates)&&ranks.matches(b.ranks)&&steps.matches(b.steps)&&counters.matches(metrics)&&main.matches(f.main.metrics)&&before.matches(f.main)&&same(memory,observe(controller))&&same(work,observe(f.main_memory))&&same(query,observe(f.query))&&frozen.unchanged(f.source));retired(b);}
  }CHECK(!controller.current());}
void early(unsigned kind){fixture f{};error e{};REQUIRE(f.initialize(e));shape before{f.main};const saved main{f.main.metrics};fitch_test::frozen frozen{f.source};memory_budget controller{16*mib},tiny{1};ogi::stop_source stop{};if(kind==2)REQUIRE(stop.request_stop());
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib,.cancellation=stop.get_token()},e));bank b{};if(kind==1)b.lanes[1].working_memory=&tiny;const auto cap=kind?68:55;auto w=b.walk(f,2,cap);auto p=b.packet(f,cap);summary metrics{};
    CHECK(!executor.run_radius_spr_walk_retained_uniform_packets(w,p,metrics,e)&&e.code==(kind==2?errc::unsupported:errc::resource_limit)&&!w.report.accepted_steps&&!w.report.rng_draws&&!metrics.execution.trajectory.submitted&&!metrics.execution.lookup_attempted&&before.matches(f.main)&&main.matches(f.main.metrics)&&frozen.unchanged(f.source)&&!f.query.allocation_count());
    if(!kind)CHECK(w.report.last.scan.incomplete&&w.report.last.scan.pairs==55&&w.report.query_count==1&&metrics.forks_attempted==1&&metrics.forks_completed==1&&!p.packets.attempted_packets);
    if(kind==1)CHECK(metrics.forks_attempted==2&&metrics.forks_completed==1&&w.report.last.scan.baseline_scored&&w.report.query_count==1&&!p.packets.attempted_packets);if(kind==2)CHECK(!metrics.forks_attempted&&!metrics.forks_completed);
    CHECK(!metrics.promotions_attempted&&!metrics.promotions_completed&&!metrics.promoted_lanes&&metrics.last_promotion_lane==spr_no_id);no_refresh(metrics);retired(b);
  }CHECK(!controller.current()&&!tiny.current());}
// CAP56 admits the original56-pair neighborhood. Its neutral MAIN commit
// creates68 pairs, so the second count fence fails only after real promotion.
// This gives a genuine committed prefix without manufacturing an otherwise
// unreachable promotion-allocation failure after successful scratch trials.
void prefix(bool terminal){fixture f{};error e{};REQUIRE(f.initialize(e));fitch_test::frozen frozen{f.source};const spr_node* pointers[10]{};for(unsigned i=0;i<10;++i)pointers[i]=&f.main.node_at(i);memory_budget controller{16*mib};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));bank b{};auto w=b.walk(f,terminal?1:2,56);auto p=b.packet(f,56);summary metrics{};const bool okay=executor.run_radius_spr_walk_retained_uniform_packets(w,p,metrics,e);CHECK(okay==terminal&&(terminal||e.code==errc::resource_limit));const auto& r=w.report;const auto& x=metrics.execution;
    CHECK(r.accepted_steps==1&&r.completed_steps==1&&r.rng_draws==1&&r.final_rng_state==1164400668813283478ULL&&r.score_known&&r.score==6&&!r.ua_score&&f.main.metrics.trial_committed==1&&f.main.metrics.trial_started==1&&f.main.node_slots()==11&&f.main.live_node_count()==11&&!f.main.trial_pending()&&w.continuation.score_known&&w.continuation.rng_state==r.final_rng_state&&metrics.forks_attempted==4&&metrics.forks_completed==4&&
      x.lookup_attempted==1&&x.lookup_completed==1&&x.lookup_queries==30&&x.physical_queries==r.query_count+30&&frozen.unchanged(f.source)&&!f.query.allocation_count());for(unsigned i=0;i<10;++i)CHECK(pointers[i]==&f.main.node_at(i));
    if(terminal)CHECK(r.step_limit_reached&&r.last.committed&&r.query_count==57&&!metrics.promotions_attempted&&!metrics.promotions_completed&&!metrics.promoted_lanes&&metrics.last_promotion_lane==spr_no_id&&x.last_lookup&&p.packets.last_begin==25&&p.packets.last_end==30&&!p.scan.report.scan.complete);
    else CHECK(r.attempted_steps==2&&!r.last.committed&&r.last.scan.incomplete&&r.last.scan.pairs==56&&r.query_count==58&&metrics.promotions_attempted==1&&metrics.promotions_completed==1&&metrics.promoted_lanes==4&&metrics.last_promotion_lane==3&&!x.last_lookup&&!p.packets.attempted_packets&&p.scan.report.scan.baseline_scored&&p.scan.report.scan.query_count==1);
    no_refresh(metrics);retired(b);
  }CHECK(!controller.current());}
} // namespace
int main(){forks();admission();early(0);early(1);early(2);prefix(true);prefix(false);if(!failures)puts("retained packet fork/admission/cap/quota/stop and real MAIN-prefix guards pass");return failures?1:0;}
