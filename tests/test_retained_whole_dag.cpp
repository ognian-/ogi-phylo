#include "retained_subdag_fixture.hpp"
#include <stdio.h>
using namespace ogi_phylo;
namespace rt=retained_test;
namespace sf=subdags_test;
namespace sd=subdag_test;
namespace {
int failures{};
void check(bool value,int line) { if (!value) { fprintf(stderr,"retained whole-DAG assertion at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
load_options plan(memory_budget& memory,storage_backend pool,genome_mode mode) { return {.memory=&memory,.storage=pool,.genomes=mode,.workers=1,.max_nodes=1024,.max_edges=4096}; }
// Complete C has TWO actual incoming boundaries, not one selected root weight.
sd::model whole(float p2=-0.0f) { auto out=rt::abc(); out.arcs[3].weight=11; out.arcs[5].weight=14; out.arcs[28].weight=-3.5f; out.arcs[29].weight=p2; return out; }
uint64_t edge(const merge_dag& owner,uint64_t p,uint64_t c) { for (uint64_t e=0;e<owner.edge_count();++e) if (owner.edge_at(e).parent==p && owner.edge_at(e).child==c) return e; return sd::none; }
struct roles {
  uint64_t ids[17]{},arcs[12]{}; const merge_node* nodes[11]{}; const merge_edge* edges[12]{};
  bool seed(const merge_dag& owner) {
    const auto literal=sd::base();
    for (unsigned a=0;a<12;++a) { auto found=sd::none; for (uint64_t e=0;e<owner.edge_count();++e) if (sd::tiny::bits(owner.edge_at(e).weight)==sd::tiny::bits(literal.arcs[a].weight)) found=e;
      if (found==sd::none) return false; arcs[a]=found; edges[a]=&owner.edge_at(found); ids[literal.arcs[a].parent]=edges[a]->parent; ids[literal.arcs[a].child]=edges[a]->child; }
    for (unsigned n=0;n<11;++n) nodes[n]=&owner.node_at(ids[n]); return true;
  }
  bool added(const merge_dag& owner,bool full) {
    for (unsigned n=11;n<17;++n) ids[n]=sd::none;
    for (uint64_t e=0;e<owner.edge_count();++e) { const auto& arc=owner.edge_at(e);
      if (arc.parent==ids[3] && arc.child!=ids[4] && arc.child!=ids[9]) ids[12]=arc.child;
      if (full && arc.parent==ids[1] && arc.child!=ids[3] && arc.child!=ids[10]) ids[15]=arc.child;
    }
    if (ids[12]==sd::none || (full && ids[15]==sd::none)) return false;
    for (uint64_t e=0;e<owner.edge_count();++e) { const auto& arc=owner.edge_at(e);
      if (arc.parent==ids[12]) { if (arc.weight==20) ids[13]=arc.child; else if (arc.weight==22) ids[14]=arc.child; else if (arc.child!=ids[7]) ids[11]=arc.child; }
      if (full && arc.parent==ids[15] && arc.child!=ids[9] && arc.child!=ids[12]) ids[16]=arc.child;
    }
    for (unsigned n=11;n<(full ? 17u : 15u);++n) if (ids[n]==sd::none) return false; return true;
  }
};
void occurrences(const merge_dag& owner,const roles& map,unsigned copies) {
  CHECK(owner.node_count()==17 && owner.edge_count()==32);
  const uint64_t counts[]{1+copies,1+copies,1+copies,1,1,1,3+copies,2+copies,3+copies,1+copies,1+copies,1,1,1+copies,1+copies,copies,copies};
  for (unsigned n=0;n<17;++n) CHECK(owner.node_at(map.ids[n]).source_count==counts[n]);
  for (unsigned n=0;n<11;++n) CHECK(map.nodes[n]==&owner.node_at(map.ids[n]));
  const auto expected=whole();
  for (unsigned e=0;e<32;++e) { const auto found=edge(owner,map.ids[expected.arcs[e].parent],map.ids[expected.arcs[e].child]); REQUIRE(found!=sd::none);
    const auto count=e<12 ? 1+((e==0 || e==2 || e==3 || e==5) ? copies : 0) : e>=17 && e<=20 ? 1+copies : e>=23 && e<=29 ? copies : 1;
    CHECK(owner.edge_at(found).source_count==count); if (e<12) CHECK(map.edges[e]==&owner.edge_at(found)); }
}
bool add_literal(merge_dag& owner,const sd::model& literal,const load_options& options,error& err,unsigned caches=0,bool reorder=false) {
  memory_budget memory{32*sd::mib}; graph source{}; const auto input=reorder ? sd::reordered(literal) : literal;
  if (!sd::tiny::emit(input,source,plan(memory,options.storage==storage_backend::chain ? storage_backend::cdra : storage_backend::chain,options.genomes),err)) return false;
  if (caches) { source.nodes[source.root].genome={__UINT64_MAX__,__UINT64_MAX__}; for (uint64_t n=1;n<source.nodes.size();++n) source.nodes[n].genome=caches==1 ? genome_handle{} : genome_handle{__UINT64_MAX__,__UINT64_MAX__}; }
  fitch_test::frozen frozen{source}; const auto result=owner.add(source,err); CHECK(frozen.unchanged(source)); return result;
}
bool seed(merge_dag& owner,const load_options& options,error& err,roles* map=nullptr) { return owner.initialize(options,err) && add_literal(owner,sd::base(),options,err) && (!map || map->seed(owner)); }
bool stage(merge_dag& owner,const sd::model& literal,uint64_t selected,const load_options& options,error& err) {
  memory_budget memory{32*sd::mib}; graph source{}; retained_subdag_stage_report report{}; return sd::tiny::emit(literal,source,plan(memory,options.storage,options.genomes),err) && owner.stage_subdag_contexts(source,selected,report,err);
}
bool ready_ab(merge_dag& owner,const load_options& options,error& err) { retained_subdag_reconcile_report report{}; return stage(owner,sf::first(),8,options,err) && stage(owner,sf::second(),6,options,err) && owner.try_reconcile_subdag_contexts(report,err) && report.ready && report.work.context_attachments==2; }
void prepared(const snapshot_plan_report& r,bool hit,uint64_t nodes,uint64_t edges) {
  CHECK(r.attempted && r.valid && r.hit==hit && r.built==!hit && r.source_nodes==nodes && r.source_edges==edges && r.active_edges==edges && r.mutation_write_edges==edges && r.problem==errc::none);
  if (hit) CHECK(!r.key_ns && !r.order_ns && !r.clade_ns && !r.edge_sort_ns && !r.mutation_count_ns && !r.clade_assignments && !r.mutation_count_edges);
}
void successful(storage_backend pool,genome_mode mode,bool reorder,unsigned caches) {
  memory_budget state{64*sd::mib},first_memory{32*sd::mib},last_memory{32*sd::mib},scratch{32*sd::mib}; graph first{},last{}; error err{};
  { auto options=plan(state,pool,mode); options.force_hash_collisions=true; merge_dag owner{}; roles map{}; REQUIRE(seed(owner,options,err,&map) && ready_ab(owner,options,err) && map.added(owner,false));
    snapshot_plan_report old{}; REQUIRE(owner.snapshot_prepared(first,plan(first_memory,pool,mode),old,err)); prepared(old,false,15,23); CHECK(sd::science(first,rt::ab(),scratch,err)); fitch_test::frozen frozen{first};
    const auto before=owner.metrics; REQUIRE(add_literal(owner,rt::third(),options,err,caches,reorder)); const auto status=owner.retained_subdag_status();
    CHECK(owner.node_count()==17 && owner.edge_count()==30 && status.intent_count==2 && status.matched_intents==2 && status.reconciled_prefix_nodes==15 && status.dirty && owner.metrics.graphs_added==2 && owner.metrics.source_nodes==23 && owner.metrics.source_edges==27 && owner.metrics.add_calls==2 && owner.metrics.duplicate_nodes-before.duplicate_nodes==9 && owner.metrics.duplicate_edges-before.duplicate_edges==8);
    { memory_budget memory{32*sd::mib}; graph dirty{}; snapshot_plan_report rejected{}; CHECK(!owner.snapshot_prepared(dirty,plan(memory,pool,mode),rejected,err) && !rejected.attempted && owner.usable() && !dirty.memory); }
    retained_subdag_reconcile_report reconciled{}; REQUIRE(owner.try_reconcile_subdag_contexts(reconciled,err)); CHECK(reconciled.ready && !reconciled.waiting && reconciled.intent_count==2 && reconciled.processed_intents==2 && reconciled.preflight_node_scans==4 && reconciled.work.context_node_scans==4 && reconciled.work.context_attachments==2);
    REQUIRE(map.added(owner,true)); occurrences(owner,map,1); snapshot_plan_report rebuilt{}; REQUIRE(owner.snapshot_prepared(last,plan(last_memory,pool,mode),rebuilt,err)); prepared(rebuilt,false,17,32); CHECK(rebuilt.invalidated && frozen.unchanged(first) && sd::science(last,whole(),scratch,err)); fitch_test::frozen last_frozen{last};
    for (unsigned repeat=0;repeat<2;++repeat) { auto c=rt::third(); c.arcs[1].weight=repeat ? -7.0f : 0.0f; const auto previous=owner.metrics; REQUIRE(add_literal(owner,c,options,err,caches,!reorder));
      CHECK(!owner.retained_subdag_status().dirty && owner.retained_subdag_status().intent_count==2 && owner.metrics.graphs_added==3+repeat && owner.metrics.source_nodes==35+12*repeat && owner.metrics.source_edges==42+15*repeat && owner.metrics.duplicate_nodes-previous.duplicate_nodes==11 && owner.metrics.duplicate_edges-previous.duplicate_edges==15);
      retained_subdag_reconcile_report none{}; REQUIRE(owner.try_reconcile_subdag_contexts(none,err)); CHECK(none.ready && !none.preflight_node_scans && !none.work.context_attachments && !none.processed_intents); occurrences(owner,map,2+repeat);
      memory_budget memory{32*sd::mib}; graph output{}; snapshot_plan_report hit{}; REQUIRE(owner.snapshot_prepared(output,plan(memory,pool,mode),hit,err)); prepared(hit,true,17,32); CHECK(hit.plan_bytes==rebuilt.plan_bytes && frozen.unchanged(first) && last_frozen.unchanged(last) && sd::science(output,whole(repeat ? -7.0f : -0.0f),scratch,err));
    }
  } CHECK(!state.current() && sd::science(first,rt::ab(),scratch,err) && sd::science(last,whole(),scratch,err));
}
void failed(storage_backend pool,genome_mode mode,unsigned kind) {
  memory_budget state{32*sd::mib},output{32*sd::mib},source_memory{32*sd::mib},scratch{32*sd::mib}; auto options=plan(state,pool,mode); if (kind==4) options.max_nodes=16; if (kind==5) options.max_edges=31; error err{};
  { merge_dag owner{}; REQUIRE(seed(owner,options,err) && ready_ab(owner,options,err)); graph old{}; snapshot_plan_report first{}; REQUIRE(owner.snapshot_prepared(old,plan(output,pool,mode),first,err)); fitch_test::frozen frozen{old};
    auto literal=rt::third(); if (kind==0) literal.name[11]='f'; if (kind==1) literal.state[7][0]=2; graph source{}; REQUIRE(sd::tiny::emit(literal,source,plan(source_memory,pool,mode),err));
    if (kind==2) source.strings[source.reference_sequence.offset]='C';
    if (kind==3) { REQUIRE(source.edges[14].mutation_count); source.alleles[source.mutations[source.edges[14].mutation_begin].alleles_begin]=1; }
    if (kind==7) { REQUIRE(source.nodes[1].genome.count); source.nodes[source.root].genome=source.nodes[1].genome; }
    void* held{}; if (kind==6) { const auto before=state.current(); auto* probe=state.allocate(1,err); REQUIRE(probe); const auto overhead=state.current()-before-1; state.deallocate(probe); held=state.allocate(size_t(state.limit()-state.current()-overhead),err); REQUIRE(held); }
    fitch_test::frozen source_frozen{source}; const auto added=owner.add(source,err); CHECK(source_frozen.unchanged(source));
    if (kind==5) { REQUIRE(added); CHECK(owner.node_count()==17 && owner.edge_count()==30); retained_subdag_reconcile_report partial{}; CHECK(!owner.try_reconcile_subdag_contexts(partial,err) && !owner.usable() && owner.edge_count()==31 && partial.processed_intents==1 && partial.work.context_attachments==2 && !partial.ready); }
    else CHECK(!added && !owner.usable() && owner.metrics.graphs_added==1 && owner.metrics.source_nodes==11 && owner.metrics.source_edges==12 && owner.metrics.add_calls==2 && owner.metrics.add_failures==1);
    if (kind==4) CHECK(owner.node_count()==16); if (kind==6) { state.deallocate(held); held=nullptr; }
    memory_budget rejected_memory{32*sd::mib}; graph rejected{}; snapshot_plan_report report{}; CHECK(!owner.snapshot_prepared(rejected,plan(rejected_memory,pool,mode),report,err) && !report.attempted && !rejected.memory && frozen.unchanged(old) && sd::science(old,rt::ab(),scratch,err));
  } CHECK(!state.current());
}
void bound_maps(storage_backend pool,genome_mode mode) {
  memory_budget source{32*sd::mib},atlas_memory{32*sd::mib},fragment_memory{16*sd::mib},state{64*sd::mib},output{32*sd::mib},scratch{32*sd::mib}; error err{}; graph base{},replacement{};
  const auto input=plan(source,pool,mode); REQUIRE(sd::tiny::emit(sd::without_second_parent(sd::base()),base,input,err)); anchored_source atlas{}; merge_dag owner{}; anchor_handle anchor{},again{}; anchored_extraction_metrics extracted{};
  REQUIRE(atlas.initialize(base,77,plan(atlas_memory,pool,mode),err) && owner.initialize(plan(state,pool,mode),err) && owner.bind_source(atlas,err) && owner.prepare_anchor(4,anchor,err) && atlas.extract(anchor,replacement,plan(fragment_memory,pool,mode),extracted,err));
  const merge_node* nodes[10]{}; const merge_edge* edges[9]{}; for (unsigned n=0;n<10;++n) nodes[n]=&owner.node_at(n); for (unsigned e=0;e<9;++e) edges[e]=&owner.edge_at(e);
  // C's physical QG is node1 (BASE P2), whereas BASE's P2 is node2.
  const auto c=rt::third(); sd::model single{}; single.nodes=c.nodes-1; auto map=[](uint64_t n) { return n>1 ? n-1 : n; };
  for (uint64_t n=0;n<c.nodes;++n) if (n!=1) { single.name[map(n)]=c.name[n]; for (unsigned p=0;p<3;++p) single.state[map(n)][p]=c.state[n][p]; }
  for (uint64_t e=0;e<c.edges;++e) if (c.arcs[e].parent!=1 && c.arcs[e].child!=1) sd::add(single,map(c.arcs[e].parent),map(c.arcs[e].child),c.arcs[e].clade,c.arcs[e].weight);
  const auto options=plan(state,pool,mode); REQUIRE(ready_ab(owner,options,err) && add_literal(owner,single,options,err)); retained_subdag_reconcile_report reconciled{}; REQUIRE(owner.try_reconcile_subdag_contexts(reconciled,err) && reconciled.ready && owner.prepare_anchor(4,again,err) && owner.add_anchored(anchor,replacement,err));
  for (unsigned n=0;n<10;++n) CHECK(nodes[n]==&owner.node_at(n)); for (unsigned e=0;e<9;++e) CHECK(edges[e]==&owner.edge_at(e)); graph snapshot{}; REQUIRE(owner.snapshot(snapshot,plan(output,pool,mode),err));
  auto expected=sd::without_second_parent(whole()); // Removed QG means P2 and its boundary never enter this owner.
  REQUIRE(sd::science(snapshot,expected,scratch,err));
}
} // namespace
int main() {
  constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra}; constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};
  for (auto pool:pools) for (auto mode:modes) { successful(pool,mode,false,0); successful(pool,mode,true,1); successful(pool,mode,false,2); bound_maps(pool,mode);
    if ((pool==storage_backend::chain && mode==genome_mode::copied) || (pool==storage_backend::cdra && mode==genome_mode::shared)) for (unsigned kind=0;kind<8;++kind) failed(pool,mode,kind); }
  if (!failures) puts("retained whole-DAG literal union/history/cache/authority/failure tests passed"); return failures ? 1 : 0;
}
