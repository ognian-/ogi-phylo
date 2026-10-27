#include "larch3_science_fixture.hpp"
#include "radius_spr_walk_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <unistd.h>

using namespace ogi_phylo;
namespace wt = radius_walk_test;
namespace fc = final_context_test;
namespace {
int failures{};
void check(bool good, int line) {
  if (!good) { fprintf(stderr, "retained budgeted walk assertion at %d\n", line); ++failures; }
}
#define CHECK(v) check(bool(v), __LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false, __LINE__); return; } } while (false)

struct ledger { uint64_t current{}, peak{}, allocations{}, copies{}, scratch{}, scratch_peak{}; };
ledger observe(const memory_budget& m) {
  return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};
}
bool same(ledger a, ledger b) {
  return a.current==b.current && a.peak==b.peak && a.allocations==b.allocations &&
    a.copies==b.copies && a.scratch==b.scratch && a.scratch_peak==b.scratch_peak;
}
bool same(const radius_spr_walk_options& a, const radius_spr_walk_options& b) {
  return a.radius==b.radius && a.pair_cap==b.pair_cap && a.max_steps==b.max_steps &&
    a.move_seed==b.move_seed && a.accept_threshold==b.accept_threshold && a.worsening_budget==b.worsening_budget;
}
bool same(const larch3::merger_stats& a, const larch3::merger_stats& b) {
  return a.handle.owner==b.handle.owner && a.handle.generation==b.handle.generation && a.phase==b.phase &&
    a.nodes==b.nodes && a.edges==b.edges && a.retained.dirty==b.retained.dirty &&
    a.retained.intent_count==b.retained.intent_count && a.problem==b.problem && a.problem_offset==b.problem_offset &&
    a.merger.current_bytes==b.merger.current_bytes && a.merger.peak_bytes==b.merger.peak_bytes &&
    a.merger.allocations==b.merger.allocations && a.merger.tracked_copy_bytes==b.merger.tracked_copy_bytes;
}
void released(const larch3::resident_merger_walk_report& r) {
  CHECK(!r.source_budget.current_bytes && !r.controller.current_bytes);
  for (size_t i=0;i<r.count && i<4;++i) CHECK(!r.working[i].current_bytes && !r.assigned[i].current_bytes);
}

// A literal ordinary tree, not a tree emitted by any sampling/SPR routine.
// All real nodes have C at site2; the reference UA is AAA. Thus baseline=2,
// UA=1, and the final assignment must preserve positive UA as well as total.
fc::model literal_tree() {
  fc::model m{}; m.nodes=10;
  for (unsigned n=1;n<10;++n) m.state[n][1]=1;
  constexpr unsigned c_nodes[]{3,7,8,9};
  for (unsigned n:c_nodes) m.state[n][0]=1;
  constexpr uint8_t names[]{'a','b','e','c','d','f'};
  for (unsigned i=0;i<6;++i) m.name[4+i]=names[i];
  fc::add(m,0,1,0,-0.0f); fc::add(m,1,2,0,3); fc::add(m,1,3,1,4);
  for (unsigned i=0;i<3;++i) fc::add(m,2,4+i,i,float(5+i));
  for (unsigned i=0;i<3;++i) fc::add(m,3,7+i,i,float(8+i));
  return m;
}
bool open_builder(larch3::workspace& w, const char* path, larch3::merger_handle& h, error& err) {
  larch3::object_handle source{}; larch3::resident_merger_begin_report begin{};
  return w.load("source",path,source,err) && w.begin_merger("builder",source,h,begin,err) && w.drop_graph(source,err);
}

struct expected_step {
  wt::step scan{};
  uint64_t spent_before{},spent_after{},delta{};
  bool blocked{};
};
struct expected_walk {
  expected_step steps[4]{};
  uint64_t attempted{},completed{},accepted{},profitable{},neutral{},worsening{},spent{};
  uint64_t pairs{},invalid{},scored{},queries{},improving{},ties{},worse{},draws{};
  uint64_t initial_score{},initial_ua{},score{},ua{},initial_rng{},final_rng{};
  bool complete{},blocked{},no_eligible{};
};
// The previous pure mathematical model supplies only ordered topology and
// exhaustive four-state costs. No native scorer, walk or merger is an oracle.
bool predict(wt::model& m, uint64_t id, const radius_spr_walk_options& o, expected_walk& out) {
  if (!o.max_steps || o.max_steps>4) return false;
  out={}; uint64_t rng=wt::keyed(o.move_seed,id); out.initial_rng=rng;
  for (uint64_t s=0;s<o.max_steps;++s) {
    auto& step=out.steps[s]; auto& x=step.scan;
    x.initial_rng=rng; x.initial_nodes=m.slots; x.initial_edges=m.edge_slots;
    int32_t assigned[wt::capacity][3]{};
    if (!m.score(x.baseline,x.ua,assigned)) return false;
    if (!s) { out.initial_score=x.baseline; out.initial_ua=x.ua; }
    size_t total{}; if (!m.enumerate(o.radius,x.pairs,total)) return false;
    x.complete=total<=o.pair_cap; x.count=total<o.pair_cap?total:o.pair_cap;
    uint64_t eligible[wt::pair_capacity]{},eligible_count{};
    for (uint64_t c=0;c<x.count;++c) {
      const auto& p=x.pairs[c]; if (!p.valid) { ++x.invalid; continue; }
      const auto before=m; m.apply(p.src,p.dst);
      const auto nodes=m.slots,edges=m.edge_slots; m=before; m.slots=nodes; m.edge_slots=edges;
      ++x.scored;
      if (p.score<x.baseline) ++x.improving;
      else if (p.score==x.baseline) ++x.ties;
      else ++x.worse;
      if (p.score<=x.baseline || p.score-x.baseline<=o.accept_threshold) eligible[eligible_count++]=c;
    }
    x.scan_nodes=m.slots; x.scan_edges=m.edge_slots;
    step.spent_before=step.spent_after=out.spent;
    if (x.complete) {
      x.eligible=eligible_count;
      if (eligible_count) {
        x.ordinal=wt::choose(rng,eligible_count,x.draws); x.chosen=eligible[x.ordinal];
        const auto& p=x.pairs[x.chosen]; step.delta=p.score>x.baseline?p.score-x.baseline:0;
        if (step.delta>o.worsening_budget-out.spent) step.blocked=out.blocked=true;
        else {
          x.move=m.apply(p.src,p.dst); x.committed=true;
          out.spent+=step.delta; step.spent_after=out.spent; ++out.accepted;
          if (p.score<x.baseline) ++out.profitable;
          else if (p.score==x.baseline) ++out.neutral;
          else ++out.worsening;
        }
      } else out.no_eligible=true;
      ++out.completed;
    }
    ++out.attempted; out.pairs+=x.count; out.invalid+=x.invalid; out.scored+=x.scored;
    out.queries+=1+x.scored; out.improving+=x.improving; out.ties+=x.ties; out.worse+=x.worse; out.draws+=x.draws;
    out.score=x.committed?x.pairs[x.chosen].score:x.baseline;
    out.ua=x.committed?x.pairs[x.chosen].ua:x.ua;
    x.final_rng=out.final_rng=rng; x.final_nodes=m.slots; x.final_edges=m.edge_slots;
    if (!x.complete) return true;
    if (step.blocked || out.no_eligible) break;
  }
  out.complete=true; return true;
}
void compare(const radius_spr_walk_report& a, const expected_walk& e, const wt::model& final) {
  CHECK(a.attempted && a.score_known && !a.cancelled && a.attempted_steps==e.attempted && a.completed_steps==e.completed &&
    a.accepted_steps==e.accepted && a.profitable_commits==e.profitable && a.neutral_commits==e.neutral &&
    a.worsening_commits==e.worsening && a.worsening_spent==e.spent && a.worsening_budget_exhausted==e.blocked &&
    a.no_eligible==e.no_eligible && a.step_limit_reached==(e.complete&&!e.blocked&&!e.no_eligible));
  CHECK(a.initial_score==e.initial_score && a.initial_ua_score==e.initial_ua && a.score==e.score && a.ua_score==e.ua &&
    a.pairs==e.pairs && a.invalid_pairs==e.invalid && a.scored_pairs==e.scored && a.query_count==e.queries &&
    a.improving==e.improving && a.ties==e.ties && a.worse==e.worse && a.rng_draws==e.draws &&
    a.initial_rng_state==e.initial_rng && a.final_rng_state==e.final_rng && a.live_nodes==final.count &&
    a.live_edges+1==final.count && a.node_slots==final.slots && a.edge_slots==final.edge_slots);
  const auto& want=e.steps[e.attempted-1]; const auto& s=want.scan; const auto& last=a.last;
  CHECK(last.attempted && last.completed==s.complete && last.selected==(s.chosen!=wt::none) && last.committed==s.committed &&
    last.budget_blocked==want.blocked && last.worsening_delta==want.delta && last.worsening_spent_before==want.spent_before &&
    last.worsening_spent_after==want.spent_after && a.blocked_worsening==(want.blocked?want.delta:0) &&
    last.initial_rng_state==s.initial_rng && last.final_rng_state==s.final_rng && last.rng_draws==s.draws &&
    last.scan.baseline_scored && last.scan.complete==s.complete && last.scan.incomplete==!s.complete &&
    last.scan.baseline_score==s.baseline && last.scan.baseline_ua_score==s.ua && last.scan.pairs==s.count &&
    last.scan.scored_pairs==s.scored && last.scan.invalid_pairs==s.invalid && last.scan.query_count==1+s.scored &&
    !last.scan.selected && !last.scan.committed);
  if (s.complete) CHECK(last.eligible==s.eligible && last.chosen_index==s.chosen && last.chosen_ordinal==s.ordinal);
  else CHECK(!last.eligible && !last.rng_draws && last.chosen_index==spr_no_id);
  if (s.chosen!=wt::none) {
    const auto& p=s.pairs[s.chosen];
    CHECK(last.src==p.src && last.dst==p.dst && last.lca==p.lca && last.chosen_score==p.score && last.chosen_ua_score==p.ua);
  }
  if (want.blocked) CHECK(last.problem==errc::none && !last.replay_ns && !last.validation_ns && !last.move.new_count);
}
void literals(const expected_walk& e, uint64_t id, const radius_spr_walk_options& o) {
  if (o.radius!=3 || o.accept_threshold!=1) return;
  const auto& first=e.steps[0].scan;
  CHECK(e.initial_score==2 && e.initial_ua==1 && first.count==44 && first.scored==42 && first.invalid==2 &&
    first.ties==18 && first.worse==24 && first.eligible==42);
  if (id==12 && o.pair_cap==64) {
    CHECK(first.chosen==17 && first.ordinal==15 && first.pairs[17].src==5 && first.pairs[17].dst==7 &&
      first.pairs[17].lca==1 && first.pairs[17].score==3 && first.pairs[17].ua==1 &&
      first.final_rng==5102300842184318010ULL);
    if (!o.worsening_budget) CHECK(e.blocked && !e.accepted && !e.spent && e.score==2 && e.ua==1 && e.draws==1);
    if (o.worsening_budget==1 && o.max_steps==3) CHECK(e.blocked && e.accepted==2 && e.neutral==1 &&
      e.worsening==1 && e.spent==1 && e.score==3 && e.steps[2].scan.pairs[e.steps[2].scan.chosen].ua==2);
  }
  if (id==4 && o.pair_cap==64 && o.max_steps==3 && o.worsening_budget==1) {
    constexpr uint64_t chosen[]{22,35,25},src[]{6,9,6},dst[]{3,6,2},score[]{2,3,2};
    for (unsigned s=0;s<3;++s) {
      const auto& x=e.steps[s].scan; const auto& p=x.pairs[x.chosen];
      CHECK(x.chosen==chosen[s] && p.src==src[s] && p.dst==dst[s] && p.score==score[s] && p.ua==1);
    }
    CHECK(e.accepted==3 && e.neutral==1 && e.worsening==1 && e.profitable==1 && e.spent==1 && e.score==2 &&
      e.queries==119 && e.draws==3 && !e.blocked);
  }
}

// Independent canonical union: exact genome + child-clade partition + leaf
// identity, not descendant-set alone. Science follows every physical input;
// only equal canonical records collapse, and first-equal float signs survive.
bool mask_less(uint64_t a, uint64_t b) {
  while (a && b) {
    const auto x=unsigned(__builtin_ctzll(a)),y=unsigned(__builtin_ctzll(b));
    if (x!=y) return x<y; a&=a-1; b&=b-1;
  }
  return !a && b;
}
struct union_node {
  node_kind kind{}; uint8_t name{}; int32_t state[3]{};
  uint64_t leaves{},parts[16]{},degree{};
};
struct union_arc { uint64_t parent{},child{}; float weight{}; };
struct expected_union {
  union_node nodes[64]{}; union_arc edges[128]{};
  uint64_t count{},edge_count{},inputs{},source_nodes{},source_edges{};
  bool equal(const union_node& a, const union_node& b) const {
    if (a.kind!=b.kind || a.name!=b.name || a.leaves!=b.leaves || a.degree!=b.degree) return false;
    for (unsigned p=0;p<3;++p) if (a.state[p]!=b.state[p]) return false;
    for (uint64_t c=0;c<a.degree;++c) if (a.parts[c]!=b.parts[c]) return false;
    return true;
  }
  static void sort_parts(union_node& n) {
    for (uint64_t i=1;i<n.degree;++i) for (uint64_t j=i;j && mask_less(n.parts[j],n.parts[j-1]);--j) {
      const auto x=n.parts[j]; n.parts[j]=n.parts[j-1]; n.parts[j-1]=x;
    }
  }
  bool add(const wt::model& m) {
    int32_t assigned[wt::capacity][3]{}; uint64_t score{},ua{};
    if (!m.score(score,ua,assigned)) return false;
    uint64_t order[wt::capacity]{m.root},n=1,leaves[wt::capacity]{},map[wt::capacity]{};
    for (uint64_t i=0;i<n;++i) for (uint64_t c=0;c<m.nodes[order[i]].degree;++c) order[n++]=m.nodes[order[i]].children[c];
    for (uint64_t i=n;i--;) {
      const auto id=order[i]; const auto& input=m.nodes[id]; union_node out{}; out.kind=input.kind;
      if (input.kind==node_kind::leaf) {
        constexpr uint8_t names[]{'a','b','e','c','d','f'};
        if (id<4 || id>9) return false; out.name=names[id-4]; leaves[id]=uint64_t{1}<<(out.name-'a');
      }
      for (uint64_t c=0;c<input.degree;++c) {
        const auto bits=leaves[input.children[c]]; out.parts[out.degree++]=bits; leaves[id]|=bits;
      }
      out.leaves=leaves[id]; sort_parts(out);
      for (unsigned p=0;p<3;++p) out.state[p]=assigned[id][p];
      uint64_t found{}; while (found<count && !equal(nodes[found],out)) ++found;
      if (found==count) { if (count==64) return false; nodes[count++]=out; }
      map[id]=found;
    }
    for (uint64_t e=0;e<m.edge_slots;++e) if (m.edges[e].active) {
      const auto& old=m.edges[e]; const auto p=map[old.parent],c=map[old.child];
      uint64_t found{}; while (found<edge_count && (edges[found].parent!=p || edges[found].child!=c)) ++found;
      if (found==edge_count) { if (edge_count==128) return false; edges[edge_count++]={p,c,old.weight}; }
      else if (old.weight<edges[found].weight) edges[found].weight=old.weight;
    }
    ++inputs; source_nodes+=m.count; source_edges+=m.count-1; return true;
  }
  uint64_t mutations() const {
    uint64_t out{};
    for (uint64_t e=0;e<edge_count;++e) for (unsigned p=0;p<3;++p)
      out+=nodes[edges[e].parent].state[p]!=nodes[edges[e].child].state[p];
    return out;
  }
  bool science(const graph& g) const {
    if (!g.finalized || g.nodes.size()!=count || g.edges.size()!=edge_count ||
        g.mutations.size()!=mutations() || g.alleles.size()!=mutations() || g.reference_sequence.size!=3) return false;
    for (unsigned p=0;p<3;++p) if (g.strings[g.reference_sequence.offset+p]!='A') return false;
    uint64_t leaves[64]{},map[64]{}; bool used[64]{},seen[128]{};
    for (uint64_t n=0;n<count;++n) if (g.nodes[n].kind==node_kind::leaf) {
      const auto name=fc::name(g,n); if (name<'a' || name>'f') return false;
      leaves[n]=uint64_t{1}<<(name-'a');
    }
    for (uint64_t pass=0;pass<count;++pass) for (uint64_t e=0;e<edge_count;++e)
      leaves[g.edges[e].parent]|=leaves[g.edges[e].child];
    for (uint64_t n=0;n<count;++n) {
      union_node out{}; out.kind=g.nodes[n].kind; out.name=out.kind==node_kind::leaf?fc::name(g,n):0; out.leaves=leaves[n];
      for (unsigned p=0;p<3;++p) out.state[p]=fitch_test::base(g,n,int32_t(p+1));
      for (uint64_t e=0;e<edge_count;++e) if (g.edges[e].parent==n) {
        const auto bits=leaves[g.edges[e].child]; uint64_t c{};
        while (c<out.degree && out.parts[c]!=bits) ++c;
        if (c==out.degree) { if (out.degree==16) return false; out.parts[out.degree++]=bits; }
      }
      sort_parts(out); uint64_t found{}; while (found<count && (used[found] || !equal(nodes[found],out))) ++found;
      if (found==count) return false; used[found]=true; map[n]=found;
    }
    for (uint64_t e=0;e<edge_count;++e) {
      const auto& a=g.edges[e]; uint64_t found{};
      while (found<edge_count && (seen[found] || edges[found].parent!=map[a.parent] || edges[found].child!=map[a.child])) ++found;
      if (found==edge_count || fc::bits(a.weight)!=fc::bits(edges[found].weight)) return false;
      seen[found]=true; const auto& parent=nodes[map[a.parent]]; const auto& child=nodes[map[a.child]];
      uint64_t clade{}; while (clade<parent.degree && parent.parts[clade]!=child.leaves) ++clade;
      if (clade==parent.degree || a.clade!=clade) return false;
      uint64_t at{};
      for (unsigned p=0;p<3;++p) if (parent.state[p]!=child.state[p]) {
        if (at==a.mutation_count) return false;
        const auto& m=g.mutations[a.mutation_begin+at++];
        if (m.position!=int32_t(p+1) || m.parent!=parent.state[p] || m.has_reference || m.reference ||
            m.allele_count!=1 || g.alleles[m.alleles_begin]!=child.state[p] || m.chromosome.size) return false;
      }
      if (at!=a.mutation_count) return false;
    }
    return true;
  }
};

void verify_phase(const larch3::resident_merger_walk_report& r, const radius_spr_walk_options& o,
                  uint64_t start, size_t count, uint32_t workers, bool complete) {
  CHECK(r.attempted && r.completed==complete && !r.cancelled && same(r.operation,o) && same(r.phase.operation,o) &&
    r.move_seed==o.move_seed && r.radius==o.radius && r.pair_cap==o.pair_cap && r.max_steps==o.max_steps &&
    r.phase.move_seed==o.move_seed && r.phase.radius==o.radius && r.phase.pair_cap==o.pair_cap && r.phase.max_steps==o.max_steps &&
    r.initial.complete && r.initial.validated && r.initial.nodes==10 && r.initial.edges==9 && r.initial.mutations==2 &&
    r.phase.preparation.prepared && r.phase.preparation.minimum_mutations==2 && r.baseline_added==count &&
    r.baseline_batch.succeeded==count && r.phase.search.started && r.phase.search.workers_used==(workers<count?workers:count) &&
    !r.phase.published && r.phase.native_source_current_bytes==r.baseline_source_current_bytes &&
    r.phase.native_source_current_bytes==r.phase.search_source_current_bytes);
  for (size_t i=0;i<count;++i) {
    const auto& b=r.baseline[i]; const auto& j=r.phase.jobs[i];
    CHECK(b.attempted && b.verified && b.add_attempted && b.added && b.score==2 && b.ua_score==1 &&
      b.nodes==10 && b.edges==9 && b.mutations==2 && j.initialized && j.id==start+i && !j.source.owner &&
      r.phase.views[i].selection.selected_nodes==10 && r.phase.views[i].selection.selected_edges==9 &&
      r.phase.views[i].selection.selected_mutations==2 && !r.phase.views[i].selection.rng_draws);
  }
  released(r);
}

void scientific(const char* path, const graph& expected_source, storage_backend backing, uint32_t workers,
                uint64_t start, size_t count, radius_spr_walk_options operation, bool alias=false) {
  auto options=larch3_test::options(backing,workers); memory_budget main{64*wt::mib},scratch{16*wt::mib}; error err{};
  wt::model initial{},final[4]{}; expected_walk predicted[4]{}; expected_union union_science{};
  REQUIRE(initial.initialize(expected_source) && union_science.add(initial));
  for (size_t i=0;i<count;++i) { REQUIRE(union_science.add(initial)); final[i]=initial;
    REQUIRE(predict(final[i],start+i,operation,predicted[i])); literals(predicted[i],start+i,operation); }
  size_t eligible{};
  for (size_t i=0;i<count;++i) if (predicted[i].accepted) { ++eligible; REQUIRE(union_science.add(final[i])); }
  if (start==12 && count==1 && operation.accept_threshold==1) {
    CHECK(union_science.count==(operation.worsening_budget?14u:10u) && union_science.edge_count==(operation.worsening_budget?19u:9u) &&
      union_science.mutations()==(operation.worsening_budget?5u:2u));
  }
  if (start==4 && operation.accept_threshold==1 && operation.max_steps==3) {
    CHECK(union_science.count==(count==4?27u:14u) && union_science.edge_count==(count==4?49u:19u) &&
      union_science.mutations()==(count==4?12u:3u));
  }
  {
    larch3::workspace w{main,options}; larch3::merger_handle h{}; REQUIRE(open_builder(w,path,h,err));
    larch3::object_handle old{},out{}; larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("before",h,old,pub,err));
    const auto* prior=w.graph_view(old,err); REQUIRE(prior); fitch_test::frozen frozen{*prior};
    expected_union original{}; REQUIRE(original.add(initial)); CHECK(frozen.unchanged(*prior) && original.science(*prior));
    // The science reader intentionally charges dense source-copy history.
    fitch_test::frozen original_after_science{*prior};
    const auto held=w.reserved_bytes(),objects=w.object_count(),current=main.current();
    larch3::resident_merger_walk_report r{}; r.operation=operation;
    REQUIRE(w.walk_merger(h,1979,start,count,alias?r.operation:operation,r,err));
    verify_phase(r,operation,start,count,workers,true);
    CHECK(r.endpoint_eligible==eligible && r.endpoint_added==eligible && r.phase.search.succeeded==count &&
      r.status.phase==larch3::merger_phase::ready && r.status.nodes==union_science.count && r.status.edges==union_science.edge_count &&
      r.merge.graphs_added==union_science.inputs && r.merge.add_calls==union_science.inputs && !r.merge.add_failures &&
      r.merge.source_nodes==union_science.source_nodes && r.merge.source_edges==union_science.source_edges &&
      r.merge.duplicate_nodes==union_science.source_nodes-union_science.inputs-(union_science.count-1) &&
      r.merge.duplicate_edges==union_science.source_edges-union_science.edge_count &&
      r.reserved_bytes==held+options.output_bytes+options.controller_bytes+count*(options.working_bytes+options.output_bytes) &&
      w.reserved_bytes()==held && w.object_count()==objects && main.current()==current && original_after_science.unchanged(*prior));
    for (size_t i=0;i<count;++i) {
      const auto& e=r.endpoint[i]; const auto& p=predicted[i]; const auto& j=r.phase.jobs[i]; compare(j.search,p,final[i]);
      CHECK(j.working.trial_committed==p.accepted && j.working.trial_rolled_back==p.scored &&
        e.attempted==bool(p.accepted) && e.verified==bool(p.accepted) && e.add_attempted==bool(p.accepted) && e.added==bool(p.accepted));
      if (p.accepted) CHECK(e.score==p.score && e.ua_score==p.ua && e.nodes==final[i].count && e.edges+1==final[i].count &&
        e.mutations==p.score && j.reassignment.score==p.score && j.reassignment.ua_score==p.ua && j.validation.score==p.score &&
        j.validation.ua_score==p.ua && j.compact.mutations>=p.score);
    }
    REQUIRE(w.publish_merger_prepared("after",h,out,pub,err)); const auto* last=w.graph_view(out,err); REQUIRE(last);
    fitch_test::frozen survivor{*last}; larch3::resident_merger_retire_report retired{};
    REQUIRE(w.retire_merger(h,retired,err)); CHECK(!retired.released.current_bytes && original_after_science.unchanged(*prior) && survivor.unchanged(*last));
    CHECK(union_science.science(*last) && validate_semantics(*last,{.memory=&scratch},err));
    w.clear();
  }
  CHECK(!main.current());
}

void defaults(const char* path, const graph& source) {
  auto options=larch3_test::options(storage_backend::chain,1); memory_budget left_memory{64*wt::mib},right_memory{64*wt::mib}; error err{};
  {
    larch3::workspace left{left_memory,options},right{right_memory,options}; larch3::merger_handle a{},b{};
    REQUIRE(open_builder(left,path,a,err) && open_builder(right,path,b,err));
    larch3::resident_merger_walk_report x{},y{}; const radius_spr_walk_options old{3,64,3,2718};
    REQUIRE(left.walk_merger(a,1979,2718,4,1,3,64,3,x,err) && right.walk_merger(b,1979,4,1,old,y,err));
    CHECK(same(x.operation,old) && same(x.phase.operation,old) && same(y.operation,old) &&
      x.merge.source_nodes==y.merge.source_nodes && x.merge.source_edges==y.merge.source_edges &&
      x.merge.duplicate_nodes==y.merge.duplicate_nodes && x.merge.duplicate_edges==y.merge.duplicate_edges &&
      x.baseline_added==y.baseline_added && x.endpoint_added==y.endpoint_added);
    wt::model m{}; expected_walk e{}; REQUIRE(m.initialize(source) && predict(m,4,old,e));
    compare(x.phase.jobs[0].search,e,m); compare(y.phase.jobs[0].search,e,m);
    larch3::object_handle lo{},ro{}; larch3::resident_merger_publish_report p{};
    REQUIRE(left.publish_merger("result",a,lo,p,err) && right.publish_merger("result",b,ro,p,err));
    REQUIRE(left.graph_view(lo,err) && right.graph_view(ro,err));
    CHECK(larch3_test::same_graph(*left.graph_view(lo,err),*right.graph_view(ro,err)));
    left.clear(); right.clear();
  }
  CHECK(!left_memory.current() && !right_memory.current());
}

void cheap_guards(const char* path) {
  auto options=larch3_test::options(storage_backend::chain,1); ogi::stop_source stop{};
  options.cancellation=stop.get_token(); memory_budget main{64*wt::mib}; error err{};
  {
    larch3::workspace w{main,options}; larch3::merger_handle h{}; REQUIRE(open_builder(w,path,h,err));
    larch3::merger_stats before{},after{}; REQUIRE(w.inspect_merger(h,before,err));
    struct bad { uint64_t start; size_t count; radius_spr_walk_options o; };
    const bad cases[]{{0,0,{3,64,1,2718,1,1}},{0,5,{3,64,1,2718,1,1}},
      {0,1,{0,64,1,2718,1,1}},{0,1,{3,0,1,2718,1,1}},{0,1,{3,64,0,2718,1,1}},
      {0,1,{3,64,65,2718,1,1}},{__UINT64_MAX__,2,{3,64,1,2718,1,1}},{0,1,{3,__UINT64_MAX__,1,2718,1,1}}};
    for (const auto& c:cases) {
      const auto saved=observe(main); const auto held=w.reserved_bytes(); larch3::resident_merger_walk_report r{};
      CHECK(!w.walk_merger(h,1979,c.start,c.count,c.o,r,err) && !r.attempted && !r.initial.attempted &&
        same(r.operation,c.o) && same(saved,observe(main)) && w.reserved_bytes()==held);
      REQUIRE(w.inspect_merger(h,after,err)); CHECK(same(before,after));
    }
    const uint64_t cap=__SIZE_MAX__/sizeof(radius_spr_candidate);
    CHECK(__SIZE_MAX__-cap*sizeof(radius_spr_candidate)<sizeof(radius_spr_walk_step));
    const radius_spr_walk_options combined{1,cap,1,2718,1,1}; larch3::resident_merger_walk_report r{};
    const auto saved=observe(main);
    CHECK(!w.walk_merger(h,1979,0,1,combined,r,err) && err.code==errc::overflow && !r.attempted &&
      !r.initial.attempted && same(saved,observe(main)));
    const radius_spr_walk_options blocked{3,64,1,2718,1,0};
    CHECK(!w.walk_merger({},1979,12,1,blocked,r,err) && !r.attempted && same(saved,observe(main)));
    // All sixteen public slots can stay occupied: production has no result slot.
    for (unsigned i=0;i<16;++i) {
      char name[32]{}; snprintf(name,sizeof name,"held%u",i); larch3::object_handle object{}; REQUIRE(w.load(name,path,object,err));
    }
    REQUIRE(w.walk_merger(h,1979,12,1,blocked,r,err));
    CHECK(w.object_count()==16 && r.completed && r.baseline_added==1 && !r.endpoint_added && r.phase.jobs[0].search.worsening_budget_exhausted);
    released(r); REQUIRE(stop.request_stop()); const auto stopped=observe(main);
    CHECK(!w.walk_merger(h,1979,12,1,blocked,r,err) && !r.attempted && r.cancelled && same(stopped,observe(main)) && same(r.operation,blocked));
    larch3::resident_merger_retire_report retired{}; const auto stale=h; REQUIRE(w.retire_merger(h,retired,err));
    CHECK(!w.walk_merger(stale,1979,12,1,blocked,r,err) && !r.attempted); w.clear();
  }
  CHECK(!main.current());
}

void quota(const char* path, bool enough) {
  auto options=larch3_test::options(storage_backend::chain,1); options.aggregate_bytes=272*wt::mib-!enough;
  memory_budget main{64*wt::mib}; error err{};
  {
    larch3::workspace w{main,options}; larch3::merger_handle h{}; REQUIRE(open_builder(w,path,h,err));
    const auto before=observe(main); larch3::resident_merger_walk_report r{}; const radius_spr_walk_options o{3,64,1,2718,1,0};
    const bool good=w.walk_merger(h,1979,12,2,o,r,err);
    CHECK(r.reserved_bytes==272*wt::mib && w.reserved_bytes()==96*wt::mib && !w.object_count() && good==enough);
    if (enough) CHECK(r.completed && r.baseline_added==2 && main.current()==before.current);
    else CHECK(!r.attempted && !r.baseline_added && same(before,observe(main)) && r.merge.graphs_added==1);
    released(r); w.clear();
  }
  CHECK(!main.current());
}

void failure_cases(const char* path, const graph& source, unsigned kind) {
  auto options=larch3_test::options(storage_backend::cdra,4);
  if (kind==1) options.max_nodes=17;
  if (kind==2) options.controller_bytes=1;
  memory_budget main{64*wt::mib}; error err{};
  {
    larch3::workspace w{main,options}; larch3::merger_handle h{}; REQUIRE(open_builder(w,path,h,err));
    larch3::object_handle old{}; larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("old",h,old,pub,err)); const auto* prior=w.graph_view(old,err); REQUIRE(prior);
    fitch_test::frozen frozen{*prior}; larch3::resident_merger_walk_report r{};
    const radius_spr_walk_options o{3,kind==0?44u:64u,3,2718,1,1};
    CHECK(!w.walk_merger(h,1979,4,2,o,r,err) && r.attempted && !r.completed && r.problem==err.code);
    CHECK(frozen.unchanged(*prior)); released(r);
    if (!kind) {
      verify_phase(r,o,4,2,4,false);
      CHECK(r.baseline_added==2 && !r.endpoint_eligible && !r.endpoint_added && !r.phase.publication.started &&
        r.status.phase==larch3::merger_phase::ready && r.status.nodes==10 && r.status.edges==9 &&
        r.merge.graphs_added==3 && !r.merge.add_failures);
      uint64_t failed{};
      for (unsigned i=0;i<2;++i) {
        wt::model m{}; expected_walk e{}; REQUIRE(m.initialize(source) && predict(m,4+i,o,e));
        compare(r.phase.jobs[i].search,e,m); failed+=!e.complete;
        const auto& history=r.phase.jobs[i].working;
        CHECK(!r.endpoint[i].attempted && history.trial_started==history.trial_committed+history.trial_rolled_back);
      }
      CHECK(failed && r.phase.search.failed==failed);
    } else if (kind==1) {
      CHECK(r.baseline_added==2 && r.endpoint_eligible==2 && r.endpoint_added==1 &&
        r.status.phase==larch3::merger_phase::failed && r.status.nodes==17 && r.merge.graphs_added==4 &&
        r.merge.add_calls==5 && r.merge.add_failures==1);
      for (unsigned i=0;i<2;++i) CHECK(r.endpoint[i].attempted && r.endpoint[i].verified &&
        r.endpoint[i].add_attempted && r.endpoint[i].added==!i && r.phase.jobs[i].search.accepted_steps);
      const auto saved=observe(main); const auto problem=r.status.problem;
      CHECK(!w.walk_merger(h,1979,4,1,o,r,err) && !r.attempted && r.status.problem==problem && same(saved,observe(main)));
    } else CHECK(!r.baseline_added && !r.endpoint_added && r.status.phase==larch3::merger_phase::ready && r.merge.graphs_added==1);
    CHECK(frozen.unchanged(*prior)); larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(h,retired,err));
    CHECK(frozen.unchanged(*prior)); w.clear();
  }
  CHECK(!main.current());
}
} // namespace

int main() {
  char directory[]="/tmp/ogi-retained-budget-walk-XXXXXX"; if (!mkdtemp(directory)) return 1;
  char path[512]{}; snprintf(path,sizeof path,"%s/source.pb",directory);
  memory_budget oracle_memory{32*wt::mib}; graph source{}; error err{};
  if (!fc::emit(literal_tree(),source,{.memory=&oracle_memory},err) || !save_native(source,path,oracle_memory,err)) return 1;
  // Canonical partitions are lexicographic leaf sets. abe precedes cdf;
  // their singleton order is a,b,e / c,d,f. A canonical SOURCE can have other
  // IDs, but its minimum view's BFS working IDs are precisely this literal.
  scientific(path,source,storage_backend::chain,1,12,1,{3,64,1,2718,1,0});
  scientific(path,source,storage_backend::chain,1,12,1,{3,64,1,2718,1,1},true);
  scientific(path,source,storage_backend::cdra,4,12,1,{3,64,3,2718,1,1});
  scientific(path,source,storage_backend::chain,1,4,1,{3,64,3,2718,1,1});
  scientific(path,source,storage_backend::chain,1,4,4,{3,64,3,2718,1,1});
  scientific(path,source,storage_backend::cdra,4,4,4,{3,64,3,2718,1,1});
  scientific(path,source,storage_backend::chain,1,12,1,{3,64,1,2718,__UINT64_MAX__,__UINT64_MAX__});
  defaults(path,source); cheap_guards(path); quota(path,false); quota(path,true);
  for (unsigned i=0;i<3;++i) failure_cases(path,source,i);
  CHECK(!unlink(path) && !rmdir(directory));
  if (!failures) puts("retained typed budgeted walks, joined prefixes and source-free science tests passed");
  return failures?1:0;
}
