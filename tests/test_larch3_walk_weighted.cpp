#include "merger_checkpoints_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace cp = checkpoint_test;
namespace wt = radius_walk_test;
namespace bt = budgeted_command_test;
namespace {
int failures{};
void check(bool value, int line) {
  if (!value) { fprintf(stderr, "retained weighted walk assertion at %d\n", line); ++failures; }
}
#define CHECK(v) check(bool(v), __LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false, __LINE__); return; } } while (false)
constexpr double half_temperature = 1.4426950408889634; // 1/log(2), not a native exp oracle.
constexpr uint64_t increment = 0x9e3779b97f4a7c15ULL;
bool same(const radius_spr_walk_options& a, const radius_spr_walk_options& b) {
  return a.radius==b.radius && a.pair_cap==b.pair_cap && a.max_steps==b.max_steps &&
    a.move_seed==b.move_seed && a.accept_threshold==b.accept_threshold && a.worsening_budget==b.worsening_budget &&
    a.selection==b.selection && a.initial_temperature==b.initial_temperature && a.cooling_rate==b.cooling_rate;
}
struct predicted_step {
  cp::step value{};
  double before{}, after{};
  uint64_t index_before{}, index_after{};
};
// Independent ordered topology + exhaustive four-state costs. For the only
// unequal-weight case, costs are 0/1 and exp(-1/T) lies in [.499999,.500001].
// A choice is accepted only if the SAME record wins throughout those bounds;
// this deliberately does not reproduce the production exp implementation.
bool advance(wt::model& m, uint64_t& rng, uint64_t& spent, double& temperature,
             uint64_t& index, const radius_spr_walk_options& o, predicted_step& out) {
  auto& p=out.value; auto& x=p.scan;
  x.initial_rng=rng; x.initial_nodes=m.slots; x.initial_edges=m.edge_slots;
  out.before=out.after=temperature; out.index_before=out.index_after=index;
  int32_t states[wt::capacity][3]{};
  size_t count{}; uint64_t eligible[wt::pair_capacity]{};
  if (!m.score(x.baseline,x.ua,states) || !m.enumerate(o.radius,x.pairs,count) || count>o.pair_cap) return false;
  x.complete=true; x.count=count; p.spent_before=p.spent_after=spent;
  for (uint64_t c=0;c<count;++c) {
    const auto& q=x.pairs[c];
    if (!q.valid) { ++x.invalid; continue; }
    const auto old=m; m.apply(q.src,q.dst); const auto n=m.slots,e=m.edge_slots;
    m=old; m.slots=n; m.edge_slots=e; ++x.scored;
    if (q.score<x.baseline) ++x.improving; else if (q.score==x.baseline) ++x.ties; else ++x.worse;
    if (q.score<=x.baseline || q.score-x.baseline<=o.accept_threshold) eligible[x.eligible++]=c;
  }
  x.scan_nodes=m.slots; x.scan_edges=m.edge_slots; p.score=x.baseline; p.ua=x.ua;
  if (x.eligible) {
    const bool weighted=o.selection==radius_spr_walk_selection::random_weighted;
    if (weighted && temperature<1e-10) {
      x.ordinal=0;
      for (uint64_t i=1;i<x.eligible;++i) {
        const auto& a=x.pairs[eligible[i]]; const auto& b=x.pairs[eligible[x.ordinal]];
        if (a.score<b.score || (a.score==b.score && (a.src<b.src || (a.src==b.src && a.dst<b.dst)))) x.ordinal=i;
      }
    } else {
      bool equal=true;
      const auto first=x.pairs[eligible[0]].score;
      const auto first_cost=first>x.baseline?first-x.baseline:0;
      for (uint64_t i=1;i<x.eligible;++i) {
        const auto score=x.pairs[eligible[i]].score;
        equal &= (score>x.baseline?score-x.baseline:0)==first_cost;
      }
      if (!weighted || equal) x.ordinal=wt::choose(rng,x.eligible,x.draws);
      else {
        if (temperature!=half_temperature) return false;
        double total_low{},total_high{};
        for (uint64_t i=0;i<x.eligible;++i) {
          const auto score=x.pairs[eligible[i]].score, cost=score>x.baseline?score-x.baseline:0;
          if (cost>1) return false;
          total_low+=cost?.499999:1; total_high+=cost?.500001:1;
        }
        rng+=increment; ++x.draws;
        const double u=double(wt::mix(rng)>>11)/9007199254740992.0;
        double low{},high{}; bool found{};
        for (uint64_t i=0;i<x.eligible;++i) {
          const auto score=x.pairs[eligible[i]].score; const bool costly=score>x.baseline;
          const double next_low=low+(costly?.499999:1), next_high=high+(costly?.500001:1);
          if (u*total_low>=high && u*total_high<next_low) { x.ordinal=i; found=true; }
          low=next_low; high=next_high;
        }
        if (!found) return false;
      }
    }
    x.chosen=eligible[x.ordinal]; const auto& q=x.pairs[x.chosen];
    p.delta=q.score>x.baseline?q.score-x.baseline:0;
    if (p.delta>o.worsening_budget-spent) p.blocked=true;
    else {
      x.move=m.apply(q.src,q.dst); x.committed=true; spent+=p.delta; p.spent_after=spent;
      p.score=q.score; p.ua=q.ua;
      if (weighted) { temperature*=o.cooling_rate; ++index; }
    }
  }
  x.final_rng=rng; x.final_nodes=m.slots; x.final_edges=m.edge_slots;
  out.after=temperature; out.index_after=index; return true;
}
struct prediction {
  wt::model tree[4]{};
  predicted_step step[4][4]{};
  cp::union_model all{};
  radius_spr_rank ranks[4][4]{};
  uint64_t levels{},attempted[4]{},accepted[4]{},ranked[4]{},rng[4]{},spent[4]{},cooling[4]{};
  double temperature[4]{};
  bool ended[4]{};
  bool initialize(const graph& source, bool six, unsigned route, uint64_t start, size_t rows,
                  const radius_spr_walk_options& o) {
    wt::model initial{};
    if (!initial.initialize(source) || !all.add(initial,six)) return false;
    for (size_t i=0;i<rows;++i) {
      tree[i]=initial; rng[i]=wt::keyed(o.move_seed,start+i);
      temperature[i]=o.selection==radius_spr_walk_selection::random_weighted?o.initial_temperature:0;
      if (!all.add(initial,six)) return false;
    }
    for (uint64_t k=0;k<o.max_steps;++k) {
      bool active{};
      for (size_t i=0;i<rows;++i) if (!ended[i]) {
        active=true; auto& p=step[k][i];
        if (!advance(tree[i],rng[i],spent[i],temperature[i],cooling[i],o,p)) return false;
        ++attempted[i]; ended[i]=p.value.blocked || !p.value.scan.eligible;
        if (p.value.scan.committed) {
          ++accepted[i]; if ((route&1) && !all.add(tree[i],six)) return false;
        }
      }
      if (active) ++levels;
    }
    if (!(route&1)) for (size_t i=0;i<rows;++i) if (accepted[i] && !all.add(tree[i],six)) return false;
    if (route>=2) {
      for (size_t i=0;i<rows;++i) {
        wt::pair pairs[wt::pair_capacity]{}; size_t count{}; uint64_t score{},ua{}; int32_t states[wt::capacity][3]{};
        if (!tree[i].score(score,ua,states) || !tree[i].enumerate(o.radius,pairs,count) || count>o.pair_cap) return false;
        for (uint64_t c=0;c<count;++c) if (pairs[c].valid) {
          const auto before=tree[i]; tree[i].apply(pairs[c].src,pairs[c].dst);
          const auto n=tree[i].slots,e=tree[i].edge_slots; tree[i]=before; tree[i].slots=n; tree[i].edge_slots=e;
          if (pairs[c].score>=score) continue;
          const radius_spr_rank candidate{c,pairs[c].src,pairs[c].dst,pairs[c].lca,pairs[c].score,pairs[c].ua};
          uint64_t at{};
          while (at<ranked[i] && (ranks[i][at].score<candidate.score ||
            (ranks[i][at].score==candidate.score && (ranks[i][at].src<candidate.src ||
             (ranks[i][at].src==candidate.src && ranks[i][at].dst<candidate.dst))))) ++at;
          if (at<4) { if (ranked[i]<4) ++ranked[i]; for (uint64_t j=ranked[i]-1;j>at;--j) ranks[i][j]=ranks[i][j-1]; ranks[i][at]=candidate; }
        }
      }
      for (unsigned k=0;k<4;++k) for (size_t i=0;i<rows;++i) if (k<ranked[i]) {
        const auto before=tree[i]; tree[i].apply(ranks[i][k].src,ranks[i][k].dst);
        if (!all.add(tree[i],six)) return false;
        const auto n=tree[i].slots,e=tree[i].edge_slots; tree[i]=before; tree[i].slots=n; tree[i].edge_slots=e;
      }
    }
    return true;
  }
};
struct reports {
  larch3::resident_merger_walk_report walk{};
  larch3::resident_merger_walk_checkpoints_report checkpoints{};
  larch3::resident_merger_walk_fanout_report fanout{};
  larch3::resident_merger_walk_checkpoints_fanout_report combined{};
  bool run(larch3::workspace& w, larch3::merger_handle h, unsigned route, uint64_t start, size_t count,
           const radius_spr_walk_options& o, error& e) {
    const radius_spr_collect_options collect{o.radius,o.pair_cap,4};
    switch (route) {
      case 0:walk.operation=o;return w.walk_merger(h,1979,start,count,walk.operation,walk,e);
      case 1:checkpoints.operation=o;return w.walk_merger_checkpoints(h,1979,start,count,checkpoints.operation,checkpoints,e);
      case 2:fanout.common.operation=o;return w.walk_merger_fanout(h,1979,start,count,fanout.common.operation,collect,fanout,e);
      default:combined.common.operation=o;return w.walk_merger_checkpoints_fanout(h,1979,start,count,combined.common.operation,collect,combined,e);
    }
  }
  const larch3::resident_merger_walk_report& final_only(unsigned route) const { return route==0?walk:fanout.common; }
  const larch3::resident_merger_walk_checkpoints_report& retained(unsigned route) const { return route==1?checkpoints:combined.common; }
  const larch3::resident_walk_phase_report& phase(unsigned route) const { return route&1?retained(route).phase:final_only(route).phase; }
};
void compare(const radius_spr_walk_report& r, const prediction& p, size_t row, bool segmented) {
  const auto last=p.attempted[row]-1; const auto& end=p.step[last][row]; const auto& s=end.value.scan;
  CHECK(r.score_known && r.score==end.value.score && r.ua_score==end.value.ua && r.final_rng_state==p.rng[row] &&
    r.temperature_after==p.temperature[row] && r.cooling_step_after==p.cooling[row] &&
    r.trajectory_spent_after==p.spent[row] && r.last.chosen_index==s.chosen && r.last.chosen_ordinal==s.ordinal &&
    r.last.temperature==end.before && r.last.cooling_step==end.index_before &&
    r.last.worsening_spent_after==end.value.spent_after && r.last.budget_blocked==end.value.blocked);
  uint64_t draws{},accepted{},queries{},spent{};
  const uint64_t begin=segmented?last:0;
  for (uint64_t k=begin;k<=last;++k) { draws+=p.step[k][row].value.scan.draws; accepted+=p.step[k][row].value.scan.committed;
    queries+=1+p.step[k][row].value.scan.scored; spent+=p.step[k][row].value.spent_after-p.step[k][row].value.spent_before; }
  CHECK(r.rng_draws==draws && r.accepted_steps==accepted && r.query_count==queries && r.worsening_spent==spent &&
    r.temperature_before==p.step[begin][row].before && r.cooling_step_before==p.step[begin][row].index_before);
  if (s.chosen!=wt::none) CHECK(r.last.src==s.pairs[s.chosen].src && r.last.dst==s.pairs[s.chosen].dst &&
    r.last.chosen_score==s.pairs[s.chosen].score && r.last.chosen_ua_score==s.pairs[s.chosen].ua);
}
bool open(larch3::workspace& w, const char* path, larch3::merger_handle& h, error& e) {
  larch3::object_handle input{}; larch3::resident_merger_begin_report b{};
  return w.load("input",path,input,e) && w.begin_merger("builder",input,h,b,e) && w.drop_graph(input,e);
}
void scientific(const char* path, const graph& source, bool six, unsigned route, uint64_t start,
                size_t count, radius_spr_walk_options o, storage_backend backing, uint32_t workers, bool full=false) {
  prediction expected{}; REQUIRE(expected.initialize(source,six,route,start,count,o));
  if (!six && start==12 && o.max_steps==3) {
    constexpr uint64_t chosen[]{3,1,5};
    for (unsigned k=0;k<3;++k) CHECK(expected.step[k][0].value.scan.chosen==chosen[k]);
    CHECK(expected.rng[0]==9456986407121163364ULL);
    if (o.selection==radius_spr_walk_selection::random_weighted)
      CHECK(expected.cooling[0]==3 && expected.temperature[0]==.09375);
    if (count==1 && (route&1)) CHECK(expected.all.nodes==10 && expected.all.edges==15);
  }
  if (six && start==9 && o.max_steps==1 && count==4) {
    constexpr uint64_t chosen[]{13,32,42,16},scores[]{3,2,3,2};
    for (unsigned i=0;i<4;++i) CHECK(expected.step[0][i].value.scan.chosen==chosen[i] && expected.step[0][i].value.score==scores[i]);
    CHECK(expected.step[0][3].value.scan.pairs[16].src==5 && expected.step[0][3].value.scan.pairs[16].dst==3);
  }
  if (six && start==9 && o.max_steps==2 && o.worsening_budget==1) CHECK(expected.step[0][0].value.score==3 && expected.step[1][0].value.score==2 &&
    expected.step[1][0].value.scan.chosen==12 && expected.spent[0]==1 && expected.cooling[0]==2 && expected.rng[0]==5333878299629433087ULL);
  auto options=larch3_test::options(backing,workers); memory_budget main{64*cp::mib},scratch{16*cp::mib}; error e{};
  {
    larch3::workspace w{main,options}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e));
    larch3::object_handle prior{},out{},held[15]{}; larch3::resident_merger_prepared_publish_report publication{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,publication,e)); const auto* before=w.graph_view(prior,e); REQUIRE(before);
    fitch_test::frozen frozen{*before};
    if (full) for (unsigned i=0;i<15;++i) { char name[24]{}; snprintf(name,sizeof name,"held%u",i); REQUIRE(w.load(name,path,held[i],e)); }
    const auto reserved=w.reserved_bytes(),objects=w.object_count(),current=main.current(); reports r{};
    REQUIRE(r.run(w,h,route,start,count,o,e)); const auto& phase=r.phase(route);
    size_t last_rows=count;
    if (route&1) { last_rows=0; for (size_t i=0;i<count;++i) last_rows+=expected.attempted[i]==expected.levels; }
    CHECK(same(phase.operation,o) && same((route&1)?r.retained(route).operation:r.final_only(route).operation,o) &&
      phase.search.succeeded==last_rows && phase.search.workers_used==(workers<last_rows?workers:last_rows) &&
      w.reserved_bytes()==reserved && w.object_count()==objects && main.current()==current);
    uint64_t alternatives{}; for (size_t i=0;i<count;++i) {
      compare(phase.jobs[i].search,expected,i,route&1); alternatives+=expected.ranked[i];
      if (route&1) { const auto& c=r.retained(route); CHECK(c.final[i].rng_state==expected.rng[i] &&
        c.final[i].worsening_spent==expected.spent[i] && c.final[i].accepted_steps==expected.accepted[i]);
        for (uint64_t k=0;k<expected.attempted[i];++k) {
          const auto& a=c.level[k].jobs[i].segment; const auto& p=expected.step[k][i];
          CHECK(c.level[k].jobs[i].active && a.score_known && a.temperature_before==p.before && a.temperature_after==p.after &&
            a.cooling_step_before==p.index_before && a.cooling_step_after==p.index_after &&
            a.rng_draws==p.value.scan.draws && a.final_rng_state==p.value.scan.final_rng &&
            a.trajectory_spent_before==p.value.spent_before && a.trajectory_spent_after==p.value.spent_after &&
            a.query_count==1+p.value.scan.scored && a.last.chosen_index==p.value.scan.chosen);
        }
      }
    }
    const auto& merger=(route&1)?r.retained(route).merge:r.final_only(route).merge;
    CHECK(merger.graphs_added==expected.all.inputs && merger.source_nodes==expected.all.source_nodes && merger.source_edges==expected.all.source_edges);
    const auto& budget=(route&1)?r.retained(route).assigned:r.final_only(route).assigned;
    for (size_t i=0;i<count;++i) CHECK(!budget[i].current_bytes && budget[i].limit_bytes==options.output_bytes);
    if (route>=2) CHECK((route==2?r.fanout.fanout:r.combined.fanout).alternatives_added==alternatives);
    if (route&1) { const auto& c=r.retained(route); CHECK(c.completed && !c.source_budget.current_bytes && !c.controller.current_bytes &&
      c.copied_report_bytes==sizeof(c.level) && c.reserved_bytes==reserved+options.output_bytes+options.controller_bytes+count*(options.working_bytes+options.output_bytes)); }
    else { const auto& c=r.final_only(route); CHECK(c.completed && !c.source_budget.current_bytes && !c.controller.current_bytes &&
      c.reserved_bytes==reserved+options.output_bytes+options.controller_bytes+count*(options.working_bytes+options.output_bytes)); }
    // Frozen-output/ledger observations precede the dense scientific oracle.
    CHECK(frozen.unchanged(*before)); if (full) REQUIRE(w.drop_graph(held[0],e));
    REQUIRE(w.publish_merger_prepared("survivor",h,out,publication,e)); const auto* result=w.graph_view(out,e); REQUIRE(result);
    fitch_test::frozen survivor{*result};
    if (full) for (unsigned i=1;i<15;++i) REQUIRE(w.drop_graph(held[i],e));
    larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(h,retired,e));
    CHECK(survivor.unchanged(*result) && frozen.unchanged(*before) && expected.all.matches(*result) &&
      validate_semantics(*result,{.memory=&scratch},e)); w.clear();
  }
  CHECK(!main.current());
}
struct ledger { uint64_t current,peak,allocations,copies,scratch,scratch_peak; };
ledger observe(const memory_budget& m) { return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()}; }
bool same(ledger a, ledger b) { return !memcmp(&a,&b,sizeof a); }
void invalid_before_work(const char* path) {
  auto o=larch3_test::options(storage_backend::chain,4); memory_budget main{64*cp::mib}; error e{};
  larch3::workspace w{main,o}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e));
  larch3::object_handle old{}; larch3::resident_merger_prepared_publish_report p{};
  REQUIRE(w.publish_merger_prepared("old",h,old,p,e)); const auto* source=w.graph_view(old,e); REQUIRE(source);
  fitch_test::frozen frozen{*source}; larch3::merger_stats before{}; REQUIRE(w.inspect_merger(h,before,e));
  uint64_t nan_bits=0x7ff8000000000001ULL,inf_bits=0x7ff0000000000000ULL; double nan{},inf{};
  memcpy(&nan,&nan_bits,8); memcpy(&inf,&inf_bits,8);
  for (unsigned route=0;route<4;++route) for (unsigned bad=0;bad<7;++bad) {
    radius_spr_walk_options operation{3,64,1,2718,1,1}; operation.selection=radius_spr_walk_selection::random_weighted;
    if (!bad) operation.selection=static_cast<radius_spr_walk_selection>(99);
    if (bad==1) operation.initial_temperature=-1;
    if (bad==2) operation.initial_temperature=nan;
    if (bad==3) operation.initial_temperature=inf;
    if (bad==4) operation.cooling_rate=-.1;
    if (bad==5) operation.cooling_rate=1.1;
    if (bad==6) operation.cooling_rate=nan;
    const auto saved=observe(main); const auto reserved=w.reserved_bytes(); reports r{};
    CHECK(!r.run(w,h,route,12,1,operation,e) && e.code==errc::invalid_graph);
    larch3::merger_stats after{}; REQUIRE(w.inspect_merger(h,after,e));
    CHECK(!r.phase(route).preparation.attempted && !r.phase(route).runtime.workers_used && same(saved,observe(main)) &&
      w.reserved_bytes()==reserved && after.phase==before.phase && after.nodes==before.nodes && after.edges==before.edges &&
      after.retained.dirty==before.retained.dirty && after.retained.intent_count==before.retained.intent_count &&
      after.merger.current_bytes==before.merger.current_bytes && after.merger.peak_bytes==before.merger.peak_bytes &&
      after.merger.allocations==before.merger.allocations && after.merger.tracked_copy_bytes==before.merger.tracked_copy_bytes && frozen.unchanged(*source));
    if (route&1) CHECK(!r.retained(route).attempted && !r.retained(route).initial.attempted && !r.retained(route).baseline_added);
    else CHECK(!r.final_only(route).attempted && !r.final_only(route).initial.attempted && !r.final_only(route).baseline_added);
  }
  larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(h,retired,e)); w.clear(); CHECK(!main.current());
}
} // namespace
int main() {
  char directory[]="/tmp/larch3-weighted-retained-XXXXXX"; if (!mkdtemp(directory)) return 1;
  char paths[3][256]{}; for (unsigned i=0;i<3;++i) snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);
  memory_budget memory{32*cp::mib},writer{8*cp::mib}; graph source[3]{}; error e{};
  if (!cp::tiny_source(source[0],{.memory=&memory},e) || !cp::tiny_source(source[1],{.memory=&memory},e,true) ||
      !bt::source(source[2],{.memory=&memory},e)) return 1;
  for (unsigned i=0;i<3;++i) if (!save_native(source[i],paths[i],writer,e)) return 1;
  for (unsigned parallel=0;parallel<2;++parallel) {
    const auto backing=parallel?storage_backend::cdra:storage_backend::chain; const uint32_t workers=parallel?4:1;
    for (unsigned route=0;route<4;++route) {
      radius_spr_walk_options tiny{2,8,3,2718}; tiny.selection=radius_spr_walk_selection::random_weighted;
      tiny.initial_temperature=.75; tiny.cooling_rate=.5;
      scientific(paths[parallel],source[parallel],false,route,12,4,tiny,backing,workers,parallel&&route==3);
      radius_spr_walk_options rich{3,64,1,2718,1,1}; rich.selection=radius_spr_walk_selection::random_weighted;
      rich.initial_temperature=half_temperature; rich.cooling_rate=.5;
      scientific(paths[2],source[2],true,route,9,4,rich,backing,workers);
    }
  }
  radius_spr_walk_options cooled{3,64,2,2718,1,1}; cooled.selection=radius_spr_walk_selection::random_weighted;
  cooled.initial_temperature=half_temperature; cooled.cooling_rate=0;
  scientific(paths[2],source[2],true,0,9,1,cooled,storage_backend::chain,1);
  scientific(paths[2],source[2],true,3,9,1,cooled,storage_backend::cdra,4);
  radius_spr_walk_options blocked{3,64,1,2718,1,0}; blocked.selection=radius_spr_walk_selection::random_weighted;
  blocked.initial_temperature=half_temperature; blocked.cooling_rate=.5;
  scientific(paths[2],source[2],true,1,9,1,blocked,storage_backend::chain,1);
  blocked.max_steps=2; blocked.cooling_rate=0;
  scientific(paths[2],source[2],true,3,9,4,blocked,storage_backend::cdra,4);
  radius_spr_walk_options uniform{2,8,3,2718}; // Old four-field API is still UNIFORM, even with T=0.
  uniform.initial_temperature=0; uniform.cooling_rate=0;
  scientific(paths[0],source[0],false,0,12,1,uniform,storage_backend::chain,1);
  radius_spr_walk_options empty{1,8,2,2718}; empty.selection=radius_spr_walk_selection::random_weighted;
  empty.initial_temperature=.75; empty.cooling_rate=.5;
  scientific(paths[1],source[1],false,3,12,1,empty,storage_backend::cdra,4);
  invalid_before_work(paths[2]);
  for (const auto& path:paths) unlink(path); rmdir(directory);
  return failures?1:0;
}
