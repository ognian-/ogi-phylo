#include "final_context_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"automatic drift guard assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
using report_type=larch3::resident_merger_auto_drift_report;
larch3::workspace_options options(){larch3::workspace_options p{};p.storage=storage_backend::cdra;p.workers=4;
  p.max_nodes=128;p.max_edges=512;p.aggregate_bytes=512*mib;p.merge_bytes=32*mib;p.output_bytes=16*mib;
  p.controller_bytes=16*mib;p.working_bytes=p.score_bytes=p.seed_bytes=8*mib;
  p.max_search_nodes=64;p.max_search_leaves=8;p.tile_sites=2;return p;}
larch3::automatic_round_options rounds(){larch3::automatic_round_options p{};
  p.selection.switch_after=100;p.selection.min_leaves=2;p.selection.max_leaves=8;p.selection.radius=2;p.selection.pair_cap=16;
  p.sample_seed=1979;p.max_iterations=3;p.patience=1;p.source_bytes=p.initial_tree_bytes=16*mib;p.radii.max_stages=1;
  p.radii.scoring.query_bytes=0;return p;}
larch3::automatic_drift_options drift(bool every=true){larch3::automatic_drift_options p{};p.enabled=true;p.every_step=every;
  p.sample_seed=1979;p.objective_source_bytes=256*mib;p.walk={2,16,1,2718,0,0};p.fanout={2,16,1};return p;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report b{};
  return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,b,e)&&w.drop_graph(g,e);}
void released(const report_type& r){const auto& n=r.rounds;const auto& c=n.last.last.common;
  CHECK(!r.objective.source.current_bytes&&!r.objective.controller.current_bytes&&!n.initial_source.current_bytes&&
    !n.last.refresh_source.current_bytes&&!c.controller.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!n.initial_trees[i].current_bytes&&!c.extracted[i].current_bytes&&!c.working[i].current_bytes&&
    !c.assigned[i].current_bytes&&!n.last.last.query[i].current_bytes);}
void no_drift(const report_type& r){CHECK(!r.attempted_drifts&&!r.completed_drifts&&!r.escapes&&!r.resumed_iterations&&
  !r.objective.attempted&&!r.objective.snapshot.attempted&&!r.objective.source.allocations&&!r.objective.controller.allocations);
  for(unsigned i=0;i<4;++i)CHECK(!r.drift[i].attempted&&!r.drift[i].public_add_attempts&&!r.last[i].accepted_steps);released(r);}
// Every real vertex is CAA, so every topology has rawDP1 and fresh Fitch1.
// Neutral checkpoint/endpoint imports can add partitions, never global escape.
fc::model constant(){fc::model m{};m.nodes=6;for(unsigned n=1;n<6;++n)m.state[n][0]=1;
  m.name[3]='c';m.name[4]='a';m.name[5]='b';fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);
  fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;}
bool constant_payload(const graph& g,memory_budget& scratch,error& e){uint64_t leaves{},names{};
  if(!g.finalized||g.root>=g.nodes.size()||g.nodes[g.root].kind!=node_kind::ua)return false;
  for(uint64_t n=0;n<g.nodes.size();++n){for(int32_t p=1;p<=3;++p)
      if(fitch_test::base(g,n,p)!=(n==g.root?0:(p==1?1:0)))return false;
    if(g.nodes[n].kind==node_kind::leaf){const auto name=fc::name(g,n);if(name<'a'||name>'c'||(names&(uint64_t{1}<<(name-'a'))))return false;
      names|=uint64_t{1}<<(name-'a');++leaves;}}
  return leaves==3&&names==7&&validate_semantics(g,{.memory=&scratch},e)&&validate_semantics_dense(g,{.memory=&scratch},e);}
void cheap(larch3::workspace& w,memory_budget& main,larch3::merger_handle h,uint64_t start,size_t count,
           const larch3::automatic_round_options& n,const larch3::automatic_drift_options& d){error e{};larch3::merger_stats before{},after{};
  REQUIRE(w.inspect_merger(h,before,e));const auto saved=observe(main);const auto held=w.reserved_bytes();report_type r{};
  CHECK(!w.collect_merger_auto_rounds(h,start,count,n,d,r,e)&&!r.public_add_attempts&&!r.rounds.initial.snapshot.attempted&&
    same(saved,observe(main))&&w.reserved_bytes()==held);no_drift(r);REQUIRE(w.inspect_merger(h,after,e));
  CHECK(after.phase==larch3::merger_phase::ready&&before.nodes==after.nodes&&before.edges==after.edges&&
    before.merger.current_bytes==after.merger.current_bytes&&before.merger.allocations==after.merger.allocations);}
void scalar_and_stop(const char* path){memory_budget main{64*mib};error e{};ogi::stop_source stop{};auto p=options();p.cancellation=stop.get_token();
  {larch3::workspace w{main,p};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto n=rounds();auto d=drift();
    cheap(w,main,h,12,0,n,d);cheap(w,main,h,12,5,n,d);
    // Normal six IDs fit exactly; the advertised enabled drift window does not.
    cheap(w,main,h,__UINT64_MAX__-5,2,n,d);
    d.objective_source_bytes=0;cheap(w,main,h,12,2,n,d);d=drift();d.objective_source_bytes=__UINT64_MAX__;cheap(w,main,h,12,2,n,d);
    d=drift();d.walk.radius=0;cheap(w,main,h,12,2,n,d);d=drift();d.walk.pair_cap=0;cheap(w,main,h,12,2,n,d);
    d=drift();d.walk.max_steps=0;cheap(w,main,h,12,2,n,d);d.walk.max_steps=5;cheap(w,main,h,12,2,n,d);
    d=drift();d.walk.pair_cap=__UINT64_MAX__;cheap(w,main,h,12,2,n,d);
    d=drift();d.walk.selection=static_cast<radius_spr_walk_selection>(255);cheap(w,main,h,12,2,n,d);
    d=drift();d.fanout.max_moves=0;cheap(w,main,h,12,2,n,d);d.fanout.max_moves=51;cheap(w,main,h,12,2,n,d);
    d=drift();d.fanout.acceptance=radius_spr_collect_acceptance::nonworsening;cheap(w,main,h,12,2,n,d);
    d=drift();d.fanout.mode=radius_spr_collect_mode::all_profitable;cheap(w,main,h,12,2,n,d);
    REQUIRE(stop.request_stop());const auto saved=observe(main);report_type r{};
    CHECK(!w.collect_merger_auto_rounds(h,12,2,n,drift(),r,e)&&r.rounds.cancelled&&!r.rounds.attempted_iterations&&
      !r.public_add_attempts&&!r.rounds.initial.snapshot.attempted&&same(saved,observe(main)));no_drift(r);
  }CHECK(!main.current());}
void disabled_and_no_next(const char* path){memory_budget a{64*mib},b{64*mib},scratch{16*mib};error e{};
  {larch3::workspace old{a,options()},fresh{b,options()};larch3::merger_handle x{},y{};REQUIRE(open(old,path,x,e)&&open(fresh,path,y,e));
    auto d=drift();d.enabled=false;d.objective_source_bytes=0;d.walk={0,0,0,0,0,0};d.walk.selection=static_cast<radius_spr_walk_selection>(255);
    d.fanout={0,0,0,radius_spr_collect_acceptance::nonworsening,radius_spr_collect_mode::all_profitable};
    larch3::resident_merger_auto_rounds_report control{};report_type r{};const auto start=__UINT64_MAX__-5;
    REQUIRE(old.collect_merger_auto_rounds(x,start,2,rounds(),control,e)&&fresh.collect_merger_auto_rounds(y,start,2,rounds(),d,r,e));
    CHECK(r.rounds.completed&&r.rounds.completed_iterations==2&&r.rounds.public_add_attempts==4&&r.public_add_attempts==4&&
      r.reserved_bytes==control.reserved_bytes&&r.rounds.merge.graphs_added==control.merge.graphs_added&&r.rounds.merge.source_nodes==control.merge.source_nodes);
    no_drift(r);d.objective_source_bytes=__UINT64_MAX__;
    REQUIRE(fresh.collect_merger_auto_rounds(y,start,2,rounds(),d,r,e));
    CHECK(r.rounds.completed&&r.public_add_attempts==4&&r.reserved_bytes==control.reserved_bytes);no_drift(r);
    larch3::object_handle p{},q{};larch3::resident_merger_prepared_publish_report publication{};larch3::resident_merger_retire_report retired{};
    REQUIRE(old.publish_merger_prepared("old",x,p,publication,e)&&fresh.publish_merger_prepared("new",y,q,publication,e)&&
      old.retire_merger(x,retired,e)&&fresh.retire_merger(y,retired,e));const auto* gp=old.graph_view(p,e);const auto* gq=fresh.graph_view(q,e);REQUIRE(gp&&gq);
    CHECK(gp->nodes.size()==gq->nodes.size()&&gp->edges.size()==gq->edges.size()&&fc::science(*gp,constant(),scratch,e)&&fc::science(*gq,constant(),scratch,e));
  }CHECK(!a.current()&&!b.current()&&!scratch.current());
  for(uint64_t maximum=1;maximum<=2;++maximum){memory_budget main{64*mib};larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    auto n=rounds();n.max_iterations=maximum;auto d=drift();d.objective_source_bytes=1;report_type r{};
    REQUIRE(w.collect_merger_auto_rounds(h,12,2,n,d,r,e));CHECK(r.rounds.completed&&r.rounds.completed_iterations==maximum&&
      r.rounds.patience_triggered==(maximum==2)&&r.public_add_attempts==2*maximum);no_drift(r);w.clear();CHECK(!main.current());}
}
void observations(const report_type& r,bool every,bool probe_ok){const auto& n=r.rounds;const auto& t=r.drift[1];
  CHECK(n.attempted_iterations==2&&n.completed_iterations==2&&n.public_add_attempts==4&&n.baseline_added==4&&!n.alternatives_added&&
    n.objective_observed&&n.observed_pre_iteration_objective==1&&n.best_observed_objective==1&&n.idle_iterations==1&&
    !n.iterations[2].attempted&&r.attempted_drifts==1&&r.completed_drifts==uint64_t(probe_ok)&&!r.escapes&&!r.resumed_iterations&&
    r.public_add_attempts==8&&n.merge.graphs_added==9&&n.merge.add_calls==9&&!n.merge.add_failures&&n.status.phase==larch3::merger_phase::ready);
  CHECK(t.attempted&&t.walk_completed&&t.completed==probe_ok&&t.iteration==1&&t.start==20&&t.count==2&&t.entry_observed&&t.entry_objective==1&&
    t.post_observed==probe_ok&&!t.escaped&&!t.resumed&&t.idle_before==1&&t.idle_after==1&&t.best_observed_objective==1&&
    t.public_add_attempts==4&&t.baseline_added==2&&t.checkpoint_added==(every?2u:0u)&&t.endpoint_added==(every?0u:2u)&&!t.alternatives_added);
  for(unsigned i=0;i<2;++i){const auto& row=r.last[i];CHECK(row.id==20+i&&row.score_known&&row.initial_score==1&&row.score==1&&row.ua_score==1&&
      row.accepted_steps==1&&row.neutral_commits==1&&!row.profitable_commits&&!row.worsening_commits&&!row.worsening_spent&&
      row.checkpoint_added==uint64_t(every)&&row.endpoint_added==uint64_t(!every)&&!row.fanout_ranked&&!row.fanout_added&&row.rng_draws);}
  CHECK(r.objective.attempted&&r.objective.completed==probe_ok&&r.objective.snapshot.attempted&&
    r.objective.preparation.prepared==probe_ok);if(probe_ok)CHECK(t.post_objective==1&&r.objective.preparation.minimum_mutations==1);released(r);
}
void aliases_full_slots_and_probe(const char* path,bool every,bool probe_ok){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle held[16]{};
    for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e));}
    report_type r{};r.rounds.before.handle=h;r.rounds.start=12;r.rounds.count=2;r.rounds.operation=rounds();r.operation=drift(every);
    if(!probe_ok)r.operation.objective_source_bytes=1;const auto current=main.current(),held_bytes=w.reserved_bytes();
    CHECK(w.collect_merger_auto_rounds(r.rounds.before.handle,r.rounds.start,size_t(r.rounds.count),r.rounds.operation,r.operation,r,e)==probe_ok);
    observations(r,every,probe_ok);CHECK(r.rounds.operation.max_iterations==3&&r.operation.enabled&&r.operation.every_step==every&&
      r.rounds.caller_report_bytes==sizeof(r.rounds)&&w.object_count()==16&&w.reserved_bytes()==held_bytes&&main.current()==current);
    // Inventory96 + CTRL16 + OBJECTIVE_SOURCE256 wins over normal240. Neither
    // the two normal iterations nor sequential drift/probe reservations are summed.
    CHECK(r.reserved_bytes==(probe_ok?368u:240u)*mib&&r.rounds.reserved_bytes==240*mib&&r.objective.reserved_bytes==(probe_ok?368*mib:112*mib+1));
    uint64_t allocations=r.rounds.temporary_allocations+r.drift[1].temporary_allocations;
    uint64_t copies=r.rounds.temporary_tracked_copy_bytes+r.drift[1].temporary_tracked_copy_bytes;
    CHECK(r.temporary_allocations==allocations&&r.temporary_tracked_copy_bytes==copies);
    if(!probe_ok)CHECK(e.code==errc::resource_limit&&!r.objective.snapshot.complete&&!r.rounds.completed&&!r.objective.preparation.prepared);
    else CHECK(r.rounds.completed&&r.rounds.patience_triggered&&!r.rounds.iteration_limit_reached);
    for(auto item:held)REQUIRE(w.drop_graph(item,e));larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};
    larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("survivor",h,out,p,e)&&w.retire_merger(h,retired,e));
    const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(constant_payload(*g,scratch,e));
  }CHECK(!main.current()&&!scratch.current());}
void held_max(const char* path,bool enough){auto p=options();p.aggregate_bytes=368*mib-!enough;memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,p};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));const auto before=observe(main);report_type r{};
    CHECK(w.collect_merger_auto_rounds(h,12,2,rounds(),drift(),r,e)==enough&&r.reserved_bytes==368*mib);released(r);
    if(enough)observations(r,true,true);else{CHECK(!r.public_add_attempts&&!r.rounds.initial.snapshot.attempted&&same(before,observe(main)));no_drift(r);}
  }CHECK(!main.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-auto-drift-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};
  snprintf(path,sizeof path,"%s/constant.pb",directory);{memory_budget m{16*mib},writer{8*mib};graph g{};error e{};
    if(!fc::emit(constant(),g,{.memory=&m},e)||!save_native(g,path,writer,e))return 1;}
  scalar_and_stop(path);disabled_and_no_next(path);held_max(path,false);held_max(path,true);
  aliases_full_slots_and_probe(path,true,true);aliases_full_slots_and_probe(path,false,true);aliases_full_slots_and_probe(path,true,false);
  CHECK(!unlink(path)&&!rmdir(directory));if(!failures)printf("automatic drift guards pass: disabled/no-next/IDs/scalars/stop/MAXheld/aliases/full16/neutral-noescape/lateprobe/sourcefree; caller=%zu bytes\n",sizeof(report_type));
  return failures?1:0;
}
