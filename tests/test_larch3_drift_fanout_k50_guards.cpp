#include "weighted_radii_fixture.hpp"
#include "../src/larch3_fanout_response.hpp"
#include "../src/larch3_checkpoint_fanout_response.hpp"
#include "../src/larch3_resume_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace wr=weighted_radii_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"drift fanout K50 guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
larch3::workspace_options options(bool poison=false){larch3::workspace_options o{};o.workers=4;o.storage=storage_backend::cdra;o.aggregate_bytes=1024*mib;o.max_nodes=poison?18:128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
radius_spr_walk_options walk(){return {2,128,1,1979,0,0};}
radius_spr_collect_options collect(uint64_t k=50){return {2,128,k,radius_spr_collect_acceptance::strict_profitable};}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,r,e)&&w.drop_graph(g,e);}
void cheap(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h,before,e));
    for(unsigned i=0;i<4;++i){auto a=walk();auto b=collect();size_t count=1;if(i==0)b.max_moves=0;if(i==1)b.max_moves=51;if(i==2)count=5;if(i==3)a.max_steps=65;
      const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),held=w.reserved_bytes();larch3::resident_merger_walk_fanout_report r{};
      CHECK(!w.walk_merger_fanout(h,1979,16,count,a,b,r,e)&&!r.common.initial.attempted&&!r.fanout.attempted&&e.code==errc::resource_limit&&
        main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&w.reserved_bytes()==held);
      FILE* f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_walk_fanout_response(f,"copied",r)&&ftell(f)==0);fclose(f);
      auto checkpoint_walk=a;if(i==3)checkpoint_walk.max_steps=5;
      larch3::resident_merger_walk_checkpoints_fanout_report c{};CHECK(!w.walk_merger_checkpoints_fanout(h,1979,16,count,checkpoint_walk,b,c,e)&&!c.common.initial.attempted&&!c.fanout.attempted&&
        main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&w.reserved_bytes()==held);
      f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_walk_checkpoints_fanout_response(f,"copied",c)&&ftell(f)==0);fclose(f);}
    larch3::resident_merger_collect_report classic{};CHECK(!w.collect_merger(h,1979,16,1,2,128,5,classic,e)&&!classic.initial.attempted&&e.code==errc::resource_limit);
    REQUIRE(w.inspect_merger(h,after,e));CHECK(before.phase==after.phase&&before.nodes==after.nodes&&before.edges==after.edges&&before.merger.current_bytes==after.merger.current_bytes&&
      before.merger.allocations==after.merger.allocations);
  }CHECK(!main.current());}
void copied(const larch3::resident_merger_walk_fanout_report& r){FILE* f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_walk_fanout_response(f,"copied",r));fclose(f);
  for(unsigned i=0;i<7;++i){auto bad=r;auto& b=bad.fanout;if(i==0)b.operation.max_moves=51;if(i==1)b.operation.max_moves=0;if(i==2)b.jobs[0].search.ranked_moves=51;
    if(i==3)b.rank[4].eligible=2;if(i==4)b.rank[4].added=1;if(i==5)b.rank[49].jobs[0].eligible=true;if(i==6)b.rank[4].jobs[1].eligible=true;
    f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_walk_fanout_response(f,"copied",bad)&&ftell(f)==0);fclose(f);}}
void late_add(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options(true)};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};
    const auto current=main.current(),held=w.reserved_bytes(),objects=w.object_count();larch3::resident_merger_walk_fanout_report r{};
    CHECK(!w.walk_merger_fanout(h,1979,16,1,walk(),collect(),r,e)&&e.code==errc::resource_limit&&r.common.attempted&&!r.common.completed&&r.common.baseline_added==1&&r.common.endpoint_added==1&&
      r.fanout.attempted&&!r.fanout.completed&&r.fanout.operation.max_moves==50&&r.fanout.ranked_moves==6&&r.fanout.alternatives_added==4&&
      main.current()==current&&w.reserved_bytes()==held&&w.object_count()==objects&&frozen.unchanged(*original));
    const auto& c=r.common;const auto& scan=r.fanout.jobs[0].search;const auto& trajectory=c.phase.jobs[0].search;
    CHECK(c.merge.graphs_added==7&&c.merge.add_calls==8&&c.merge.add_failures==1&&c.merge.source_nodes==78&&c.merge.source_edges==71&&c.status.phase==larch3::merger_phase::failed&&
      c.baseline[0].verified&&c.endpoint[0].verified&&c.endpoint[0].score==6&&!c.endpoint[0].ua_score&&trajectory.accepted_steps==1&&trajectory.neutral_commits==1&&
      trajectory.last.chosen_index==28&&trajectory.last.src==6&&trajectory.last.dst==2&&scan.complete&&scan.pairs==68&&scan.scored_pairs==66&&scan.ranked_moves==6);
    constexpr uint64_t ids[]{16,24,35,45,50};for(unsigned k=0;k<5;++k){const auto& rank=r.fanout.rank[k];const auto& job=rank.jobs[0];const auto& a=job.assignment;
      CHECK(rank.eligible==1&&rank.added==uint64_t(k<4)&&rank.batch.submitted==1&&rank.batch.succeeded==1&&job.eligible&&job.selected.candidate_index==ids[k]&&
        job.begun&&job.rolled_back&&a.attempted&&a.verified&&a.status==sampling_job_status::succeeded&&a.add_attempted&&a.added==bool(k<4)&&a.problem==(k<4?errc::none:errc::resource_limit));}
    for(unsigned k=5;k<radius_spr_rank_capacity;++k){CHECK(!r.fanout.rank[k].eligible&&!r.fanout.rank[k].added&&!r.fanout.rank[k].batch.started);
      for(const auto& job:r.fanout.rank[k].jobs)CHECK(!job.eligible&&!job.begun&&!job.assignment.attempted&&!job.assignment.add_attempted&&!job.assignment.added);}
    CHECK(!c.source_budget.current_bytes&&!c.controller.current_bytes);for(unsigned i=0;i<4;++i)CHECK(!c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!r.fanout.jobs[i].scoring_budget.current_bytes);
    copied(r);larch3::object_handle denied{};larch3::resident_merger_publish_report rejected{};CHECK(!w.publish_merger("poisoned",h,denied,rejected,e)&&!denied.owner);
    larch3::resident_merger_retire_report owner{};REQUIRE(w.retire_merger(h,owner,e));CHECK(!owner.released.current_bytes&&frozen.unchanged(*original)&&wr::science(*original,star(),scratch,e,'h'));copied(r);
  }CHECK(!main.current()&&!scratch.current());}
larch3::automatic_run_options automatic(){larch3::automatic_run_options p{};p.total_iterations=3;auto& n=p.rounds;n.sample_seed=1979;n.max_iterations=1;n.patience=0;
  n.source_bytes=n.initial_tree_bytes=16*mib;n.selection.switch_after=__UINT64_MAX__;n.selection.min_leaves=2;n.selection.max_leaves=8;n.selection.radius=2;n.selection.pair_cap=128;n.radii.max_stages=1;
  n.radii.scoring.parsimony_coefficient=0;n.radii.scoring.delta_ceiling=-1;n.radii.scoring.query_bytes=__UINT64_MAX__;auto& d=p.drift;d.enabled=true;d.max_attempts=1;
  d.sample_seed=1979;d.objective_source_bytes=16*mib;d.walk=walk();d.fanout=collect();d.fanout_radius=larch3::fanout_radius_policy::fixed;return p;}
void binding_and_inactive(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=automatic();larch3::resident_merger_auto_chunk_report r{};
    REQUIRE(w.begin_merger_automatic(h,12,p,r,e));p=r.operation;larch3::resident_merger_optimize_status_report before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));
    CHECK(before.initialized&&!before.stale&&before.state.operation.drift.fanout.max_moves==50&&!r.work.attempted_drifts&&r.after.next_iteration==1);
    auto bad=before.state;bad.operation.drift.fanout.max_moves=49;const saved old{bad};const saved owned{before.state};const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes();
    CHECK(!w.collect_merger_auto_chunk(h,12,1,p,bad,r,e)&&!r.admitted&&e.code==errc::invalid_graph&&old.matches(bad)&&main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies);
    auto invalid=p;invalid.drift.max_attempts=5;CHECK(!w.begin_merger_automatic(h,12,invalid,r,e)&&!r.admitted&&e.code==errc::resource_limit&&main.current()==current&&main.allocation_count()==allocations);
    REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(owned.matches(after.state));p.drift.mode=larch3::automatic_drift_mode::walk_only;
    p.drift.fanout={0,__UINT64_MAX__,__UINT64_MAX__,radius_spr_collect_acceptance(255),radius_spr_collect_mode(255),working_fitch_scoring(255)};p.drift.fanout_radius=larch3::fanout_radius_policy(255);
    REQUIRE(w.begin_merger_automatic(h,30,p,r,e)&&w.inspect_merger_automatic(h,after,e));CHECK(!r.work.attempted_drifts&&after.state.operation.drift.mode==larch3::automatic_drift_mode::walk_only);
    FILE* f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_optimize_status_response(f,"copied",after));fclose(f);larch3::object_handle out{};larch3::resident_merger_prepared_publish_report pub{};
    larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("out",h,out,pub,e)&&w.retire_merger(h,retired,e));const auto* graph=w.graph_view(out,e);REQUIRE(graph);
    CHECK(!retired.released.current_bytes&&wr::science(*graph,star(),scratch,e,'h'));
  }CHECK(!main.current()&&!scratch.current());}
void once(const char* path){memory_budget main{64*mib},parse{16*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options(true)};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};
    larch3::command_frontend f{parse};REQUIRE(f.begin(text("merger_walk_checkpoints_fanout(builder,1979,1979,16,1,2,128,search(1,0,0,50));drop(prior);"),e)&&f.refine(4,e)==larch3::parse_status::ready);
    larch3::dispatch_result d{};CHECK(!f.dispatch(w,nullptr,d,e)&&d.committed_commands==1&&e.code==errc::resource_limit&&frozen.unchanged(*original)&&w.object_count()==1);
    const auto code=e.code;const auto offset=e.offset;const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes();
    CHECK(!f.dispatch(w,nullptr,d,e)&&d.committed_commands==1&&e.code==code&&e.offset==offset&&main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&w.object_count()==1);
    larch3::object_handle denied{};larch3::resident_merger_publish_report failed{};CHECK(!w.publish_merger("poisoned",h,denied,failed,e)&&!denied.owner&&failed.merge.graphs_added==7&&
      failed.merge.add_calls==8&&failed.merge.add_failures==1&&failed.merge.source_nodes==78&&failed.merge.source_edges==71);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes&&frozen.unchanged(*original)&&wr::science(*original,star(),scratch,e,'h'));
  }CHECK(!main.current()&&!parse.current()&&!scratch.current());}
} // namespace
int main(){CHECK(radius_spr_rank_capacity==50);char directory[]="/tmp/ogi-drift-fanout-k50-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/star.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(star(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  cheap(path);late_add(path);binding_and_inactive(path);once(path);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("drift fanout K50 guards pass");return failures?1:0;}
