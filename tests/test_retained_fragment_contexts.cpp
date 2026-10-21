#include "retained_subdag_fixture.hpp"
#include <stdio.h>
using namespace ogi_phylo;
namespace rt=retained_test;
namespace sf=subdags_test;
namespace sd=subdag_test;
namespace {
int failures{};
void check(bool value,int line) { if (!value) { fprintf(stderr,"retained fragment native assertion at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
load_options plan(memory_budget& memory,storage_backend pool,genome_mode mode,uint64_t nodes=1024,uint64_t edges=4096) {
  return {.memory=&memory,.storage=pool,.genomes=mode,.workers=1,.max_nodes=nodes,.max_edges=edges};
}
// The actual boundary differs, but both fragments reconstruct the SAME W/ac.
sd::model fragment(bool boundary=true,float weight=19) {
  auto source=sf::first(); if (!boundary) source.state[4][0]=0;
  auto out=sd::selected(source,8); out.arcs[0].weight=weight; return out;
}
sd::model whole(float weight=19) { auto out=rt::abc(weight); out.arcs[3].weight=11; out.arcs[5].weight=14; out.arcs[28].weight=-3.5f; return out; }
uint64_t edge(const merge_dag& owner,uint64_t parent,uint64_t child) {
  for (uint64_t e=0;e<owner.edge_count();++e) if (owner.edge_at(e).parent==parent && owner.edge_at(e).child==child) return e;
  return sd::none;
}
struct history {
  uint64_t nodes{},edges{},nc[32]{},ec[64]{}; uint32_t weights[64]{};
  const merge_node* np[32]{}; const merge_edge* ep[64]{};
  bool capture(const merge_dag& owner) {
    nodes=owner.node_count(); edges=owner.edge_count(); if (nodes>32 || edges>64) return false;
    for (uint64_t n=0;n<nodes;++n) { nc[n]=owner.node_at(n).source_count; np[n]=&owner.node_at(n); }
    for (uint64_t e=0;e<edges;++e) { ec[e]=owner.edge_at(e).source_count; weights[e]=sd::tiny::bits(owner.edge_at(e).weight); ep[e]=&owner.edge_at(e); }
    return true;
  }
  bool unchanged(const merge_dag& owner) const {
    if (nodes!=owner.node_count() || edges!=owner.edge_count()) return false;
    for (uint64_t n=0;n<nodes;++n) if (nc[n]!=owner.node_at(n).source_count || np[n]!=&owner.node_at(n)) return false;
    for (uint64_t e=0;e<edges;++e) if (ec[e]!=owner.edge_at(e).source_count || weights[e]!=sd::tiny::bits(owner.edge_at(e).weight) || ep[e]!=&owner.edge_at(e)) return false;
    return true;
  }
};
struct roles {
  uint64_t id[17]{},arcs[12]{}; const merge_node* np[11]{}; const merge_edge* ep[12]{};
  bool seed(const merge_dag& owner) {
    const auto base=sd::base();
    for (unsigned a=0;a<12;++a) {
      uint64_t found=sd::none; for (uint64_t e=0;e<owner.edge_count();++e) if (sd::tiny::bits(owner.edge_at(e).weight)==sd::tiny::bits(base.arcs[a].weight)) found=e;
      if (found==sd::none) return false; arcs[a]=found; ep[a]=&owner.edge_at(found); id[base.arcs[a].parent]=ep[a]->parent; id[base.arcs[a].child]=ep[a]->child;
    }
    for (unsigned n=0;n<11;++n) np[n]=&owner.node_at(id[n]); return true;
  }
  bool added(const merge_dag& owner,bool full) {
    for (unsigned n=11;n<17;++n) id[n]=sd::none;
    for (uint64_t e=0;e<owner.edge_count();++e) { const auto& a=owner.edge_at(e);
      if (a.parent==id[3] && a.child!=id[4] && a.child!=id[9]) id[12]=a.child;
      if (full && a.parent==id[1] && a.child!=id[3] && a.child!=id[10]) id[15]=a.child;
    }
    if (id[12]==sd::none || (full && id[15]==sd::none)) return false;
    for (uint64_t e=0;e<owner.edge_count();++e) { const auto& a=owner.edge_at(e);
      if (a.parent==id[12]) { if (a.weight==20) id[13]=a.child; else if (a.weight==22) id[14]=a.child; else if (a.child!=id[7]) id[11]=a.child; }
      if (full && a.parent==id[15] && a.child!=id[9] && a.child!=id[12]) id[16]=a.child;
    }
    for (unsigned n=11;n<(full ? 17u : 15u);++n) if (id[n]==sd::none) return false; return true;
  }
};
bool add_literal(merge_dag& owner,const sd::model& literal,const load_options& options,error& err) {
  memory_budget memory{32*sd::mib}; graph source{};
  if (!sd::tiny::emit(literal,source,plan(memory,options.storage,options.genomes),err)) return false;
  fitch_test::frozen frozen{source}; const bool result=owner.add(source,err); CHECK(frozen.unchanged(source)); return result;
}
bool seed(merge_dag& owner,const load_options& options,error& err) { return owner.initialize(options,err) && add_literal(owner,sd::base(),options,err); }
bool stage(merge_dag& owner,const sd::model& literal,const load_options& options,retained_fragment_stage_report& report,error& err,bool reorder=false) {
  memory_budget memory{32*sd::mib}; graph source{};
  const auto input=reorder ? sd::reordered(literal) : literal;
  if (!sd::tiny::emit(input,source,plan(memory,options.storage==storage_backend::chain ? storage_backend::cdra : storage_backend::chain,
      options.genomes==genome_mode::shared ? genome_mode::copied : genome_mode::shared),err)) return false;
  fitch_test::frozen frozen{source}; const bool result=owner.stage_fragment_contexts(source,report,err); CHECK(frozen.unchanged(source)); return result;
}
bool stage_b(merge_dag& owner,const load_options& options,error& err) {
  memory_budget memory{32*sd::mib}; graph source{}; retained_subdag_stage_report report{};
  if (!sd::tiny::emit(sf::second(),source,plan(memory,options.storage,options.genomes),err)) return false;
  fitch_test::frozen frozen{source}; const bool result=owner.stage_subdag_contexts(source,6,report,err); CHECK(frozen.unchanged(source));
  CHECK(!result || (report.retained && report.local_staged && report.work.local_nodes==6 && report.work.internal_edges==7)); return result;
}
void staged(const retained_fragment_stage_report& r,uint64_t index,bool boundary) {
  uint64_t remaining=r.total_ns; bool timing=true;
  const uint64_t phases[]{r.work.setup_ns,r.work.validation_ns,r.work.local_ns,r.work.context_ns,r.work.statistics_ns};
  for (auto phase:phases) { if (phase>remaining) timing=false; else remaining-=phase; }
  CHECK(r.attempted && r.local_staged && r.retained && r.intent_index==index && r.intent_count==index+1 && r.source_nodes==4 && r.source_edges==3 && r.problem==errc::none);
  CHECK(r.work.local_nodes==3 && r.work.internal_edges==2 && !r.work.context_attachments && !r.work.context_node_scans && r.work.projection.edges==3 &&
    r.work.projection.mutation_records==(boundary ? 4u : 3u) && r.work.projection.allele_values==(boundary ? 4u : 3u) && timing);
}
void prepared(const snapshot_plan_report& r,bool hit,uint64_t nodes,uint64_t edges) {
  CHECK(r.attempted && r.valid && r.hit==hit && r.built==!hit && r.source_nodes==nodes && r.source_edges==edges && r.active_edges==edges && r.problem==errc::none);
  if (hit) CHECK(!r.key_ns && !r.order_ns && !r.clade_ns && !r.edge_sort_ns && !r.mutation_count_ns && !r.mutation_count_edges);
}
void occurrences(const merge_dag& owner,const roles& map,unsigned count) {
  const uint64_t counts[]{2,2,2,1,1,1,3+count,3,3+count,2,2,count,1,2,2,1,1};
  for (unsigned n=0;n<17;++n) CHECK(owner.node_at(map.id[n]).source_count==counts[n]);
  for (unsigned n=0;n<11;++n) CHECK(map.np[n]==&owner.node_at(map.id[n]));
  const auto expected=whole();
  for (unsigned a=0;a<32;++a) { const auto found=edge(owner,map.id[expected.arcs[a].parent],map.id[expected.arcs[a].child]); REQUIRE(found!=sd::none);
    const uint64_t wanted=a<12 ? 1+((a==0 || a==2 || a==3 || a==5) ? 1 : 0) : a<14 || a==22 || a==31 ? count : a>=17 && a<=20 ? 2 : 1;
    CHECK(owner.edge_at(found).source_count==wanted); if (a<12) CHECK(map.ep[a]==&owner.edge_at(found));
  }
}
void successful(storage_backend pool,genome_mode mode,bool boundary) {
  // Each frozen output owns its budget; dense science precedes its freeze.
  memory_budget state{64*sd::mib},first_memory{32*sd::mib},last_memory{32*sd::mib},scratch{32*sd::mib}; graph first{},last{}; error err{};
  { auto options=plan(state,pool,mode); options.force_hash_collisions=true; merge_dag owner{}; roles map{}; REQUIRE(seed(owner,options,err) && map.seed(owner));
    { memory_budget memory{32*sd::mib}; graph output{}; snapshot_plan_report r{}; REQUIRE(owner.snapshot_prepared(output,plan(memory,pool,mode),r,err)); prepared(r,false,11,12); }
    const auto legacy=owner.metrics; const float zero=boundary ? -0.0f : 0.0f; retained_fragment_stage_report sr{}; retained_subdag_reconcile_report rr{};
    REQUIRE(stage(owner,fragment(boundary,zero),options,sr,err,boundary)); staged(sr,0,boundary); CHECK(owner.node_count()==12 && owner.edge_count()==14);
    history waiting{}; REQUIRE(waiting.capture(owner)); REQUIRE(owner.try_reconcile_subdag_contexts(rr,err));
    CHECK(rr.waiting && !rr.ready && rr.first_waiting==0 && rr.waiting_intents==1 && !rr.processed_intents && !rr.work.context_attachments && waiting.unchanged(owner) && owner.usable());
    { memory_budget memory{32*sd::mib}; graph absent{}; snapshot_plan_report r{}; CHECK(!owner.snapshot_prepared(absent,plan(memory,pool,mode),r,err) && !r.attempted && !absent.memory && owner.usable()); }
    REQUIRE(stage_b(owner,options,err) && owner.try_reconcile_subdag_contexts(rr,err)); CHECK(rr.ready && rr.work.context_attachments==2 && owner.node_count()==15 && owner.edge_count()==23);
    bool unchanged=true; sd::tiny::legacy_unchanged(legacy,owner.metrics,unchanged); CHECK(unchanged);
    snapshot_plan_report old{}; REQUIRE(owner.snapshot_prepared(first,plan(first_memory,pool,mode),old,err)); prepared(old,false,15,23); CHECK(old.invalidated && sd::science(first,rt::ab(zero),scratch,err)); fitch_test::frozen frozen{first};
    REQUIRE(add_literal(owner,rt::third(),options,err)); CHECK(owner.node_count()==17 && owner.edge_count()==30 && owner.retained_subdag_status().intent_count==2 && owner.retained_subdag_status().dirty);
    REQUIRE(owner.try_reconcile_subdag_contexts(rr,err)); CHECK(rr.ready && rr.processed_intents==2 && rr.work.context_node_scans==4 && rr.work.context_attachments==2); REQUIRE(map.added(owner,true)); occurrences(owner,map,1);
    snapshot_plan_report rebuilt{}; REQUIRE(owner.snapshot_prepared(last,plan(last_memory,pool,mode),rebuilt,err)); prepared(rebuilt,false,17,32);
    CHECK(rebuilt.invalidated && frozen.unchanged(first)); CHECK(sd::science(last,whole(zero),scratch,err) && last.mutations.size()==38); fitch_test::frozen last_frozen{last};
    for (unsigned repeat=0;repeat<2;++repeat) {
      const float weight=repeat ? -3.5f : boundary ? 0.0f : -0.0f;
      REQUIRE(stage(owner,fragment(!boundary,weight),options,sr,err)); staged(sr,2+repeat,!boundary);
      REQUIRE(owner.try_reconcile_subdag_contexts(rr,err)); CHECK(rr.ready && rr.processed_intents==1 && rr.work.context_attachments==2 && owner.node_count()==17 && owner.edge_count()==32); occurrences(owner,map,2+repeat);
      memory_budget memory{32*sd::mib}; graph output{}; snapshot_plan_report hit{}; REQUIRE(owner.snapshot_prepared(output,plan(memory,pool,mode),hit,err)); prepared(hit,true,17,32);
      CHECK(frozen.unchanged(first) && last_frozen.unchanged(last)); CHECK(sd::science(output,whole(repeat ? -3.5f : zero),scratch,err));
      history before{}; REQUIRE(before.capture(owner)); REQUIRE(owner.try_reconcile_subdag_contexts(rr,err)); CHECK(rr.ready && !rr.processed_intents && !rr.work.context_attachments && before.unchanged(owner));
    }
    CHECK(owner.metrics.graphs_added==2 && owner.metrics.source_nodes==23 && owner.metrics.source_edges==27 && owner.metrics.add_calls==2 && !owner.metrics.fragment_calls);
  }
  CHECK(!state.current()); CHECK(sd::science(first,rt::ab(boundary ? -0.0f : 0.0f),scratch,err)); CHECK(sd::science(last,whole(boundary ? -0.0f : 0.0f),scratch,err));
}
void waiting_and_legacy(storage_backend pool,genome_mode mode) {
  memory_budget state{64*sd::mib},output_memory{32*sd::mib},scratch{32*sd::mib}; const auto options=plan(state,pool,mode); error err{}; merge_dag owner{}; REQUIRE(seed(owner,options,err)); roles map{}; REQUIRE(map.seed(owner));
  const auto tree=sd::without_second_parent(sd::base()); const auto matching=sd::tiny::fragment(tree,4); retained_fragment_stage_report sr{};
  REQUIRE(stage(owner,matching,options,sr,err) && stage(owner,fragment(),options,sr,err)); history before{}; REQUIRE(before.capture(owner)); retained_subdag_reconcile_report rr{};
  REQUIRE(owner.try_reconcile_subdag_contexts(rr,err)); CHECK(rr.waiting && rr.first_waiting==1 && rr.preflight_matches==1 && !rr.work.context_attachments && !rr.processed_intents && before.unchanged(owner));
  REQUIRE(stage_b(owner,options,err) && owner.try_reconcile_subdag_contexts(rr,err)); CHECK(rr.ready && rr.work.context_attachments==3 && owner.edge_at(map.arcs[8]).source_count==2);
  graph output{}; REQUIRE(owner.snapshot(output,plan(output_memory,pool,mode),err)); CHECK(sd::science(output,rt::ab(),scratch,err));
  // The old one-shot API keeps its eager behavior and own legacy counters.
  memory_budget old_memory{64*sd::mib},donor_memory{32*sd::mib},fragment_memory{16*sd::mib},snapshot_memory{32*sd::mib}; merge_dag old{}; graph donor{},compact{},snapshot{};
  REQUIRE(seed(old,plan(old_memory,pool,mode),err) && sd::tiny::emit(sf::second(),donor,plan(donor_memory,pool,mode),err)); subdag_context_report selected{};
  REQUIRE(old.add_subdag_contexts(donor,6,selected,err) && sd::tiny::emit(fragment(),compact,plan(fragment_memory,pool,mode),err) && old.add_fragment_contexts(compact,err));
  CHECK(old.metrics.fragment_calls==1 && old.metrics.fragment_successes==1 && !old.retained_subdag_status().intent_count);
  REQUIRE(old.snapshot(snapshot,plan(snapshot_memory,pool,mode),err)); CHECK(sd::science(snapshot,rt::ab(),scratch,err));
}
void failed(storage_backend pool,genome_mode mode,unsigned kind) {
  memory_budget state{32*sd::mib},source_memory{32*sd::mib},output_memory{32*sd::mib},scratch{32*sd::mib}; auto options=plan(state,pool,mode); if (kind==7) options.max_nodes=11;
  merge_dag owner{}; error err{}; REQUIRE(seed(owner,options,err)); graph old{}; REQUIRE(owner.snapshot(old,plan(output_memory,pool,mode),err)); fitch_test::frozen frozen{old};
  auto literal=fragment(); if (kind==2) literal.state[2][0]=2;
  if (kind==4) literal=sd::without_second_parent(sd::base());
  if (kind==5) { literal={}; literal.nodes=3; literal.name[2]='a'; sd::add(literal,0,1,0,1); sd::add(literal,1,2,0,2); }
  if (kind==9) literal=sd::base();
  graph source{}; REQUIRE(sd::tiny::emit(literal,source,plan(source_memory,pool,mode),err));
  if (kind==0) source.nodes[1].genome={};
  if (kind==1) source.nodes[0].genome={sd::none,sd::none};
  if (kind==3) { source.nodes[2].samples_begin=0; source.nodes[2].sample_count=2; }
  if (kind==6) source.strings[source.reference_sequence.offset]='C';
  void* held{}; if (kind==8) { const auto before=state.current(); auto* probe=state.allocate(1,err); REQUIRE(probe); const auto overhead=state.current()-before-1; state.deallocate(probe); held=state.allocate(size_t(state.limit()-state.current()-overhead),err); REQUIRE(held); }
  fitch_test::frozen source_frozen{source}; retained_fragment_stage_report r{}; CHECK(!owner.stage_fragment_contexts(source,r,err));
  CHECK(r.attempted && !r.local_staged && !r.retained && r.intent_index==sd::none && !r.intent_count && r.source_nodes==source.nodes.size() && r.source_edges==source.edges.size() && r.problem==err.code && !owner.usable());
  CHECK(source_frozen.unchanged(source)); if (held) state.deallocate(held);
  CHECK(frozen.unchanged(old)); CHECK(sd::science(old,sd::base(),scratch,err)); graph absent{}; snapshot_plan_report rejected{};
  CHECK(!owner.snapshot_prepared(absent,plan(source_memory,pool,mode),rejected,err) && !rejected.attempted && !absent.memory && !owner.metrics.fragment_calls);
}
void late_failure_and_guards(storage_backend pool,genome_mode mode) {
  memory_budget state{64*sd::mib},source_memory{32*sd::mib},output_memory{32*sd::mib},scratch{32*sd::mib}; auto options=plan(state,pool,mode,1024,31); error err{}; merge_dag owner{};
  REQUIRE(seed(owner,options,err)); retained_fragment_stage_report sr{}; retained_subdag_reconcile_report rr{};
  REQUIRE(stage(owner,fragment(),options,sr,err) && stage_b(owner,options,err) && owner.try_reconcile_subdag_contexts(rr,err)); graph old{};
  REQUIRE(owner.snapshot(old,plan(output_memory,pool,mode),err)); fitch_test::frozen frozen{old}; REQUIRE(add_literal(owner,rt::third(),options,err));
  CHECK(!owner.try_reconcile_subdag_contexts(rr,err) && !owner.usable() && owner.edge_count()==31 && rr.processed_intents==1 && rr.work.context_attachments==2 && !rr.ready && !rr.waiting);
  CHECK(frozen.unchanged(old)); CHECK(sd::science(old,rt::ab(),scratch,err));
  graph source{}; REQUIRE(sd::tiny::emit(fragment(),source,plan(source_memory,pool,mode),err)); merge_dag empty{},unseeded{}; retained_fragment_stage_report r{};
  CHECK(!empty.stage_fragment_contexts(source,r,err) && !r.attempted && !r.retained && r.source_nodes==4 && r.source_edges==3);
  REQUIRE(unseeded.initialize(plan(state,pool,mode),err)); CHECK(!unseeded.stage_fragment_contexts(source,r,err) && !r.attempted && !r.retained && !unseeded.usable());
}
void bound_maps(storage_backend pool,genome_mode mode) {
  memory_budget source{32*sd::mib},atlas_memory{32*sd::mib},fragment_memory{16*sd::mib},state{64*sd::mib},output_memory{32*sd::mib},scratch{32*sd::mib}; error err{}; graph base{},original{},output{};
  REQUIRE(sd::tiny::emit(sd::without_second_parent(sd::base()),base,plan(source,pool,mode),err)); anchored_source atlas{}; merge_dag owner{}; anchor_handle anchor{},again{}; anchored_extraction_metrics extraction{};
  REQUIRE(atlas.initialize(base,77,plan(atlas_memory,pool,mode),err) && owner.initialize(plan(state,pool,mode),err) && owner.bind_source(atlas,err) && owner.prepare_anchor(4,anchor,err) && atlas.extract(anchor,original,plan(fragment_memory,pool,mode),extraction,err));
  const merge_node* nodes[10]{}; const merge_edge* edges[9]{}; for (unsigned n=0;n<10;++n) nodes[n]=&owner.node_at(n); for (unsigned e=0;e<9;++e) edges[e]=&owner.edge_at(e);
  retained_fragment_stage_report sr{}; retained_subdag_reconcile_report rr{}; const auto options=plan(state,pool,mode);
  REQUIRE(stage(owner,fragment(),options,sr,err) && stage_b(owner,options,err) && owner.try_reconcile_subdag_contexts(rr,err) && owner.prepare_anchor(4,again,err) && owner.add_anchored(anchor,original,err));
  for (unsigned n=0;n<10;++n) CHECK(nodes[n]==&owner.node_at(n)); for (unsigned e=0;e<9;++e) CHECK(edges[e]==&owner.edge_at(e));
  REQUIRE(owner.snapshot(output,plan(output_memory,pool,mode),err)); CHECK(sd::science(output,sd::without_second_parent(rt::ab()),scratch,err));
}
} // namespace
int main() {
  constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra}; constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};
  for (auto pool:pools) for (auto mode:modes) { successful(pool,mode,false); successful(pool,mode,true); waiting_and_legacy(pool,mode); bound_maps(pool,mode);
    if ((pool==storage_backend::chain && mode==genome_mode::copied) || (pool==storage_backend::cdra && mode==genome_mode::shared)) { for (unsigned kind=0;kind<10;++kind) failed(pool,mode,kind); late_failure_and_guards(pool,mode); }
  }
  if (!failures) puts("retained compact fragment boundary/history/waiting/backfill/cache/failure/map tests passed"); return failures ? 1 : 0;
}
