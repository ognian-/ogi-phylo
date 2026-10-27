#include "larch3_science_fixture.hpp"
#include "merger_checkpoints_fixture.hpp"
#include <ogi_phylo/sampling_spr.hpp>
#include <ogi_phylo/save_native.hpp>
#include <unistd.h>

using namespace ogi_phylo;
namespace cp=checkpoint_test;
namespace wt=radius_walk_test;
namespace bt=budgeted_command_test;
namespace {
int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"checkpoint fanout guard assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same(const radius_spr_walk_options& a,const radius_spr_walk_options& b){return a.radius==b.radius&&a.pair_cap==b.pair_cap&&a.max_steps==b.max_steps&&a.move_seed==b.move_seed&&a.accept_threshold==b.accept_threshold&&a.worsening_budget==b.worsening_budget;}
bool same(const radius_spr_collect_options& a,const radius_spr_collect_options& b){return a.radius==b.radius&&a.pair_cap==b.pair_cap&&a.max_moves==b.max_moves&&a.acceptance==b.acceptance;}
bool same(const larch3::merger_stats& a,const larch3::merger_stats& b){return a.handle.owner==b.handle.owner&&a.handle.generation==b.handle.generation&&a.phase==b.phase&&a.nodes==b.nodes&&a.edges==b.edges&&a.retained.dirty==b.retained.dirty&&a.retained.intent_count==b.retained.intent_count&&a.problem==b.problem&&a.problem_offset==b.problem_offset&&a.merger.current_bytes==b.merger.current_bytes&&a.merger.peak_bytes==b.merger.peak_bytes&&a.merger.allocations==b.merger.allocations&&a.merger.tracked_copy_bytes==b.merger.tracked_copy_bytes;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report b{};return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,b,e)&&w.drop_graph(g,e);}
void released(const larch3::resident_merger_walk_checkpoints_fanout_report& r){
  CHECK(!r.common.source_budget.current_bytes&&!r.common.controller.current_bytes);
  for(size_t i=0;i<r.common.count&&i<4;++i)CHECK(!r.common.working[i].current_bytes&&!r.common.assigned[i].current_bytes);
  if(r.common.attempted)CHECK(r.common.copied_report_bytes==sizeof(r.common.level));
}
// Pure ordered-tree/Sankoff history, never a production sampling/merge oracle.
bool prefix(const graph& source,uint64_t start,size_t count,size_t levels,cp::union_model& u,wt::model* final=nullptr){
  wt::model initial{},models[2]{};uint64_t rng[2]{},spent[2]{};
  if(count>2||!initial.initialize(source)||!u.add(initial,true))return false;
  for(size_t i=0;i<count;++i){models[i]=initial;rng[i]=wt::keyed(2718,start+i);if(!u.add(initial,true))return false;}
  for(size_t k=0;k<levels;++k)for(size_t i=0;i<count;++i){cp::step s{};
    if(!cp::advance(models[i],rng[i],spent[i],{3,64,1,2718,1,1},s)||!s.scan.committed||!u.add(models[i],true))return false;}
  if(final)for(size_t i=0;i<count;++i)final[i]=models[i];return true;
}
void retained_walk_observations(const larch3::resident_merger_walk_checkpoints_report& c,size_t count,size_t levels){
  CHECK(c.completed_levels==levels&&c.attempted_levels==levels&&c.baseline_added==count&&
    c.checkpoint_eligible==count*levels&&c.checkpoint_added==count*levels);
  for(size_t k=0;k<levels;++k){const auto& l=c.level[k];
    CHECK(l.index==k&&l.joined&&l.successful&&l.verified&&l.completed&&l.active_rows==count&&l.eligible==count&&l.added==count);
    for(size_t i=0;i<count;++i){const auto& j=l.jobs[i];
      CHECK(j.active&&j.eligible&&!j.ended&&j.segment.accepted_steps==1&&j.checkpoint.added&&
        j.checkpoint.score==j.segment.score&&j.checkpoint.ua_score==j.segment.ua_score&&j.checkpoint.mutations==j.segment.score);}}
  for(size_t i=0;i<count;++i){const auto& last=c.level[levels-1].jobs[i].segment;const auto& f=c.final[i];
    CHECK(f.initialized&&f.score_known&&!f.stopped&&f.accepted_steps==levels&&f.checkpoint_added==levels&&
      f.score==last.score&&f.ua_score==last.ua_score&&f.rng_state==last.final_rng_state&&
      f.worsening_spent==last.trajectory_spent_after&&c.phase.jobs[i].search.final_rng_state==f.rng_state&&
      c.phase.jobs[i].search.last.chosen_index==last.last.chosen_index&&c.phase.jobs[i].reassignment.score==f.score&&
      c.phase.jobs[i].reassignment.ua_score==f.ua_score);}
}
void upfront(const char* path){
  auto o=larch3_test::options(storage_backend::chain,1);ogi::stop_source stop{};o.cancellation=stop.get_token();memory_budget main{64*cp::mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h,before,e));
    struct bad{uint64_t start;size_t count;radius_spr_walk_options walk;radius_spr_collect_options collect;};
    const bad cases[]{
      {12,0,{3,64,2,2718,1,1},{3,64,4}},{12,5,{3,64,2,2718,1,1},{3,64,4}},
      {12,1,{0,64,2,2718,1,1},{3,64,4}},{12,1,{3,0,2,2718,1,1},{3,64,4}},
      {12,1,{3,64,0,2718,1,1},{3,64,4}},{12,1,{3,64,5,2718,1,1},{3,64,4}},
      {12,1,{3,64,2,2718,1,1},{0,64,4}},{12,1,{3,64,2,2718,1,1},{3,0,4}},
      {12,1,{3,64,2,2718,1,1},{3,64,0}},{12,1,{3,64,2,2718,1,1},{3,64,51}},
      {12,1,{3,64,2,2718,1,1},{3,64,4,radius_spr_collect_acceptance::nonworsening}},
      {12,1,{3,64,2,2718,1,1},{3,64,4,static_cast<radius_spr_collect_acceptance>(255)}},
      {__UINT64_MAX__,2,{3,64,2,2718,1,1},{3,64,4}},
      {12,1,{3,__UINT64_MAX__,4,2718,1,1},{3,64,4}},{12,1,{3,64,4,2718,1,1},{3,__UINT64_MAX__,4}},
      {12,1,{3,uint64_t(__INT64_MAX__)/4,4,2718,1,1},{3,64,4}}};
    for(const auto& b:cases){const auto saved=observe(main);const auto held=w.reserved_bytes();larch3::resident_merger_walk_checkpoints_fanout_report r{};
      r.common.operation=b.walk;r.fanout.operation=b.collect;
      CHECK(!w.walk_merger_checkpoints_fanout(h,1979,b.start,b.count,r.common.operation,r.fanout.operation,r,e)&&
        !r.common.attempted&&!r.common.initial.attempted&&!r.fanout.attempted&&same(r.common.operation,b.walk)&&
        same(r.fanout.operation,b.collect)&&same(saved,observe(main))&&w.reserved_bytes()==held);
      REQUIRE(w.inspect_merger(h,after,e));CHECK(same(before,after));}
    const radius_spr_walk_options a{3,64,2,2718,1,0};const radius_spr_collect_options b{3,64,4};larch3::resident_merger_walk_checkpoints_fanout_report r{};
    REQUIRE(w.walk_merger_checkpoints_fanout(h,1979,12,1,a,b,r,e));CHECK(r.common.completed&&r.common.baseline_added==1&&
      !r.common.checkpoint_added&&r.common.final[0].stopped&&r.common.final[0].score_known&&r.common.final[0].score==2&&
      r.common.final[0].ua_score==1&&r.fanout.completed&&!r.fanout.alternatives_added);
    REQUIRE(w.inspect_merger(h,before,e));const auto saved=observe(main);REQUIRE(stop.request_stop());
    CHECK(!w.walk_merger_checkpoints_fanout(h,1979,12,1,a,b,r,e)&&r.common.cancelled&&!r.common.attempted&&!r.fanout.attempted&&same(saved,observe(main)));
    REQUIRE(w.inspect_merger(h,after,e));CHECK(same(before,after)&&r.common.merge.graphs_added==2);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!w.walk_merger_checkpoints_fanout(h,1979,12,1,a,b,r,e)&&!r.common.attempted);w.clear();}
  CHECK(!main.current());
}
void failed_barrier(const char* path,const graph& source,unsigned kind,uint32_t workers){
  auto o=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);
  if(kind==1){o.emission=fitch_emission::transition_journal;o.max_journal_entries=2;}
  const uint64_t start=kind==2?12:4;const size_t levels=kind==1?1:2;
  const radius_spr_walk_options a{3,kind==0?44u:64u,kind==2?2u:3u,2718,1,1};
  const radius_spr_collect_options b{3,kind==2?45u:64u,4};
  cp::union_model expected{};REQUIRE(prefix(source,start,2,levels,expected));
  CHECK(expected.nodes==(kind==0?21u:kind==1?16u:20u)&&expected.edges==(kind==0?35u:kind==1?23u:35u)&&
    expected.mutations()==(kind==0?10u:kind==1?6u:11u));
  memory_budget main{64*cp::mib},scratch{16*cp::mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{},out{};
    larch3::resident_merger_prepared_publish_report p{};REQUIRE(w.publish_merger_prepared("prior",h,prior,p,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);
    fitch_test::frozen frozen{*old};const auto held=w.reserved_bytes();larch3::resident_merger_walk_checkpoints_fanout_report r{};
    CHECK(!w.walk_merger_checkpoints_fanout(h,1979,start,2,a,b,r,e)&&r.common.attempted&&!r.common.completed&&
      r.common.completed_levels==levels&&r.common.baseline_added==2&&r.common.checkpoint_added==2*levels&&
      r.common.status.phase==larch3::merger_phase::ready&&r.common.status.nodes==expected.nodes&&r.common.status.edges==expected.edges&&
      r.common.merge.graphs_added==expected.inputs&&r.common.merge.source_nodes==expected.source_nodes&&
      r.common.merge.source_edges==expected.source_edges&&!r.common.merge.add_failures&&w.reserved_bytes()==held);
    if(kind<2){const auto& failed=r.common.level[levels];CHECK(failed.attempted&&failed.joined&&!failed.completed&&!failed.verified&&
        !failed.added&&!r.fanout.attempted&&r.common.attempted_levels==levels+1);
      if(kind==0)CHECK(!failed.successful&&failed.search.failed==2&&!failed.eligible&&!failed.assignment.started);
      else CHECK(failed.successful&&failed.search.succeeded==2&&failed.eligible==2&&failed.assignment.failed==2);
      for(unsigned i=0;i<2;++i){const auto& assigned=failed.jobs[i].checkpoint;CHECK(!assigned.add_attempted&&!assigned.added&&r.common.final[i].score_known&&
          r.common.final[i].accepted_steps==2&&r.common.final[i].checkpoint_added==levels&&r.common.final[i].worsening_spent==1);
        if(kind==1)CHECK(assigned.attempted&&!assigned.verified&&assigned.status==sampling_job_status::failed);}}
    else {retained_walk_observations(r.common,2,2);CHECK(r.fanout.attempted&&!r.fanout.completed&&r.fanout.search.failed==1&&
        r.fanout.search.succeeded==1&&r.fanout.jobs[0].search.incomplete&&r.fanout.jobs[1].search.complete&&!r.fanout.alternatives_added);}
    for(unsigned k=0;k<4;++k){CHECK(!r.fanout.rank[k].eligible&&!r.fanout.rank[k].added&&!r.fanout.rank[k].batch.started);
      for(unsigned i=0;i<2;++i)CHECK(!r.fanout.rank[k].jobs[i].begun&&!r.fanout.rank[k].jobs[i].assignment.attempted);}
    released(r);CHECK(frozen.unchanged(*old));REQUIRE(w.publish_merger_prepared("survivor",h,out,p,e));const auto* result=w.graph_view(out,e);REQUIRE(result);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(frozen.unchanged(*old)&&expected.matches(*result)&&validate_semantics(*result,{.memory=&scratch},e));w.clear();}
  CHECK(!main.current());
}
void late_add(const char* path,size_t count){
  auto o=larch3_test::options(storage_backend::cdra,4);o.max_nodes=count==1?16:18;const size_t levels=count==1?2:1;
  memory_budget main{64*cp::mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report p{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,p,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen frozen{*old};
    const radius_spr_walk_options a{3,64,levels,2718,1,1};const radius_spr_collect_options b{3,64,4};larch3::resident_merger_walk_checkpoints_fanout_report r{};
    const uint64_t accepted=1+count+count*levels+(count-1);
    CHECK(!w.walk_merger_checkpoints_fanout(h,1979,12,count,a,b,r,e)&&r.common.attempted&&!r.common.completed&&
      r.common.merge.graphs_added==accepted&&r.common.merge.add_calls==accepted+1&&r.common.merge.add_failures==1&&
      r.common.status.phase==larch3::merger_phase::failed&&r.common.status.nodes<=o.max_nodes&&r.fanout.search.succeeded==count&&
      r.fanout.attempted&&!r.fanout.completed&&r.fanout.alternatives_added==count-1);
    retained_walk_observations(r.common,count,levels);const auto& rank=r.fanout.rank[0];CHECK(rank.eligible==count&&rank.added==count-1&&rank.batch.succeeded==count);
    for(size_t i=0;i<count;++i){const auto& row=rank.jobs[i];const auto& assigned=row.assignment;
      CHECK(row.eligible&&row.begun&&row.rolled_back&&assigned.attempted&&assigned.verified&&assigned.status==sampling_job_status::succeeded&&
        assigned.score==2&&assigned.ua_score==1&&assigned.mutations==2&&assigned.add_attempted&&assigned.added==(i+1<count));}
    CHECK(r.common.final[0].score==3&&r.common.final[0].ua_score==1&&r.common.phase.jobs[0].reassignment.score==3);
    for(unsigned k=1;k<4;++k)CHECK(!r.fanout.rank[k].eligible&&!r.fanout.rank[k].added);
    released(r);CHECK(frozen.unchanged(*old));const auto saved=observe(main);const auto poison=r.common.status;
    CHECK(!w.walk_merger_checkpoints_fanout(h,1979,12,1,a,b,r,e)&&!r.common.attempted&&same(poison,r.common.status)&&same(saved,observe(main)));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(frozen.unchanged(*old));w.clear();}
  CHECK(!main.current());
}
void quota_and_alias(const char* path,bool enough,bool controller=false){
  auto o=larch3_test::options(storage_backend::chain,1);o.aggregate_bytes=272*cp::mib-!enough;if(controller)o.controller_bytes=1;
  memory_budget main{64*cp::mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));const auto saved=observe(main);larch3::resident_merger_walk_checkpoints_fanout_report r{};
    r.common.operation={3,64,2,2718,1,1};r.fanout.operation={3,64,4};const auto a=r.common.operation;const auto b=r.fanout.operation;
    const bool good=w.walk_merger_checkpoints_fanout(h,1979,12,2,r.common.operation,r.fanout.operation,r,e);
    CHECK(same(a,r.common.operation)&&same(b,r.fanout.operation)&&w.reserved_bytes()==96*cp::mib&&!w.object_count());released(r);
    if(controller)CHECK(!good&&r.common.attempted&&!r.common.baseline_added&&!r.fanout.attempted&&r.common.merge.graphs_added==1);
    else if(!enough)CHECK(!good&&!r.common.attempted&&!r.common.initial.attempted&&same(saved,observe(main))&&r.common.merge.graphs_added==1);
    else {retained_walk_observations(r.common,2,2);CHECK(good&&r.common.completed&&r.fanout.completed&&r.fanout.alternatives_added==1&&
        r.common.status.nodes==21&&r.common.status.edges==38&&r.common.merge.graphs_added==8&&r.common.merge.source_nodes==85&&
        r.common.merge.source_edges==77&&r.common.reserved_bytes==272*cp::mib&&main.current()==saved.current);
      CHECK(r.fanout.jobs[0].search.baseline_score==r.common.final[0].score&&r.fanout.jobs[0].search.baseline_ua_score==r.common.final[0].ua_score&&
        r.fanout.jobs[1].search.baseline_score==r.common.final[1].score&&r.fanout.jobs[1].search.baseline_ua_score==r.common.final[1].ua_score);
      const auto& rank=r.fanout.rank[0];CHECK(rank.eligible==1&&rank.added==1&&rank.batch.succeeded==1&&rank.jobs[0].begun&&rank.jobs[0].rolled_back&&
        rank.jobs[0].assignment.verified&&rank.jobs[0].assignment.score==2&&rank.jobs[0].assignment.ua_score==1&&rank.jobs[0].assignment.added&&!rank.jobs[1].eligible);
      CHECK(rank.source_current_bytes==r.common.baseline_source_current_bytes&&rank.batch.aggregate_reserved_bytes==rank.source_current_bytes+
        rank.controller_current_bytes+o.working_bytes+o.output_bytes&&r.fanout.search.aggregate_reserved_bytes==r.fanout.source_current_bytes+
        r.fanout.controller_current_bytes+2*(o.working_bytes+o.output_bytes));
      for(unsigned k=1;k<4;++k)CHECK(!r.fanout.rank[k].eligible&&!r.fanout.rank[k].added&&!r.fanout.rank[k].batch.started);
      // Two levels AND K4 still reuse ONE assigned OUTPUT per row. Copied
      // checkpoint levels remain caller bytes, not another runtime owner.
      for(unsigned i=0;i<2;++i)CHECK(r.common.assigned[i].limit_bytes==o.output_bytes&&r.common.working[i].limit_bytes==o.working_bytes);}
    w.clear();}
  CHECK(!main.current());
}
void source_free_full_slots(const char* path,const graph& source){
  cp::union_model expected{};wt::model final[2]{};REQUIRE(prefix(source,12,1,2,expected,final));final[0].apply(5,2);REQUIRE(expected.add(final[0],true));
  CHECK(expected.nodes==17&&expected.edges==28&&expected.mutations()==7);
  auto o=larch3_test::options(storage_backend::cdra,4);memory_budget main{64*cp::mib},scratch{16*cp::mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle held[16]{};
    for(unsigned i=0;i<16;++i){char name[16]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e));}
    const auto reserved=w.reserved_bytes();larch3::resident_merger_walk_checkpoints_fanout_report r{};
    REQUIRE(w.walk_merger_checkpoints_fanout(h,1979,12,1,{3,64,2,2718,1,1},{3,64,4},r,e));retained_walk_observations(r.common,1,2);
    CHECK(r.common.completed&&r.fanout.completed&&r.common.checkpoint_added==2&&r.fanout.alternatives_added==1&&
      w.object_count()==16&&w.reserved_bytes()==reserved&&r.common.merge.snapshot_calls==1);released(r);
    REQUIRE(w.drop_graph(held[0],e));larch3::object_handle out{};larch3::resident_merger_publish_report p{};REQUIRE(w.publish_merger("out",h,out,p,e));
    const auto* result=w.graph_view(out,e);REQUIRE(result);for(unsigned i=1;i<16;++i)REQUIRE(w.drop_graph(held[i],e));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(expected.matches(*result)&&validate_semantics(*result,{.memory=&scratch},e));w.clear();}
  CHECK(!main.current());
}
}
int main(){
  char directory[]="/tmp/ogi-checkpoint-fanout-guards-XXXXXX";if(!mkdtemp(directory))return 1;
  char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);memory_budget oracle{32*cp::mib};graph source{};error e{};
  if(!bt::source(source,{.memory=&oracle},e)||!save_native(source,path,oracle,e))return 1;
  upfront(path);quota_and_alias(path,false);quota_and_alias(path,true);quota_and_alias(path,true,true);
  constexpr uint32_t workers[]{1,4};for(auto p:workers)for(unsigned kind=0;kind<3;++kind)failed_barrier(path,source,kind,p);
  late_add(path,1);late_add(path,2);source_free_full_slots(path,source);
  CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("checkpoint fanout barriers, distinct histories, copied observations and ownership guards passed");return failures?1:0;
}
