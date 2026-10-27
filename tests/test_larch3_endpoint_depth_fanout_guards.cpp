#include "automatic_rounds_drift_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace dt=automatic_rounds_drift_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using policy=larch3::fanout_radius_policy;
using final_report=larch3::resident_merger_walk_fanout_report;
using checkpoint_report=larch3::resident_merger_walk_checkpoints_fanout_report;
int failures{};void check(bool okay,int line){if(!okay){fprintf(stderr,"endpoint-depth fanout guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;
  o.max_nodes=128;o.max_edges=512;o.max_search_nodes=64;o.max_search_leaves=8;o.aggregate_bytes=512*mib;
  o.merge_bytes=32*mib;o.output_bytes=o.controller_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;return o;}
radius_spr_walk_options walk(){return {3,64,1,2718,0,0};}
radius_spr_collect_options collect(uint64_t radius=2,uint64_t cap=64){return {radius,cap,1};}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,r,e)&&w.drop_graph(g,e);}
template<class Common>void released(const Common& r){CHECK(!r.source_budget.current_bytes&&!r.controller.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!r.working[i].current_bytes&&!r.assigned[i].current_bytes);}
void no_ranks(const larch3::resident_walk_fanout_report& r){CHECK(!r.ranked_moves&&!r.alternatives_added);
  for(const auto& rank:r.rank)CHECK(!rank.eligible&&!rank.added&&!rank.batch.started);}
void early_guards(const char* path){memory_budget main{64*mib};error e{};ogi::stop_source stop{};auto o=options();o.cancellation=stop.get_token();
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    const unsigned invalid_values[]{2,255};for(auto value:invalid_values){final_report a{};checkpoint_report b{};a.common.baseline_added=77;b.common.checkpoint_added=88;
      unsigned char saved_a[sizeof a]{},saved_b[sizeof b]{};memcpy(saved_a,&a,sizeof a);memcpy(saved_b,&b,sizeof b);
      const auto before=observe(main);const auto invalid=static_cast<policy>(value);
      CHECK(!w.walk_merger_fanout(h,1979,8,1,walk(),collect(),invalid,a,e)&&e.code==errc::invalid_graph&&
        !memcmp(saved_a,&a,sizeof a)&&same(before,observe(main)));
      CHECK(!w.walk_merger_checkpoints_fanout(h,1979,8,1,walk(),collect(),invalid,b,e)&&e.code==errc::invalid_graph&&
        !memcmp(saved_b,&b,sizeof b)&&same(before,observe(main)));}
    const auto rejected=[&](radius_spr_walk_options operation,radius_spr_collect_options fanout,policy chosen){
      const auto before=observe(main);final_report r{};
      CHECK(!w.walk_merger_fanout(h,1979,8,1,operation,fanout,chosen,r,e)&&!r.common.initial.attempted&&!r.fanout.attempted&&
        !r.common.source_budget.allocations&&!r.common.controller.allocations&&same(before,observe(main)));released(r.common);};
    rejected(walk(),collect(0),policy::fixed);rejected(walk(),collect(0,0),policy::endpoint_depth);
    auto fanout=collect(0);fanout.max_moves=0;rejected(walk(),fanout,policy::endpoint_depth);
    fanout.max_moves=51;rejected(walk(),fanout,policy::endpoint_depth);
    fanout=collect(0);fanout.acceptance=radius_spr_collect_acceptance::nonworsening;rejected(walk(),fanout,policy::endpoint_depth);
    fanout=collect(0);fanout.mode=radius_spr_collect_mode::all_profitable;rejected(walk(),fanout,policy::endpoint_depth);
    auto operation=walk();operation.radius=0;rejected(operation,collect(0),policy::endpoint_depth); // Only FANOUT radius is ignored.
    REQUIRE(stop.request_stop());const auto before=observe(main);final_report stopped{};
    CHECK(!w.walk_merger_fanout(h,1979,8,1,walk(),collect(0),policy::endpoint_depth,stopped,e)&&stopped.common.cancelled&&
      !stopped.common.initial.attempted&&!stopped.fanout.attempted&&same(before,observe(main)));released(stopped.common);
  }CHECK(!main.current());
}
void equivalent(const char* path,unsigned variant){memory_budget old_memory{64*mib},new_memory{64*mib},scratch{16*mib};error e{};
  {larch3::workspace old{old_memory,options()},fresh{new_memory,options()};larch3::merger_handle x{},y{};
    REQUIRE(open(old,path,x,e)&&open(fresh,path,y,e));final_report a{},b{};
    const auto chosen=variant?policy::endpoint_depth:policy::fixed;
    const uint64_t configured=variant==2?__UINT64_MAX__:variant?0:2;
    REQUIRE(old.walk_merger_fanout(x,1979,8,1,walk(),collect(variant?6:2),a,e));
    // Actual option borrows and handle value come from the report being reset.
    b.common.before.handle=y;b.common.operation=walk();b.fanout.operation=collect(configured);b.fanout.radius_policy=chosen;
    const auto current=new_memory.current(),held=fresh.reserved_bytes();
    REQUIRE(fresh.walk_merger_fanout(b.common.before.handle,1979,8,1,b.common.operation,b.fanout.operation,b.fanout.radius_policy,b,e));
    const auto& row=b.fanout.jobs[0];const auto& ref=a.fanout.jobs[0].search;
    CHECK(a.common.completed&&b.common.completed&&a.fanout.radius_policy==policy::fixed&&!a.fanout.jobs[0].depth_known&&
      !a.fanout.jobs[0].endpoint_depth&&row.depth_known==bool(variant)&&row.endpoint_depth==(variant?3u:0u)&&
      row.effective_radius==(variant?6u:2u)&&b.fanout.operation.radius==configured&&b.fanout.radius_policy==chosen&&
      row.search.complete&&row.search.pairs==ref.pairs&&row.search.scored_pairs==ref.scored_pairs&&
      row.search.ranked_moves==ref.ranked_moves&&b.fanout.alternatives_added==a.fanout.alternatives_added&&
      b.common.baseline_added==1&&b.common.endpoint_added==1&&a.common.reserved_bytes==152*mib&&b.common.reserved_bytes==152*mib&&
      new_memory.current()==current&&fresh.reserved_bytes()==held);
    released(a.common);released(b.common);larch3::object_handle left{},right{};larch3::resident_merger_prepared_publish_report p{};
    larch3::resident_merger_retire_report retired{};
    REQUIRE(old.publish_merger_prepared("left",x,left,p,e)&&fresh.publish_merger_prepared("right",y,right,p,e)&&
      old.retire_merger(x,retired,e)&&fresh.retire_merger(y,retired,e));
    const auto* l=old.graph_view(left,e);const auto* r=fresh.graph_view(right,e);REQUIRE(l&&r);
    CHECK(larch3_test::same_graph(*l,*r)&&validate_semantics(*r,{.memory=&scratch},e)&&validate_semantics_dense(*r,{.memory=&scratch},e));
  }CHECK(!old_memory.current()&&!new_memory.current()&&!scratch.current());
}
template<class Common>void failed_prefix(const Common& c,const larch3::resident_walk_fanout_report& f){
  CHECK(c.attempted&&!c.completed&&c.baseline_added==1&&c.status.phase==larch3::merger_phase::ready&&
    c.status.nodes==16&&c.status.edges==25&&c.merge.add_calls==3&&c.merge.graphs_added==3&&!c.merge.add_failures&&
    c.merge.source_nodes==31&&c.merge.source_edges==30&&c.merge.duplicate_nodes==13&&c.merge.duplicate_edges==5&&
    f.attempted&&!f.completed&&f.search.started&&f.search.failed==1&&f.jobs[0].depth_known&&f.jobs[0].endpoint_depth==3&&
    f.jobs[0].effective_radius==6&&f.jobs[0].search.incomplete&&!f.jobs[0].search.complete&&f.jobs[0].search.pairs==1);
  no_ranks(f);released(c);
}
void incomplete(const char* path,bool checkpoints){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    if(checkpoints){checkpoint_report r{};
      CHECK(!w.walk_merger_checkpoints_fanout(h,1979,8,1,walk(),collect(0,1),policy::endpoint_depth,r,e)&&e.code==errc::resource_limit);
      failed_prefix(r.common,r.fanout);CHECK(r.common.checkpoint_added==1&&r.common.completed_levels==1&&
        r.common.level[0].added==1&&r.common.copied_report_bytes==sizeof(r.common.level));
    }else{final_report r{};
      CHECK(!w.walk_merger_fanout(h,1979,8,1,walk(),collect(0,1),policy::endpoint_depth,r,e)&&e.code==errc::resource_limit);
      failed_prefix(r.common,r.fanout);CHECK(r.common.endpoint_added==1);}
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("prefix",h,out,p,e)&&w.retire_merger(h,retired,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    CHECK(g->nodes.size()==16&&g->edges.size()==25&&g->mutations.size()==18&&validate_semantics(*g,{.memory=&scratch},e)&&
      validate_semantics_dense(*g,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());
}
void held_boundary(const char* path,bool enough){auto o=options();o.aggregate_bytes=152*mib-(enough?0:1);memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));const auto before=observe(main);final_report r{};
    const bool okay=w.walk_merger_fanout(h,1979,8,1,walk(),collect(__UINT64_MAX__),policy::endpoint_depth,r,e);
    CHECK(okay==enough&&r.common.reserved_bytes==152*mib);
    if(enough)CHECK(r.common.completed&&r.fanout.completed&&r.fanout.jobs[0].effective_radius==6);
    else CHECK(e.code==errc::resource_limit&&!r.common.initial.attempted&&!r.fanout.attempted&&
      !r.common.source_budget.allocations&&!r.common.controller.allocations&&same(before,observe(main)));
    released(r.common);w.clear();CHECK(!main.current());}
}
void automatic_guards(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::automatic_round_options n{};n.selection.switch_after=100;n.selection.min_leaves=2;n.selection.max_leaves=8;
    n.selection.radius=2;n.selection.pair_cap=64;n.sample_seed=1979;n.max_iterations=n.patience=1;
    n.source_bytes=n.initial_tree_bytes=16*mib;n.radii.scoring.parsimony_coefficient=0;n.radii.scoring.novelty_coefficient=0;n.radii.scoring.query_bytes=0;
    larch3::automatic_drift_options d{};d.enabled=true;d.sample_seed=1979;d.objective_source_bytes=16*mib;
    d.walk=walk();d.fanout=collect(0);d.fanout_radius=static_cast<policy>(255);larch3::resident_merger_auto_drift_report r{};
    const auto before=observe(main);CHECK(!w.collect_merger_auto_rounds(h,2,1,n,d,r,e)&&e.code==errc::invalid_graph&&
      !r.rounds.attempted_iterations&&!r.rounds.initial.snapshot.attempted&&!r.attempted_drifts&&same(before,observe(main)));
    // Disabled extension ignores every drift-only admission field, including
    // the invalid policy. Enabled endpoint mode still needs no drift owners
    // when the ordinary iteration budget leaves no following iteration.
    for(unsigned enabled=0;enabled<2;++enabled){d.enabled=enabled;d.walk.radius=enabled?3:0;d.objective_source_bytes=enabled?1:0;
      d.fanout_radius=enabled?policy::endpoint_depth:static_cast<policy>(255);d.fanout.radius=__UINT64_MAX__;
      REQUIRE(w.collect_merger_auto_rounds(h,2,1,n,d,r,e));
      CHECK(r.rounds.completed&&r.rounds.completed_iterations==1&&!r.attempted_drifts&&!r.completed_drifts&&!r.escapes&&
        !r.objective.attempted&&!r.objective.source.allocations&&!r.objective.controller.allocations&&
        r.caller_report_bytes==sizeof r&&r.rounds.caller_report_bytes==sizeof(r.rounds));
      for(const auto& row:r.last)CHECK(!row.fanout_depth_known&&!row.fanout_endpoint_depth&&!row.fanout_effective_radius);
      CHECK(!r.rounds.initial_source.current_bytes&&!r.rounds.initial_trees[0].current_bytes);}
  }CHECK(!main.current());
}
} // namespace
int main(){char directory[]="/tmp/ogi-depth-fanout-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};
  snprintf(path,sizeof path,"%s/source.pb",directory);{memory_budget source{32*mib},writer{8*mib};graph g{};error e{};
    if(!dt::ac::ct::emit(g,{.memory=&source},e)||!save_native(g,path,writer,e))return 1;}
  early_guards(path);for(unsigned i=0;i<3;++i)equivalent(path,i);incomplete(path,false);incomplete(path,true);
  held_boundary(path,false);held_boundary(path,true);automatic_guards(path);CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)printf("endpoint-depth fanout guards pass: domain/aliases/fixed control/MAX radius/CAP prefixes/unchanged LIMIT/disabled and skipped owners; caller bytes final=%zu checkpoint=%zu automatic=%zu\n",
    sizeof(final_report),sizeof(checkpoint_report),sizeof(larch3::resident_merger_auto_drift_report));return failures?1:0;
}
