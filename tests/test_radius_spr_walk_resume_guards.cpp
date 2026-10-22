#include "radius_spr_walk_fixture.hpp"
#include <ogi_phylo/radius_spr_walk.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace fc = final_context_test;
namespace wt = radius_walk_test;
namespace {
int failures{};
void check(bool good, int line) {
  if (!good) { fprintf(stderr,"walk resume guard assertion at %d\n",line); ++failures; }
}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
struct ledger { uint64_t current,peak,allocations,copies,scratch,scratch_peak; };
ledger observe(const memory_budget& m) {
  return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};
}
bool same(ledger a, ledger b) {
  return a.current==b.current && a.peak==b.peak && a.allocations==b.allocations &&
    a.copies==b.copies && a.scratch==b.scratch && a.scratch_peak==b.scratch_peak;
}
bool same(const radius_spr_walk_continuation& a,const radius_spr_walk_continuation& b) {
  return a.enabled==b.enabled && a.initialized==b.initialized && a.score_known==b.score_known &&
    a.owner==b.owner && a.source==b.source && a.id==b.id && a.move_seed==b.move_seed &&
    a.worsening_budget==b.worsening_budget && a.rng_state==b.rng_state &&
    a.worsening_spent==b.worsening_spent && a.score==b.score && a.ua_score==b.ua_score;
}
uint64_t live_signature(const working_tree& tree) {
  uint64_t h=1469598103934665603ULL;
  const auto add=[&](uint64_t value) { h=(h^value)*1099511628211ULL; };
  add(tree.live_node_count()); add(tree.live_edge_count());
  // Inactive trial history may grow on failure; every ACTIVE identity, link,
  // cached genome and weight must stay at the last committed topology.
  for (uint64_t n=0;n<tree.node_slots();++n) {
    const auto& v=tree.node_at(n); if (!v.active) continue;
    add(n); add(v.source_node); add(v.parent_edge); add(v.first_child); add(v.last_child);
    add(v.child_count); add(v.genome.id); add(v.genome.count); add(uint64_t(v.kind));
  }
  for (uint64_t e=0;e<tree.edge_slots();++e) {
    const auto& v=tree.edge_at(e); if (!v.active) continue;
    add(e); add(v.parent); add(v.child); add(v.previous); add(v.next); add(fc::bits(v.weight));
  }
  return h;
}
struct fixture {
  memory_budget source_memory{32*wt::mib},work{32*wt::mib},score{16*wt::mib};
  graph source{}; working_tree tree{};
  radius_spr_candidate candidates[64]{}; radius_spr_walk_step steps[3]{};
  radius_spr_walk_job job{};
  bool initialize(storage_backend storage,uint64_t id=12) {
    fc::model m{}; m.nodes=10;
    for (unsigned n=1;n<10;++n) m.state[n][1]=1;
    constexpr unsigned c_nodes[]{3,7,8,9};
    for (unsigned n:c_nodes) m.state[n][0]=1;
    constexpr uint8_t names[]{'a','b','e','c','d','f'};
    for (unsigned i=0;i<6;++i) m.name[4+i]=names[i];
    fc::add(m,0,1,0,-0.0f); fc::add(m,1,2,0,3); fc::add(m,1,3,1,4);
    for (unsigned i=0;i<3;++i) { fc::add(m,2,4+i,i,float(5+i)); fc::add(m,3,7+i,i,float(8+i)); }
    error err{};
    load_options input{.memory=&source_memory,.storage=storage,.genomes=genome_mode::shared,
                       .workers=1,.max_nodes=160,.max_edges=640};
    if (!fc::emit(m,source,input,err)) return false;
    input.memory=&work; if (!tree.initialize(source,input,err,{512})) return false;
    input.memory=&score;
    job={.id=id,.working=&tree,.memory=&score,.options=input,.algorithm={2,8,1000000},
         .operation={3,64,1,2718,1,1},.candidates=candidates,.candidate_capacity=64,
         .steps=steps,.step_capacity=3};
    job.continuation.enabled=true; return true;
  }
};
bool paid_first(fixture& f) {
  const bool ran=run_radius_spr_walk(f.job); CHECK(ran); if (!ran) return false;
  const auto& r=f.job.report; const auto& p=f.job.continuation;
  const bool good=r.accepted_steps==1 && r.worsening_commits==1 && r.worsening_spent==1 &&
    r.trajectory_spent_before==0 && r.trajectory_spent_after==1 && r.score_known && r.score==3 && r.ua_score==1 &&
    r.rng_draws==1 && r.final_rng_state==5102300842184318010ULL &&
    p.initialized && p.score_known && p.owner==&f.tree && p.source==&f.source && p.id==12 &&
    p.move_seed==2718 && p.worsening_budget==1 && p.worsening_spent==1 && p.rng_state==r.final_rng_state &&
    p.score==3 && p.ua_score==1 && !f.tree.trial_pending() && !f.score.current();
  CHECK(good); return good;
}
void direct_cancellation_and_failures(storage_backend storage) {
  fixture f{}; REQUIRE(f.initialize(storage)); fitch_test::frozen frozen{f.source};
  // Direct entry has accepted preflight: even the FIRST prestop binds its seed,
  // unlike cancellation of an executor job BEFORE its kernel ever starts.
  ogi::stop_source stop{}; REQUIRE(stop.request_stop());
  const auto source=observe(f.source_memory),work=observe(f.work),score=observe(f.score);
  const auto original=live_signature(f.tree);
  CHECK(!run_radius_spr_walk(f.job,stop.get_token()) && f.job.status==sampling_job_status::cancelled &&
    f.job.continuation.initialized && !f.job.continuation.score_known && f.job.continuation.rng_state==wt::keyed(2718,12) &&
    !f.job.continuation.worsening_spent && !f.job.report.query_count && !f.job.report.rng_draws &&
    same(source,observe(f.source_memory)) && same(work,observe(f.work)) && same(score,observe(f.score)) &&
    original==live_signature(f.tree));
  f.job.status=sampling_job_status::pending; REQUIRE(paid_first(f));
  const auto progress=f.job.continuation; const auto live=live_signature(f.tree);
  f.job.status=sampling_job_status::pending;
  CHECK(!run_radius_spr_walk(f.job,stop.get_token()) && same(progress,f.job.continuation) &&
    f.job.report.score_known && f.job.report.initial_score==3 && f.job.report.score==3 && f.job.report.ua_score==1 &&
    f.job.report.trajectory_spent_before==1 && f.job.report.trajectory_spent_after==1 &&
    !f.job.report.query_count && !f.job.report.rng_draws && !f.job.report.worsening_spent && live==live_signature(f.tree));
  // A later INCOMPLETE scan cannot choose/draw/replay or lose the old endpoint.
  f.job.status=sampling_job_status::pending; f.job.operation.pair_cap=1;
  CHECK(!run_radius_spr_walk(f.job) && f.job.status==sampling_job_status::failed && same(progress,f.job.continuation) &&
    f.job.report.score_known && f.job.report.score==3 && f.job.report.ua_score==1 && f.job.report.last.scan.incomplete &&
    !f.job.report.rng_draws && !f.job.report.accepted_steps && !f.job.report.worsening_spent &&
    f.job.report.trajectory_spent_before==1 && f.job.report.trajectory_spent_after==1 && live==live_signature(f.tree) &&
    !f.tree.trial_pending() && !f.score.current());
  // Score scratch is not the bound trajectory identity. Exhaust it on a later
  // baseline query; no new score is known, but the CARRIED exact score stays.
  memory_budget tiny{1}; f.job.status=sampling_job_status::pending; f.job.operation.pair_cap=64;
  f.job.memory=f.job.options.memory=&tiny;
  CHECK(!run_radius_spr_walk(f.job) && f.job.problem.code==errc::resource_limit && same(progress,f.job.continuation) &&
    f.job.report.score_known && f.job.report.initial_score==3 && f.job.report.score==3 && f.job.report.ua_score==1 &&
    f.job.report.query_count==1 && !f.job.report.rng_draws && !f.job.report.accepted_steps && !tiny.current() &&
    f.job.report.trajectory_spent_before==1 && f.job.report.trajectory_spent_after==1 && live==live_signature(f.tree) &&
    !f.tree.trial_pending());
  // Recovery keeps the fixed budget and actual RNG; a neutral commit costs0 in
  // THIS segment while trajectory spending remains1, not reset or refunded.
  f.job.status=sampling_job_status::pending; f.job.memory=f.job.options.memory=&f.score;
  CHECK(run_radius_spr_walk(f.job) && f.job.report.accepted_steps==1 && f.job.report.neutral_commits==1 &&
    !f.job.report.worsening_spent && f.job.report.trajectory_spent_before==1 && f.job.report.trajectory_spent_after==1 &&
    f.job.continuation.worsening_spent==1 && f.job.report.initial_rng_state==progress.rng_state &&
    f.job.report.final_rng_state==progress.rng_state+0x9e3779b97f4a7c15ULL && frozen.unchanged(f.source));
}
void direct_binding_guards() {
  fixture f{}; REQUIRE(f.initialize(storage_backend::chain) && paid_first(f));
  f.job.status=sampling_job_status::pending; const auto valid=f.job;
  const auto source=observe(f.source_memory),work=observe(f.work),score=observe(f.score);
  const auto live=live_signature(f.tree);
  for (unsigned variant=0;variant<7;++variant) {
    f.job=valid;
    // These intentionally bogus SAVED pointers must only be compared, NEVER
    // dereferenced. The actual working/source descriptors remain valid.
    if (variant==0) f.job.continuation.owner=reinterpret_cast<working_tree*>(uintptr_t{1});
    if (variant==1) f.job.continuation.source=reinterpret_cast<graph*>(uintptr_t{1});
    if (variant==2) ++f.job.id;
    if (variant==3) ++f.job.operation.move_seed;
    if (variant==4) ++f.job.operation.worsening_budget;
    if (variant==5) f.job.continuation.worsening_spent=2;
    if (variant==6) f.job.step_capacity=__SIZE_MAX__;
    const auto progress=f.job.continuation;
    uint8_t cb[sizeof f.candidates]{},sb[sizeof f.steps]{};
    memcpy(cb,f.candidates,sizeof cb); memcpy(sb,f.steps,sizeof sb);
    CHECK(!run_radius_spr_walk(f.job) && !f.job.report.attempted && same(progress,f.job.continuation) &&
      !memcmp(cb,f.candidates,sizeof cb) && !memcmp(sb,f.steps,sizeof sb) && live==live_signature(f.tree) &&
      same(source,observe(f.source_memory)) && same(work,observe(f.work)) && same(score,observe(f.score)));
  }
}
void batch_preflight_and_queued_cancel(storage_backend storage,uint32_t workers) {
  fixture a{},b{}; REQUIRE(a.initialize(storage,12) && b.initialize(storage,4));
  radius_spr_walk_job jobs[2]{a.job,b.job};
  memory_budget controller{16*wt::mib}; ogi::stop_source stop{}; error err{};
  sampling_executor executor{};
  REQUIRE(executor.initialize(2,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=uint64_t{1}<<30,
                                 .cancellation=stop.get_token()},err));
  sampling_spr_batch_metrics report{};
  REQUIRE(executor.run_radius_spr_walk(jobs,2,report,err));
  CHECK(report.succeeded==2 && !report.failed && report.workers_requested==workers && report.workers_used==(workers<2?workers:2) &&
    jobs[0].continuation.worsening_spent==1 && jobs[0].continuation.score==3 && jobs[0].continuation.ua_score==1 &&
    !jobs[1].continuation.worsening_spent && jobs[1].continuation.score==2 && jobs[1].continuation.ua_score==1);
  for (auto& j:jobs) j.status=sampling_job_status::pending;
  const radius_spr_walk_job valid[2]{jobs[0],jobs[1]};
  const auto as=observe(a.source_memory),aw=observe(a.work),am=observe(a.score),
    bs=observe(b.source_memory),bw=observe(b.work),bm=observe(b.score);
  const auto alive=live_signature(a.tree),blive=live_signature(b.tree);
  const auto unchanged=[&]() {
    return same(as,observe(a.source_memory)) && same(aw,observe(a.work)) && same(am,observe(a.score)) &&
      same(bs,observe(b.source_memory)) && same(bw,observe(b.work)) && same(bm,observe(b.score)) &&
      alive==live_signature(a.tree) && blive==live_signature(b.tree) && !a.tree.trial_pending() && !b.tree.trial_pending();
  };
  for (unsigned variant=0;variant<6;++variant) {
    jobs[0]=valid[0]; jobs[1]=valid[1];
    if (variant==0) jobs[1].candidates=reinterpret_cast<radius_spr_candidate*>(&jobs[0].continuation);
    if (variant==1) jobs[1].steps=reinterpret_cast<radius_spr_walk_step*>(&jobs[0].continuation);
    if (variant==2) jobs[1].memory=jobs[1].options.memory=jobs[0].memory;
    if (variant==3) ++jobs[1].operation.worsening_budget;
    if (variant==4) jobs[1].step_capacity=__SIZE_MAX__;
    if (variant==5) jobs[1].operation.max_steps=__UINT64_MAX__;
    uint8_t jb[sizeof jobs]{},ac[sizeof a.candidates]{},bc[sizeof b.candidates]{},ast[sizeof a.steps]{},bst[sizeof b.steps]{};
    memcpy(jb,jobs,sizeof jb); memcpy(ac,a.candidates,sizeof ac); memcpy(bc,b.candidates,sizeof bc);
    memcpy(ast,a.steps,sizeof ast); memcpy(bst,b.steps,sizeof bst);
    CHECK(!executor.run_radius_spr_walk(jobs,2,report,err) && !report.started && !memcmp(jb,jobs,sizeof jb) &&
      !memcmp(ac,a.candidates,sizeof ac) && !memcmp(bc,b.candidates,sizeof bc) &&
      !memcmp(ast,a.steps,sizeof ast) && !memcmp(bst,b.steps,sizeof bst) && unchanged());
  }
  jobs[0]=valid[0]; jobs[1]=valid[1]; uint64_t admission{},rejected{};
  uint8_t jb[sizeof jobs]{}; memcpy(jb,jobs,sizeof jb);
  REQUIRE(radius_spr_walk_detail::check_jobs(jobs,2,&controller,uint64_t{1}<<30,admission,err));
  CHECK(admission==controller.current()+a.source_memory.current()+b.source_memory.current()+
    a.work.limit()+a.score.limit()+b.work.limit()+b.score.limit() &&
    !radius_spr_walk_detail::check_jobs(jobs,2,&controller,admission-1,rejected,err) && !memcmp(jb,jobs,sizeof jb) && unchanged());
  // Stop is requested ONLY after executor initialization and a successful join.
  // The next joined admission cannot enter either native kernel or change its
  // embedded continuation/journals, although cancellation status/report changes.
  const auto ap=jobs[0].continuation,bp=jobs[1].continuation;
  uint8_t ac[sizeof a.candidates]{},bc[sizeof b.candidates]{},ast[sizeof a.steps]{},bst[sizeof b.steps]{};
  memcpy(ac,a.candidates,sizeof ac); memcpy(bc,b.candidates,sizeof bc);
  memcpy(ast,a.steps,sizeof ast); memcpy(bst,b.steps,sizeof bst);
  REQUIRE(stop.request_stop());
  CHECK(!executor.run_radius_spr_walk(jobs,2,report,err) && report.started && !report.succeeded && !report.failed && report.cancelled==2 &&
    same(ap,jobs[0].continuation) && same(bp,jobs[1].continuation) && !jobs[0].report.attempted && !jobs[1].report.attempted &&
    !memcmp(ac,a.candidates,sizeof ac) && !memcmp(bc,b.candidates,sizeof bc) &&
    !memcmp(ast,a.steps,sizeof ast) && !memcmp(bst,b.steps,sizeof bst) && unchanged());
}
} // namespace
int main() {
  direct_cancellation_and_failures(storage_backend::chain);
  direct_cancellation_and_failures(storage_backend::cdra);
  direct_binding_guards();
  batch_preflight_and_queued_cancel(storage_backend::chain,1);
  batch_preflight_and_queued_cancel(storage_backend::cdra,4);
  return failures?1:0;
}
