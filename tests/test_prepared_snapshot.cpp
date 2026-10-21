#include "retained_subdag_fixture.hpp"
#include <stdio.h>
using namespace ogi_phylo;
namespace rt=retained_test;
namespace sf=subdags_test;
namespace sd=subdag_test;
namespace {
int failures{};
void check(bool value,int line) { if (!value) { fprintf(stderr,"prepared snapshot native assertion at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
load_options plan(memory_budget& memory,storage_backend pool,genome_mode mode) { return {.memory=&memory,.storage=pool,.genomes=mode,.workers=1,.max_nodes=1024,.max_edges=4096}; }
bool seed(merge_dag& owner,const load_options& options,error& err,const sd::model& literal=sd::base()) {
  memory_budget source{32*sd::mib}; graph graph{};
  return sd::tiny::emit(literal,graph,plan(source,options.storage,options.genomes),err) && owner.initialize(options,err) && owner.add(graph,err);
}
bool stage(merge_dag& owner,const sd::model& literal,uint64_t edge,const load_options& options,error& err,bool legacy=false) {
  memory_budget source{32*sd::mib}; graph graph{};
  if (!sd::tiny::emit(literal,graph,plan(source,options.storage,options.genomes),err)) return false; fitch_test::frozen frozen{graph};
  retained_subdag_stage_report retained{}; subdag_context_report immediate{};
  const auto result=legacy ? owner.add_subdag_contexts(graph,edge,immediate,err) : owner.stage_subdag_contexts(graph,edge,retained,err);
  CHECK(frozen.unchanged(graph)); return result;
}
bool reconcile(merge_dag& owner,error& err) { retained_subdag_reconcile_report report{}; return owner.try_reconcile_subdag_contexts(report,err) && report.ready && !report.waiting; }
bool timing(const snapshot_plan_report& report) {
  uint64_t remaining=report.total_ns;
  const uint64_t phases[]{report.key_ns,report.order_ns,report.clade_ns,report.edge_sort_ns,report.mutation_count_ns,report.emit_ns,report.mutation_write_ns,report.transfer_ns,report.finalize_ns};
  for (auto phase:phases) { if (phase>remaining) return false; remaining-=phase; }
  return report.prepare_ns<=report.total_ns && report.transfer_plan_ns<=report.transfer_ns && report.seed_check_ns<=report.finalize_ns;
}
void observed(const snapshot_plan_report& report,bool hit,uint64_t nodes,uint64_t stored_edges,uint64_t active_edges,uint64_t mutations,genome_mode owner_mode,genome_mode output_mode) {
  CHECK(report.attempted && report.hit==hit && report.built==!hit && report.valid && report.source_nodes==nodes && report.source_edges==stored_edges &&
    report.active_edges==active_edges && report.mutations==mutations && report.plan_bytes>=nodes*8+active_edges*32 && report.problem==errc::none && timing(report));
  CHECK(report.mutation_write_edges==active_edges && report.transfer_calls==uint64_t(owner_mode==genome_mode::shared && output_mode==genome_mode::shared) &&
    report.transfer_roots==(owner_mode==genome_mode::shared && output_mode==genome_mode::shared ? nodes : 0));
  if (hit) CHECK(!report.key_ns && !report.order_ns && !report.clade_ns && !report.edge_sort_ns && !report.mutation_count_ns && !report.clade_assignments && !report.sort_calls && !report.mutation_count_edges);
  else CHECK(report.clade_assignments==active_edges && report.mutation_count_edges==active_edges);
}
struct history {
  uint64_t nodes{},edges{},node_counts[32]{},edge_counts[64]{}; uint32_t weights[64]{}; const merge_node* ns[32]{}; const merge_edge* es[64]{};
  bool capture(const merge_dag& owner) { nodes=owner.node_count(); edges=owner.edge_count(); if (nodes>32 || edges>64) return false;
    for (uint64_t n=0;n<nodes;++n) { node_counts[n]=owner.node_at(n).source_count; ns[n]=&owner.node_at(n); }
    for (uint64_t e=0;e<edges;++e) { edge_counts[e]=owner.edge_at(e).source_count; weights[e]=sd::tiny::bits(owner.edge_at(e).weight); es[e]=&owner.edge_at(e); } return true; }
  bool unchanged(const merge_dag& owner) const { if (owner.node_count()!=nodes || owner.edge_count()!=edges) return false;
    for (uint64_t n=0;n<nodes;++n) if (node_counts[n]!=owner.node_at(n).source_count || ns[n]!=&owner.node_at(n)) return false;
    for (uint64_t e=0;e<edges;++e) if (edge_counts[e]!=owner.edge_at(e).source_count || weights[e]!=sd::tiny::bits(owner.edge_at(e).weight) || es[e]!=&owner.edge_at(e)) return false; return true; }
};
void lifecycle(storage_backend pool,genome_mode mode,bool legacy) {
  memory_budget state{64*sd::mib},first_memory{32*sd::mib},last_memory{32*sd::mib},scratch{32*sd::mib}; graph first{},last{}; error err{};
  { auto options=plan(state,pool,mode); options.force_hash_collisions=true; merge_dag owner{}; REQUIRE(seed(owner,options,err));
    { memory_budget memory{32*sd::mib}; graph output{}; snapshot_plan_report report{}; const auto before=state.current(); REQUIRE(owner.snapshot_prepared(output,plan(memory,pool,mode),report,err)); observed(report,false,11,12,12,9,mode,mode); CHECK(state.current()>=before+report.plan_bytes && sd::science(output,sd::base(),scratch,err)); }
    REQUIRE(stage(owner,sf::first(),8,options,err));
    { memory_budget memory{32*sd::mib}; graph output{}; snapshot_plan_report report{}; history before{}; REQUIRE(before.capture(owner)); CHECK(!owner.snapshot_prepared(output,plan(memory,pool,mode),report,err) && !report.attempted && owner.usable() && !output.memory && before.unchanged(owner)); }
    REQUIRE(stage(owner,sf::second(),6,options,err) && reconcile(owner,err)); snapshot_plan_report first_report{};
    REQUIRE(owner.snapshot_prepared(first,plan(first_memory,pool,mode),first_report,err)); observed(first_report,false,15,23,23,23,mode,mode); CHECK(first_report.invalidated && sd::science(first,rt::ab(),scratch,err)); fitch_test::frozen frozen{first};
    { memory_budget memory{32*sd::mib}; graph ordinary{}; const auto current=state.current(); REQUIRE(owner.snapshot(ordinary,plan(memory,pool,mode),err)); CHECK(state.current()==current && sd::science(ordinary,rt::ab(),scratch,err) && frozen.unchanged(first)); }
    { memory_budget memory{32*sd::mib}; graph hit{}; snapshot_plan_report report{}; const auto current=state.current(),allocations=state.allocation_count(); REQUIRE(owner.snapshot_prepared(hit,plan(memory,pool,mode),report,err)); observed(report,true,15,23,23,23,mode,mode); CHECK(report.plan_bytes==first_report.plan_bytes && state.current()==current && state.allocation_count()==allocations && frozen.unchanged(first) && sd::science(hit,rt::ab(),scratch,err)); }
    REQUIRE(stage(owner,rt::third(),1,options,err,legacy));
    { memory_budget memory{32*sd::mib}; graph dirty{}; snapshot_plan_report report{}; CHECK(!owner.snapshot_prepared(dirty,plan(memory,pool,mode),report,err) && !report.attempted && owner.usable()); }
    REQUIRE(reconcile(owner,err)); snapshot_plan_report last_report{}; REQUIRE(owner.snapshot_prepared(last,plan(last_memory,pool,mode),last_report,err)); observed(last_report,false,17,32,32,38,mode,mode); CHECK(last_report.invalidated && frozen.unchanged(first) && sd::science(last,rt::abc(),scratch,err)); fitch_test::frozen last_frozen{last};
    for (unsigned lowering=0;lowering<2;++lowering) {
      auto a=sf::first(); if (lowering) a.arcs[8].weight=-3.5f; REQUIRE(stage(owner,a,8,options,err) && reconcile(owner,err));
      const auto nodes=owner.node_count(),edges=owner.edge_count(); memory_budget memory{32*sd::mib}; graph output{}; snapshot_plan_report report{}; REQUIRE(owner.snapshot_prepared(output,plan(memory,pool,mode),report,err)); observed(report,true,17,32,32,38,mode,mode);
      CHECK(owner.node_count()==nodes && owner.edge_count()==edges && frozen.unchanged(first) && last_frozen.unchanged(last) && sd::science(output,rt::abc(lowering ? -3.5f : 19),scratch,err));
    }
    history complete{}; REQUIRE(complete.capture(owner));
    // Cache geometry is independent of the NEW destination genome/backing policy.
    constexpr genome_mode outputs[]{genome_mode::copied,genome_mode::shared}; for (auto output_mode:outputs) {
      memory_budget memory{32*sd::mib}; graph output{}; snapshot_plan_report report{}; REQUIRE(owner.snapshot_prepared(output,plan(memory,pool==storage_backend::chain ? storage_backend::cdra : storage_backend::chain,output_mode),report,err));
      observed(report,true,17,32,32,38,mode,output_mode); CHECK(complete.unchanged(owner) && frozen.unchanged(first) && last_frozen.unchanged(last) && sd::science(output,rt::abc(-3.5f),scratch,err));
    }
  }
  CHECK(!state.current() && sd::science(first,rt::ab(),scratch,err) && sd::science(last,rt::abc(),scratch,err));
}
void zeros(storage_backend pool,genome_mode mode,bool positive) {
  memory_budget state{64*sd::mib},scratch{32*sd::mib}; error err{}; const auto options=plan(state,pool,mode); merge_dag owner{}; REQUIRE(seed(owner,options,err));
  auto a=sf::first(); a.arcs[8].weight=positive ? 0.0f : -0.0f; REQUIRE(stage(owner,a,8,options,err) && stage(owner,sf::second(),6,options,err) && reconcile(owner,err));
  { memory_budget memory{32*sd::mib}; graph output{}; snapshot_plan_report report{}; REQUIRE(owner.snapshot_prepared(output,plan(memory,pool,mode),report,err)); observed(report,false,15,23,23,23,mode,mode); CHECK(sd::science(output,rt::ab(positive ? 0.0f : -0.0f),scratch,err)); }
  a.arcs[8].weight=positive ? -0.0f : 0.0f; REQUIRE(stage(owner,a,8,options,err) && reconcile(owner,err));
  { memory_budget memory{32*sd::mib}; graph output{}; snapshot_plan_report report{}; REQUIRE(owner.snapshot_prepared(output,plan(memory,pool,mode),report,err)); observed(report,true,15,23,23,23,mode,mode); CHECK(sd::science(output,rt::ab(positive ? 0.0f : -0.0f),scratch,err)); }
}
sd::model ua_fixture(bool variant=false) {
  sd::model out{};
  if (!variant) { out.nodes=12; out.state[2][0]=2; out.state[3][0]=1; for (unsigned n=7;n<12;++n) out.name[n]=uint8_t('a'+n-7);
    sd::add(out,0,1,0,11); sd::add(out,0,3,0,12); sd::add(out,3,2,0,13); sd::add(out,1,4,0,14); sd::add(out,1,11,1,15); sd::add(out,2,4,0,16); sd::add(out,2,11,1,17);
    sd::add(out,4,5,0,18); sd::add(out,4,10,1,19); sd::add(out,5,6,0,20); sd::add(out,5,9,1,21); sd::add(out,6,7,0,22); sd::add(out,6,8,1,23);
  } else { out.nodes=11; out.state[1][0]=1; for (unsigned n=6;n<11;++n) out.name[n]=uint8_t('a'+n-6);
    sd::add(out,0,1,0,12); sd::add(out,1,2,0,13); sd::add(out,2,3,0,14); sd::add(out,2,10,1,15); sd::add(out,3,4,0,18); sd::add(out,3,9,1,19); sd::add(out,4,5,0,20); sd::add(out,4,8,1,21); sd::add(out,5,6,0,22); sd::add(out,5,7,1,23); }
  return out;
}
void edge_only_ua(storage_backend pool,genome_mode mode) {
  memory_budget state{64*sd::mib},first_memory{32*sd::mib},last_memory{32*sd::mib},scratch{32*sd::mib}; graph first{},last{}; error err{};
  { const auto options=plan(state,pool,mode); merge_dag owner{}; const auto before=ua_fixture(); REQUIRE(seed(owner,options,err,before)); snapshot_plan_report initial{};
    REQUIRE(owner.snapshot_prepared(first,plan(first_memory,pool,mode),initial,err)); observed(initial,false,12,13,13,4,mode,mode); CHECK(sd::science(first,before,scratch,err)); fitch_test::frozen frozen{first};
    { memory_budget source{32*sd::mib}; graph addition{}; REQUIRE(sd::tiny::emit(ua_fixture(true),addition,plan(source,pool,mode),err) && owner.add(addition,err)); }
    CHECK(owner.node_count()==12 && owner.edge_count()==14 && !owner.retained_subdag_status().dirty); snapshot_plan_report rebuilt{};
    REQUIRE(owner.snapshot_prepared(last,plan(last_memory,pool,mode),rebuilt,err)); observed(rebuilt,false,12,14,13,5,mode,mode); CHECK(rebuilt.invalidated && frozen.unchanged(first));
    auto expected=before; expected.edges=0; for (uint64_t e=1;e<before.edges;++e) sd::add(expected,before.arcs[e].parent,before.arcs[e].child,before.arcs[e].clade,before.arcs[e].weight); sd::add(expected,3,1,0,13);
    CHECK(sd::science(last,expected,scratch,err));
  }
  CHECK(!state.current());
}
void* fill(memory_budget& state,error& err) {
  const auto before=state.current(); auto* probe=state.allocate(1,err); if (!probe) return nullptr; const auto overhead=state.current()-before-1; state.deallocate(probe);
  auto* held=state.allocate(size_t(state.limit()-state.current()-overhead),err); CHECK(!held || state.current()==state.limit()); return held;
}
void allocation_failures(storage_backend pool,genome_mode mode,bool invalidated) {
  memory_budget state{32*sd::mib},scratch{32*sd::mib}; const auto options=plan(state,pool,mode); error err{}; merge_dag owner{}; REQUIRE(seed(owner,options,err));
  REQUIRE(stage(owner,sf::first(),8,options,err) && stage(owner,sf::second(),6,options,err) && reconcile(owner,err));
  if (invalidated) { memory_budget memory{32*sd::mib}; graph old{}; snapshot_plan_report report{}; REQUIRE(owner.snapshot_prepared(old,plan(memory,pool,mode),report,err)); REQUIRE(stage(owner,rt::third(),1,options,err) && reconcile(owner,err)); }
  history before{}; REQUIRE(before.capture(owner)); void* held=fill(state,err); REQUIRE(held);
  { memory_budget memory{32*sd::mib}; graph failed{}; snapshot_plan_report report{}; CHECK(!owner.snapshot_prepared(failed,plan(memory,pool,mode),report,err) && err.code==errc::resource_limit && report.attempted && !report.built && !report.hit && !report.valid && report.invalidated==invalidated && owner.usable() && before.unchanged(owner)); }
  // The existing uncached OUTPUT-budget planner still works with MERGE full.
  { memory_budget memory{32*sd::mib}; graph fallback{}; REQUIRE(owner.snapshot(fallback,plan(memory,pool,mode),err)); CHECK(sd::science(fallback,invalidated ? rt::abc() : rt::ab(),scratch,err) && before.unchanged(owner)); }
  state.deallocate(held);
  { memory_budget memory{32*sd::mib}; graph retry{}; snapshot_plan_report report{}; REQUIRE(owner.snapshot_prepared(retry,plan(memory,pool,mode),report,err)); observed(report,false,invalidated ? 17 : 15,invalidated ? 32 : 23,invalidated ? 32 : 23,invalidated ? 38 : 23,mode,mode); CHECK(sd::science(retry,invalidated ? rt::abc() : rt::ab(),scratch,err)); }
  held=fill(state,err); REQUIRE(held);
  { memory_budget memory{32*sd::mib}; graph hit{}; snapshot_plan_report report{}; REQUIRE(owner.snapshot_prepared(hit,plan(memory,pool,mode),report,err)); observed(report,true,invalidated ? 17 : 15,invalidated ? 32 : 23,invalidated ? 32 : 23,invalidated ? 38 : 23,mode,mode); CHECK(before.unchanged(owner)); }
  state.deallocate(held);
}
void output_and_guards(storage_backend pool,genome_mode mode) {
  memory_budget state{64*sd::mib},scratch{32*sd::mib}; const auto options=plan(state,pool,mode); error err{}; merge_dag owner{}; REQUIRE(seed(owner,options,err)); history before{}; REQUIRE(before.capture(owner));
  { memory_budget memory{1}; graph failed{}; snapshot_plan_report report{}; CHECK(!owner.snapshot_prepared(failed,plan(memory,pool,mode),report,err) && err.code==errc::resource_limit && report.attempted && report.built && report.valid && !report.hit && owner.usable() && before.unchanged(owner)); }
  { memory_budget memory{32*sd::mib}; graph retry{}; snapshot_plan_report report{}; REQUIRE(owner.snapshot_prepared(retry,plan(memory,pool,mode),report,err)); observed(report,true,11,12,12,9,mode,mode); CHECK(sd::science(retry,sd::base(),scratch,err)); snapshot_plan_report rejected{}; CHECK(!owner.snapshot_prepared(retry,plan(memory,pool,mode),rejected,err) && !rejected.attempted && owner.usable()); }
  { memory_budget memory{32*sd::mib}; graph capped{}; auto small=plan(memory,pool,mode); small.max_nodes=10; snapshot_plan_report report{}; CHECK(!owner.snapshot_prepared(capped,small,report,err) && owner.usable() && before.unchanged(owner)); }
  memory_budget source{32*sd::mib}; graph donor{}; REQUIRE(sd::tiny::emit(sf::first(),donor,plan(source,pool,mode),err)); retained_subdag_stage_report failed{}; CHECK(!owner.stage_subdag_contexts(donor,sd::none,failed,err) && !owner.usable());
  { memory_budget memory{32*sd::mib}; graph output{}; snapshot_plan_report report{}; CHECK(!owner.snapshot_prepared(output,plan(memory,pool,mode),report,err) && !report.attempted); }
}
void bound_maps(storage_backend pool,genome_mode mode) {
  memory_budget source{32*sd::mib},atlas_memory{32*sd::mib},fragment_memory{16*sd::mib},state{64*sd::mib},scratch{32*sd::mib}; error err{};
  graph base{},replacement{}; REQUIRE(sd::tiny::emit(sd::without_second_parent(sd::base()),base,plan(source,pool,mode),err)); anchored_source atlas{}; merge_dag owner{}; anchor_handle old{},after{}; anchored_extraction_metrics extracted{};
  REQUIRE(atlas.initialize(base,77,plan(atlas_memory,pool,mode),err) && owner.initialize(plan(state,pool,mode),err) && owner.bind_source(atlas,err) && owner.prepare_anchor(4,old,err) && atlas.extract(old,replacement,plan(fragment_memory,pool,mode),extracted,err));
  const merge_node* ns[10]{}; const merge_edge* es[9]{}; for (unsigned n=0;n<10;++n) ns[n]=&owner.node_at(n); for (unsigned e=0;e<9;++e) es[e]=&owner.edge_at(e); const auto options=plan(state,pool,mode);
  REQUIRE(stage(owner,sf::first(),8,options,err) && stage(owner,sf::second(),6,options,err) && reconcile(owner,err));
  { memory_budget memory{32*sd::mib}; graph output{}; snapshot_plan_report report{}; REQUIRE(owner.snapshot_prepared(output,plan(memory,pool,mode),report,err)); CHECK(report.built); }
  REQUIRE(stage(owner,rt::third(),1,options,err) && reconcile(owner,err));
  { memory_budget memory{32*sd::mib}; graph output{}; snapshot_plan_report report{}; REQUIRE(owner.snapshot_prepared(output,plan(memory,pool,mode),report,err)); CHECK(report.built && report.invalidated && sd::science(output,sd::without_second_parent(rt::abc()),scratch,err)); }
  REQUIRE(owner.prepare_anchor(4,after,err) && owner.add_anchored(old,replacement,err));
  for (unsigned n=0;n<10;++n) CHECK(ns[n]==&owner.node_at(n)); for (unsigned e=0;e<9;++e) CHECK(es[e]==&owner.edge_at(e));
  { memory_budget memory{32*sd::mib}; graph output{}; snapshot_plan_report report{}; REQUIRE(owner.snapshot_prepared(output,plan(memory,pool,mode),report,err)); CHECK(report.hit && sd::science(output,sd::without_second_parent(rt::abc()),scratch,err)); }
}
} // namespace
int main() {
  constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra}; constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};
  for (auto pool:pools) for (auto mode:modes) { lifecycle(pool,mode,false); lifecycle(pool,mode,true); zeros(pool,mode,false); zeros(pool,mode,true); edge_only_ua(pool,mode); allocation_failures(pool,mode,false); allocation_failures(pool,mode,true); output_and_guards(pool,mode); bound_maps(pool,mode); }
  if (!failures) puts("prepared snapshot exact cache/invalidation/weights/source-free/limits tests passed"); return failures ? 1 : 0;
}
