#include "radius_spr_fixture.hpp"
#include <ogi_phylo/radius_spr_walk.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;using mode=working_fitch_scoring;
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"walk index guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{uint8_t bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return !memcmp(&a,&b,sizeof a);}
uint64_t live(const working_tree& t){uint64_t h=1469598103934665603ULL;const auto add=[&](uint64_t v){h=(h^v)*1099511628211ULL;};add(t.live_node_count());add(t.live_edge_count());
  for(uint64_t n=0;n<t.node_slots();++n){const auto& v=t.node_at(n);if(!v.active)continue;add(n);add(v.source_node);add(v.parent_edge);add(v.first_child);add(v.last_child);add(v.child_count);add(v.genome.id);add(v.genome.count);}
  for(uint64_t e=0;e<t.edge_slots();++e){const auto& v=t.edge_at(e);if(!v.active)continue;uint32_t weight{};memcpy(&weight,&v.weight,sizeof weight);add(e);add(v.parent);add(v.child);add(v.previous);add(v.next);add(weight);}return h;}
struct row{memory_budget work{16*mib},score{8*mib};working_tree tree{};radius_spr_candidate candidates[64]{};radius_spr_walk_step steps[2]{};radius_spr_walk_job job{};
  bool initialize(const graph& source,uint64_t id,storage_backend backing){error e{};load_options o{.memory=&work,.storage=backing,.workers=1,.max_nodes=64,.max_edges=256};
    if(!tree.initialize(source,o,e,{128}))return false;o.memory=&score;job={.id=id,.working=&tree,.memory=&score,.options=o,.algorithm={2,8,1000000},.operation={2,8,1,2718,0,0},
      .candidates=candidates,.candidate_capacity=64,.steps=steps,.step_capacity=2};job.continuation.enabled=true;job.scoring=mode::affected_ancestors;return true;}
};
void native_prefix(storage_backend backing){memory_budget memory{32*mib};graph source{};error e{};REQUIRE(radius_test::fixture(source,{.memory=&memory,.storage=backing},e));fitch_test::frozen frozen{source};
  row r{};REQUIRE(r.initialize(source,12,backing)&&run_radius_spr_walk(r.job));CHECK(r.job.report.accepted_steps==1&&r.job.report.last.scan.index.prepared&&!r.score.current());
  const saved progress{r.job.continuation};const auto topology=live(r.tree);const auto score=observe(r.score);r.job.status=sampling_job_status::pending;r.job.scoring=mode(255);
  CHECK(!run_radius_spr_walk(r.job)&&r.job.problem.code==errc::invalid_graph&&!r.job.report.attempted&&progress.matches(r.job.continuation)&&topology==live(r.tree)&&same(score,observe(r.score)));
  r.job.status=sampling_job_status::pending;r.job.scoring=mode::affected_ancestors;r.job.operation.pair_cap=1;
  CHECK(!run_radius_spr_walk(r.job)&&r.job.report.last.scan.incomplete&&r.job.report.last.scan.index.prepared&&!r.job.report.rng_draws&&!r.job.report.accepted_steps&&
    r.job.report.score_known&&r.job.report.score==r.job.continuation.score&&progress.matches(r.job.continuation)&&topology==live(r.tree)&&!r.tree.trial_pending()&&!r.score.current());
  memory_budget tiny{1};r.job.status=sampling_job_status::pending;r.job.operation.pair_cap=8;r.job.memory=r.job.options.memory=&tiny;
  CHECK(!run_radius_spr_walk(r.job)&&r.job.problem.code==errc::resource_limit&&!r.job.report.last.scan.index.prepared&&!r.job.report.rng_draws&&r.job.report.score_known&&
    progress.matches(r.job.continuation)&&topology==live(r.tree)&&!r.tree.trial_pending()&&!tiny.current());
  r.job.status=sampling_job_status::pending;r.job.memory=r.job.options.memory=&r.score;r.job.scoring=mode::full_tree;ogi::stop_source stop{};REQUIRE(stop.request_stop());
  CHECK(!run_radius_spr_walk(r.job,stop.get_token())&&r.job.status==sampling_job_status::cancelled&&!r.job.report.rng_draws&&progress.matches(r.job.continuation)&&topology==live(r.tree));
  r.job.status=sampling_job_status::pending;REQUIRE(run_radius_spr_walk(r.job));CHECK(!r.job.report.last.scan.index.prepared&&!r.tree.trial_pending()&&!r.score.current()&&frozen.unchanged(source));
}
void joined_guards(bool enough){memory_budget source_memory{32*mib},controller{8*mib};graph source{};error e{};REQUIRE(radius_test::fixture(source,{.memory=&source_memory},e));
  row a{},b{};REQUIRE(a.initialize(source,12,storage_backend::cdra)&&b.initialize(source,13,storage_backend::cdra));fitch_test::frozen frozen{source};
  radius_spr_walk_job jobs[]{a.job,b.job};sampling_batch_options o{.memory=&controller,.workers=4,.aggregate_owned_bytes=uint64_t{1}<<30};sampling_executor_plan plan{};
  REQUIRE(sampling_executor::requirements(2,o,plan,e));const auto exact=plan.owned_bytes+source_memory.current()+2*(a.work.limit()+a.score.limit());o.aggregate_owned_bytes=exact-uint64_t(!enough);
  ogi::stop_source stop{};o.cancellation=stop.get_token();sampling_executor executor{};REQUIRE(executor.initialize(2,o,e));CHECK(controller.current()==plan.owned_bytes);sampling_spr_batch_metrics report{};
  const auto at=live(a.tree),bt=live(b.tree);const auto am=observe(a.work),bm=observe(b.work),as=observe(a.score),bs=observe(b.score);const radius_spr_walk_job valid[]{jobs[0],jobs[1]};
  for(unsigned variant=0;variant<4;++variant){jobs[0]=valid[0];jobs[1]=valid[1];if(variant==0)jobs[1].scoring=mode(255);
    if(variant==1)jobs[1].memory=jobs[1].options.memory=jobs[0].memory;if(variant==2)jobs[1].working=reinterpret_cast<working_tree*>(jobs);
    if(variant==3)jobs[1].steps=reinterpret_cast<radius_spr_walk_step*>(a.candidates);
    const saved records{jobs};const saved ac{a.candidates},bc{b.candidates};const saved ast{a.steps},bst{b.steps};
    CHECK(!executor.run_radius_spr_walk(jobs,2,report,e)&&!report.started&&records.matches(jobs)&&ac.matches(a.candidates)&&bc.matches(b.candidates)&&ast.matches(a.steps)&&bst.matches(b.steps)&&
      live(a.tree)==at&&live(b.tree)==bt&&same(am,observe(a.work))&&same(bm,observe(b.work))&&same(as,observe(a.score))&&same(bs,observe(b.score))&&frozen.unchanged(source));}
  jobs[0]=valid[0];jobs[1]=valid[1];const saved records{jobs};CHECK(executor.run_radius_spr_walk(jobs,2,report,e)==enough&&report.aggregate_reserved_bytes==exact);
  if(!enough){CHECK(!report.started&&records.matches(jobs)&&frozen.unchanged(source));return;}
  CHECK(report.succeeded==2&&!report.failed&&report.workers_requested==4&&report.workers_used==2&&!a.tree.trial_pending()&&!b.tree.trial_pending()&&!a.score.current()&&!b.score.current());
  for(auto& job:jobs)CHECK(job.report.last.scan.index.prepared&&job.report.accepted_steps==1);
  jobs[0].status=jobs[1].status=sampling_job_status::pending;jobs[0].scoring=mode::full_tree;REQUIRE(executor.run_radius_spr_walk(jobs,2,report,e));
  CHECK(report.succeeded==2&&!jobs[0].report.last.scan.index.prepared&&jobs[1].report.last.scan.index.prepared&&!a.score.current()&&!b.score.current());
  jobs[0].status=jobs[1].status=sampling_job_status::pending;const saved ap{jobs[0].continuation},bp{jobs[1].continuation};const auto al=live(a.tree),bl=live(b.tree);REQUIRE(stop.request_stop());
  CHECK(!executor.run_radius_spr_walk(jobs,2,report,e)&&report.started&&report.cancelled==2&&!report.failed&&!report.succeeded&&ap.matches(jobs[0].continuation)&&bp.matches(jobs[1].continuation)&&
    !jobs[0].report.attempted&&!jobs[1].report.attempted&&live(a.tree)==al&&live(b.tree)==bl&&!a.tree.trial_pending()&&!b.tree.trial_pending()&&!a.score.current()&&!b.score.current()&&frozen.unchanged(source));
}
larch3::workspace_options settings(bool inner){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.aggregate_bytes=512*mib;o.max_nodes=128;o.max_edges=512;
  o.controller_bytes=16*mib;o.working_bytes=o.score_bytes=o.seed_bytes=8*mib;o.merge_bytes=32*mib;o.output_bytes=16*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;
  if(inner)o.radius_scoring=mode::affected_ancestors;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,input,e)&&w.begin_merger("builder",input,h,r,e)&&w.drop_graph(input,e);}
void budget(const larch3::resident_spr_budget& b,uint64_t limit,bool used){CHECK(b.limit_bytes==limit&&!b.current_bytes);
  if(used)CHECK(b.allocations&&b.peak_bytes&&b.scratch_peak_bytes);else CHECK(!b.allocations&&!b.peak_bytes&&!b.scratch_peak_bytes&&!b.tracked_copy_bytes);}
void resident_phases(const char* path,bool inner,bool fanout,bool enough){auto o=settings(inner);if(!inner&&!fanout)o.score_bytes=0;
  // MAIN64+MERGE32+SOURCE16+CTRL16+COUNT2*(WORK8+ASSIGNED16+[SCORE8]).
  const auto exact=uint64_t(inner||fanout?192:176)*mib;o.aggregate_bytes=exact-uint64_t(!enough);memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));const auto before=observe(main);const auto held=w.reserved_bytes();larch3::resident_merger_walk_fanout_report r{};
    r.common.operation={2,8,1,2718,0,0};r.fanout.operation={2,8,2};r.fanout.operation.scoring=fanout?mode::affected_ancestors:mode::full_tree;
    CHECK(w.walk_merger_fanout(h,1979,12,2,r.common.operation,r.fanout.operation,r,e)==enough&&r.common.reserved_bytes==exact&&w.reserved_bytes()==held&&!w.object_count());
    if(!enough)CHECK(!r.common.attempted&&!r.common.initial.attempted&&!r.fanout.attempted&&e.code==errc::resource_limit&&same(before,observe(main)));
    else{CHECK(r.common.completed&&r.fanout.completed&&r.common.baseline_added==2&&r.common.endpoint_added==2&&r.common.status.phase==larch3::merger_phase::ready);
      for(unsigned i=0;i<2;++i){const auto& walk=r.common.phase.jobs[i];const auto& tail=r.fanout.jobs[i];CHECK(walk.search.last.scan.index.prepared==inner&&tail.search.index.prepared==fanout);
        budget(walk.scoring_budget,inner&&!fanout?8*mib:0,inner&&!fanout);budget(tail.scoring_budget,fanout?8*mib:0,fanout);CHECK(!r.common.assigned[i].current_bytes&&!r.common.working[i].current_bytes);}}
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
  }CHECK(!main.current());}
void resident_failure(const char* path,unsigned kind){auto o=settings(true);if(kind==0)o.score_bytes=1;if(kind==2)o.radius_scoring=mode(255);ogi::stop_source stop{};o.cancellation=stop.get_token();
  memory_budget main{64*mib},scratch{8*mib};error e{};{larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));if(kind==1)REQUIRE(stop.request_stop());
    const auto before=observe(main);const auto held=w.reserved_bytes();larch3::resident_merger_walk_report r{};CHECK(!w.walk_merger(h,1979,12,2,{2,8,1,2718,0,0},r,e)&&!r.completed&&!r.endpoint_added&&w.reserved_bytes()==held&&!w.object_count());
    if(kind){CHECK(!r.attempted&&!r.initial.attempted&&!r.baseline_added&&same(before,observe(main))&&r.cancelled==bool(kind==1));if(kind==2)CHECK(e.code==errc::invalid_graph);}
    else{CHECK(e.code==errc::resource_limit&&r.attempted&&r.baseline_added==2&&r.phase.search.failed==2&&r.merge.graphs_added==3&&r.status.phase==larch3::merger_phase::ready);
      for(unsigned i=0;i<2;++i){budget(r.phase.jobs[i].scoring_budget,1,false);CHECK(!r.phase.jobs[i].search.last.scan.index.prepared&&!r.phase.jobs[i].search.accepted_steps);}
      larch3::object_handle result{};larch3::resident_merger_prepared_publish_report p{};REQUIRE(w.publish_merger_prepared("prefix",h,result,p,e));larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
      const auto* g=w.graph_view(result,e);REQUIRE(g);CHECK(g->memory->limit()==16*mib&&validate_semantics(*g,{.memory=&scratch},e));REQUIRE(w.drop_graph(result,e));}
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){native_prefix(storage_backend::chain);native_prefix(storage_backend::cdra);joined_guards(false);joined_guards(true);
  char directory[]="/tmp/ogi-walk-index-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget source{16*mib},writer{8*mib};graph g{};error e{};if(!radius_test::fixture(g,{.memory=&source},e)||!save_native(g,path,writer,e))return 1;}
  for(unsigned inner=0;inner<2;++inner)for(unsigned fanout=0;fanout<2;++fanout)resident_phases(path,inner,fanout,true);resident_phases(path,true,true,false);
  for(unsigned kind=0;kind<3;++kind)resident_failure(path,kind);CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("walk index guards pass: per-step cleanup/known prefix/RNG, enum and batch alias preflight, shared-source CURRENT+ALL LIMIT exact/minus1, joins/reuse/cancel, phase-specific SCORE OR once and source-free retained prefix");return failures?1:0;}
