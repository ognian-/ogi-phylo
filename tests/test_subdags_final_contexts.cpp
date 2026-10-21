#include "subdags_final_context_fixture.hpp"
#include <stdio.h>
using namespace ogi_phylo;
namespace sf=subdags_test;
namespace sd=subdag_test;
namespace {
int failures{};
void check(bool value,int line) { if (!value) { fprintf(stderr,"final subdags native assertion at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
load_options plan(memory_budget& memory,storage_backend pool,genome_mode mode,uint64_t nodes=1024,uint64_t edges=4096) {
  return {.memory=&memory,.storage=pool,.genomes=mode,.workers=1,.max_nodes=nodes,.max_edges=edges};
}
uint64_t edge(const merge_dag& owner,uint64_t parent,uint64_t child) {
  for (uint64_t e=0;e<owner.edge_count();++e) if (owner.edge_at(e).parent==parent && owner.edge_at(e).child==child) return e;
  return sd::none;
}
struct prefix { uint64_t ids[11]{},edges[12]{}; const merge_node* nodes[11]{}; const merge_edge* arcs[12]{}; };
bool capture(const merge_dag& owner,prefix& out) {
  const auto literal=sd::base();
  for (uint64_t a=0;a<literal.edges;++a) {
    uint64_t match=sd::none;
    for (uint64_t e=0;e<owner.edge_count();++e) if (sd::tiny::bits(owner.edge_at(e).weight)==sd::tiny::bits(literal.arcs[a].weight)) match=e;
    if (match==sd::none) return false;
    out.edges[a]=match; out.arcs[a]=&owner.edge_at(match); out.ids[literal.arcs[a].parent]=out.arcs[a]->parent; out.ids[literal.arcs[a].child]=out.arcs[a]->child;
  }
  for (unsigned n=0;n<11;++n) out.nodes[n]=&owner.node_at(out.ids[n]); return true;
}
void occurrences(const merge_dag& owner,const prefix& saved,unsigned first,unsigned second) {
  for (unsigned n=0;n<11;++n) CHECK(&owner.node_at(saved.ids[n])==saved.nodes[n] && owner.node_at(saved.ids[n]).source_count==
    1+((n==6 || n==8) ? first+second : n==7 ? second : 0));
  for (unsigned e=0;e<12;++e) CHECK(&owner.edge_at(saved.edges[e])==saved.arcs[e] && owner.edge_at(saved.edges[e]).source_count==1);
  uint64_t b=sd::none,w=sd::none,u=sd::none,v=sd::none;
  for (uint64_t e=0;e<owner.edge_count();++e) if (owner.edge_at(e).parent==saved.ids[3] && owner.edge_at(e).child!=saved.ids[4] && owner.edge_at(e).child!=saved.ids[9]) b=owner.edge_at(e).child;
  REQUIRE(b!=sd::none);
  for (uint64_t e=0;e<owner.edge_count();++e) if (owner.edge_at(e).parent==b) {
    const auto& arc=owner.edge_at(e); if (arc.weight==19) w=arc.child; if (arc.weight==20) u=arc.child; if (arc.weight==22) v=arc.child;
  }
  REQUIRE(w!=sd::none && u!=sd::none && v!=sd::none);
  CHECK(owner.node_at(w).source_count==first && owner.node_at(b).source_count==second && owner.node_at(u).source_count==second && owner.node_at(v).source_count==second);
  const uint64_t parents[]{w,w,b,b,b,u,u,v,v,saved.ids[3],b};
  const uint64_t children[]{saved.ids[6],saved.ids[8],u,v,saved.ids[7],saved.ids[6],saved.ids[8],saved.ids[6],saved.ids[8],b,w};
  for (unsigned i=0;i<11;++i) { const auto found=edge(owner,parents[i],children[i]); REQUIRE(found!=sd::none); CHECK(owner.edge_at(found).source_count==((i<2 || i==10) ? first : second)); }
}
void report_ok(const subdag_context_request* requests,size_t count,const subdag_context_final_report& report) {
  const auto& b=report.fragment; uint64_t unique{},duration{};
  CHECK(b.attempted && b.complete && b.count==count && b.stage_attempted==count && b.staged==count && b.attach_attempted==count && b.attached==count && sd::tiny::timing(b));
  for (size_t i=0;i<count;++i) {
    size_t first=i; for (size_t j=0;j<i;++j) if (requests[j].donor==requests[i].donor) { first=j; break; }
    const auto& row=report.inputs[i]; unique+=first==i; duration+=row.donor_validation_ns;
    CHECK(row.validation_input==first && row.validation_attempted==(first==i) && row.validation_reused==(first!=i) && row.source_validated && row.selection_complete && row.source_edge==requests[i].source_edge);
    if (first!=i) CHECK(!row.donor_validation_ns);
    CHECK(b.inputs[i].stage_attempted && b.inputs[i].staged && b.inputs[i].attach_attempted && b.inputs[i].attached);
  }
  CHECK(report.unique_donors==unique && report.donor_validation_attempts==unique && report.donors_validated==unique &&
    report.donor_validation_reuses==count-unique && report.donor_validation_ns==duration && duration<=b.work.validation_ns);
}
void successful(storage_backend pool,genome_mode mode,bool reverse,bool reorder,unsigned third) {
  memory_budget output_memory{32*sd::mib},scratch{32*sd::mib}; graph output{}; error err{};
  {
    memory_budget sources{32*sd::mib},state{64*sd::mib}; graph base{},a{},b{},copy{}; auto ma=sf::first(),mb=sf::second();
    if (reorder) { ma=sd::reordered(ma); mb=sd::reordered(mb); }
    const auto source=plan(sources,pool==storage_backend::chain ? storage_backend::cdra : storage_backend::chain,
      mode==genome_mode::shared ? genome_mode::copied : genome_mode::shared); auto options=plan(state,pool,mode); options.force_hash_collisions=true;
    REQUIRE(sd::tiny::emit(sd::base(),base,source,err) && sd::tiny::emit(ma,a,source,err) && sd::tiny::emit(mb,b,source,err) && sd::tiny::emit(mb,copy,source,err));
    fitch_test::frozen fa{a},fb{b},fc{copy},fbase{base}; merge_dag owner{};
    REQUIRE(owner.initialize(options,err) && owner.add(base,err)); prefix saved{}; REQUIRE(capture(owner,saved)); const auto before=owner.metrics;
    subdag_context_request requests[3]{{&a,sf::selected(ma,true)},{&b,sf::selected(mb,false)},{third==2 ? &copy : third==3 ? &b : &a,third==1 ? sf::selected(ma,true) : sf::selected(mb,false)}};
    if (reverse) { const auto swap=requests[0]; requests[0]=requests[1]; requests[1]=swap; }
    const auto count=third ? 3u : 2u; subdag_context_final_report report{};
    REQUIRE(owner.add_subdags_final_contexts(requests,count,report,err)); report_ok(requests,count,report);
    const unsigned a_count=1+(third==1),b_count=1+(third==2 || third==3);
    CHECK(report.fragment.final_prefix_nodes==15 && report.fragment.work.local_nodes==3*a_count+6*b_count &&
      report.fragment.work.internal_edges==2*a_count+7*b_count && report.fragment.work.context_attachments==count && report.fragment.work.context_node_scans==14*count);
    for (size_t i=0;i<count;++i) {
      const bool first=requests[i].donor==&a; const auto& row=report.inputs[i];
      CHECK(row.selected_nodes==(first ? 3u : 6u) && row.selected_edges==(first ? 3u : 8u) && row.selected_leaves==(first ? 2u : 3u) && row.boundary_entries==(first ? 1u : 2u) &&
        row.alternative_checks==(first ? 0u : 2u) && row.alternative_projection.edges==(first ? 0u : 2u));
    }
    occurrences(owner,saved,a_count,b_count); bool legacy=true; sd::tiny::legacy_unchanged(before,owner.metrics,legacy); CHECK(legacy);
    CHECK(fa.unchanged(a) && fb.unchanged(b) && fc.unchanged(copy) && fbase.unchanged(base));
    REQUIRE(owner.snapshot(output,plan(output_memory,pool,mode),err)); CHECK(sd::science(output,sf::expected(),scratch,err) && output.mutations.size()==23);
  }
  CHECK(sd::science(output,sf::expected(),scratch,err));
}
void repeated_boundaries(storage_backend pool,genome_mode mode,size_t count,bool zeros) {
  memory_budget sources{32*sd::mib},state{64*sd::mib},output_memory{32*sd::mib},scratch{32*sd::mib}; graph base{},donor{},output{}; error err{};
  auto literal=sd::donor(); if (zeros) literal.arcs[4].weight=0.0f;
  REQUIRE(sd::tiny::emit(sd::base(),base,plan(sources,pool,mode),err) && sd::tiny::emit(literal,donor,plan(sources,pool,mode),err));
  merge_dag owner{}; REQUIRE(owner.initialize(plan(state,pool,mode),err) && owner.add(base,err)); prefix saved{}; REQUIRE(capture(owner,saved));
  const subdag_context_request requests[]{{&donor,1},{&donor,4},{&donor,1}}; subdag_context_final_report report{};
  REQUIRE(owner.add_subdags_final_contexts(requests,count,report,err)); report_ok(requests,count,report);
  CHECK(report.unique_donors==1 && report.donor_validation_reuses==count-1 && report.fragment.work.local_nodes==8*count &&
    report.fragment.work.internal_edges==9*count && report.fragment.work.context_attachments==2*count && report.fragment.final_prefix_nodes==14);
  for (unsigned n=0;n<11;++n) CHECK(owner.node_at(saved.ids[n]).source_count==1+((n>=5 && n<=9) ? count : 0));
  for (unsigned e=0;e<12;++e) CHECK(owner.edge_at(saved.edges[e]).source_count==1+(e>=10 ? count : 0));
  REQUIRE(owner.snapshot(output,plan(output_memory,pool,mode),err)); CHECK(sd::science(output,sd::expected(count>1 && !zeros ? -3.5f : -0.0f),scratch,err));
  // Validation cannot escape into the next call, even for this same pointer.
  REQUIRE(owner.add_subdags_final_contexts(requests,1,report,err)); CHECK(report.donor_validation_attempts==1 && !report.donor_validation_reuses && report.inputs[0].validation_attempted);
}
void failed(storage_backend pool,genome_mode mode,unsigned kind) {
  memory_budget sources{32*sd::mib},state{64*sd::mib},output_memory{32*sd::mib}; graph base{},a{},b{},unmatched{},output{}; error err{};
  auto bad=sf::second(); if (kind==1) bad.state[7][0]=2;
  REQUIRE(sd::tiny::emit(sd::base(),base,plan(sources,pool,mode),err) && sd::tiny::emit(sf::first(),a,plan(sources,pool,mode),err) &&
    sd::tiny::emit(bad,b,plan(sources,pool,mode),err) && sd::tiny::emit(sd::donor(),unmatched,plan(sources,pool,mode),err));
  if (!kind) { const auto& mutation=b.mutations[b.edges[13].mutation_begin]; b.alleles[mutation.alleles_begin]=2; }
  auto options=plan(state,pool,mode); if (kind==4) options.max_nodes=14; if (kind==5) options.max_edges=22;
  merge_dag owner{}; REQUIRE(owner.initialize(options,err) && owner.add(base,err)); const auto before=owner.metrics;
  subdag_context_request requests[]{{&a,8},{(kind==2 || kind==3) ? &unmatched : &b,(kind==2 || kind==3) ? 1u : 6u}};
  if (kind==3) { const auto swap=requests[0]; requests[0]=requests[1]; requests[1]=swap; }
  fitch_test::frozen fa{a},fb{b}; subdag_context_final_report report{};
  CHECK(!owner.add_subdags_final_contexts(requests,2,report,err) && !owner.usable() && report.fragment.attempted && !report.fragment.complete && report.fragment.problem==err.code && err.code!=errc::none && sd::tiny::timing(report.fragment));
  if (kind<=1 || kind==4) CHECK(report.fragment.stage_attempted==2 && report.fragment.staged==1 && !report.fragment.final_prefix_nodes && !report.fragment.attach_attempted);
  else CHECK(report.fragment.staged==2 && report.fragment.final_prefix_nodes && report.fragment.attach_attempted==(kind==2 ? 1u : 2u) && report.fragment.attached==(kind==2 ? 0u : 1u));
  CHECK(report.unique_donors==2 && report.donor_validation_attempts==2 && report.donors_validated==(!kind ? 1u : 2u) && !report.donor_validation_reuses);
  if (!kind) CHECK(report.inputs[0].source_validated && report.inputs[1].validation_attempted && !report.inputs[1].source_validated && !report.inputs[1].selection_complete);
  bool legacy=true; sd::tiny::legacy_unchanged(before,owner.metrics,legacy); CHECK(legacy && fa.unchanged(a) && fb.unchanged(b));
  CHECK(!owner.snapshot(output,plan(output_memory,pool,mode),err) && !owner.add_subdags_final_contexts(requests,2,report,err));
  graph good{}; REQUIRE(sd::tiny::emit(sf::second(),good,plan(sources,pool,mode),err)); merge_dag retry{}; const subdag_context_request valid[]{{&a,8},{&good,6}};
  REQUIRE(retry.initialize(plan(state,pool,mode),err) && retry.add(base,err) && retry.add_subdags_final_contexts(valid,2,report,err));
}
void cheap_and_bytes(storage_backend pool,genome_mode mode) {
  memory_budget sources{32*sd::mib},state{32*sd::mib}; graph base{},a{},b{}; error err{};
  REQUIRE(sd::tiny::emit(sd::base(),base,plan(sources,pool,mode),err) && sd::tiny::emit(sf::first(),a,plan(sources,pool,mode),err) && sd::tiny::emit(sf::second(),b,plan(sources,pool,mode),err));
  for (unsigned kind=0;kind<9;++kind) {
    merge_dag owner{}; REQUIRE(owner.initialize(plan(state,pool,mode),err) && owner.add(base,err));
    subdag_context_request requests[]{{&a,8},{&b,6},{&b,6}}; size_t count=3;
    if (kind<3) { constexpr size_t invalid[]{0,4,__SIZE_MAX__}; count=invalid[kind]; }
    if (kind==4) requests[2].donor=nullptr; if (kind==5) requests[2].source_edge=sd::none; if (kind==6) requests[2].source_edge=0;
    if (kind==7) b.finalized=false;
    subdag_context_final_report report{};
    if (kind<8) CHECK(!owner.add_subdags_final_contexts(kind==3 ? nullptr : requests,count,report,err) && !owner.usable() && report.fragment.attempted && !report.fragment.stage_attempted && !report.unique_donors && !report.donor_validation_attempts);
    else {
      const auto before=state.current(); auto* probe=state.allocate(1,err); REQUIRE(probe); const auto overhead=state.current()-before-1; state.deallocate(probe);
      auto* held=state.allocate(size_t(state.limit()-state.current()-overhead),err); REQUIRE(held);
      CHECK(!owner.add_subdags_final_contexts(requests,2,report,err) && !owner.usable() && err.code==errc::resource_limit && report.unique_donors==2 && report.donor_validation_attempts==1 && !report.donors_validated && report.fragment.stage_attempted==1 && !report.fragment.staged); state.deallocate(held);
    }
    b.finalized=true;
  }
  merge_dag uninitialized{},unseeded{}; const subdag_context_request requests[]{{&a,8},{&b,6}}; subdag_context_final_report report{};
  CHECK(!uninitialized.add_subdags_final_contexts(requests,2,report,err) && !report.fragment.stage_attempted);
  REQUIRE(unseeded.initialize(plan(state,pool,mode),err)); CHECK(!unseeded.add_subdags_final_contexts(requests,2,report,err) && !unseeded.usable() && !report.fragment.stage_attempted);
  merge_dag singular{}; REQUIRE(singular.initialize(plan(state,pool,mode),err) && singular.add(base,err)); subdag_context_report old{};
  CHECK(!singular.add_subdag_contexts(a,8,old,err) && !singular.usable() && old.fragment.staged && old.fragment.attach_attempted && !old.fragment.attached);
}
void bound_maps(storage_backend pool,genome_mode mode) {
  memory_budget sources{32*sd::mib},atlas_memory{32*sd::mib},fragment_memory{16*sd::mib},state{64*sd::mib},out_memory{32*sd::mib},scratch{32*sd::mib};
  graph base{},a{},b{},original{},output{}; error err{}; const auto literal=sd::without_second_parent(sd::base());
  REQUIRE(sd::tiny::emit(literal,base,plan(sources,pool,mode),err) && sd::tiny::emit(sf::first(),a,plan(sources,pool,mode),err) && sd::tiny::emit(sf::second(),b,plan(sources,pool,mode),err));
  anchored_source atlas{}; merge_dag owner{}; anchor_handle old{},after{}; anchored_extraction_metrics extracted{};
  REQUIRE(atlas.initialize(base,77,plan(atlas_memory,pool,mode),err) && owner.initialize(plan(state,pool,mode),err) && owner.bind_source(atlas,err) && owner.prepare_anchor(4,old,err) && atlas.extract(old,original,plan(fragment_memory,pool,mode),extracted,err));
  const merge_node* nodes[10]{}; const merge_edge* edges[9]{}; for (unsigned n=0;n<10;++n) nodes[n]=&owner.node_at(n); for (unsigned e=0;e<9;++e) edges[e]=&owner.edge_at(e);
  const subdag_context_request requests[]{{&a,8},{&b,6}}; subdag_context_final_report report{};
  REQUIRE(owner.add_subdags_final_contexts(requests,2,report,err) && owner.prepare_anchor(4,after,err) && owner.add_anchored(old,original,err));
  for (unsigned n=0;n<10;++n) CHECK(nodes[n]==&owner.node_at(n)); for (unsigned e=0;e<9;++e) CHECK(edges[e]==&owner.edge_at(e));
  REQUIRE(owner.snapshot(output,plan(out_memory,pool,mode),err)); CHECK(sd::science(output,sd::without_second_parent(sf::expected()),scratch,err));
}
} // namespace
int main() {
  constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra}; constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};
  for (auto pool:pools) for (auto mode:modes) {
    successful(pool,mode,false,false,0); successful(pool,mode,true,false,0); successful(pool,mode,false,true,0);
    for (unsigned third=1;third<=3;++third) successful(pool,mode,false,false,third);
    for (size_t count=1;count<=3;++count) repeated_boundaries(pool,mode,count,false); repeated_boundaries(pool,mode,2,true);
    for (unsigned kind=0;kind<6;++kind) failed(pool,mode,kind); cheap_and_bytes(pool,mode); bound_maps(pool,mode);
  }
  if (!failures) puts("request-final multi-donor DAG literal/context/reuse/history/failure/lifetime tests passed"); return failures ? 1 : 0;
}
