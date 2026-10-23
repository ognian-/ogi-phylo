#include "larch3_science_fixture.hpp"
#include "spr_min_collect_fixture.hpp"
#include <ogi_phylo/sampling_spr.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace ct=collect_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr auto all_mode=radius_spr_collect_mode::all_profitable;
constexpr radius_spr_collect_options old_ranked{3,28,4};
static_assert(old_ranked.mode==radius_spr_collect_mode::ranked);
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"ALL collection guard assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct frozen_bytes{unsigned char bytes[sizeof(T)]{};
  explicit frozen_bytes(const T& value){memcpy(bytes,&value,sizeof(value));}
  bool matches(const T& value)const{return !memcmp(bytes,&value,sizeof(value));}};
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same(const larch3::merger_stats& a,const larch3::merger_stats& b){return a.handle.owner==b.handle.owner&&a.handle.generation==b.handle.generation&&
  a.phase==b.phase&&a.nodes==b.nodes&&a.edges==b.edges&&a.problem==b.problem&&a.problem_offset==b.problem_offset&&
  a.retained.dirty==b.retained.dirty&&a.retained.intent_count==b.retained.intent_count&&
  a.merger.current_bytes==b.merger.current_bytes&&a.merger.peak_bytes==b.merger.peak_bytes&&
  a.merger.allocations==b.merger.allocations&&a.merger.tracked_copy_bytes==b.merger.tracked_copy_bytes;}
load_options options(memory_budget& m,storage_backend backing=storage_backend::chain,const graph* source=nullptr){
  load_options o{.memory=&m,.storage=backing,.workers=1,.max_nodes=128,.max_edges=512};
  if(source)o.root_boundary={&source->genome_storage,source->nodes[source->root].genome};return o;
}
struct frozen_work{
  unsigned char nodes[128*sizeof(spr_node)]{},edges[512*sizeof(spr_edge)]{};
  uint64_t ns{},es{};frozen_bytes<spr_metrics> metrics;ledger memory{};
  explicit frozen_work(const working_tree& w):ns{w.node_slots()},es{w.edge_slots()},metrics{w.metrics},memory{observe(*w.memory())}{
    if(ns>128||es>512){check(false,__LINE__);return;}
    for(uint64_t n=0;n<ns;++n)memcpy(nodes+n*sizeof(spr_node),&w.node_at(n),sizeof(spr_node));
    for(uint64_t e=0;e<es;++e)memcpy(edges+e*sizeof(spr_edge),&w.edge_at(e),sizeof(spr_edge));}
  bool matches(const working_tree& w)const{
    if(ns>128||es>512||w.node_slots()!=ns||w.edge_slots()!=es||w.trial_pending()||
       !metrics.matches(w.metrics)||!same(memory,observe(*w.memory())))return false;
    for(uint64_t n=0;n<ns;++n)if(memcmp(nodes+n*sizeof(spr_node),&w.node_at(n),sizeof(spr_node)))return false;
    for(uint64_t e=0;e<es;++e)if(memcmp(edges+e*sizeof(spr_edge),&w.edge_at(e),sizeof(spr_edge)))return false;
    return true;}
};
radius_spr_collect_job native_job(working_tree& tree,memory_budget& score,radius_spr_candidate* candidates,radius_spr_rank* ranks,uint64_t id=12){
  return {.id=id,.working=&tree,.memory=&score,.options=options(score),.algorithm={2,8,1000000},
    .operation={3,28,0,radius_spr_collect_acceptance::strict_profitable,all_mode},
    .candidates=candidates,.candidate_capacity=28,.ranks=ranks,.rank_capacity=32};
}
void native_policy_spans_and_prestop(){
  memory_budget source_memory{32*mib},work{32*mib},score{16*mib};graph source{};error e{};
  REQUIRE(ct::selected_tree(source,options(source_memory),e));working_tree tree{};
  REQUIRE(tree.initialize(source,options(work,storage_backend::chain,&source),e,{128}));
  radius_spr_candidate candidates[28]{};radius_spr_rank ranks[32]{};
  fitch_test::frozen source_before{source};const frozen_work before{tree};const auto scoring=observe(score);
  for(unsigned variant=0;variant<9;++variant){auto job=native_job(tree,score,candidates,ranks);
    if(variant==0){job.operation.mode=static_cast<radius_spr_collect_mode>(255);job.working=reinterpret_cast<working_tree*>(uintptr_t{1});}
    if(variant==1)job.operation.max_moves=1;
    if(variant==2)job.operation.acceptance=radius_spr_collect_acceptance::nonworsening;
    if(variant==3)job.rank_capacity=27;
    if(variant==4)job.candidate_capacity=27;
    if(variant==5)job.ranks=reinterpret_cast<radius_spr_rank*>(candidates);
    if(variant==6)job.rank_capacity=__SIZE_MAX__;
    if(variant==7){
      // The conflicting descriptor is BEYOND required28, but inside the
      // declared32-rank span. No fake budget is interpreted before rejection.
      job.memory=reinterpret_cast<memory_budget*>(&ranks[29]);job.options.memory=job.memory;
    }
    if(variant==8)job.operation.pair_cap=__UINT64_MAX__;
    const frozen_bytes c{candidates};const frozen_bytes r{ranks};
    CHECK(!run_radius_spr_collect(job)&&job.status==sampling_job_status::failed&&job.problem.code!=errc::none&&
      !job.report.attempted&&!job.report.ranked_moves&&c.matches(candidates)&&r.matches(ranks)&&
      before.matches(tree)&&source_before.unchanged(source)&&same(scoring,observe(score)));}
  ogi::stop_source stop{};REQUIRE(stop.request_stop());auto job=native_job(tree,score,candidates,ranks);
  CHECK(!run_radius_spr_collect(job,stop.get_token())&&job.status==sampling_job_status::cancelled&&job.report.cancelled&&
    !job.report.ranked_moves&&before.matches(tree)&&source_before.unchanged(source)&&same(scoring,observe(score)));
}
void native_batch_guards(uint32_t workers){
  memory_budget source_memory{32*mib},work[2]{memory_budget{32*mib},memory_budget{32*mib}},
    score[2]{memory_budget{16*mib},memory_budget{16*mib}},control{16*mib};graph source{};error e{};
  REQUIRE(ct::selected_tree(source,options(source_memory),e));working_tree trees[2]{};
  for(unsigned i=0;i<2;++i)REQUIRE(trees[i].initialize(source,options(work[i],storage_backend::chain,&source),e,{128}));
  radius_spr_candidate candidates[2][28]{};radius_spr_rank ranks[2][32]{};radius_spr_collect_job jobs[2]{};
  fitch_test::frozen original{source};ogi::stop_source stop{};
  {sampling_executor executor{};REQUIRE(executor.initialize(2,{.memory=&control,.workers=workers,
      .aggregate_owned_bytes=uint64_t{1}<<30,.cancellation=stop.get_token()},e));
    const auto controller=observe(control);sampling_spr_batch_metrics batch{};
    for(unsigned variant=0;variant<5;++variant){
      for(unsigned i=0;i<2;++i)jobs[i]=native_job(trees[i],score[i],candidates[i],ranks[i],12+i);
      if(variant==0)jobs[1].operation.mode=static_cast<radius_spr_collect_mode>(255);
      if(variant==1)jobs[1].operation.max_moves=1;
      if(variant==2)jobs[1].ranks=jobs[0].ranks;
      if(variant==3){jobs[1].memory=jobs[0].memory;jobs[1].options.memory=jobs[1].memory;}
      if(variant==4)jobs[1].rank_capacity=__SIZE_MAX__;
      const frozen_bytes j{jobs};const frozen_bytes c{candidates};const frozen_bytes r{ranks};
      const frozen_work a{trees[0]};const frozen_work b{trees[1]};const auto s0=observe(score[0]),s1=observe(score[1]);
      CHECK(!executor.run_radius_spr_collect(jobs,2,batch,e)&&!batch.started&&j.matches(jobs)&&c.matches(candidates)&&r.matches(ranks)&&
        a.matches(trees[0])&&b.matches(trees[1])&&original.unchanged(source)&&same(s0,observe(score[0]))&&same(s1,observe(score[1]))&&same(controller,observe(control)));}
    for(unsigned i=0;i<2;++i)jobs[i]=native_job(trees[i],score[i],candidates[i],ranks[i],12+i);
    REQUIRE(executor.run_radius_spr_collect(jobs,2,batch,e));
    CHECK(batch.succeeded==2&&!batch.failed&&batch.workers_used==(workers<2?workers:2)&&
      batch.aggregate_reserved_bytes==source_memory.current()+control.current()+2*(work[0].limit()+score[0].limit())&&
      control.current()==controller.current&&control.scratch_current()==controller.scratch);
    for(const auto& job:jobs)CHECK(job.report.ranked_moves==6&&job.report.complete&&job.report.baseline_score==4);
    const frozen_bytes c{candidates};const frozen_bytes r{ranks};const frozen_work a{trees[0]};const frozen_work b{trees[1]};
    for(auto& job:jobs)job.status=sampling_job_status::pending;REQUIRE(stop.request_stop());
    CHECK(!executor.run_radius_spr_collect(jobs,2,batch,e)&&batch.started&&batch.cancelled==2&&!batch.failed&&
      c.matches(candidates)&&r.matches(ranks)&&a.matches(trees[0])&&b.matches(trees[1])&&original.unchanged(source));
    for(const auto& job:jobs)CHECK(job.status==sampling_job_status::cancelled&&!job.report.ranked_moves&&job.report.cancelled);
  }
  CHECK(!control.current()&&!control.scratch_current());
}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){
  larch3::object_handle source{};larch3::resident_merger_begin_report began{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,began,e)&&w.drop_graph(source,e);
}
void released(const larch3::resident_merger_collect_all_report& r){
  CHECK(!r.source_budget.current_bytes&&!r.controller.current_bytes);
  for(size_t i=0;i<r.count&&i<4;++i)CHECK(!r.working[i].current_bytes&&!r.assigned[i].current_bytes);
}
void retained_prework_and_legacy_modes(const char* path){
  auto o=larch3_test::options(storage_backend::chain,1);ogi::stop_source stop{};o.cancellation=stop.get_token();memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::merger_stats before{},after{};
    REQUIRE(w.inspect_merger(h,before,e));
    struct bad{uint64_t start;size_t count;uint64_t radius,cap;};
    const bad cases[]{{12,0,3,28},{12,5,3,28},{12,1,0,28},{12,1,3,0},{__UINT64_MAX__,2,3,28},
      {12,1,3,__UINT64_MAX__},{12,1,3,uint64_t(__INT64_MAX__)/4}};
    for(const auto& c:cases){const auto saved=observe(main);const auto held=w.reserved_bytes();larch3::resident_merger_collect_all_report r{};
      CHECK(!w.collect_merger_all(h,1979,c.start,c.count,c.radius,c.cap,r,e)&&!r.attempted&&!r.initial.attempted&&
        !r.baseline_added&&!r.alternatives_added&&!r.replay_batches_attempted&&same(saved,observe(main))&&w.reserved_bytes()==held);
      REQUIRE(w.inspect_merger(h,after,e));CHECK(same(before,after));}
    for(unsigned mode=0;mode<2;++mode){radius_spr_collect_options collection{3,28,0,radius_spr_collect_acceptance::strict_profitable,all_mode};
      if(mode)collection.mode=static_cast<radius_spr_collect_mode>(255);
      const radius_spr_walk_options walk{3,28,1,2718};const auto saved=observe(main);
      larch3::resident_merger_walk_fanout_report f{};
      CHECK(!w.walk_merger_fanout(h,1979,12,1,walk,collection,f,e)&&!f.common.attempted&&!f.common.initial.attempted&&!f.fanout.attempted&&same(saved,observe(main)));
      larch3::resident_merger_walk_checkpoints_fanout_report c{};
      CHECK(!w.walk_merger_checkpoints_fanout(h,1979,12,1,walk,collection,c,e)&&!c.common.attempted&&!c.common.initial.attempted&&!c.fanout.attempted&&same(saved,observe(main)));
      REQUIRE(w.inspect_merger(h,after,e));CHECK(same(before,after));}
    REQUIRE(stop.request_stop());const auto saved=observe(main);larch3::resident_merger_collect_all_report r{};
    CHECK(!w.collect_merger_all(h,1979,12,1,3,28,r,e)&&r.cancelled&&!r.attempted&&!r.initial.attempted&&same(saved,observe(main)));
    REQUIRE(w.inspect_merger(h,after,e));CHECK(same(before,after));released(r);w.clear();}
  CHECK(!main.current());
}
void scan_barrier(const char* path,uint32_t workers){
  auto o=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::resident_merger_collect_all_report r{};
    CHECK(!w.collect_merger_all(h,1979,12,2,3,27,r,e)&&r.attempted&&!r.completed&&r.baseline_added==2&&!r.alternatives_added&&
      r.phase.search.failed==2&&!r.replay_batches_attempted&&!r.replay_batches_verified&&!r.replay_batches_completed&&
      !r.last.eligible&&!r.last.added&&!r.last.batch.started&&r.merge.graphs_added==3&&!r.merge.add_failures&&
      r.status.phase==larch3::merger_phase::ready&&r.status.nodes==14&&r.status.edges==19);
    for(unsigned i=0;i<2;++i)CHECK(r.phase.jobs[i].search.incomplete&&!r.phase.jobs[i].search.ranked_moves&&
      !r.alternatives_added_per_row[i]&&!r.last.jobs[i].begun&&!r.last.jobs[i].assignment.attempted);
    released(r);larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};
    REQUIRE(w.publish_merger_prepared("prefix",h,out,p,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(g->nodes.size()==14&&g->edges.size()==19&&g->mutations.size()==15&&validate_semantics(*g,{.memory=&scratch},e));w.clear();}
  CHECK(!main.current());
}
void add_failure_barrier(const char* path,uint64_t cap,uint32_t workers){
  auto o=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);o.max_nodes=cap;
  memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report p{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,p,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen frozen{*old};
    larch3::resident_merger_collect_all_report r{};const uint64_t completed=cap==14?0:2;
    CHECK(!w.collect_merger_all(h,1979,12,2,3,28,r,e)&&r.attempted&&!r.completed&&r.baseline_added==2&&
      r.alternatives_added==2*completed&&r.alternatives_added_per_row[0]==completed&&r.alternatives_added_per_row[1]==completed&&
      r.phase.search.succeeded==2&&r.replay_batches_attempted==completed+1&&r.replay_batches_verified==completed+1&&
      r.replay_batches_completed==completed&&r.last.rank==completed&&r.last.eligible==2&&!r.last.added&&r.last.batch.succeeded==2&&
      r.merge.graphs_added==3+2*completed&&r.merge.add_calls==4+2*completed&&r.merge.add_failures==1&&
      r.status.phase==larch3::merger_phase::failed&&r.status.nodes<=cap);
    for(unsigned i=0;i<2;++i){const auto& row=r.last.jobs[i];const auto& a=row.assignment;
      CHECK(row.eligible&&row.begun&&row.rolled_back&&row.selected.candidate_index==(completed?10u:8u)&&
        a.attempted&&a.verified&&a.status==sampling_job_status::succeeded&&a.score==(completed?2u:3u)&&!a.ua_score&&
        a.add_attempted==(i==0)&&!a.added);}
    released(r);CHECK(frozen.unchanged(*old));const auto poison=r.status;const auto saved=observe(main);
    CHECK(!w.collect_merger_all(h,1979,12,1,3,28,r,e)&&!r.attempted&&same(poison,r.status)&&same(saved,observe(main)));
    larch3::object_handle never{};larch3::resident_merger_publish_report fail{};
    CHECK(!w.publish_merger("never",h,never,fail,e)&&!never.owner);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(frozen.unchanged(*old));w.clear();}
  CHECK(!main.current());
}
void held_quota_and_source_free(const char* path,unsigned kind){
  auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=272*mib-(kind==0);if(kind==2)o.controller_bytes=1;
  memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle held[16]{};
    if(kind==1)for(unsigned i=0;i<16;++i){char name[16]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e));}
    const auto saved=observe(main);const auto reservation=w.reserved_bytes();larch3::resident_merger_collect_all_report r{};
    const bool success=w.collect_merger_all(h,1979,12,2,3,28,r,e);released(r);
    CHECK(w.reserved_bytes()==reservation&&main.current()==saved.current&&r.caller_report_bytes==sizeof(r));
    if(kind==0)CHECK(!success&&!r.attempted&&!r.initial.attempted&&same(saved,observe(main))&&r.merge.graphs_added==1);
    else if(kind==2)CHECK(!success&&r.attempted&&r.initial.attempted&&!r.baseline_added&&!r.alternatives_added&&r.merge.graphs_added==1&&r.status.phase==larch3::merger_phase::ready);
    else{
      CHECK(success&&r.completed&&r.baseline_added==2&&r.alternatives_added==12&&r.alternatives_added_per_row[0]==6&&r.alternatives_added_per_row[1]==6&&
        r.replay_batches_attempted==6&&r.replay_batches_verified==6&&r.replay_batches_completed==6&&r.last.rank==5&&r.last.added==2&&
        r.reserved_bytes==272*mib&&r.phase.max_moves==0&&r.status.nodes==25&&r.status.edges==46&&w.object_count()==16);
      CHECK(r.phase.search.aggregate_reserved_bytes==r.phase.search_source_current_bytes+r.phase.search_controller_current_bytes+2*(o.working_bytes+o.output_bytes)&&
        r.last.batch.aggregate_reserved_bytes==r.last.source_current_bytes+r.last.controller_current_bytes+2*(o.working_bytes+o.output_bytes));
      for(unsigned i=0;i<2;++i)CHECK(r.working[i].limit_bytes==o.working_bytes&&r.assigned[i].limit_bytes==o.output_bytes&&
        r.last.jobs[i].begun&&r.last.jobs[i].rolled_back&&r.last.jobs[i].assignment.verified&&r.last.jobs[i].assignment.added);
      REQUIRE(w.drop_graph(held[0],e));larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};
      REQUIRE(w.publish_merger_prepared("out",h,out,p,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
      for(unsigned i=1;i<16;++i)REQUIRE(w.drop_graph(held[i],e));larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
      CHECK(g->nodes.size()==25&&g->edges.size()==46&&g->mutations.size()==28&&validate_semantics(*g,{.memory=&scratch},e));}
    w.clear();}
  CHECK(!main.current());
}
} // namespace
int main(){
  char directory[]="/tmp/ogi-collect-all-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  memory_budget source_memory{32*mib},writer{8*mib};graph source{};error e{};
  if(!ct::emit(source,options(source_memory),e)||!save_native(source,path,writer,e))return 1;
  native_policy_spans_and_prestop();native_batch_guards(1);native_batch_guards(4);retained_prework_and_legacy_modes(path);
  constexpr uint32_t worker_counts[]{1,4};
  for(auto workers:worker_counts){scan_barrier(path,workers);add_failure_barrier(path,14,workers);add_failure_barrier(path,19,workers);}
  for(unsigned kind=0;kind<3;++kind)held_quota_and_source_free(path,kind);
  CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("ALL collection policy/span, rollback/import-prefix and ownership guards passed");
  return failures?1:0;
}
