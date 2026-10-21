#include "final_context_fixture.hpp"
#include <stdio.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
int failures{};
void check(bool value,int line) { if (!value) { fprintf(stderr,"final-context native assertion at %d\n",line); ++failures; } }
#define CHECK(value) check(bool(value),__LINE__)
#define REQUIRE(value) do { if (!(value)) { check(false,__LINE__); return; } } while (false)
load_options plan(memory_budget& memory,storage_backend pool,genome_mode mode,uint64_t nodes=1024,uint64_t edges=4096) {
  return {.memory=&memory,.storage=pool,.genomes=mode,.workers=1,.max_nodes=nodes,.max_edges=edges};
}
uint64_t edge(const merge_dag& owner,uint64_t parent,uint64_t child) {
  for (uint64_t e=0;e<owner.edge_count();++e) if (owner.edge_at(e).parent==parent && owner.edge_at(e).child==child) return e;
  return fc::none;
}
struct prefix {
  uint64_t ids[8]{},edges[7]{}; const merge_node* nodes[8]{}; const merge_edge* arcs[7]{};
};
bool capture(const merge_dag& owner,prefix& saved) {
  const auto literal=fc::four(); saved.ids[0]=0;
  for (size_t a=0;a<literal.edges;++a) {
    uint64_t match=fc::none;
    for (uint64_t e=0;e<owner.edge_count();++e) if (fc::bits(owner.edge_at(e).weight)==fc::bits(literal.arcs[a].weight)) match=e;
    if (match==fc::none) return false;
    saved.edges[a]=match; saved.ids[literal.arcs[a].parent]=owner.edge_at(match).parent;
    saved.ids[literal.arcs[a].child]=owner.edge_at(match).child; saved.arcs[a]=&owner.edge_at(match);
  }
  for (unsigned n=0;n<8;++n) saved.nodes[n]=&owner.node_at(saved.ids[n]);
  return true;
}
void occurrences(const merge_dag& owner,const prefix& saved,size_t second_count) {
  const uint64_t counts[]{1,1,1,2,2+second_count,2+second_count,2,1};
  for (unsigned n=0;n<8;++n) CHECK(&owner.node_at(saved.ids[n])==saved.nodes[n] && owner.node_at(saved.ids[n]).source_count==counts[n]);
  const uint64_t edge_counts[]{1,1,1,1,1,2,2};
  for (unsigned e=0;e<7;++e) CHECK(&owner.edge_at(saved.edges[e])==saved.arcs[e] && owner.edge_at(saved.edges[e]).source_count==edge_counts[e]);
  uint64_t t=fc::none,w=fc::none;
  for (uint64_t e=0;e<owner.edge_count();++e) {
    const auto& arc=owner.edge_at(e);
    if (arc.parent==saved.ids[1] && arc.child!=saved.ids[2] && arc.child!=saved.ids[7]) t=arc.child;
    if (arc.parent==saved.ids[2] && arc.child!=saved.ids[3] && arc.child!=saved.ids[6]) w=arc.child;
  }
  REQUIRE(t!=fc::none && w!=fc::none);
  CHECK(owner.node_at(t).source_count==1 && owner.node_at(w).source_count==second_count);
  const uint64_t parents[]{saved.ids[1],t,t,saved.ids[2],t,w,w};
  const uint64_t children[]{t,saved.ids[3],saved.ids[6],w,w,saved.ids[4],saved.ids[5]};
  const uint64_t expected[]{1,1,1,second_count,second_count,second_count,second_count};
  for (unsigned i=0;i<7;++i) {
    const auto id=edge(owner,parents[i],children[i]); REQUIRE(id!=fc::none); CHECK(owner.edge_at(id).source_count==expected[i]);
  }
}
void successful(storage_backend pool,genome_mode mode,bool reverse,bool prerequisite,size_t count=2) {
  memory_budget output_memory{32*fc::mib},scratch{32*fc::mib}; graph output{}; error err{};
  {
    memory_budget sources{32*fc::mib},state{64*fc::mib}; graph base{},first{},second{};
    const auto source_pool=pool==storage_backend::chain ? storage_backend::cdra : storage_backend::chain;
    const auto source_mode=mode==genome_mode::shared ? genome_mode::copied : genome_mode::shared;
    auto source_options=plan(sources,source_pool,source_mode),owner_options=plan(state,pool,mode);
    owner_options.force_hash_collisions=true;
    REQUIRE(fc::emit(fc::four(),base,source_options,err) &&
      fc::emit(fc::fragment(fc::four(prerequisite ? 1 : 3),2),first,source_options,err) &&
      fc::emit(fc::fragment(fc::four(prerequisite ? 2 : 4),3),second,source_options,err));
    fitch_test::frozen base_before{base},first_before{first},second_before{second};
    merge_dag owner{}; REQUIRE(owner.initialize(owner_options,err) && owner.add(base,err));
    prefix saved{}; REQUIRE(capture(owner,saved)); const auto before=owner.metrics;
    const graph* input[3]{reverse ? &second : &first,reverse ? &first : &second,&second};
    fragment_context_batch_report report{};
    REQUIRE(owner.add_fragments_final_contexts(input,count,report,err));
    const auto nodes=prerequisite ? 11u : 10u;
    CHECK(report.attempted && report.complete && report.count==count && report.stage_attempted==count && report.staged==count &&
      report.attach_attempted==count && report.attached==count && report.final_prefix_nodes==nodes && report.problem==errc::none &&
      report.work.context_node_scans==count*(nodes-1) && report.work.context_attachments==(prerequisite ? count : count==3 ? 5 : 3) && fc::timing(report));
    for (size_t i=0;i<count;++i) CHECK(report.inputs[i].stage_attempted && report.inputs[i].staged &&
      report.inputs[i].attach_attempted && report.inputs[i].attached && report.inputs[i].problem==errc::none);
    bool same=true; fc::legacy_unchanged(before,owner.metrics,same); CHECK(same);
    CHECK(base_before.unchanged(base) && first_before.unchanged(first) && second_before.unchanged(second));
    if (!prerequisite) occurrences(owner,saved,count-1);
    REQUIRE(owner.snapshot(output,plan(output_memory,pool,mode),err));
    CHECK(fc::science(output,prerequisite ? fc::prerequisite_expected() : fc::order_expected(),scratch,err));
  }
  // Every borrowed source, boundary store, interner and merger has retired.
  CHECK(fc::science(output,prerequisite ? fc::prerequisite_expected() : fc::order_expected(),scratch,err));
}
void ordered_unchanged(storage_backend pool,genome_mode mode) {
  memory_budget memory{64*fc::mib},output_memory{32*fc::mib},scratch{32*fc::mib}; error err{};
  auto options=plan(memory,pool,mode); graph base{},first{},second{};
  REQUIRE(fc::emit(fc::four(),base,options,err) && fc::emit(fc::fragment(fc::four(3),2),first,options,err) &&
    fc::emit(fc::fragment(fc::four(4),3),second,options,err));
  constexpr bool orders[]{false,true};
  for (bool reverse:orders) {
    merge_dag owner{}; graph output{}; REQUIRE(owner.initialize(options,err) && owner.add(base,err));
    REQUIRE(owner.add_fragment_contexts(reverse ? second : first,err) && owner.add_fragment_contexts(reverse ? first : second,err) &&
      owner.snapshot(output,plan(output_memory,pool,mode),err));
    CHECK(fc::science(output,fc::order_expected(!reverse),scratch,err) && owner.metrics.fragment_successes==2);
  }
  graph prerequisite{},needed{};
  REQUIRE(fc::emit(fc::fragment(fc::four(1),2),prerequisite,options,err) && fc::emit(fc::fragment(fc::four(2),3),needed,options,err));
  merge_dag owner{}; REQUIRE(owner.initialize(options,err) && owner.add(base,err));
  CHECK(!owner.add_fragment_contexts(needed,err) && !owner.usable());
}
void failed(storage_backend pool,genome_mode mode,unsigned kind) {
  memory_budget sources{32*fc::mib},state{64*fc::mib},output_memory{32*fc::mib}; error err{};
  auto source_options=plan(sources,pool,mode),options=plan(state,pool,mode);
  if (kind==2) options.max_nodes=9;
  if (kind==3) options.max_edges=13;
  graph base{},first{},second{},bad{},output{};
  REQUIRE(fc::emit(fc::four(),base,source_options,err) && fc::emit(fc::fragment(fc::four(3),2),first,source_options,err) &&
    fc::emit(fc::fragment(fc::four(4),3),second,source_options,err));
  REQUIRE(fc::emit(fc::fragment(kind ? fc::unmatched() : fc::four(5),2),bad,source_options,err));
  merge_dag owner{}; REQUIRE(owner.initialize(options,err) && owner.add(base,err));
  const auto before=owner.metrics; fitch_test::frozen a{first},b{second},c{bad};
  const graph* inputs[]{kind==4 ? &bad : &first,(kind==2 || kind==3) ? &second : kind==4 ? &first : &bad,&second};
  fragment_context_batch_report report{}; const auto count=(kind==2 || kind==3) ? 2u : 3u;
  CHECK(!owner.add_fragments_final_contexts(inputs,count,report,err) && report.attempted && !report.complete &&
    !owner.usable() && report.problem!=errc::none && report.problem==err.code && fc::timing(report));
  if (kind==0 || kind==2) CHECK(report.stage_attempted==2 && report.staged==1 && !report.attach_attempted &&
    !report.attached && !report.final_prefix_nodes && report.inputs[0].staged && !report.inputs[0].attach_attempted &&
    report.inputs[1].stage_attempted && !report.inputs[1].staged && !report.inputs[2].stage_attempted);
  else if (kind==4) CHECK(report.staged==3 && report.attach_attempted==1 && !report.attached && report.final_prefix_nodes &&
    report.inputs[0].attach_attempted && !report.inputs[0].attached && report.inputs[1].staged && !report.inputs[1].attach_attempted);
  else CHECK(report.staged==count && report.attach_attempted==2 && report.attached==1 && report.final_prefix_nodes &&
    report.inputs[0].attached && report.inputs[1].staged && report.inputs[1].attach_attempted && !report.inputs[1].attached &&
    !report.inputs[2].attach_attempted);
  bool same=true; fc::legacy_unchanged(before,owner.metrics,same); CHECK(same);
  CHECK(a.unchanged(first) && b.unchanged(second) && c.unchanged(bad));
  CHECK(!owner.snapshot(output,plan(output_memory,pool,mode),err));
  // A poisoned owner cannot be retried; a fresh owner can use the same sources.
  fragment_context_batch_report again{};
  CHECK(!owner.add_fragments_final_contexts(inputs,count,again,err));
  merge_dag retry{}; const graph* good[]{&second,&first};
  REQUIRE(retry.initialize(plan(state,pool,mode),err) && retry.add(base,err) && retry.add_fragments_final_contexts(good,2,again,err));
}
void invalid_spans(storage_backend pool,genome_mode mode) {
  constexpr size_t counts[]{0,4,__SIZE_MAX__};
  for (auto count:counts) {
    memory_budget memory{64*fc::mib}; error err{}; auto options=plan(memory,pool,mode); graph base{}; merge_dag owner{};
    REQUIRE(fc::emit(fc::four(),base,options,err) && owner.initialize(options,err) && owner.add(base,err));
    const graph* inputs[]{&base}; fragment_context_batch_report report{};
    CHECK(!owner.add_fragments_final_contexts(inputs,count,report,err) && report.attempted && !report.complete && !owner.usable() &&
      !report.staged && !report.attached && !report.final_prefix_nodes);
  }
  memory_budget memory{64*fc::mib}; error err{}; auto options=plan(memory,pool,mode); graph base{}; merge_dag owner{};
  REQUIRE(fc::emit(fc::four(),base,options,err) && owner.initialize(options,err) && owner.add(base,err));
  fragment_context_batch_report report{};
  CHECK(!owner.add_fragments_final_contexts(nullptr,1,report,err) && report.attempted && !owner.usable());
  merge_dag uninitialized{},unseeded{},null_input{}; const graph* inputs[]{&base};
  CHECK(!uninitialized.add_fragments_final_contexts(inputs,1,report,err) && report.attempted && !report.staged);
  REQUIRE(unseeded.initialize(options,err));
  CHECK(!unseeded.add_fragments_final_contexts(inputs,1,report,err) && !unseeded.usable() && !report.stage_attempted);
  REQUIRE(null_input.initialize(options,err) && null_input.add(base,err)); const graph* nulls[]{&base,nullptr};
  CHECK(!null_input.add_fragments_final_contexts(nulls,2,report,err) && !null_input.usable() && !report.stage_attempted &&
    report.inputs[1].problem==errc::invalid_graph);
}
void byte_exhaustion(storage_backend pool,genome_mode mode) {
  memory_budget sources{16*fc::mib},state{16*fc::mib}; error err{}; graph base{},fragment{};
  REQUIRE(fc::emit(fc::four(),base,plan(sources,pool,mode),err) &&
    fc::emit(fc::fragment(fc::four(3),2),fragment,plan(sources,pool,mode),err));
  merge_dag owner{}; REQUIRE(owner.initialize(plan(state,pool,mode),err) && owner.add(base,err));
  const auto before=state.current(); auto* probe=state.allocate(1,err); REQUIRE(probe);
  const auto overhead=state.current()-before-1; state.deallocate(probe);
  // Occupy the actual remaining budget with a real allocation, not a mock
  // allocator/failure hook. The first local staging allocation must fail.
  auto* held=state.allocate(size_t(state.limit()-state.current()-overhead),err); REQUIRE(held);
  CHECK(state.current()==state.limit()); const graph* inputs[]{&fragment}; fragment_context_batch_report report{};
  CHECK(!owner.add_fragments_final_contexts(inputs,1,report,err) && err.code==errc::resource_limit &&
    !owner.usable() && report.stage_attempted==1 && !report.staged && !report.attach_attempted && !report.final_prefix_nodes);
  state.deallocate(held);
}
void repeated_existing(storage_backend pool,genome_mode mode) {
  for (size_t count=1;count<=3;++count) {
    memory_budget sources{32*fc::mib},state{64*fc::mib},output_memory{32*fc::mib},scratch{32*fc::mib}; error err{};
    auto expected=fc::four(),local=fc::fragment(expected,2); local.arcs[0].weight=0.0f; local.arcs[1].weight=-3;
    graph base{},fragment{},output{}; auto options=plan(sources,pool,mode);
    REQUIRE(fc::emit(expected,base,options,err) && fc::emit(local,fragment,options,err));
    merge_dag owner{}; REQUIRE(owner.initialize(plan(state,pool,mode),err) && owner.add(base,err));
    prefix saved{}; REQUIRE(capture(owner,saved)); const graph* inputs[]{&fragment,&fragment,&fragment}; fragment_context_batch_report report{};
    REQUIRE(owner.add_fragments_final_contexts(inputs,count,report,err));
    CHECK(report.staged==count && report.attached==count && report.final_prefix_nodes==8 && report.work.local_nodes==count*5 &&
      report.work.internal_edges==count*4 && report.work.context_attachments==count);
    for (unsigned n=0;n<8;++n) CHECK(owner.node_at(saved.ids[n]).source_count==(n>=2 && n<=6 ? count+1 : 1));
    CHECK(fc::bits(owner.edge_at(saved.edges[1]).weight)==fc::bits(-0.0f) && owner.edge_at(saved.edges[1]).source_count==count+1 &&
      owner.edge_at(saved.edges[3]).weight==-3 && owner.node_at(saved.ids[0]).source_count==1);
    expected.arcs[3].weight=-3;
    REQUIRE(owner.snapshot(output,plan(output_memory,pool,mode),err)); CHECK(fc::science(output,expected,scratch,err));
  }
}
void bound_maps(storage_backend pool,genome_mode mode) {
  memory_budget sources{32*fc::mib},fragment_memory{16*fc::mib},atlas_memory{32*fc::mib},state{64*fc::mib},output_memory{32*fc::mib},scratch{32*fc::mib}; error err{};
  graph base{},first{},second{},original{},output{}; auto source_options=plan(sources,pool,mode);
  REQUIRE(fc::emit(fc::four(),base,source_options,err) && fc::emit(fc::fragment(fc::four(3),2),first,source_options,err) &&
    fc::emit(fc::fragment(fc::four(4),3),second,source_options,err));
  anchored_source atlas{}; merge_dag owner{}; anchor_handle old{},after{}; anchored_extraction_metrics extracted{};
  REQUIRE(atlas.initialize(base,77,plan(atlas_memory,pool,mode),err) && owner.initialize(plan(state,pool,mode),err) &&
    owner.bind_source(atlas,err) && owner.prepare_anchor(3,old,err) && atlas.extract(old,original,plan(fragment_memory,pool,mode),extracted,err));
  prefix saved{}; REQUIRE(capture(owner,saved)); const graph* inputs[]{&second,&first}; fragment_context_batch_report report{};
  REQUIRE(owner.add_fragments_final_contexts(inputs,2,report,err)); occurrences(owner,saved,1);
  REQUIRE(owner.prepare_anchor(3,after,err) && owner.add_anchored(old,original,err));
  for (unsigned n=0;n<8;++n) CHECK(&owner.node_at(saved.ids[n])==saved.nodes[n]);
  REQUIRE(owner.snapshot(output,plan(output_memory,pool,mode),err)); CHECK(fc::science(output,fc::order_expected(),scratch,err));
}
} // namespace
int main() {
  constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra};
  constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared}; constexpr bool orders[]{false,true};
  for (auto pool:pools) for (auto mode:modes) {
    for (bool reverse:orders) { successful(pool,mode,reverse,false); successful(pool,mode,reverse,true); }
    successful(pool,mode,false,false,3); ordered_unchanged(pool,mode);
    for (unsigned kind=0;kind<5;++kind) failed(pool,mode,kind);
    invalid_spans(pool,mode); byte_exhaustion(pool,mode); repeated_existing(pool,mode); bound_maps(pool,mode);
  }
  if (!failures) puts("request-final native contexts literal permutation/occurrence/poison/map/lifetime tests passed");
  return failures ? 1 : 0;
}
