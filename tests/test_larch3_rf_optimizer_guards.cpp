#include "rf_sampling_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace rf = rf_sampling_test;
namespace fc = final_context_test;
namespace {
constexpr uint64_t mib = uint64_t{1} << 20;
using domain = tree_sampling_domain;
using policy = minimum_sampling_policy;
using chunk = larch3::resident_merger_auto_chunk_report;
using state = larch3::automatic_run_state;
using status = larch3::resident_merger_optimize_status_report;
int failures{};
void check(bool value, int line) {
  if (!value) { fprintf(stderr,"RF optimizer guard at %d\n",line); ++failures; }
}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
template<class T> struct saved {
  uint8_t bytes[sizeof(T)]{};
  explicit saved(const T& value) { memcpy(bytes,&value,sizeof value); }
  bool matches(const T& value) const { return !memcmp(bytes,&value,sizeof value); }
};
struct ledger { uint64_t current,peak,allocations,copies,scratch,scratch_peak; };
ledger observe(const memory_budget& m) {
  return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};
}
bool same(ledger a,ledger b) {
  return a.current==b.current && a.peak==b.peak && a.allocations==b.allocations &&
    a.copies==b.copies && a.scratch==b.scratch && a.scratch_peak==b.scratch_peak;
}
bool same_owner(const status& a,const status& b) {
  return a.current_revision==b.current_revision && a.status.nodes==b.status.nodes &&
    a.status.edges==b.status.edges && a.status.phase==b.status.phase;
}
larch3::workspace_options options() {
  larch3::workspace_options o{}; o.storage=storage_backend::cdra; o.workers=4; o.aggregate_bytes=512*mib;
  o.max_nodes=128; o.max_edges=512; o.merge_bytes=32*mib; o.output_bytes=o.controller_bytes=16*mib;
  o.working_bytes=o.score_bytes=o.seed_bytes=8*mib; o.max_search_nodes=64; o.max_search_leaves=8; o.tile_sites=2;
  return o;
}
larch3::automatic_run_options operation(domain d) {
  larch3::automatic_run_options p{}; p.total_iterations=3;
  auto& n=p.rounds; n.max_iterations=1; n.patience=10; n.sample_seed=1979;
  n.source_bytes=n.initial_tree_bytes=16*mib; n.sampling_domain=d;
  n.selection.switch_after=100; n.selection.min_leaves=2; n.selection.max_leaves=8;
  n.selection.selection_seed=1979; n.selection.radius=2; n.selection.pair_cap=64;
  n.radii.max_stages=1; n.radii.scoring.query_bytes=0; n.radii.scoring.delta_ceiling=-1;
  return p;
}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e) {
  larch3::object_handle input{}; larch3::resident_merger_begin_report begin{};
  return w.load("base",path,input,e) && w.begin_merger("builder",input,h,begin,e) && w.drop_graph(input,e);
}
void released(const chunk& r) {
  const auto& n=r.work.rounds; const auto& b=n.last.last;
  CHECK(!n.initial_source.current_bytes && !n.last.refresh_source.current_bytes && !b.common.controller.current_bytes &&
    !b.parallel.working.current_bytes && !b.parallel.scoring.current_bytes && !b.generation.scoring.current_bytes &&
    !b.verification.scoring.current_bytes && !r.work.objective.source.current_bytes && !r.work.objective.controller.current_bytes);
  for (unsigned i=0;i<4;++i) CHECK(!n.initial_trees[i].current_bytes && !b.common.extracted[i].current_bytes &&
    !b.common.working[i].current_bytes && !b.common.assigned[i].current_bytes &&
    !b.common.phase.jobs[i].scoring_budget.current_bytes && !b.query[i].current_bytes);
}
void observed(const chunk& r,uint64_t count,uint64_t first,bool zero=true) {
  const auto& n=r.work.rounds; const auto& initial=n.initial; const auto& t=n.iterations[0];
  const auto& prep=initial.rf_preparation; const auto expected=prep.optimal_sum;
  CHECK(r.admitted && r.completed && r.count==count && n.completed && n.count==count && n.completed_iterations==1 &&
    initial.complete && initial.count==count && prep.prepared && prep.source_nodes==initial.snapshot.nodes &&
    prep.source_edges==initial.snapshot.edges && prep.dp_nodes==initial.snapshot.nodes && prep.dp_edges==initial.snapshot.edges &&
    prep.budget_current_bytes==initial.sampling_controller_current_bytes && initial.sampling_source_current_bytes &&
    initial.sampling_controller_current_bytes && !initial.preparation.attempted && !initial.weight_preparation.attempted);
  CHECK(!zero || (!expected && prep.represented_trees==1));
  CHECK(prep.objective==(r.operation.rounds.sampling_domain==domain::maximum_rf_sum ?
    rf_sampling_objective::maximum_sum : rf_sampling_objective::minimum_sum));
  CHECK(initial.sampling.submitted==count && initial.sampling.succeeded==count &&
    initial.assignment.submitted==count && initial.assignment.succeeded==count);
  CHECK(r.after.objective_observed && r.after.observed_sampled_rf_sum==expected && r.after.best_sampled_rf_sum==expected &&
    n.objective_observed && n.observed_sampled_rf_sum==expected && n.best_sampled_rf_sum==expected &&
    t.objective_observed && t.observed_sampled_rf_sum==expected && t.best_sampled_rf_sum==expected && t.observed_rf_sample_id==first);
  CHECK(!r.after.best_observed_objective && !r.after.observed_sampled_edge_weight && !r.after.best_sampled_edge_weight &&
    !n.observed_pre_iteration_objective && !n.best_observed_objective && !n.observed_sampled_edge_weight && !n.best_sampled_edge_weight &&
    !t.observed_pre_iteration_objective && !t.best_observed_objective && !t.observed_sampled_edge_weight &&
    !t.best_sampled_edge_weight && !t.observed_weight_sample_id && !t.initial_minimum_trees && !t.initial_all_trees &&
    t.initial_count_scope==tree_count_scope::none && !t.initial_count_payload_bytes && !t.initial_count_nodes && !t.initial_count_edges);
  for (uint64_t i=0;i<count;++i) CHECK(initial.rows[i].active && initial.rows[i].id==first+i &&
    initial.rows[i].sampling.selected_rf_sum==expected && initial.rows[i].sample_validation.selected_rf_sum==expected);
  for (uint64_t i=count;i<4;++i) CHECK(!initial.rows[i].active && !n.initial_trees[i].allocations);
  released(r);
}

void cheap_rejections(const char* path,domain d) {
  memory_budget main{64*mib}; error e{};
  {
    larch3::workspace w{main,options()}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e));
    auto p=operation(d); chunk r{}; REQUIRE(w.begin_merger_automatic(h,12,p,r,e)); observed(r,1,12);
    status before{},after{}; REQUIRE(w.inspect_merger_automatic(h,before,e)); const saved owned{before.state};
    for (unsigned variant=0;variant<5;++variant) {
      auto bad=p; uint64_t count=1;
      if (variant==0) count=0;
      if (variant==1) count=5;
      if (variant==2) bad.drift.enabled=true;
      if (variant==3) bad.rounds.sampling_policy=policy(255);
      if (variant==4) bad.rounds.sampling_domain=domain(255);
      state fresh{}; const saved unchanged{fresh}; const auto memory=observe(main);
      CHECK(!w.collect_merger_auto_chunk(h,12,count,bad,fresh,r,e) && !r.admitted &&
        !r.work.rounds.initial.snapshot.attempted && !r.work.public_add_attempts && unchanged.matches(fresh) && same(memory,observe(main)));
      CHECK(e.code==(variant<2 ? errc::resource_limit : errc::invalid_graph));
      if (variant==2) CHECK(!strcmp(e.message,"RF automatic sampling requires disabled drift"));
      REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(owned.matches(after.state) && same_owner(before,after)); released(r);
    }
    auto bad=p; bad.drift.enabled=true; const auto memory=observe(main);
    CHECK(!w.begin_merger_automatic(h,12,bad,r,e) && !r.admitted && !r.work.rounds.initial.snapshot.attempted &&
      !strcmp(e.message,"RF automatic sampling requires disabled drift") && same(memory,observe(main)));
    REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(owned.matches(after.state) && same_owner(before,after));
  }
  CHECK(!main.current());
}
struct preparation { uint64_t peak,current,payload,count_payload; };
void boundary(const char* path,domain d,uint64_t count,bool enough,bool counted,preparation& out) {
  auto o=options();
  // MAIN64 + MERGE32 + CTRL16 + SOURCE16 + COUNT*(TREE16+EXTRACT16+WORK8+ASSIGNED16).
  const auto expected=(128+56*count)*mib; o.aggregate_bytes=expected-uint64_t(!enough);
  memory_budget main{64*mib}; error e{};
  {
    larch3::workspace w{main,o}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e)); auto p=operation(d);
    p.rounds.sampling_policy=counted ? policy::full_minimum_trees : policy::local_edges;
    const auto before=observe(main); const auto held=w.reserved_bytes(); state cursor{}; const saved unchanged{cursor}; chunk r{};
    CHECK(w.collect_merger_auto_chunk(h,12,count,p,cursor,r,e)==enough && r.work.reserved_bytes==expected &&
      r.work.rounds.reserved_bytes==expected && w.reserved_bytes()==held && !w.object_count());
    if (!enough) CHECK(e.code==errc::resource_limit && !strcmp(e.message,"automatic MAX phase LIMITs exceed aggregate capacity") &&
      !r.admitted && unchanged.matches(cursor) && !r.work.rounds.initial.snapshot.attempted &&
      !r.work.public_add_attempts && same(before,observe(main)));
    else {
      observed(r,count,12); const auto& n=r.work.rounds; const auto& prep=n.initial.rf_preparation;
      CHECK(cursor.count==count && cursor.progress.next_iteration==1 && cursor.progress.public_add_attempts==count &&
        n.baseline_added==count && !n.alternatives_added && prep.optimal_trees==uint64_t(counted) &&
        bool(prep.count_payload_bytes)==counted && prep.payload_bytes>=2*prep.source_nodes*sizeof(int64_t) &&
        prep.policy==p.rounds.sampling_policy && n.initial_source.limit_bytes==16*mib && main.current()==before.current);
      out={n.initial_source.peak_bytes,n.initial.sampling_source_current_bytes,prep.payload_bytes,prep.count_payload_bytes};
      const saved state_before{cursor}; const saved report_before{r}; auto& alias=*reinterpret_cast<error*>(&cursor);
      CHECK(!w.collect_merger_auto_chunk(h,12,count,p,cursor,r,alias) && state_before.matches(cursor) && report_before.matches(r));
    }
    released(r);
  }
  CHECK(!main.current());
}
void resume_and_revision(const char* path,const char* changed,domain d) {
  memory_budget main{64*mib},scratch{16*mib}; error e{};
  {
    larch3::workspace w{main,options()}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e));
    larch3::object_handle prior{}; larch3::resident_merger_prepared_publish_report published{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,published,e)); const auto* kept=w.graph_view(prior,e); REQUIRE(kept);
    fitch_test::frozen frozen{*kept}; auto p=operation(d); state cursor{}; chunk r{};
    REQUIRE(w.collect_merger_auto_chunk(h,12,2,p,cursor,r,e)); observed(r,2,12); const saved original{cursor};
    status before{},after{}; REQUIRE(w.inspect_merger_automatic(h,before,e));
    for (unsigned variant=0;variant<7;++variant) {
      auto bad=cursor; auto requested=p; uint64_t count=2;
      if (variant==0) count=4;
      if (variant==1) requested.rounds.sampling_domain=d==domain::minimum_rf_sum ? domain::maximum_rf_sum : domain::minimum_rf_sum;
      if (variant==2) requested.rounds.sampling_policy=policy::full_minimum_trees;
      if (variant==3) bad.progress.best_observed_objective=1;
      if (variant==4) bad.progress.observed_sampled_edge_weight=1;
      if (variant==5) bad.progress.best_sampled_edge_weight=1;
      if (variant==6) bad.progress.observed_sampled_rf_sum=d==domain::minimum_rf_sum ? -1 : 1;
      const saved unchanged{bad}; const auto memory=observe(main);
      CHECK(!w.collect_merger_auto_chunk(h,12,count,requested,bad,r,e) && e.code==errc::invalid_graph && !r.admitted &&
        !r.work.rounds.initial.snapshot.attempted && !r.work.public_add_attempts && unchanged.matches(bad) &&
        original.matches(cursor) && same(memory,observe(main)) && frozen.unchanged(*kept));
      if (variant>=3) CHECK(!strcmp(e.message,"automatic run RF observations are inconsistent with their saved objective"));
      REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(same_owner(before,after)); released(r);
    }
    // Alias operation into the preceding report; it is copied before reset.
    r.operation=p; REQUIRE(w.collect_merger_auto_chunk(h,12,2,r.operation,cursor,r,e)); observed(r,2,14);
    CHECK(r.first_iteration==1 && cursor.progress.next_iteration==2 && cursor.progress.public_add_attempts==4 && cursor.progress.idle_iterations==1);
    const auto revision=cursor.progress.mutation_revision;
    larch3::object_handle other{}; larch3::resident_merger_add_report added{};
    REQUIRE(w.load("changed",changed,other,e) && w.add_merger(h,other,added,e) && w.drop_graph(other,e));
    REQUIRE(w.inspect_merger_automatic(h,before,e)); CHECK(before.current_revision>revision);
    const saved stale{cursor}; const auto memory=observe(main);
    CHECK(!w.collect_merger_auto_chunk(h,12,2,p,cursor,r,e) && e.code==errc::invalid_graph && !r.admitted &&
      !strcmp(e.message,"retained merger mutated outside this automatic run") && stale.matches(cursor) &&
      same(memory,observe(main)) && frozen.unchanged(*kept)); released(r);
    cursor={}; REQUIRE(w.collect_merger_auto_chunk(h,12,2,p,cursor,r,e)); observed(r,2,12,false);
    CHECK(r.work.rounds.initial.rf_preparation.represented_trees==2 && r.after.observed_sampled_rf_sum==2 && cursor.progress.next_iteration==1);
    larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(h,retired,e));
    larch3::merger_handle fresh{}; REQUIRE(open(w,path,fresh,e));
    CHECK(fresh.owner==h.owner && fresh.generation!=h.generation); const saved old_binding{cursor}; const auto retired_memory=observe(main);
    CHECK(!w.collect_merger_auto_chunk(fresh,12,2,p,cursor,r,e) && e.code==errc::invalid_graph && !r.admitted &&
      old_binding.matches(cursor) && same(retired_memory,observe(main)) && frozen.unchanged(*kept)); released(r);
    cursor={}; REQUIRE(w.collect_merger_auto_chunk(fresh,12,2,p,cursor,r,e)); observed(r,2,12);
    CHECK(frozen.unchanged(*kept) && validate_semantics(*kept,{.memory=&scratch},e) && validate_semantics_dense(*kept,{.memory=&scratch},e));
    REQUIRE(w.drop_graph(prior,e));
  }
  CHECK(!main.current() && !scratch.current());
}
void quota_stages_and_retry(const char* path,domain d,bool tree_quota) {
  memory_budget main{64*mib}; error e{};
  {
    larch3::workspace w{main,options()}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e)); auto p=operation(d);
    if (tree_quota) p.rounds.initial_tree_bytes=1; else p.rounds.source_bytes=1;
    const auto current=main.current(),held=w.reserved_bytes(); chunk r{};
    CHECK(!w.begin_merger_automatic(h,12,p,r,e) && e.code==errc::resource_limit && r.admitted && !r.completed);
    status s{}; REQUIRE(w.inspect_merger_automatic(h,s,e)); const auto& n=r.work.rounds;
    CHECK(s.initialized && s.ready && s.usable && !s.stale && s.state.progress.terminal && s.state.progress.failed &&
      s.state.progress.attempted_iterations==1 && !s.state.progress.completed_iterations && !s.state.progress.next_iteration &&
      !s.state.progress.objective_observed && !r.work.public_add_attempts && main.current()==current && w.reserved_bytes()==held);
    CHECK(n.initial.snapshot.attempted && n.initial.snapshot.complete==tree_quota && n.initial.rf_preparation.prepared==tree_quota);
    if (tree_quota) CHECK(n.initial.sampling.succeeded==1 && n.initial.rows[0].temporary_initialized && n.initial.assignment.failed==1);
    else CHECK(!n.initial.rf_preparation.attempted && !n.initial.sampling.submitted && !n.initial.assignment.submitted);
    released(r); p=operation(d); REQUIRE(w.begin_merger_automatic(h,12,p,r,e)); observed(r,1,12);
    REQUIRE(w.inspect_merger_automatic(h,s,e)); CHECK(!s.state.progress.failed && !s.state.progress.terminal && s.state.progress.next_iteration==1);
  }
  CHECK(!main.current());
}
void durable_prefix(const char* path,domain d) {
  memory_budget main{64*mib},scratch{16*mib}; error e{};
  {
    larch3::workspace w{main,options()}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e));
    larch3::object_handle prior{}; larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e)); const auto* kept=w.graph_view(prior,e); REQUIRE(kept); fitch_test::frozen frozen{*kept};
    auto p=operation(d); p.rounds.radii.max_stages=2; p.rounds.radii.refresh_whole=true; p.rounds.radii.refresh_seed=1979;
    p.rounds.radii.refresh_source_bytes=1; p.rounds.radii.scoring.delta_ceiling=0; p.rounds.radii.scoring.all_scored=true;
    state cursor{}; chunk r{}; const auto current=main.current(),held=w.reserved_bytes();
    CHECK(!w.collect_merger_auto_chunk(h,12,2,p,cursor,r,e) && e.code==errc::resource_limit && r.admitted && !r.completed &&
      cursor.progress.terminal && cursor.progress.failed && !cursor.progress.next_iteration &&
      cursor.progress.attempted_iterations==1 && !cursor.progress.completed_iterations && !cursor.progress.objective_observed);
    const auto& n=r.work.rounds;
    CHECK(n.initial.complete && n.initial.count==2 && n.initial.rf_preparation.prepared && !n.initial.rf_preparation.optimal_sum &&
      !n.initial.preparation.attempted && !n.initial.weight_preparation.attempted && n.baseline_added==2 && n.alternatives_added==2 &&
      r.work.public_add_attempts==4 && cursor.progress.public_add_attempts==4 && n.last.stages[0].negative &&
      n.last.last_refresh.snapshot.attempted && !n.last.last_refresh.snapshot.complete && !n.last.last_refresh.rf_preparation.attempted &&
      !n.iterations[0].objective_observed && !n.initial.rows[0].sampling.selected_rf_sum && !n.initial.rows[1].sampling.selected_rf_sum &&
      main.current()==current && w.reserved_bytes()==held && frozen.unchanged(*kept)); released(r);
    const saved terminal{cursor}; const auto memory=observe(main);
    CHECK(!w.collect_merger_auto_chunk(h,12,2,p,cursor,r,e) && e.code==errc::invalid_graph && !r.admitted &&
      terminal.matches(cursor) && same(memory,observe(main)) && frozen.unchanged(*kept)); released(r);
    cursor={}; p=operation(d); REQUIRE(w.collect_merger_auto_chunk(h,12,2,p,cursor,r,e)); observed(r,2,12,false);
    CHECK(cursor.progress.next_iteration==1 && !cursor.progress.failed && frozen.unchanged(*kept));
    larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(h,retired,e));
    CHECK(frozen.unchanged(*kept) && validate_semantics(*kept,{.memory=&scratch},e) && validate_semantics_dense(*kept,{.memory=&scratch},e));
    REQUIRE(w.drop_graph(prior,e));
  }
  CHECK(!main.current() && !scratch.current());
}
void unary_stage(const char* path,domain d) {
  memory_budget main{64*mib}; error e{};
  {
    larch3::workspace w{main,options()}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e));
    auto p=operation(d); state cursor{}; chunk r{}; const auto current=main.current(),held=w.reserved_bytes();
    CHECK(!w.collect_merger_auto_chunk(h,12,1,p,cursor,r,e) && e.code==errc::unsupported && r.admitted && !r.completed &&
      cursor.progress.failed && cursor.progress.terminal && !cursor.progress.objective_observed && !cursor.progress.public_add_attempts);
    const auto& n=r.work.rounds;
    CHECK(n.initial.snapshot.complete && n.initial.rf_preparation.prepared && n.initial.rf_preparation.represented_trees==1 &&
      n.initial.rf_preparation.optimal_sum==-12 && n.initial.sampling.succeeded==1 && n.initial.rows[0].sampling.selected_rf_sum==-12 &&
      !n.initial.rows[0].temporary_initialized && !n.initial.assignment.submitted && !n.initial.complete &&
      !n.initial.preparation.attempted && !n.initial.weight_preparation.attempted && !n.iterations[0].collector_entered &&
      main.current()==current && w.reserved_bytes()==held);
    CHECK(strstr(e.message,"unary")!=nullptr); released(r);
  }
  CHECK(!main.current());
}
void cancellation(const char* path,domain d) {
  auto o=options(); ogi::stop_source stop{}; o.cancellation=stop.get_token(); memory_budget main{64*mib}; error e{};
  {
    larch3::workspace w{main,o}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e)); auto p=operation(d); chunk r{};
    REQUIRE(w.begin_merger_automatic(h,12,p,r,e)); observed(r,1,12);
    status before{},after{}; REQUIRE(w.inspect_merger_automatic(h,before,e)); const saved prior{before.state}; const auto memory=observe(main);
    REQUIRE(stop.request_stop());
    CHECK(!w.step_merger_automatic(h,1,r,e) && !r.admitted && r.cancelled && !r.work.rounds.initial.snapshot.attempted &&
      !r.work.public_add_attempts && same(memory,observe(main)));
    REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(prior.matches(after.state) && same_owner(before,after)); released(r);
    state fresh{}; const saved empty{fresh};
    CHECK(!w.collect_merger_auto_chunk(h,12,4,p,fresh,r,e) && !r.admitted && r.cancelled && empty.matches(fresh) && same(memory,observe(main)));
    released(r);
  }
  CHECK(!main.current());
}
fc::model simple(bool crossed=false) {
  fc::model m{}; m.nodes=6; m.name[3]=crossed ? 'b' : 'c'; m.name[4]='a'; m.name[5]=crossed ? 'c' : 'b';
  fc::add(m,0,1,0,-.5f); fc::add(m,1,2,0,0); fc::add(m,1,3,1,0); fc::add(m,2,4,0,0); fc::add(m,2,5,1,0);
  return m;
}
fc::model improving() {
  const auto source=weighted_refresh_test::initial(); fc::model m{}; m.nodes=source.tree.count;
  for (uint64_t n=0;n<m.nodes;++n) { m.name[n]=source.names[n]; for (unsigned p=0;p<3;++p) m.state[n][p]=uint8_t(source.tree.nodes[n].bases[p]); }
  // This mature strict R2 winner reaches refresh after both durable imports.
  for (uint64_t n=0;n<m.nodes;++n) for (uint64_t c=0;c<source.tree.nodes[n].degree;++c)
    fc::add(m,n,source.tree.nodes[n].children[c],c,n ? 0.0f : -.5f);
  return m;
}
fc::model resident_unary() {
  auto m=rf::unary();
  // Distinct genomes preserve both unary nodes through canonical merge;
  // the three repeated singleton occurrences still give C3/T1 and RF -12.
  m.state[1][0]=1; m.state[2][0]=2;
  return m;
}
} // namespace

int main() {
  char directory[]="/tmp/ogi-rf-optimizer-guards-XXXXXX"; if (!mkdtemp(directory)) return 1; char paths[4][512]{};
  for (unsigned i=0;i<4;++i) {
    snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);
    memory_budget source{16*mib},writer{8*mib}; graph g{}; error e{};
    const auto model=i==3 ? resident_unary() : i==2 ? improving() : simple(i==1);
    if (!fc::emit(model,g,{.memory=&source},e) || !save_native(g,paths[i],writer,e)) return 1;
  }
  const domain domains[]{domain::minimum_rf_sum,domain::maximum_rf_sum};
  for (auto d:domains) {
    cheap_rejections(paths[0],d); preparation two{},four{},unused{};
    boundary(paths[0],d,2,false,true,unused); boundary(paths[0],d,2,true,true,two);
    boundary(paths[0],d,4,false,true,unused); boundary(paths[0],d,4,true,true,four);
    CHECK(two.peak && two.peak==four.peak && two.current==four.current && two.payload==four.payload && two.count_payload==four.count_payload);
    boundary(paths[0],d,1,true,false,unused); resume_and_revision(paths[0],paths[1],d);
    quota_stages_and_retry(paths[0],d,false); quota_stages_and_retry(paths[0],d,true);
    durable_prefix(paths[2],d); unary_stage(paths[3],d); cancellation(paths[0],d);
  }
  for (const auto* path:paths) CHECK(!unlink(path)); CHECK(!rmdir(directory));
  if (!failures) puts("RF optimizer guards passed: min/max policy and drift fences, one-plan exact budgets, quota and unary stages, durable prefix/reset, stale resume, cancellation and retired-source payloads");
  return failures ? 1 : 0;
}
