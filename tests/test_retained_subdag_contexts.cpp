#include "retained_subdag_fixture.hpp"
#include <stdio.h>
using namespace ogi_phylo;
namespace rt=retained_test;
namespace sf=subdags_test;
namespace sd=subdag_test;
namespace {
int failures{};
void check(bool value,int line) { if (!value) { fprintf(stderr,"retained subdag native assertion at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
load_options plan(memory_budget& memory,storage_backend pool,genome_mode mode,uint64_t nodes=1024,uint64_t edges=4096) {
  return {.memory=&memory,.storage=pool,.genomes=mode,.workers=1,.max_nodes=nodes,.max_edges=edges};
}
bool same(retained_subdag_state a,retained_subdag_state b) { return a.intent_count==b.intent_count && a.matched_intents==b.matched_intents && a.reconciled_prefix_nodes==b.reconciled_prefix_nodes && a.dirty==b.dirty; }
struct history {
  uint64_t nodes{},edges{},node_counts[32]{},edge_counts[64]{}; uint32_t weights[64]{};
  const merge_node* node_addresses[32]{}; const merge_edge* edge_addresses[64]{};
  bool capture(const merge_dag& owner) {
    nodes=owner.node_count(); edges=owner.edge_count(); if (nodes>32 || edges>64) return false;
    for (uint64_t n=0;n<nodes;++n) { node_counts[n]=owner.node_at(n).source_count; node_addresses[n]=&owner.node_at(n); }
    for (uint64_t e=0;e<edges;++e) { edge_counts[e]=owner.edge_at(e).source_count; weights[e]=sd::tiny::bits(owner.edge_at(e).weight); edge_addresses[e]=&owner.edge_at(e); } return true;
  }
  bool unchanged(const merge_dag& owner) const {
    if (owner.node_count()!=nodes || owner.edge_count()!=edges) return false;
    for (uint64_t n=0;n<nodes;++n) if (node_counts[n]!=owner.node_at(n).source_count || node_addresses[n]!=&owner.node_at(n)) return false;
    for (uint64_t e=0;e<edges;++e) if (edge_counts[e]!=owner.edge_at(e).source_count || weights[e]!=sd::tiny::bits(owner.edge_at(e).weight) || edge_addresses[e]!=&owner.edge_at(e)) return false; return true;
  }
};
uint64_t edge(const merge_dag& owner,uint64_t p,uint64_t c) { for (uint64_t e=0;e<owner.edge_count();++e) if (owner.edge_at(e).parent==p && owner.edge_at(e).child==c) return e; return sd::none; }
struct prefix { uint64_t ids[11]{},edges[12]{}; const merge_node* nodes[11]{}; const merge_edge* arcs[12]{}; };
bool capture(const merge_dag& owner,prefix& saved) {
  const auto base=sd::base();
  for (uint64_t a=0;a<base.edges;++a) {
    uint64_t found=sd::none; for (uint64_t e=0;e<owner.edge_count();++e) if (sd::tiny::bits(owner.edge_at(e).weight)==sd::tiny::bits(base.arcs[a].weight)) found=e;
    if (found==sd::none) return false; saved.edges[a]=found; saved.arcs[a]=&owner.edge_at(found);
    saved.ids[base.arcs[a].parent]=saved.arcs[a]->parent; saved.ids[base.arcs[a].child]=saved.arcs[a]->child;
  }
  for (unsigned n=0;n<11;++n) saved.nodes[n]=&owner.node_at(saved.ids[n]); return true;
}
void occurrences(const merge_dag& owner,const prefix& saved,unsigned a_count,bool continued) {
  for (unsigned n=0;n<11;++n) CHECK(saved.nodes[n]==&owner.node_at(saved.ids[n]) && owner.node_at(saved.ids[n]).source_count==
    1+((n==6 || n==8) ? a_count+1+continued : n==7 ? 1+continued : n==9 ? continued : 0));
  for (unsigned e=0;e<12;++e) CHECK(saved.arcs[e]==&owner.edge_at(saved.edges[e]) && owner.edge_at(saved.edges[e]).source_count==1);
  uint64_t b=sd::none,w=sd::none,u=sd::none,v=sd::none,x=sd::none,c=sd::none;
  for (uint64_t e=0;e<owner.edge_count();++e) { const auto& arc=owner.edge_at(e);
    if (arc.parent==saved.ids[3] && arc.child!=saved.ids[4] && arc.child!=saved.ids[9]) b=arc.child;
    if (arc.parent==saved.ids[1] && arc.child!=saved.ids[3] && arc.child!=saved.ids[10]) x=arc.child;
  }
  REQUIRE(b!=sd::none);
  for (uint64_t e=0;e<owner.edge_count();++e) if (owner.edge_at(e).parent==b) {
    const auto& arc=owner.edge_at(e); if (arc.weight==20) u=arc.child; else if (arc.weight==22) v=arc.child;
    else if (arc.child!=saved.ids[7]) w=arc.child;
  }
  REQUIRE(w!=sd::none && u!=sd::none && v!=sd::none);
  CHECK(owner.node_at(w).source_count==a_count && owner.node_at(b).source_count==1 && owner.node_at(u).source_count==1+continued && owner.node_at(v).source_count==1+continued);
  const uint64_t parents[]{w,w,b,b,b,u,u,v,v,saved.ids[3],b};
  const uint64_t children[]{saved.ids[6],saved.ids[8],u,v,saved.ids[7],saved.ids[6],saved.ids[8],saved.ids[6],saved.ids[8],b,w};
  for (unsigned i=0;i<11;++i) { const auto found=edge(owner,parents[i],children[i]); REQUIRE(found!=sd::none);
    CHECK(owner.edge_at(found).source_count==((i<2 || i==10) ? a_count : i>=5 && i<=8 ? 1+continued : 1)); }
  if (continued) {
    REQUIRE(x!=sd::none); for (uint64_t e=0;e<owner.edge_count();++e) if (owner.edge_at(e).parent==x && owner.edge_at(e).child!=saved.ids[9] && owner.edge_at(e).child!=b) c=owner.edge_at(e).child;
    REQUIRE(c!=sd::none); CHECK(owner.node_at(x).source_count==1 && owner.node_at(c).source_count==1);
    const uint64_t ps[]{x,x,c,c,c,saved.ids[1],saved.ids[2],x,c}; const uint64_t cs[]{c,saved.ids[9],u,v,saved.ids[7],x,x,b,w};
    for (unsigned i=0;i<9;++i) { const auto found=edge(owner,ps[i],cs[i]); REQUIRE(found!=sd::none); CHECK(owner.edge_at(found).source_count==(i==8 ? a_count : 1)); }
  }
}
bool seed(merge_dag& owner,const load_options& options,error& err,bool single_parent=false) {
  memory_budget source{32*sd::mib}; graph base{};
  return sd::tiny::emit(single_parent ? sd::without_second_parent(sd::base()) : sd::base(),base,plan(source,options.storage,options.genomes),err) && owner.initialize(options,err) && owner.add(base,err);
}
bool stage(merge_dag& owner,sd::model literal,uint64_t selected,const load_options& options,retained_subdag_stage_report& report,error& err,bool reorder=false) {
  if (reorder) { const auto target=literal.arcs[selected].child; const auto old=literal; literal=sd::reordered(old); selected=old.edges-1-selected; CHECK(literal.arcs[selected].child==old.nodes-target); }
  memory_budget memory{32*sd::mib}; graph donor{}; auto source=plan(memory,options.storage==storage_backend::chain ? storage_backend::cdra : storage_backend::chain,
    options.genomes==genome_mode::shared ? genome_mode::copied : genome_mode::shared);
  if (!sd::tiny::emit(literal,donor,source,err)) return false; fitch_test::frozen frozen{donor};
  const auto success=owner.stage_subdag_contexts(donor,selected,report,err); CHECK(frozen.unchanged(donor)); return success;
}
void staged(const retained_subdag_stage_report& report,uint64_t index,uint64_t local,uint64_t internal) {
  CHECK(report.attempted && report.local_staged && report.retained && report.intent_index==index && report.intent_count==index+1 &&
    report.problem==errc::none && report.selection.source_validated && report.selection.selection_complete && report.work.local_nodes==local &&
    report.work.internal_edges==internal && !report.work.context_attachments && rt::stage_timing(report));
}
void successful(storage_backend pool,genome_mode mode,bool reverse,bool reorder,bool legacy) {
  // frozen observes the whole budget, so the first snapshot owns it exclusively.
  memory_budget first_output_memory{32*sd::mib},output_memory{64*sd::mib},scratch{32*sd::mib}; graph first{},last{}; error err{};
  {
    memory_budget state{64*sd::mib}; auto options=plan(state,pool,mode); options.force_hash_collisions=true; merge_dag owner{}; REQUIRE(seed(owner,options,err)); prefix saved{}; REQUIRE(capture(owner,saved)); const auto metrics=owner.metrics;
    retained_subdag_stage_report sr{}; retained_subdag_reconcile_report rr{};
    REQUIRE(stage(owner,reverse ? sf::second() : sf::first(),reverse ? 6 : 8,options,sr,err,reorder)); staged(sr,0,reverse ? 6 : 3,reverse ? 7 : 2);
    if (!reverse) {
      CHECK(owner.node_count()==12 && owner.edge_count()==14); history before{}; REQUIRE(before.capture(owner)); const auto status=owner.retained_subdag_status();
      REQUIRE(owner.try_reconcile_subdag_contexts(rr,err)); CHECK(rr.attempted && rr.waiting && !rr.ready && rr.waiting_intents==1 && rr.first_waiting==0 && !rr.work.context_attachments && !rr.processed_intents && rt::reconcile_timing(rr) && before.unchanged(owner) && same(status,owner.retained_subdag_status()) && owner.usable());
      graph blocked{}; CHECK(!owner.snapshot(blocked,plan(output_memory,pool,mode),err) && owner.usable() && before.unchanged(owner));
    }
    REQUIRE(stage(owner,reverse ? sf::first() : sf::second(),reverse ? 8 : 6,options,sr,err,reorder)); staged(sr,1,reverse ? 3 : 6,reverse ? 2 : 7);
    CHECK(owner.node_count()==15 && owner.edge_count()==21); REQUIRE(owner.try_reconcile_subdag_contexts(rr,err));
    CHECK(rr.ready && !rr.waiting && rr.intent_count==2 && !rr.waiting_intents && rr.work.context_attachments==2 && rt::reconcile_timing(rr));
    auto status=owner.retained_subdag_status(); CHECK(status.intent_count==2 && status.matched_intents==2 && status.reconciled_prefix_nodes==15 && !status.dirty);
    REQUIRE(owner.snapshot(first,plan(first_output_memory,pool,mode),err)); CHECK(sd::science(first,rt::ab(),scratch,err) && first.mutations.size()==23); occurrences(owner,saved,1,false);
    fitch_test::frozen frozen{first};
    if (legacy) {
      memory_budget source{32*sd::mib}; graph c{}; REQUIRE(sd::tiny::emit(rt::third(),c,plan(source,pool,mode),err)); subdag_context_report immediate{}; REQUIRE(owner.add_subdag_contexts(c,1,immediate,err));
      CHECK(owner.node_count()==17 && owner.edge_count()==30 && owner.retained_subdag_status().intent_count==2 && owner.retained_subdag_status().dirty);
    } else { REQUIRE(stage(owner,rt::third(),1,options,sr,err,reorder)); staged(sr,2,8,9); CHECK(owner.node_count()==17 && owner.edge_count()==28); }
    graph dirty{}; CHECK(!owner.snapshot(dirty,plan(output_memory,pool,mode),err) && owner.usable());
    REQUIRE(owner.try_reconcile_subdag_contexts(rr,err)); CHECK(rr.ready && !rr.waiting && rr.work.context_attachments==(legacy ? 2u : 4u) && owner.edge_count()==32 && rt::reconcile_timing(rr));
    CHECK(frozen.unchanged(first)); occurrences(owner,saved,1,true); history complete{}; REQUIRE(complete.capture(owner)); status=owner.retained_subdag_status();
    REQUIRE(owner.try_reconcile_subdag_contexts(rr,err)); CHECK(rr.ready && !rr.waiting && !rr.work.context_attachments && complete.unchanged(owner) && same(status,owner.retained_subdag_status()));
    REQUIRE(owner.snapshot(last,plan(output_memory,pool,mode),err)); CHECK(sd::science(last,rt::abc(),scratch,err) && last.mutations.size()==38 && frozen.unchanged(first));
    // Output allocation is not a mutation of the retained canonical owner.
    { memory_budget short_memory{1}; graph short_output{}; CHECK(!owner.snapshot(short_output,plan(short_memory,pool,mode),err) && err.code==errc::resource_limit && owner.usable() && complete.unchanged(owner) && same(status,owner.retained_subdag_status())); }
    graph again{}; REQUIRE(owner.snapshot(again,plan(output_memory,pool,mode),err)); CHECK(sd::science(again,rt::abc(),scratch,err) && complete.unchanged(owner));
    bool unchanged=true; sd::tiny::legacy_unchanged(metrics,owner.metrics,unchanged); // Snapshot counters are outside this helper's legacy checks.
    CHECK(unchanged && !owner.metrics.fragment_calls);
  }
  CHECK(sd::science(first,rt::ab(),scratch,err) && sd::science(last,rt::abc(),scratch,err));
}
void all_root_waiting(storage_backend pool,genome_mode mode,bool reverse) {
  memory_budget state{64*sd::mib},output_memory{32*sd::mib},scratch{32*sd::mib}; error err{}; merge_dag owner{}; const auto options=plan(state,pool,mode); REQUIRE(seed(owner,options,err));
  retained_subdag_stage_report sr{}; REQUIRE(stage(owner,reverse ? sf::first() : sd::donor(),reverse ? 8 : 1,options,sr,err));
  REQUIRE(stage(owner,reverse ? sd::donor() : sf::first(),reverse ? 1 : 8,options,sr,err));
  CHECK(owner.node_count()==15 && owner.edge_count()==21); const auto status=owner.retained_subdag_status(); history before{}; REQUIRE(before.capture(owner)); retained_subdag_reconcile_report rr{};
  REQUIRE(owner.try_reconcile_subdag_contexts(rr,err)); CHECK(rr.waiting && !rr.ready && rr.waiting_intents==1 && rr.first_waiting==(reverse ? 0u : 1u) && rr.preflight_root_visits==2 && rr.preflight_matches==2 && !rr.work.context_attachments && !rr.processed_intents && before.unchanged(owner) && same(status,owner.retained_subdag_status()));
  REQUIRE(stage(owner,sf::second(),6,options,sr,err) && owner.try_reconcile_subdag_contexts(rr,err)); CHECK(rr.ready && rr.work.context_attachments==5);
  history done{}; REQUIRE(done.capture(owner)); REQUIRE(owner.try_reconcile_subdag_contexts(rr,err)); CHECK(rr.ready && !rr.work.context_attachments && done.unchanged(owner));
  graph output{}; REQUIRE(owner.snapshot(output,plan(output_memory,pool,mode),err)); CHECK(sd::science(output,rt::with_old_root(),scratch,err) && output.mutations.size()==37);
}
void weights_and_multiplicity(storage_backend pool,genome_mode mode,bool positive_first) {
  // Keep the frozen first snapshot's budget independent of later destinations.
  memory_budget state{64*sd::mib},first_output_memory{32*sd::mib},output_memory{64*sd::mib},scratch{32*sd::mib}; error err{}; merge_dag owner{}; const auto options=plan(state,pool,mode); REQUIRE(seed(owner,options,err)); prefix saved{}; REQUIRE(capture(owner,saved));
  auto a=sf::first(); a.arcs[8].weight=positive_first ? 0.0f : -0.0f; retained_subdag_stage_report sr{}; retained_subdag_reconcile_report rr{};
  REQUIRE(stage(owner,a,8,options,sr,err) && stage(owner,sf::second(),6,options,sr,err) && owner.try_reconcile_subdag_contexts(rr,err));
  a.arcs[8].weight=positive_first ? -0.0f : 0.0f; REQUIRE(stage(owner,a,8,options,sr,err)); staged(sr,2,3,2);
  REQUIRE(owner.try_reconcile_subdag_contexts(rr,err)); CHECK(rr.work.context_attachments==1); occurrences(owner,saved,2,false);
  REQUIRE(stage(owner,rt::third(),1,options,sr,err)); staged(sr,3,8,9); REQUIRE(owner.try_reconcile_subdag_contexts(rr,err)); CHECK(rr.work.context_attachments==5 && owner.retained_subdag_status().intent_count==4);
  occurrences(owner,saved,2,true); graph first{}; REQUIRE(owner.snapshot(first,plan(first_output_memory,pool,mode),err)); CHECK(sd::science(first,rt::abc(positive_first ? 0.0f : -0.0f),scratch,err)); fitch_test::frozen frozen{first};
  a.arcs[8].weight=-3.5f; REQUIRE(stage(owner,a,8,options,sr,err)); staged(sr,4,3,2); REQUIRE(owner.try_reconcile_subdag_contexts(rr,err)); CHECK(rr.work.context_attachments==2 && owner.retained_subdag_status().intent_count==5);
  occurrences(owner,saved,3,true); graph last{}; REQUIRE(owner.snapshot(last,plan(output_memory,pool,mode),err)); CHECK(sd::science(last,rt::abc(-3.5f),scratch,err) && frozen.unchanged(first));
  history done{}; REQUIRE(done.capture(owner)); REQUIRE(owner.try_reconcile_subdag_contexts(rr,err)); CHECK(!rr.work.context_attachments && done.unchanged(owner));
}
void failed(storage_backend pool,genome_mode mode,unsigned kind) {
  memory_budget state{32*sd::mib},output_memory{32*sd::mib},scratch{32*sd::mib}; auto options=plan(state,pool,mode); if (kind==1) options.max_nodes=16; if (kind==2) options.max_edges=31;
  error err{}; merge_dag owner{}; REQUIRE(seed(owner,options,err)); retained_subdag_stage_report sr{}; retained_subdag_reconcile_report rr{};
  REQUIRE(stage(owner,sf::first(),8,options,sr,err) && stage(owner,sf::second(),6,options,sr,err) && owner.try_reconcile_subdag_contexts(rr,err)); graph old{};
  REQUIRE(owner.snapshot(old,plan(output_memory,pool,mode),err)); fitch_test::frozen frozen{old};
  if (kind==2) { REQUIRE(stage(owner,rt::third(),1,options,sr,err)); CHECK(!owner.try_reconcile_subdag_contexts(rr,err) && err.code==errc::resource_limit && !owner.usable() && !rr.ready && !rr.waiting && owner.edge_count()==31); }
  else {
    void* held{}; if (kind==3) { const auto before=state.current(); auto* probe=state.allocate(1,err); REQUIRE(probe); const auto overhead=state.current()-before-1; state.deallocate(probe); held=state.allocate(size_t(state.limit()-state.current()-overhead),err); REQUIRE(held); }
    auto bad=kind ? rt::third() : sf::first(); if (!kind) bad.state[6][0]=2;
    CHECK(!stage(owner,bad,kind ? 1 : 8,options,sr,err) && !owner.usable() && sr.attempted && !sr.retained && !sr.local_staged && sr.problem==err.code);
    if (kind) CHECK(err.code==errc::resource_limit); if (held) state.deallocate(held);
  }
  CHECK(frozen.unchanged(old) && sd::science(old,rt::ab(),scratch,err)); graph absent{}; CHECK(!owner.snapshot(absent,plan(output_memory,pool,mode),err) && !owner.try_reconcile_subdag_contexts(rr,err));
}
void invalid_and_maps(storage_backend pool,genome_mode mode) {
  memory_budget sources{32*sd::mib},state{64*sd::mib}; error err{}; graph donor{}; REQUIRE(sd::tiny::emit(sf::first(),donor,plan(sources,pool,mode),err));
  constexpr uint64_t bad_edges[]{0,12,sd::none}; for (auto selected:bad_edges) { merge_dag owner{}; REQUIRE(seed(owner,plan(state,pool,mode),err)); retained_subdag_stage_report sr{}; CHECK(!owner.stage_subdag_contexts(donor,selected,sr,err) && !owner.usable() && !sr.retained && !sr.attempted); }
  merge_dag uninitialized{},unseeded{},ordinary{}; retained_subdag_stage_report sr{}; retained_subdag_reconcile_report rr{};
  CHECK(!uninitialized.stage_subdag_contexts(donor,8,sr,err)); REQUIRE(unseeded.initialize(plan(state,pool,mode),err)); CHECK(!unseeded.stage_subdag_contexts(donor,8,sr,err) && !unseeded.usable());
  REQUIRE(seed(ordinary,plan(state,pool,mode),err)); CHECK(!ordinary.retained_subdag_status().dirty && !ordinary.retained_subdag_status().intent_count); REQUIRE(ordinary.try_reconcile_subdag_contexts(rr,err)); CHECK(rr.ready && !rr.waiting && !rr.work.context_attachments);
}
void bound_maps(storage_backend pool,genome_mode mode) {
  memory_budget sources{32*sd::mib},atlas_memory{32*sd::mib},fragment_memory{16*sd::mib},state{64*sd::mib},output_memory{32*sd::mib},scratch{32*sd::mib}; error err{};
  graph base{},original{},output{}; REQUIRE(sd::tiny::emit(sd::without_second_parent(sd::base()),base,plan(sources,pool,mode),err)); anchored_source atlas{}; merge_dag owner{}; anchor_handle old{},after{}; anchored_extraction_metrics extracted{};
  REQUIRE(atlas.initialize(base,77,plan(atlas_memory,pool,mode),err) && owner.initialize(plan(state,pool,mode),err) && owner.bind_source(atlas,err) && owner.prepare_anchor(4,old,err) && atlas.extract(old,original,plan(fragment_memory,pool,mode),extracted,err));
  const merge_node* nodes[10]{}; const merge_edge* edges[9]{}; for (unsigned n=0;n<10;++n) nodes[n]=&owner.node_at(n); for (unsigned e=0;e<9;++e) edges[e]=&owner.edge_at(e);
  retained_subdag_stage_report sr{}; retained_subdag_reconcile_report rr{}; const auto options=plan(state,pool,mode);
  REQUIRE(stage(owner,sf::first(),8,options,sr,err) && stage(owner,sf::second(),6,options,sr,err) && owner.try_reconcile_subdag_contexts(rr,err) && stage(owner,rt::third(),1,options,sr,err) && owner.try_reconcile_subdag_contexts(rr,err));
  REQUIRE(owner.prepare_anchor(4,after,err) && owner.add_anchored(old,original,err)); CHECK(!owner.retained_subdag_status().dirty);
  for (unsigned n=0;n<10;++n) CHECK(nodes[n]==&owner.node_at(n)); for (unsigned e=0;e<9;++e) CHECK(edges[e]==&owner.edge_at(e));
  REQUIRE(owner.snapshot(output,plan(output_memory,pool,mode),err)); CHECK(sd::science(output,sd::without_second_parent(rt::abc()),scratch,err));
}
} // namespace
int main() {
  constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra}; constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};
  for (auto pool:pools) for (auto mode:modes) {
    successful(pool,mode,false,false,false); successful(pool,mode,true,true,false); successful(pool,mode,false,false,true);
    all_root_waiting(pool,mode,false); all_root_waiting(pool,mode,true); weights_and_multiplicity(pool,mode,false); weights_and_multiplicity(pool,mode,true);
    for (unsigned kind=0;kind<4;++kind) failed(pool,mode,kind); invalid_and_maps(pool,mode); bound_maps(pool,mode);
  }
  if (!failures) puts("retained DAG root waiting/backfill/history/weight/lifetime/poison/map tests passed"); return failures ? 1 : 0;
}
