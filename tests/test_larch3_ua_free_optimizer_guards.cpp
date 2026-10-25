#include "weighted_refresh_fixture.hpp"
#include <signal.h>
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace fc = final_context_test;
namespace {
constexpr uint64_t mib = uint64_t{1} << 20;
using domain = tree_sampling_domain;
using policy = minimum_sampling_policy;
using root_policy = mutation_record_root_policy;
using chunk = larch3::resident_merger_auto_chunk_report;
using state = larch3::automatic_run_state;
using status = larch3::resident_merger_optimize_status_report;
int failures{};
void check(bool value, int line) {
  if (!value) { fprintf(stderr,"UA-free optimizer guard at %d\n",line); ++failures; }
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
larch3::automatic_run_options operation() {
  larch3::automatic_run_options p{}; p.total_iterations=3;
  auto& n=p.rounds; n.max_iterations=1; n.patience=10; n.sample_seed=1979;
  n.source_bytes=n.initial_tree_bytes=16*mib; n.sampling_domain=domain::minimum_records; n.root_policy=root_policy::exclude_ua;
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
void observed(const chunk& r,uint64_t count,uint64_t first,bool single=true) {
  const auto& n=r.work.rounds; const auto& initial=n.initial; const auto& prep=initial.preparation;
  CHECK(r.admitted && r.completed && r.count==count && n.completed && n.count==count && n.completed_iterations==1 &&
    initial.complete && prep.prepared && prep.root_policy==root_policy::exclude_ua && !prep.minimum_mutations &&
    prep.minimum_mutations_including_ua==1 && prep.dp_nodes==initial.snapshot.nodes && prep.dp_edges==initial.snapshot.edges &&
    !initial.weight_preparation.attempted && !initial.rf_preparation.attempted && r.operation.rounds.root_policy==root_policy::exclude_ua);
  CHECK(r.after.objective_observed && !r.after.best_observed_objective && n.objective_observed &&
    !n.observed_pre_iteration_objective && !n.best_observed_objective && !r.after.observed_sampled_edge_weight &&
    !r.after.best_sampled_edge_weight && !r.after.observed_sampled_rf_sum && !r.after.best_sampled_rf_sum);
  CHECK(initial.sampling.succeeded==count && initial.assignment.succeeded==count);
  if (prep.policy==policy::full_minimum_trees) CHECK(prep.minimum_trees && (!single || prep.minimum_trees==1) && prep.count_payload_bytes);
  else CHECK(!prep.minimum_trees && !prep.count_payload_bytes);
  for (uint64_t i=0;i<count;++i) CHECK(initial.rows[i].active && initial.rows[i].id==first+i && initial.rows[i].sampling.selected_mutations==1 &&
    initial.rows[i].score==1 && initial.rows[i].ua_score==1);
  released(r);
}
void cheap_rejections(const char* path) {
  memory_budget main{64*mib}; error e{};
  {
    larch3::workspace w{main,options()}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e)); auto p=operation(); chunk r{};
    REQUIRE(w.begin_merger_automatic(h,12,p,r,e)); observed(r,1,12); status before{},after{}; REQUIRE(w.inspect_merger_automatic(h,before,e));
    const saved owned{before.state}; const domain bad_domains[]{domain::all_local,domain::all_uniform,domain::minimum_edge_weight,domain::minimum_rf_sum,domain::maximum_rf_sum};
    for (unsigned variant=0;variant<7;++variant) {
      auto bad=p; if (variant==0) bad.rounds.root_policy=root_policy(255); else if (variant==1) bad.rounds.sampling_policy=policy(255); else bad.rounds.sampling_domain=bad_domains[variant-2];
      state fresh{}; const saved unchanged{fresh}; const auto memory=observe(main);
      CHECK(!w.collect_merger_auto_chunk(h,12,1,bad,fresh,r,e) && e.code==errc::invalid_graph && !r.admitted &&
        !r.work.rounds.initial.snapshot.attempted && !r.work.public_add_attempts && unchanged.matches(fresh) && same(memory,observe(main)));
      if (!variant) CHECK(!strcmp(e.message,"invalid automatic mutation-record root policy"));
      if (variant>=2) CHECK(!strcmp(e.message,"exclude-UA automatic sampling requires minimum_records"));
      REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(owned.matches(after.state) && same_owner(before,after)); released(r);
    }
  }
  CHECK(!main.current());
}
void run_binding_and_stale(const char* path,const char* changed,policy counting) {
  memory_budget main{64*mib},scratch{16*mib}; error e{};
  {
    larch3::workspace w{main,options()}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e)); auto p=operation(); p.rounds.sampling_policy=counting;
    larch3::object_handle prior{}; larch3::resident_merger_prepared_publish_report pub{}; REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));
    const auto* kept=w.graph_view(prior,e); REQUIRE(kept); fitch_test::frozen frozen{*kept}; state cursor{}; chunk r{};
    REQUIRE(w.collect_merger_auto_chunk(h,12,2,p,cursor,r,e)); observed(r,2,12); const saved original{cursor};
    for (unsigned variant=0;variant<2;++variant) {
      auto bad=cursor; auto requested=p;
      if (variant) bad.operation.rounds.root_policy=root_policy::include_ua; else requested.rounds.root_policy=root_policy::include_ua;
      const saved unchanged{bad}; const auto memory=observe(main);
      CHECK(!w.collect_merger_auto_chunk(h,12,2,requested,bad,r,e) && e.code==errc::invalid_graph && !r.admitted &&
        !r.work.rounds.initial.snapshot.attempted && unchanged.matches(bad) && original.matches(cursor) && same(memory,observe(main)) && frozen.unchanged(*kept));
      CHECK(!strcmp(e.message,"automatic run binding or fixed configuration changed; reset state to begin anew")); released(r);
    }
    r.operation=p; REQUIRE(w.collect_merger_auto_chunk(h,12,2,r.operation,cursor,r,e)); observed(r,2,14);
    CHECK(cursor.progress.next_iteration==2 && cursor.progress.idle_iterations==1 && cursor.progress.public_add_attempts==4);
    larch3::object_handle other{}; larch3::resident_merger_add_report added{};
    REQUIRE(w.load("changed",changed,other,e) && w.add_merger(h,other,added,e) && w.drop_graph(other,e));
    const saved stale{cursor}; const auto memory=observe(main);
    CHECK(!w.collect_merger_auto_chunk(h,12,2,p,cursor,r,e) && !r.admitted && e.code==errc::invalid_graph &&
      stale.matches(cursor) && same(memory,observe(main)) && frozen.unchanged(*kept)); released(r);
    cursor={}; REQUIRE(w.collect_merger_auto_chunk(h,12,2,p,cursor,r,e)); observed(r,2,12,false);
    larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(h,retired,e)); larch3::merger_handle fresh{}; REQUIRE(open(w,path,fresh,e));
    CHECK(fresh.owner==h.owner && fresh.generation!=h.generation); const saved old_binding{cursor}; const auto held=observe(main);
    CHECK(!w.collect_merger_auto_chunk(fresh,12,2,p,cursor,r,e) && !r.admitted && old_binding.matches(cursor) && same(held,observe(main)) && frozen.unchanged(*kept));
    cursor={}; REQUIRE(w.collect_merger_auto_chunk(fresh,12,2,p,cursor,r,e)); observed(r,2,12);
    CHECK(frozen.unchanged(*kept) && validate_semantics(*kept,{.memory=&scratch},e) && validate_semantics_dense(*kept,{.memory=&scratch},e)); REQUIRE(w.drop_graph(prior,e));
  }
  CHECK(!main.current() && !scratch.current());
}
struct preparation { uint64_t peak,current,payload,count_payload; };
void boundary(const char* path,uint64_t count,bool enough,bool counted,preparation& out) {
  auto o=options();
  // MAIN64 + MERGE32 + CTRL16 + SOURCE16 + COUNT*(TREE16+EXTRACT16+WORK8+ASSIGNED16).
  const auto expected=(128+56*count)*mib; o.aggregate_bytes=expected-uint64_t(!enough);
  memory_budget main{64*mib}; error e{};
  {
    larch3::workspace w{main,o}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e)); auto p=operation();
    p.rounds.sampling_policy=counted ? policy::full_minimum_trees : policy::local_edges;
    const auto before=observe(main); const auto held=w.reserved_bytes(); state cursor{}; const saved unchanged{cursor}; chunk r{};
    CHECK(w.collect_merger_auto_chunk(h,12,count,p,cursor,r,e)==enough && r.work.reserved_bytes==expected &&
      r.work.rounds.reserved_bytes==expected && w.reserved_bytes()==held && !w.object_count());
    if (!enough) CHECK(e.code==errc::resource_limit && !strcmp(e.message,"automatic MAX phase LIMITs exceed aggregate capacity") &&
      !r.admitted && unchanged.matches(cursor) && !r.work.rounds.initial.snapshot.attempted &&
      !r.work.public_add_attempts && same(before,observe(main)));
    else {
      observed(r,count,12); const auto& n=r.work.rounds; const auto& prep=n.initial.preparation;
      CHECK(cursor.count==count && cursor.progress.next_iteration==1 && cursor.progress.public_add_attempts==count &&
        n.baseline_added==count && !n.alternatives_added && prep.minimum_trees==uint64_t(counted) &&
        bool(prep.count_payload_bytes)==counted && prep.payload_bytes==prep.source_nodes*sizeof(uint64_t) &&
        prep.policy==p.rounds.sampling_policy && n.initial_source.limit_bytes==16*mib && main.current()==before.current);
      out={n.initial_source.peak_bytes,n.initial.sampling_source_current_bytes,prep.payload_bytes,prep.count_payload_bytes};
      const saved state_before{cursor}; const saved report_before{r}; auto& alias=*reinterpret_cast<error*>(&cursor);
      CHECK(!w.collect_merger_auto_chunk(h,12,count,p,cursor,r,alias) && state_before.matches(cursor) && report_before.matches(r));
    }
    released(r);
  }
  CHECK(!main.current());
}
void quota_stages_and_retry(const char* path,bool tree_quota) {
  memory_budget main{64*mib}; error e{};
  {
    larch3::workspace w{main,options()}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e)); auto p=operation();
    if (tree_quota) p.rounds.initial_tree_bytes=1; else p.rounds.source_bytes=1;
    const auto current=main.current(),held=w.reserved_bytes(); chunk r{};
    CHECK(!w.begin_merger_automatic(h,12,p,r,e) && e.code==errc::resource_limit && r.admitted && !r.completed);
    status s{}; REQUIRE(w.inspect_merger_automatic(h,s,e)); const auto& n=r.work.rounds;
    CHECK(s.initialized && s.ready && s.usable && !s.stale && s.state.progress.terminal && s.state.progress.failed &&
      s.state.progress.attempted_iterations==1 && !s.state.progress.completed_iterations && !s.state.progress.next_iteration &&
      !s.state.progress.objective_observed && !r.work.public_add_attempts && main.current()==current && w.reserved_bytes()==held);
    CHECK(n.initial.snapshot.attempted && n.initial.snapshot.complete==tree_quota && n.initial.preparation.prepared==tree_quota);
    if (tree_quota) CHECK(n.initial.sampling.succeeded==1 && n.initial.rows[0].temporary_initialized && n.initial.assignment.failed==1);
    else CHECK(!n.initial.preparation.attempted && !n.initial.sampling.submitted && !n.initial.assignment.submitted);
    released(r); p=operation(); REQUIRE(w.begin_merger_automatic(h,12,p,r,e)); observed(r,1,12);
    REQUIRE(w.inspect_merger_automatic(h,s,e)); CHECK(!s.state.progress.failed && !s.state.progress.terminal && s.state.progress.next_iteration==1);
  }
  CHECK(!main.current());
}
void durable_prefix(const char* path) {
  memory_budget main{64*mib},scratch{16*mib}; error e{};
  {
    larch3::workspace w{main,options()}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e));
    larch3::object_handle prior{}; larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e)); const auto* kept=w.graph_view(prior,e); REQUIRE(kept); fitch_test::frozen frozen{*kept};
    auto p=operation(); p.rounds.radii.max_stages=2; p.rounds.radii.refresh_whole=true; p.rounds.radii.refresh_seed=1979;
    p.rounds.radii.refresh_source_bytes=1; p.rounds.radii.scoring.delta_ceiling=0; p.rounds.radii.scoring.all_scored=true;
    state cursor{}; chunk r{}; const auto current=main.current(),held=w.reserved_bytes();
    CHECK(!w.collect_merger_auto_chunk(h,12,2,p,cursor,r,e) && e.code==errc::resource_limit && r.admitted && !r.completed &&
      cursor.progress.terminal && cursor.progress.failed && !cursor.progress.next_iteration &&
      cursor.progress.attempted_iterations==1 && !cursor.progress.completed_iterations && !cursor.progress.objective_observed);
    const auto& n=r.work.rounds;
    CHECK(n.initial.complete && n.initial.count==2 && n.initial.preparation.prepared && n.initial.preparation.root_policy==root_policy::exclude_ua &&
      !n.initial.rf_preparation.attempted && !n.initial.weight_preparation.attempted && n.baseline_added==2 && n.alternatives_added==2 &&
      r.work.public_add_attempts==4 && cursor.progress.public_add_attempts==4 && n.last.stages[0].negative &&
      n.last.last_refresh.snapshot.attempted && !n.last.last_refresh.snapshot.complete && !n.last.last_refresh.preparation.attempted &&
      !n.iterations[0].objective_observed && n.initial.rows[0].sampling.selected_mutations==n.initial.preparation.minimum_mutations_including_ua && n.initial.rows[1].sampling.selected_mutations==n.initial.preparation.minimum_mutations_including_ua &&
      main.current()==current && w.reserved_bytes()==held && frozen.unchanged(*kept)); released(r);
    const saved terminal{cursor}; const auto memory=observe(main);
    CHECK(!w.collect_merger_auto_chunk(h,12,2,p,cursor,r,e) && e.code==errc::invalid_graph && !r.admitted &&
      terminal.matches(cursor) && same(memory,observe(main)) && frozen.unchanged(*kept)); released(r);
    cursor={}; p=operation(); REQUIRE(w.collect_merger_auto_chunk(h,12,2,p,cursor,r,e)); CHECK(r.completed && r.after.objective_observed && r.work.rounds.initial.preparation.root_policy==root_policy::exclude_ua); released(r);
    CHECK(cursor.progress.next_iteration==1 && !cursor.progress.failed && frozen.unchanged(*kept));
    larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(h,retired,e));
    CHECK(frozen.unchanged(*kept) && validate_semantics(*kept,{.memory=&scratch},e) && validate_semantics_dense(*kept,{.memory=&scratch},e));
    REQUIRE(w.drop_graph(prior,e));
  }
  CHECK(!main.current() && !scratch.current());
}
void cancellation(const char* path) {
  auto o=options(); ogi::stop_source stop{}; o.cancellation=stop.get_token(); memory_budget main{64*mib}; error e{};
  {
    larch3::workspace w{main,o}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e)); auto p=operation(); chunk r{};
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
void full_entry_gate(const char* path,bool counted,bool checkpoints) {
  memory_budget main{64*mib}; error e{};
  {
    larch3::workspace w{main,options()}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e)); auto n=operation().rounds;
    n.max_iterations=3; n.patience=1; n.sampling_policy=counted ? policy::full_minimum_trees : policy::local_edges;
    larch3::automatic_drift_options d{}; d.enabled=true; d.every_step=checkpoints; d.sample_seed=1979; d.objective_source_bytes=16*mib;
    d.walk={2,64,1,2718,0,0}; d.fanout={2,64,1}; larch3::resident_merger_auto_drift_report r{};
    REQUIRE(w.collect_merger_auto_rounds(h,12,1,n,d,r,e)); const auto& t=r.attempts[1][0];
    CHECK(r.rounds.completed_iterations==2 && r.attempted_drifts==1 && r.completed_drifts==1 && !r.escapes && !r.resumed_iterations &&
      r.rounds.objective_observed && !r.rounds.observed_pre_iteration_objective && !r.rounds.best_observed_objective &&
      r.rounds.initial.preparation.root_policy==root_policy::exclude_ua && !r.rounds.initial.preparation.minimum_mutations &&
      r.rounds.initial.preparation.minimum_mutations_including_ua==1 && r.rounds.initial.rows[0].sampling.selected_mutations==1);
    CHECK(t.completed && t.entry_observed && t.post_observed && t.root_policy==root_policy::exclude_ua &&
      !t.sampling_minimum_mutations && t.entry_objective==1 && t.post_objective==1 && !t.escaped &&
      t.minimum_trees==uint64_t(counted) && bool(t.count_payload_bytes)==counted && t.sampling_policy==n.sampling_policy);
    const auto& full=r.objective.preparation;
    CHECK(r.objective.completed && full.prepared && full.root_policy==root_policy::include_ua && full.minimum_mutations==1 &&
      full.minimum_mutations_including_ua==1 && full.policy==policy::local_edges && !full.count_payload_bytes && !full.minimum_trees &&
      !r.objective.source.current_bytes && !r.objective.controller.current_bytes && r.last[0].initial_score==1 && r.last[0].initial_ua_score==1);
  }
  CHECK(!main.current());
}
bool same_state(const status& a,const status& b) {
  return !memcmp(&a.state,&b.state,sizeof a.state) && same_owner(a,b) && a.initialized==b.initialized && a.stale==b.stale && a.ready==b.ready && a.usable==b.usable;
}
byte_view text(const char* s) { return {reinterpret_cast<const uint8_t*>(s),strlen(s)}; }
bool ready(larch3::command_frontend& f,const char* s,error& e) { return f.begin(text(s),e) && f.refine(4,e)==larch3::parse_status::ready; }
bool open(larch3::workspace& w,const char* path,larch3::object_handle& base,larch3::merger_handle& h,error& e) {
  larch3::resident_merger_begin_report r{}; return w.load("base",path,base,e) && w.begin_merger("builder",base,h,r,e);
}
const char* modes[]{"minimum_ua_free","minimum_ua_free_uniform"};
struct command_case {
  bool begin{}; const char* name="builder"; const char* mode="minimum_ua_free";
  const char* number[10]{"1979","12","1","16777216","16777216","1","1","1","64","1"};
};
void command(char* out,size_t cap,const command_case& c,const char* suffix="") {
  const auto n=snprintf(out,cap,"%s(%s,%s,%s,%s,sampling(%s,%s,%s),rounds(%s,%s,%s,%s,%s));%s",
    c.begin ? "merger_optimize_begin" : "merger_optimize",c.name,c.number[0],c.number[1],c.number[2],c.mode,
    c.number[3],c.number[4],c.number[5],c.number[6],c.number[7],c.number[8],c.number[9],suffix);
  CHECK(n>0 && size_t(n)<cap);
}
command_case begin_case(const char* mode) {
  command_case c{}; c.begin=true; c.mode=mode; c.number[2]="0"; c.number[5]="6"; c.number[6]="10"; c.number[9]="0"; return c;
}
void dispatch(larch3::command_frontend& f,larch3::workspace& w,const char* s,uint64_t committed,error& e) {
  larch3::dispatch_result r{}; REQUIRE(ready(f,s,e) && f.dispatch(w,nullptr,r,e)); CHECK(r.committed_commands==committed);
}
void sticky(larch3::command_frontend& f,larch3::workspace& w,memory_budget& main,larch3::merger_handle h,uint64_t committed) {
  error e{}; status before{},after{}; REQUIRE(w.inspect_merger_automatic(h,before,e)); const auto memory=observe(main);
  larch3::dispatch_result r{}; CHECK(!f.dispatch(w,nullptr,r,e) && r.committed_commands==committed && same(memory,observe(main)));
  REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(same_state(before,after));
}

void closed_pipe(const char* path,unsigned mode,unsigned variant) {
  memory_budget main{64*mib},parse{16*mib}; error e{};
  {
    larch3::workspace w{main,options()}; larch3::object_handle base{}; larch3::merger_handle h{}; REQUIRE(open(w,path,base,h,e));
    larch3::command_frontend front{parse}; char source[2048]{}; auto c=begin_case(modes[mode]);
    if (variant>=2) { command(source,sizeof source,c); dispatch(front,w,source,1,e); }
    if (!variant) { auto once=command_case{}; once.mode=modes[mode]; command(source,sizeof source,once,"drop(base);"); }
    else if (variant==1) command(source,sizeof source,c,"drop(base);");
    else snprintf(source,sizeof source,"%sdrop(base);",variant==2 ? "merger_optimize_step(builder,2);" : "merger_optimize_status(builder);");
    REQUIRE(ready(front,source,e)); int descriptors[2]{}; REQUIRE(!pipe(descriptors) && !close(descriptors[0]));
    const auto prior=signal(SIGPIPE,SIG_IGN); REQUIRE(prior!=SIG_ERR); FILE* sink=fdopen(descriptors[1],"w"); REQUIRE(sink && !setvbuf(sink,nullptr,_IONBF,0));
    larch3::dispatch_result r{}; CHECK(!front.dispatch(w,sink,r,e) && e.code==errc::io && r.committed_commands==uint64_t(variant!=3));
    fclose(sink); signal(SIGPIPE,prior); status before{},after{}; REQUIRE(w.inspect_merger_automatic(h,before,e)); CHECK(w.graph_view(base,e));
    if (variant) CHECK(before.initialized && !before.stale && before.state.progress.next_iteration==(variant==2 ? 3u : 1u) && before.state.operation.rounds.root_policy==root_policy::exclude_ua && !before.state.progress.best_observed_objective);
    else CHECK(!before.initialized);
    sticky(front,w,main,h,uint64_t(variant!=3)); REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(same_state(before,after));
  }
  CHECK(!main.current() && !parse.current());
}
fc::model improving() {
  const auto source=weighted_refresh_test::initial(); fc::model m{}; m.nodes=source.tree.count;
  for (uint64_t n=0;n<m.nodes;++n) { m.name[n]=source.names[n]; for (unsigned p=0;p<3;++p) m.state[n][p]=uint8_t(source.tree.nodes[n].bases[p]); }
  // This mature strict R2 winner reaches refresh after both durable imports.
  for (uint64_t n=0;n<m.nodes;++n) for (uint64_t c=0;c<source.tree.nodes[n].degree;++c)
    fc::add(m,n,source.tree.nodes[n].children[c],c,n ? 0.0f : -.5f);
  return m;
}
void successful_once(const char* path,unsigned mode) {
  memory_budget main{64*mib},parse{16*mib}; error e{};
  {
    larch3::workspace w{main,options()}; larch3::object_handle base{}; larch3::merger_handle h{}; REQUIRE(open(w,path,base,h,e));
    larch3::command_frontend front{parse}; char source[2048]{}; auto c=begin_case(modes[mode]); command(source,sizeof source,c); dispatch(front,w,source,1,e);
    status before{},after{}; REQUIRE(w.inspect_merger_automatic(h,before,e));
    CHECK(before.initialized && before.state.progress.objective_observed && before.state.progress.next_iteration==1 &&
      !before.state.progress.best_observed_objective && before.state.operation.rounds.root_policy==root_policy::exclude_ua &&
      before.state.operation.rounds.sampling_policy==(mode ? policy::full_minimum_trees : policy::local_edges));
    const auto memory=observe(main); larch3::dispatch_result repeated{};
    CHECK(front.dispatch(w,nullptr,repeated,e) && repeated.committed_commands==1 && same(memory,observe(main)));
    REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(same_state(before,after));
    dispatch(front,w,"merger_optimize_status(builder);",0,e); REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(same_state(before,after) && same(memory,observe(main)));
  }
  CHECK(!main.current() && !parse.current());
}
fc::model simple(bool crossed=false) {
  fc::model m{}; m.nodes=6; for (unsigned n=1;n<6;++n) m.state[n][0]=1;
  m.name[3]=crossed ? 'b' : 'c'; m.name[4]='a'; m.name[5]=crossed ? 'c' : 'b';
  fc::add(m,0,1,0,-.5f); fc::add(m,1,2,0,0); fc::add(m,1,3,1,0); fc::add(m,2,4,0,0); fc::add(m,2,5,1,0); return m;
}
} // namespace
int main() {
  char directory[]="/tmp/ogi-ua-free-optimizer-guards-XXXXXX"; if (!mkdtemp(directory)) return 1; char paths[3][512]{};
  for (unsigned i=0;i<3;++i) {
    snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i); memory_budget source{16*mib},writer{8*mib}; graph input{}; error e{};
    if (!fc::emit(i==2 ? improving() : simple(i==1),input,{.memory=&source},e) || !save_native(input,paths[i],writer,e)) return 1;
  }
  cheap_rejections(paths[0]); preparation two{},four{},unused{};
  boundary(paths[0],2,false,true,unused); boundary(paths[0],2,true,true,two); boundary(paths[0],4,false,true,unused); boundary(paths[0],4,true,true,four);
  CHECK(two.peak && two.peak==four.peak && two.current==four.current && two.payload==four.payload && two.count_payload==four.count_payload);
  boundary(paths[0],1,true,false,unused); const policy policies[]{policy::local_edges,policy::full_minimum_trees};
  for (auto counting:policies) run_binding_and_stale(paths[0],paths[1],counting);
  quota_stages_and_retry(paths[0],false); quota_stages_and_retry(paths[0],true); durable_prefix(paths[2]); cancellation(paths[0]);
  for (unsigned counted=0;counted<2;++counted) for (unsigned checkpoints=0;checkpoints<2;++checkpoints) full_entry_gate(paths[0],bool(counted),bool(checkpoints));
  for (unsigned mode=0;mode<2;++mode) { successful_once(paths[0],mode); for (unsigned variant=0;variant<4;++variant) closed_pipe(paths[0],mode,variant); }
  for (const auto* path:paths) CHECK(!unlink(path)); CHECK(!rmdir(directory));
  if (!failures) puts("UA-free optimizer guards pass: invalid/nonminimum policies, saved root binding, one-plan exact admission, source/tree quota/retry, durable prefix/stale/reset/cancel, selected0/raw1/fullENTRY1/POST1 drift, local/full once-only and optimizer/begin/step/status EPIPE");
  return failures ? 1 : 0;
}
