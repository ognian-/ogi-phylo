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
void check(bool v,int line) { if(!v){fprintf(stderr,"checkpoint guard assertion at %d\n",line);++failures;} }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if(!(v)){check(false,__LINE__);return;} } while(false)
struct ledger { uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{}; };
ledger observe(const memory_budget& m) { return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()}; }
bool same(ledger a,ledger b) { return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak; }
bool same(const radius_spr_walk_options& a,const radius_spr_walk_options& b) {
  return a.radius==b.radius&&a.pair_cap==b.pair_cap&&a.max_steps==b.max_steps&&a.move_seed==b.move_seed&&
    a.accept_threshold==b.accept_threshold&&a.worsening_budget==b.worsening_budget;
}
bool same(const larch3::merger_stats& a,const larch3::merger_stats& b) {
  return a.handle.owner==b.handle.owner&&a.handle.generation==b.handle.generation&&a.phase==b.phase&&
    a.nodes==b.nodes&&a.edges==b.edges&&a.retained.dirty==b.retained.dirty&&a.retained.intent_count==b.retained.intent_count&&
    a.problem==b.problem&&a.problem_offset==b.problem_offset&&a.merger.current_bytes==b.merger.current_bytes&&
    a.merger.peak_bytes==b.merger.peak_bytes&&a.merger.allocations==b.merger.allocations&&
    a.merger.tracked_copy_bytes==b.merger.tracked_copy_bytes;
}
void released(const larch3::resident_merger_walk_checkpoints_report& r) {
  CHECK(!r.source_budget.current_bytes&&!r.controller.current_bytes);
  for(size_t i=0;i<r.count&&i<4;++i)CHECK(!r.working[i].current_bytes&&!r.assigned[i].current_bytes);
  if(r.attempted)CHECK(r.copied_report_bytes==sizeof(r.level)); // Caller storage, not a controller charge.
}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e) {
  larch3::object_handle source{};larch3::resident_merger_begin_report begin{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,begin,e)&&w.drop_graph(source,e);
}
bool expected_prefix(const graph& source,size_t rows,size_t levels,cp::union_model& u) {
  wt::model initial{},m[2]{};uint64_t rng[2]{},spent[2]{};
  if(rows>2||!initial.initialize(source)||!u.add(initial,true))return false;
  for(size_t i=0;i<rows;++i){m[i]=initial;rng[i]=wt::keyed(2718,4+i);if(!u.add(initial,true))return false;}
  const radius_spr_walk_options o{3,64,1,2718,1,1};
  for(size_t k=0;k<levels;++k)for(size_t i=0;i<rows;++i){cp::step s{};
    if(!cp::advance(m[i],rng[i],spent[i],o,s)||!s.scan.committed||!u.add(m[i],true))return false;}
  return true;
}
void joined_failure(const char* path,const graph& source,bool journal,uint32_t workers) {
  auto options=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);
  if(journal){options.emission=fitch_emission::transition_journal;options.max_journal_entries=2;}
  memory_budget main{64*cp::mib},scratch{16*cp::mib};error e{};
  cp::union_model expected{};REQUIRE(expected_prefix(source,2,journal?1:2,expected));
  CHECK(expected.nodes==(journal?16u:21u)&&expected.edges==(journal?23u:35u)&&expected.mutations()==(journal?6u:10u));
  {
    larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::object_handle prior{},out{};larch3::resident_merger_prepared_publish_report p{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,p,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);
    fitch_test::frozen frozen{*old};const auto held=w.reserved_bytes(),objects=w.object_count();
    larch3::resident_merger_walk_checkpoints_report r{};const radius_spr_walk_options o{3,journal?64u:44u,3,2718,1,1};
    CHECK(!w.walk_merger_checkpoints(h,1979,4,2,o,r,e)&&r.attempted&&!r.completed&&r.problem==e.code);
    const size_t good=journal?1:2,failed=good;
    CHECK(r.baseline_added==2&&r.completed_levels==good&&r.attempted_levels==good+1&&r.checkpoint_added==2*good&&
      r.status.phase==larch3::merger_phase::ready&&r.status.nodes==expected.nodes&&r.status.edges==expected.edges&&
      r.merge.graphs_added==expected.inputs&&r.merge.source_nodes==expected.source_nodes&&r.merge.source_edges==expected.source_edges&&
      r.merge.add_calls==expected.inputs&&!r.merge.add_failures&&w.object_count()==objects&&w.reserved_bytes()==held);
    for(size_t k=0;k<good;++k){const auto& l=r.level[k];
      CHECK(l.attempted&&l.joined&&l.successful&&l.verified&&l.completed&&l.active_rows==2&&l.eligible==2&&l.added==2&&
        l.search.succeeded==2&&l.assignment.succeeded==2&&l.search.workers_used==(workers==1?1u:2u));
      for(size_t i=0;i<2;++i){const auto& a=l.jobs[i].checkpoint;
        CHECK(a.attempted&&a.verified&&a.add_attempted&&a.added&&a.score==(k?3u:2u)&&a.ua_score==1&&a.mutations==a.score);}
    }
    const auto& l=r.level[failed];CHECK(l.attempted&&l.joined&&!l.completed&&!l.verified&&!l.added&&l.active_rows==2);
    if(journal)CHECK(l.successful&&l.eligible==2&&l.search.succeeded==2&&l.assignment.started&&l.assignment.failed==2&&
      r.checkpoint_eligible==4&&e.code==errc::resource_limit);
    else CHECK(!l.successful&&!l.eligible&&!l.assignment.started&&l.search.failed==2&&r.checkpoint_eligible==4);
    for(size_t i=0;i<2;++i){const auto& row=l.jobs[i];const auto& a=row.checkpoint;
      CHECK(row.active&&row.segment.score_known&&r.final[i].score_known&&r.final[i].worsening_spent==1&&
        r.final[i].accepted_steps==2&&r.final[i].checkpoint_added==good&&!a.add_attempted&&!a.added);
      if(journal)CHECK(a.attempted&&!a.verified&&a.status==sampling_job_status::failed&&row.segment.score==3&&row.segment.ua_score==1);
      else CHECK(!a.attempted&&!row.eligible&&row.status==sampling_job_status::failed&&row.segment.last.scan.incomplete&&
        !row.segment.rng_draws&&!row.segment.accepted_steps&&row.segment.score==3&&row.segment.ua_score==1);
    }
    released(r);CHECK(frozen.unchanged(*old));
    REQUIRE(w.publish_merger_prepared("survivor",h,out,p,e));const auto* result=w.graph_view(out,e);REQUIRE(result);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(!retired.released.current_bytes&&frozen.unchanged(*old)&&expected.matches(*result)&&validate_semantics(*result,{.memory=&scratch},e));
    w.clear();
  }
  CHECK(!main.current());
}
void import_failure(const char* path,unsigned node_cap) {
  auto options=larch3_test::options(storage_backend::cdra,4);options.max_nodes=node_cap;
  memory_budget main{64*cp::mib};error e{};
  {
    larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report p{};REQUIRE(w.publish_merger_prepared("prior",h,prior,p,e));
    const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen frozen{*old};
    const size_t count=node_cap==12?1:2;const uint64_t added=node_cap==12?0:1;
    const radius_spr_walk_options o{3,64,1,2718,1,1};larch3::resident_merger_walk_checkpoints_report r{};
    CHECK(!w.walk_merger_checkpoints(h,1979,4,count,o,r,e)&&r.attempted&&!r.completed&&r.baseline_added==count&&
      r.attempted_levels==1&&!r.completed_levels&&r.checkpoint_eligible==count&&r.checkpoint_added==added&&
      r.status.phase==larch3::merger_phase::failed&&r.status.nodes<=node_cap&&r.merge.graphs_added==1+count+added&&
      r.merge.add_calls==2+count+added&&r.merge.add_failures==1);
    const auto& l=r.level[0];CHECK(l.joined&&l.successful&&l.verified&&!l.completed&&l.assignment.succeeded==count&&l.added==added);
    // ALL fresh total+UA checks finish before the first irreversible add,
    // including the zero-added failure and the later poisoned prefix.
    for(size_t i=0;i<count;++i){const auto& a=l.jobs[i].checkpoint;
      CHECK(a.attempted&&a.verified&&a.score==2&&a.ua_score==1&&a.mutations==2&&a.add_attempted&&a.added==(i<added));}
    released(r);CHECK(frozen.unchanged(*old));const auto saved=observe(main);const auto poison=r.status;
    CHECK(!w.walk_merger_checkpoints(h,1979,4,1,o,r,e)&&!r.attempted&&same(poison,r.status)&&same(saved,observe(main)));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(frozen.unchanged(*old));w.clear();
  }
  CHECK(!main.current());
}
void upfront(const char* path) {
  auto options=larch3_test::options(storage_backend::chain,1);ogi::stop_source stop{};options.cancellation=stop.get_token();
  memory_budget main{64*cp::mib};error e{};
  {
    larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h,before,e));
    struct bad {uint64_t start;size_t count;radius_spr_walk_options o;};
    const bad cases[]{{4,0,{3,64,3,2718,1,1}},{4,5,{3,64,3,2718,1,1}},
      {4,1,{0,64,3,2718,1,1}},{4,1,{3,0,3,2718,1,1}},{4,1,{3,64,0,2718,1,1}},
      {4,1,{3,64,5,2718,1,1}},{__UINT64_MAX__,2,{3,64,3,2718,1,1}},
      {4,1,{3,__UINT64_MAX__,3,2718,1,1}},
      {4,1,{3,uint64_t(__INT64_MAX__)/4,4,2718,1,1}}};
    for(const auto& c:cases){const auto saved=observe(main);const auto held=w.reserved_bytes();
      larch3::resident_merger_walk_checkpoints_report r{};r.operation=c.o;
      CHECK(!w.walk_merger_checkpoints(h,1979,c.start,c.count,r.operation,r,e)&&!r.attempted&&!r.initial.attempted&&
        same(c.o,r.operation)&&same(saved,observe(main))&&w.reserved_bytes()==held);
      REQUIRE(w.inspect_merger(h,after,e));CHECK(same(before,after));}
    larch3::resident_merger_walk_checkpoints_report r{};const radius_spr_walk_options o{3,64,1,2718,1,0};
    REQUIRE(w.walk_merger_checkpoints(h,1979,12,1,o,r,e));CHECK(r.baseline_added==1&&!r.checkpoint_added&&r.final[0].stopped&&
      r.final[0].score_known&&r.final[0].score==2&&r.final[0].ua_score==1&&!r.final[0].worsening_spent);
    REQUIRE(w.inspect_merger(h,before,e));const auto saved=observe(main);REQUIRE(stop.request_stop());
    CHECK(!w.walk_merger_checkpoints(h,1979,4,2,o,r,e)&&r.cancelled&&!r.attempted&&!r.initial.attempted&&
      !r.baseline_added&&!r.checkpoint_added&&same(saved,observe(main)));
    REQUIRE(w.inspect_merger(h,after,e));CHECK(same(before,after)&&r.merge.graphs_added==2);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(!w.walk_merger_checkpoints(h,1979,4,1,o,r,e)&&!r.attempted);w.clear();
  }
  CHECK(!main.current());
}
void quota(const char* path,bool enough,bool controller_limit=false) {
  auto options=larch3_test::options(storage_backend::chain,1);
  options.aggregate_bytes=272*cp::mib-!enough;if(controller_limit)options.controller_bytes=1;
  memory_budget main{64*cp::mib};error e{};
  {
    larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    const auto saved=observe(main);larch3::resident_merger_walk_checkpoints_report r{};
    const radius_spr_walk_options o{3,64,3,2718,1,1};const bool good=w.walk_merger_checkpoints(h,1979,4,2,o,r,e);
    const uint64_t reservation=96*cp::mib+options.output_bytes+options.controller_bytes+2*(options.working_bytes+options.output_bytes);
    CHECK(r.reserved_bytes==reservation&&w.reserved_bytes()==96*cp::mib&&!w.object_count());released(r);
    if(controller_limit)CHECK(!good&&r.attempted&&!r.baseline_added&&!r.checkpoint_added&&r.merge.graphs_added==1);
    else if(enough)CHECK(good&&r.completed&&r.baseline_added==2&&r.checkpoint_added==6&&
      r.completed_levels==3&&main.current()==saved.current);
    else CHECK(!good&&!r.attempted&&!r.initial.attempted&&same(saved,observe(main))&&r.merge.graphs_added==1);
    // Three configured levels still reserve ONE assigned OUTPUT per row.
    if(!controller_limit)CHECK(reservation==272*cp::mib);
    w.clear();
  }
  CHECK(!main.current());
}
void full_slots(const char* path,const graph& source) {
  auto options=larch3_test::options(storage_backend::cdra,4);memory_budget main{64*cp::mib},scratch{16*cp::mib};error e{};
  cp::union_model expected{};REQUIRE(expected_prefix(source,1,1,expected));
  {
    larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle held[16]{};
    for(unsigned i=0;i<16;++i){char name[16]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e));}
    const auto reserved=w.reserved_bytes();larch3::resident_merger_walk_checkpoints_report r{};r.operation={3,64,1,2718,1,1};
    const auto copied=r.operation;REQUIRE(w.walk_merger_checkpoints(h,1979,4,1,r.operation,r,e));
    CHECK(same(r.operation,copied)&&r.completed&&r.checkpoint_added==1&&w.object_count()==16&&w.reserved_bytes()==reserved&&
      r.merge.snapshot_calls==1);released(r);
    REQUIRE(w.drop_graph(held[0],e));larch3::object_handle out{};larch3::resident_merger_publish_report p{};
    REQUIRE(w.publish_merger("result",h,out,p,e));const auto* result=w.graph_view(out,e);REQUIRE(result);
    for(unsigned i=1;i<16;++i)REQUIRE(w.drop_graph(held[i],e));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(w.object_count()==1&&expected.matches(*result)&&validate_semantics(*result,{.memory=&scratch},e));w.clear();
  }
  CHECK(!main.current());
}
void default_identity(const char* path) {
  auto options=larch3_test::options(storage_backend::chain,1);memory_budget a{64*cp::mib},b{64*cp::mib};error e{};
  {
    larch3::workspace left{a,options},right{b,options};larch3::merger_handle l{},r{};REQUIRE(open(left,path,l,e)&&open(right,path,r,e));
    const radius_spr_walk_options o{3,64,1,2718};larch3::resident_merger_walk_report old{};larch3::resident_merger_walk_checkpoints_report fresh{};
    REQUIRE(left.walk_merger(l,1979,4,1,o,old,e)&&right.walk_merger_checkpoints(r,1979,4,1,o,fresh,e));
    CHECK(fresh.completed&&same(fresh.operation,o)&&old.endpoint_added==fresh.checkpoint_added&&old.baseline_added==fresh.baseline_added&&
      old.merge.graphs_added==fresh.merge.graphs_added&&old.merge.source_nodes==fresh.merge.source_nodes&&old.merge.source_edges==fresh.merge.source_edges&&
      old.phase.jobs[0].search.final_rng_state==fresh.final[0].rng_state&&old.phase.jobs[0].search.score==fresh.final[0].score&&
      old.phase.jobs[0].search.ua_score==fresh.final[0].ua_score);
    larch3::object_handle x{},y{};larch3::resident_merger_publish_report p{};
    REQUIRE(left.publish_merger("out",l,x,p,e)&&right.publish_merger("out",r,y,p,e));
    REQUIRE(left.graph_view(x,e)&&right.graph_view(y,e));CHECK(larch3_test::same_graph(*left.graph_view(x,e),*right.graph_view(y,e)));
    left.clear();right.clear();
  }
  CHECK(!a.current()&&!b.current());
}
}
int main() {
  char directory[]="/tmp/ogi-checkpoint-guards-XXXXXX";if(!mkdtemp(directory))return 1;
  char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  memory_budget oracle{32*cp::mib};graph source{};error e{};
  if(!bt::source(source,{.memory=&oracle},e)||!save_native(source,path,oracle,e))return 1;
  upfront(path);quota(path,false);quota(path,true);quota(path,true,true);
  constexpr uint32_t pools[]{1,4};
  for(uint32_t workers:pools){joined_failure(path,source,false,workers);joined_failure(path,source,true,workers);}
  import_failure(path,12);import_failure(path,13);full_slots(path,source);default_identity(path);
  CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("joined checkpoint barriers, retained failure prefixes, quotas and ownership guards passed");
  return failures?1:0;
}
