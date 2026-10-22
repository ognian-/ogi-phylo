#include "larch3_science_fixture.hpp"
#include "radius_spr_walk_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <unistd.h>

using namespace ogi_phylo;
namespace wt = radius_walk_test;
namespace nt = neutral_collect_test;
namespace ct = collect_test;
namespace {
int failures{};
void check(bool value, int line) {
  if (!value) { fprintf(stderr, "retained walk assertion at %d\n", line); ++failures; }
}
#define CHECK(v) check(bool(v), __LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false, __LINE__); return; } } while (false)
struct charge { uint64_t current{}, peak{}, allocations{}, copies{}, scratch{}, scratch_peak{}; };
charge observe(const memory_budget& m) {
  return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};
}
bool same(charge a, charge b) {
  return a.current==b.current && a.peak==b.peak && a.allocations==b.allocations && a.copies==b.copies &&
         a.scratch==b.scratch && a.scratch_peak==b.scratch_peak;
}
bool retired(charge a, charge b) {
  return a.current==b.current && a.copies==b.copies && a.scratch==b.scratch &&
         a.allocations<=b.allocations && a.peak<=b.peak && a.scratch_peak<=b.scratch_peak;
}
bool same(const larch3::merger_stats& a, const larch3::merger_stats& b) {
  return a.handle.owner==b.handle.owner && a.handle.generation==b.handle.generation && a.phase==b.phase &&
         a.nodes==b.nodes && a.edges==b.edges && a.retained.dirty==b.retained.dirty &&
         a.retained.intent_count==b.retained.intent_count && a.problem==b.problem &&
         a.problem_offset==b.problem_offset && a.merger.current_bytes==b.merger.current_bytes &&
         a.merger.peak_bytes==b.merger.peak_bytes && a.merger.allocations==b.merger.allocations &&
         a.merger.tracked_copy_bytes==b.merger.tracked_copy_bytes;
}
void released(const larch3::resident_merger_walk_report& r) {
  // phase.controller is the earlier live executor/journal observation; these
  // outer histories are copied only after those owners and the source retire.
  CHECK(!r.source_budget.current_bytes && !r.controller.current_bytes);
  for (size_t i=0;i<r.count && i<4;++i)
    CHECK(!r.working[i].current_bytes && !r.assigned[i].current_bytes);
}
bool open(larch3::workspace& w, const char* path, larch3::merger_handle& h, error& err, bool enrich=false) {
  larch3::object_handle source{}; larch3::resident_merger_begin_report begin{};
  if (!w.load("base",path,source,err) || !w.begin_merger("builder",source,h,begin,err) || !w.drop_graph(source,err))
    return false;
  if (enrich) {
    larch3::resident_merger_collect_report c{};
    if (!w.collect_merger(h,1979,0,3,3,28,2,c,err)) return false;
    CHECK(c.completed && c.baseline_added==3 && c.alternatives_added==6 && c.merge.graphs_added==10 &&
          c.merge.source_nodes==101 && c.merge.source_edges==93 && c.merge.duplicate_nodes==73 &&
          c.merge.duplicate_edges==62 && c.status.nodes==19 && c.status.edges==31);
  }
  return true;
}
void transcript(const radius_spr_walk_report& actual, const wt::transcript& want, const wt::model& endpoint) {
  CHECK(actual.attempted && actual.score_known && !actual.cancelled && actual.attempted_steps==want.attempted &&
        actual.completed_steps==want.completed && actual.accepted_steps==want.accepted &&
        actual.profitable_commits==want.profitable && actual.neutral_commits==want.neutral &&
        actual.initial_score==want.initial_score && actual.initial_ua_score==want.initial_ua &&
        actual.score==want.score && actual.ua_score==want.ua && actual.pairs==want.pairs &&
        actual.invalid_pairs==want.invalid && actual.scored_pairs==want.scored && actual.query_count==want.queries &&
        actual.improving==want.improving && actual.ties==want.ties && actual.worse==want.worse &&
        actual.initial_rng_state==want.initial_rng && actual.final_rng_state==want.final_rng && actual.rng_draws==want.draws &&
        actual.live_nodes==endpoint.count && actual.live_edges+1==endpoint.count &&
        actual.node_slots==endpoint.slots && actual.edge_slots==endpoint.edge_slots && actual.no_eligible==want.no_eligible);
  const auto& last=actual.last; const auto& s=want.steps[want.attempted-1]; const auto& scan=last.scan;
  CHECK(last.attempted && last.completed==s.complete && last.selected==s.committed && last.committed==s.committed &&
        scan.attempted && scan.baseline_scored && scan.complete==s.complete && scan.incomplete==!s.complete &&
        !scan.selected && !scan.committed && scan.best_index==spr_no_id &&
        scan.baseline_score==s.baseline && scan.baseline_ua_score==s.ua && scan.pairs==s.count &&
        scan.invalid_pairs==s.invalid && scan.scored_pairs==s.scored && scan.query_count==s.scored+1 &&
        scan.improving==s.improving && scan.ties==s.ties && scan.worse==s.worse &&
        last.initial_rng_state==s.initial_rng && last.final_rng_state==s.final_rng && last.rng_draws==s.draws);
  if (s.complete) CHECK(last.eligible==s.eligible);
  else CHECK(!last.eligible && !last.rng_draws && last.chosen_index==spr_no_id && last.chosen_ordinal==spr_no_id);
  if (s.committed) {
    const auto& chosen=s.pairs[s.chosen];
    CHECK(last.chosen_index==s.chosen && last.chosen_ordinal==s.ordinal && last.src==chosen.src &&
          last.dst==chosen.dst && last.lca==chosen.lca && last.chosen_score==chosen.score &&
          last.chosen_ua_score==chosen.ua && last.move.new_parent==s.move.new_parent);
  }
}
void assignments(const larch3::resident_merger_walk_report& r, size_t count, uint32_t workers) {
  const auto& p=r.phase;
  CHECK(r.attempted && r.completed && !r.cancelled && r.problem==errc::none && r.baseline_added==count &&
        r.endpoint_eligible==count && r.endpoint_added==count && r.initial.complete && r.initial.validated &&
        r.initial.nodes==19 && r.initial.edges==31 && r.initial.mutations==20 &&
        p.preparation.prepared && p.preparation.minimum_mutations==2 && p.sampling.succeeded==count &&
        p.search.succeeded==count && p.publication.succeeded==count && r.baseline_batch.succeeded==count &&
        p.search.workers_used==(workers<count?workers:count) && !p.published &&
        p.native_source_current_bytes && p.native_source_current_bytes==p.search_source_current_bytes &&
        p.native_source_current_bytes==p.publication_source_current_bytes &&
        p.native_source_current_bytes==r.baseline_source_current_bytes);
  for (size_t i=0;i<count;++i) {
    const auto& j=p.jobs[i]; const auto& b=r.baseline[i]; const auto& e=r.endpoint[i];
    CHECK(j.initialized && j.id==r.start+i && !j.source.owner && j.status==sampling_job_status::succeeded &&
          j.search_status==sampling_job_status::succeeded && j.publication_status==sampling_job_status::succeeded &&
          j.working.trial_committed==2 && j.working.trial_rolled_back==40 && j.working.node_slots==52 &&
          j.working.edge_slots==177 && j.reassignment.score==2 && !j.reassignment.ua_score &&
          j.validation.score==2 && !j.validation.ua_score &&
          b.attempted && b.verified && b.add_attempted && b.added && b.score==2 && !b.ua_score &&
          b.compact_mutations==2 && b.nodes==10 && b.edges==9 && b.mutations==2 &&
          e.attempted && e.verified && e.add_attempted && e.added && e.score==2 && !e.ua_score &&
          e.compact_mutations==2 && e.nodes==10 && e.edges==9 && e.mutations==2 &&
          p.views[i].selection.selected_mutations==2 && !p.views[i].selection.rng_draws);
  }
  released(r);
}
void scientific(const char* raw, storage_backend backing, uint32_t workers) {
  auto options=larch3_test::options(backing,workers);
  memory_budget main{64*wt::mib}, oracle{16*wt::mib}; error err{}; graph selected{};
  REQUIRE(nt::selected_tree(selected,{.memory=&oracle},err));
  {
    larch3::workspace w{main,options}; larch3::merger_handle h{}; larch3::object_handle old{},out{};
    REQUIRE(open(w,raw,h,err,true));
    larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("before",h,old,pub,err));
    const auto* prior=w.graph_view(old,err); REQUIRE(prior); fitch_test::frozen before{*prior};
    const auto held=w.reserved_bytes(), objects=w.object_count(); const auto history=observe(main);
    larch3::resident_merger_walk_report r{};
    REQUIRE(w.walk_merger(h,1979,2718,3,3,3,32,2,r,err));
    assignments(r,3,workers);
    for (unsigned i=0;i<3;++i) {
      wt::model model{}; wt::transcript expected{};
      REQUIRE(model.initialize(selected) && wt::predict(model,2718,3+i,3,32,2,expected));
      CHECK(wt::rich_literal(expected,3+i,2,32)); transcript(r.phase.jobs[i].search,expected,model);
      CHECK(r.phase.jobs[i].search.step_limit_reached);
    }
    CHECK(r.reserved_bytes==held+options.output_bytes+options.controller_bytes+3*(options.working_bytes+options.output_bytes) &&
          r.reserved_bytes==344*wt::mib && w.reserved_bytes()==held && w.object_count()==objects &&
          retired(history,observe(main)) && before.unchanged(*prior) && r.initial.plan.hit &&
          r.status.phase==larch3::merger_phase::ready && r.status.nodes==21 && r.status.edges==36 &&
          r.merge.graphs_added==16 && r.merge.add_calls==16 && r.merge.add_successes==16 && !r.merge.add_failures &&
          r.merge.source_nodes==161 && r.merge.source_edges==147 && r.merge.duplicate_nodes==125 &&
          r.merge.duplicate_edges==111 && r.merge.add_projection_work.edges==145 &&
          r.merge.add_projection_work.mutation_records==46);
    REQUIRE(w.publish_merger_prepared("after",h,out,pub,err));
    CHECK(pub.plan.built && pub.plan.invalidated && pub.common.validated);
    const auto* endpoint=w.graph_view(out,err); REQUIRE(endpoint); fitch_test::frozen survivor{*endpoint};
    // Old DEFAULT collection remains strict after a neutral evolving call.
    larch3::resident_merger_collect_report strict{};
    REQUIRE(w.collect_merger(h,1979,30,1,3,100,4,strict,err));
    CHECK(strict.completed && strict.baseline_added==1 && !strict.alternatives_added &&
          !strict.phase.jobs[0].search.profitable_pairs && !strict.phase.jobs[0].search.ranked_moves &&
          !strict.phase.jobs[0].working.trial_committed && strict.status.nodes==21 && strict.status.edges==36);
    CHECK(before.unchanged(*prior) && survivor.unchanged(*endpoint));
    larch3::resident_merger_retire_report retired_owner{};
    REQUIRE(w.retire_merger(h,retired_owner,err)); CHECK(!retired_owner.released.current_bytes);
    // Exclusive ledgers precede dense test-oracle work; neither output borrows its retired producer.
    CHECK(before.unchanged(*prior) && survivor.unchanged(*endpoint));
    CHECK(ct::science(*prior) && wt::science(*endpoint));
    larch3::resident_validation_report valid{}; const larch3::object_handle both[]{old,out};
    REQUIRE(w.validate_graphs(both,2,valid,err)); CHECK(valid.batch.succeeded==2);
    w.clear();
  }
  CHECK(!main.current());
}
void late_cap_and_no_move(const char* current) {
  auto options=larch3_test::options(storage_backend::cdra,4);
  memory_budget main{64*wt::mib}, oracle{16*wt::mib}; error err{}; graph selected{};
  REQUIRE(nt::selected_tree(selected,{.memory=&oracle},err));
  {
    larch3::workspace w{main,options}; larch3::merger_handle h{}; REQUIRE(open(w,current,h,err));
    larch3::resident_merger_walk_report r{};
    wt::model model{}; wt::transcript expected{};
    REQUIRE(model.initialize(selected) && wt::predict(model,2718,4,3,28,3,expected));
    CHECK(!expected.complete && wt::rich_literal(expected,4,3,28));
    CHECK(!w.walk_merger(h,1979,2718,4,1,3,28,3,r,err));
    transcript(r.phase.jobs[0].search,expected,model); released(r);
    CHECK(r.attempted && !r.completed && r.baseline_added==1 && !r.endpoint_eligible && !r.endpoint_added &&
          r.status.phase==larch3::merger_phase::ready && r.status.nodes==19 && r.status.edges==31 &&
          r.merge.graphs_added==2 && r.merge.source_nodes==29 && r.merge.source_edges==40 &&
          !r.merge.add_failures && !r.phase.publication.started && !r.endpoint[0].attempted &&
          r.phase.jobs[0].working.trial_committed==2 && r.phase.jobs[0].working.trial_rolled_back==60 &&
          r.phase.jobs[0].search.pairs==84 && r.phase.jobs[0].search.query_count==63 &&
          !r.phase.jobs[0].search.step_limit_reached);
    model={}; expected={};
    REQUIRE(model.initialize(selected) && wt::predict(model,2718,4,3,32,3,expected));
    CHECK(expected.complete && wt::rich_literal(expected,4,3,32));
    REQUIRE(w.walk_merger(h,1979,2718,4,1,3,32,3,r,err));
    transcript(r.phase.jobs[0].search,expected,model); released(r);
    CHECK(r.completed && r.baseline_added==1 && r.endpoint_added==1 && r.phase.jobs[0].search.step_limit_reached &&
          r.phase.jobs[0].working.trial_committed==3 && r.phase.jobs[0].working.trial_rolled_back==64 &&
          r.endpoint[0].verified && r.endpoint[0].score==2 && !r.endpoint[0].ua_score);
    REQUIRE(w.walk_merger(h,1979,2718,12,4,1,100,4,r,err));
    CHECK(r.completed && r.baseline_added==4 && !r.endpoint_eligible && !r.endpoint_added && !r.phase.publication.started);
    for (unsigned i=0;i<4;++i) CHECK(r.phase.jobs[i].search.no_eligible && !r.phase.jobs[i].search.step_limit_reached &&
          r.phase.jobs[i].search.completed_steps==1 && !r.phase.jobs[i].search.accepted_steps &&
          !r.phase.jobs[i].search.rng_draws && !r.endpoint[i].attempted);
    released(r); w.clear();
  }
  CHECK(!main.current());
}
void guards_and_slots(const char* current) {
  auto options=larch3_test::options(storage_backend::chain,1); ogi::stop_source stop{};
  options.cancellation=stop.get_token(); memory_budget main{64*wt::mib}; error err{};
  {
    larch3::workspace w{main,options}; larch3::merger_handle h{}; REQUIRE(open(w,current,h,err));
    larch3::merger_stats before{},after{}; REQUIRE(w.inspect_merger(h,before,err));
    struct invalid { uint64_t start,count,radius,cap,steps; };
    constexpr invalid cases[]{{0,0,3,32,2},{0,5,3,32,2},{0,1,0,32,2},{0,1,3,0,2},{0,1,3,32,0},
      {0,1,3,32,5},{__UINT64_MAX__,2,3,32,2},{0,1,3,__UINT64_MAX__,2}};
    for (auto c:cases) {
      const auto history=observe(main); const auto held=w.reserved_bytes(); larch3::resident_merger_walk_report r{};
      CHECK(!w.walk_merger(h,1979,2718,c.start,size_t(c.count),c.radius,c.cap,c.steps,r,err) && !r.attempted &&
            !r.completed && !r.initial.attempted && same(history,observe(main)) && held==w.reserved_bytes());
      REQUIRE(w.inspect_merger(h,after,err)); CHECK(same(before,after));
    }
    larch3::resident_merger_walk_report r{}; const auto history=observe(main);
    CHECK(!w.walk_merger({},1979,2718,0,1,3,32,2,r,err) && !r.attempted && same(history,observe(main)));
    // No public output slot is needed, even when every graph slot is occupied.
    for (unsigned i=0;i<16;++i) { char name[32]{}; snprintf(name,sizeof name,"held%u",i);
      larch3::object_handle out{}; REQUIRE(w.load(name,current,out,err)); }
    REQUIRE(w.walk_merger(h,1979,2718,12,1,1,100,1,r,err));
    CHECK(w.object_count()==16 && r.completed && !r.endpoint_added); released(r);
    REQUIRE(stop.request_stop()); const auto stopped=observe(main);
    CHECK(!w.walk_merger(h,1979,2718,0,1,3,32,2,r,err) && !r.attempted && r.cancelled && same(stopped,observe(main)));
    const auto stale=h; larch3::resident_merger_retire_report retired_owner{};
    REQUIRE(w.retire_merger(h,retired_owner,err));
    CHECK(!w.walk_merger(stale,1979,2718,0,1,3,32,2,r,err) && !r.attempted);
    w.clear();
  }
  CHECK(!main.current());
}
void quota(const char* current, bool enough) {
  auto options=larch3_test::options(storage_backend::chain,1); options.aggregate_bytes=272*wt::mib-!enough;
  memory_budget main{64*wt::mib}; error err{};
  {
    larch3::workspace w{main,options}; larch3::merger_handle h{}; REQUIRE(open(w,current,h,err));
    const auto history=observe(main); larch3::resident_merger_walk_report r{};
    const bool good=w.walk_merger(h,1979,2718,3,2,3,32,2,r,err);
    CHECK(r.reserved_bytes==272*wt::mib && w.reserved_bytes()==96*wt::mib && !w.object_count());
    if (enough) CHECK(good && r.completed && r.baseline_added==2 && r.endpoint_added==2 && retired(history,observe(main)));
    else CHECK(!good && !r.attempted && !r.baseline_added && same(history,observe(main)) && r.merge.graphs_added==1);
    released(r); w.clear();
  }
  CHECK(!main.current());
}
void failures_and_aba(const char* current, unsigned kind) {
  auto options=larch3_test::options(storage_backend::chain,1);
  if (!kind) options.max_nodes=20; else options.controller_bytes=1;
  memory_budget main{64*wt::mib}; error err{};
  {
    larch3::workspace w{main,options}; larch3::merger_handle h{}; REQUIRE(open(w,current,h,err));
    larch3::object_handle old{}; larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("old",h,old,pub,err));
    const auto* prior=w.graph_view(old,err); REQUIRE(prior); fitch_test::frozen frozen{*prior};
    larch3::resident_merger_walk_report r{};
    CHECK(!w.walk_merger(h,1979,2718,3,3,3,32,2,r,err) && r.attempted && !r.completed && r.problem==err.code);
    released(r); CHECK(frozen.unchanged(*prior));
    if (!kind) {
      CHECK(r.baseline_added==3 && r.endpoint_eligible==3 && r.endpoint_added==1 &&
            r.status.phase==larch3::merger_phase::failed && r.status.nodes==20 &&
            r.merge.graphs_added==5 && r.merge.add_calls==6 && r.merge.add_failures==1);
      for (unsigned i=0;i<3;++i) CHECK(r.endpoint[i].verified && r.endpoint[i].add_attempted==(i<2) &&
            r.endpoint[i].added==(i==0) && r.phase.jobs[i].search.accepted_steps==2);
      const auto problem=r.status.problem; const auto offset=r.status.problem_offset; const auto history=observe(main);
      CHECK(!w.walk_merger(h,1979,2718,3,1,3,32,2,r,err) && !r.attempted && same(history,observe(main)) &&
            r.status.problem==problem && r.status.problem_offset==offset);
    } else CHECK(!r.baseline_added && !r.endpoint_added && r.status.phase==larch3::merger_phase::ready &&
                 r.merge.graphs_added==1 && !r.merge.add_failures);
    const auto stale=h; larch3::resident_merger_retire_report retired_owner{};
    REQUIRE(w.retire_merger(h,retired_owner,err));
    CHECK(frozen.unchanged(*prior) && nt::science(*prior,0));
    larch3::resident_merger_begin_report begin{}; REQUIRE(w.begin_merger("replacement",old,h,begin,err));
    CHECK(h.generation!=stale.generation);
    CHECK(!w.walk_merger(stale,1979,2718,0,1,3,32,2,r,err) && !r.attempted);
    w.clear();
  }
  CHECK(!main.current());
}
byte_view text(const char* s) { return {reinterpret_cast<const uint8_t*>(s),strlen(s)}; }
void commands(const char* current) {
  auto options=larch3_test::options(storage_backend::cdra,4);
  memory_budget main{64*wt::mib}, parse{16*wt::mib}; error err{};
  {
    larch3::workspace w{main,options}; larch3::merger_handle h{}; REQUIRE(open(w,current,h,err));
    larch3::command_frontend front{parse}; larch3::dispatch_result result{};
    REQUIRE(front.begin(text("const prior=1;merger_walk_neutral(builder,1979,2718,4,1,3,"),err));
    const auto pending=observe(main);
    CHECK(front.refine(4,err)==larch3::parse_status::need_input && same(pending,observe(main)));
    REQUIRE(front.append(text("32,2);"),err)); CHECK(front.refine(4,err)==larch3::parse_status::ready);
    REQUIRE(front.dispatch(w,nullptr,result,err)); CHECK(result.committed_commands==1 && !w.object_count());
    larch3::merger_stats before{},after{}; REQUIRE(w.inspect_merger(h,before,err)); const auto once=observe(main);
    REQUIRE(front.dispatch(w,nullptr,result,err) && w.inspect_merger(h,after,err));
    CHECK(result.committed_commands==1 && same(before,after) && same(once,observe(main)));
    REQUIRE(front.begin(text("merger_walk_neutral(builder,1979,2718,4,1,3,1,2);merger_retire(builder);"),err));
    CHECK(front.refine(4,err)==larch3::parse_status::ready && !front.dispatch(w,nullptr,result,err) && !result.committed_commands);
    REQUIRE(w.inspect_merger(h,before,err)); CHECK(!front.dispatch(w,nullptr,result,err));
    REQUIRE(w.inspect_merger(h,after,err)); CHECK(same(before,after));
    REQUIRE(front.begin(text("merger_walk_neutral(builder,1979,2718,12,1,1,100,1);merger_retire(builder);"),err));
    CHECK(front.refine(4,err)==larch3::parse_status::ready); auto* file=fopen("/dev/full","w"); REQUIRE(file);
    CHECK(!setvbuf(file,nullptr,_IONBF,0));
    CHECK(!front.dispatch(w,file,result,err) && result.committed_commands==1 && err.code==errc::io); fclose(file);
    REQUIRE(w.inspect_merger(h,before,err)); CHECK(!front.dispatch(w,nullptr,result,err) && result.committed_commands==1);
    REQUIRE(w.inspect_merger(h,after,err)); CHECK(same(before,after)); w.clear();
  }
  CHECK(!main.current() && !parse.current());
}
} // namespace
int main() {
  char directory[]="/tmp/ogi-neutral-walk-XXXXXX"; if (!mkdtemp(directory)) return 1;
  char raw[512]{},current[512]{}; snprintf(raw,sizeof raw,"%s/raw.pb",directory); snprintf(current,sizeof current,"%s/current.pb",directory);
  { memory_budget memory{32*wt::mib}; graph a{},b{}; error err{};
    if (!ct::emit(a,{.memory=&memory},err) || !save_native(a,raw,memory,err) ||
        !nt::emit_current(b,{.memory=&memory},err) || !save_native(b,current,memory,err)) return 1; }
  scientific(raw,storage_backend::chain,1); scientific(raw,storage_backend::chain,4);
  scientific(raw,storage_backend::cdra,1); scientific(raw,storage_backend::cdra,4);
  late_cap_and_no_move(current); guards_and_slots(current); quota(current,false); quota(current,true);
  failures_and_aba(current,0); failures_and_aba(current,1); commands(current);
  CHECK(!unlink(raw) && !unlink(current) && !rmdir(directory));
  if (!failures) puts("retained evolving uniform walks, final-only science and source-free ownership tests passed");
  return failures?1:0;
}
