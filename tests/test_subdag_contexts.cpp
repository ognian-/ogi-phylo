#include "subdag_context_fixture.hpp"
#include <stdio.h>
using namespace ogi_phylo;
namespace sd=subdag_test;
namespace {
int failures{};
void check(bool value,int line) { if (!value) { fprintf(stderr,"subdag native assertion at %d\n",line); ++failures; } }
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
bool capture(const merge_dag& owner,const sd::model& literal,prefix& out) {
  out.ids[0]=0;
  for (uint64_t a=0;a<literal.edges;++a) {
    uint64_t match=sd::none;
    for (uint64_t e=0;e<owner.edge_count();++e) if (sd::tiny::bits(owner.edge_at(e).weight)==sd::tiny::bits(literal.arcs[a].weight)) match=e;
    if (match==sd::none) return false;
    out.edges[a]=match; out.arcs[a]=&owner.edge_at(match);
    out.ids[literal.arcs[a].parent]=out.arcs[a]->parent; out.ids[literal.arcs[a].child]=out.arcs[a]->child;
  }
  for (uint64_t n=0;n<literal.nodes;++n) out.nodes[n]=&owner.node_at(out.ids[n]);
  return true;
}
void occurrences(const merge_dag& owner,const prefix& saved,unsigned calls) {
  for (unsigned n=0;n<11;++n) CHECK(&owner.node_at(saved.ids[n])==saved.nodes[n] &&
    owner.node_at(saved.ids[n]).source_count==1+((n>=5 && n<=9) ? calls : 0));
  for (unsigned e=0;e<12;++e) CHECK(&owner.edge_at(saved.edges[e])==saved.arcs[e] &&
    owner.edge_at(saved.edges[e]).source_count==1+(e>=10 ? calls : 0));
  uint64_t root_edge=sd::none;
  for (uint64_t e=0;e<owner.edge_count();++e) if (owner.edge_at(e).parent==saved.ids[1] &&
    owner.edge_at(e).child!=saved.ids[3] && owner.edge_at(e).child!=saved.ids[10]) root_edge=e;
  REQUIRE(root_edge!=sd::none); const auto r=owner.edge_at(root_edge).child;
  CHECK(owner.node_at(r).source_count==calls && owner.node_count()==14 && owner.edge_count()==21);
  for (uint64_t n=11;n<14;++n) CHECK(owner.node_at(n).source_count==calls);
  for (uint64_t e=12;e<owner.edge_count();++e) CHECK(owner.edge_at(e).source_count==calls);
}
void successful(storage_backend pool,genome_mode mode,bool second,bool reverse,bool repeat) {
  memory_budget output_memory{32*sd::mib},scratch{32*sd::mib}; graph output{}; error err{};
  {
    memory_budget sources{32*sd::mib},state{64*sd::mib}; graph base{},donor{};
    auto literal=sd::donor(); if (repeat) literal.arcs[4].weight=0.0f;
    if (reverse) literal=sd::reordered(literal);
    const auto source_options=plan(sources,pool==storage_backend::chain ? storage_backend::cdra : storage_backend::chain,
      mode==genome_mode::shared ? genome_mode::copied : genome_mode::shared);
    auto options=plan(state,pool,mode); options.force_hash_collisions=true;
    REQUIRE(sd::tiny::emit(sd::base(),base,source_options,err) && sd::tiny::emit(literal,donor,source_options,err));
    fitch_test::frozen a{base},b{donor}; merge_dag owner{};
    REQUIRE(owner.initialize(options,err) && owner.add(base,err)); const auto before=owner.metrics;
    prefix saved{}; REQUIRE(capture(owner,sd::base(),saved));
    const auto selected=sd::selected_edge(literal,second); REQUIRE(selected!=sd::none);
    subdag_context_report report{}; REQUIRE(owner.add_subdag_contexts(donor,selected,report,err));
    const auto& batch=report.fragment;
    CHECK(batch.attempted && batch.complete && batch.count==1 && batch.stage_attempted==1 && batch.staged==1 &&
      batch.attach_attempted==1 && batch.attached==1 && batch.final_prefix_nodes==14 && sd::tiny::timing(batch));
    CHECK(report.source_edge==selected && report.source_parent==literal.arcs[selected].parent && report.source_root==literal.arcs[selected].child &&
      report.source_nodes==12 && report.source_edges==15 && report.selected_nodes==8 && report.selected_edges==10 && report.selected_leaves==4 &&
      report.boundary_entries==(second ? 2u : 1u) && report.source_validated && report.selection_complete && report.source_node_scans==12 &&
      report.selection_node_visits==8 && report.selection_edge_visits==9 && report.selection_scratch_bytes &&
      report.alternative_scanned_edges==10 && report.alternative_checks==2 && report.alternative_projection.edges==2);
    CHECK(batch.work.local_nodes==8 && batch.work.internal_edges==9 && batch.work.context_attachments==2 &&
      batch.work.context_node_scans==13 && batch.work.projection.edges==8);
    bool legacy=true; sd::tiny::legacy_unchanged(before,owner.metrics,legacy); CHECK(legacy);
    CHECK(a.unchanged(base) && b.unchanged(donor)); occurrences(owner,saved,1);
    float attachment=second ? literal.arcs[selected].weight : -0.0f;
    if (repeat) {
      const auto another=sd::selected_edge(literal,!second);
      REQUIRE(owner.add_subdag_contexts(donor,another,report,err)); occurrences(owner,saved,2);
      // Equal +/-zero keeps the first actual stored attachment, not last input.
      attachment=second ? 0.0f : -0.0f;
    }
    REQUIRE(owner.snapshot(output,plan(output_memory,pool,mode),err));
    CHECK(sd::science(output,sd::expected(attachment),scratch,err));
    CHECK(output.nodes.size()==14 && output.edges.size()==21 && output.mutations.size()==22 && output.alleles.size()==22);
  }
  CHECK(sd::science(output,sd::expected(repeat && second ? 0.0f : second ? -3.5f : -0.0f),scratch,err));
}
void failed(storage_backend pool,genome_mode mode,unsigned variant,unsigned corruption=0) {
  memory_budget sources{32*sd::mib},state{64*sd::mib},out_memory{32*sd::mib}; graph base{},donor{},output{}; error err{};
  REQUIRE(sd::tiny::emit(sd::base(),base,plan(sources,pool,mode),err) && sd::tiny::emit(sd::donor(variant),donor,plan(sources,pool,mode),err));
  uint64_t selected=variant==7 ? 4 : variant==3 && !corruption ? 16 : 1;
  if (corruption) {
    const auto e=corruption==1 ? 11u : 16u; REQUIRE(donor.edges[e].mutation_count);
    const auto& mutation=donor.mutations[donor.edges[e].mutation_begin+donor.edges[e].mutation_count-1];
    donor.alleles[mutation.alleles_begin]=2; // NONFIRST incoming path only; cached genomes unchanged.
  }
  fitch_test::frozen before{donor}; merge_dag owner{}; REQUIRE(owner.initialize(plan(state,pool,mode),err) && owner.add(base,err));
  const auto metrics=owner.metrics; subdag_context_report report{};
  CHECK(!owner.add_subdag_contexts(donor,selected,report,err) && !owner.usable() && report.fragment.attempted &&
    report.fragment.stage_attempted==1 && !report.fragment.complete && report.fragment.problem==err.code && err.code!=errc::none);
  if (corruption || variant==4 || variant==5) CHECK(!report.source_validated && !report.selection_complete && !report.selected_nodes && !report.fragment.staged);
  else if (variant==8) CHECK(report.source_validated && report.selection_complete && report.fragment.staged==1 &&
    report.fragment.attach_attempted==1 && !report.fragment.attached && report.fragment.final_prefix_nodes);
  else CHECK(report.source_validated && report.selection_complete && !report.fragment.staged && !report.fragment.attach_attempted);
  bool legacy=true; sd::tiny::legacy_unchanged(metrics,owner.metrics,legacy); CHECK(legacy && before.unchanged(donor));
  CHECK(!owner.snapshot(output,plan(out_memory,pool,mode),err));
  CHECK(!owner.add_subdag_contexts(donor,1,report,err));
  graph good{}; REQUIRE(sd::tiny::emit(sd::donor(),good,plan(sources,pool,mode),err)); merge_dag retry{};
  REQUIRE(retry.initialize(plan(state,pool,mode),err) && retry.add(base,err) && retry.add_subdag_contexts(good,1,report,err));
}
void invalid_and_old(storage_backend pool,genome_mode mode) {
  memory_budget memory{64*sd::mib}; graph base{},donor{},compact{}; error err{}; const auto options=plan(memory,pool,mode);
  REQUIRE(sd::tiny::emit(sd::base(),base,options,err) && sd::tiny::emit(sd::donor(),donor,options,err) &&
    sd::tiny::emit(sd::selected(sd::donor(),1),compact,options,err));
  constexpr uint64_t invalid[]{0,3,15,sd::none};
  for (auto selected:invalid) {
    merge_dag owner{}; REQUIRE(owner.initialize(options,err) && owner.add(base,err)); subdag_context_report report{};
    CHECK(!owner.add_subdag_contexts(donor,selected,report,err) && !owner.usable() && report.fragment.attempted &&
      report.fragment.count==1 && !report.fragment.stage_attempted && !report.selection_complete);
  }
  merge_dag uninitialized{},unseeded{}; subdag_context_report report{};
  CHECK(!uninitialized.add_subdag_contexts(donor,1,report,err) && report.fragment.attempted && !report.fragment.stage_attempted);
  REQUIRE(unseeded.initialize(options,err)); CHECK(!unseeded.add_subdag_contexts(donor,1,report,err) && !unseeded.usable() && !report.fragment.stage_attempted);
  for (unsigned method=0;method<3;++method) {
    merge_dag owner{}; REQUIRE(owner.initialize(options,err) && owner.add(base,err));
    if (!method) CHECK(!owner.add_subdag_contexts(compact,1,report,err) && !owner.usable() && !report.fragment.stage_attempted);
    else if (method==1) CHECK(!owner.add_fragment_contexts(compact,err) && !owner.usable());
    else { const graph* inputs[]{&compact}; fragment_context_batch_report final{}; CHECK(!owner.add_fragments_final_contexts(inputs,1,final,err) && !owner.usable()); }
  }
}
void bounded(storage_backend pool,genome_mode mode,unsigned which) {
  memory_budget sources{32*sd::mib},state{32*sd::mib}; graph base{},donor{}; error err{};
  REQUIRE(sd::tiny::emit(sd::base(),base,plan(sources,pool,mode),err) && sd::tiny::emit(sd::donor(),donor,plan(sources,pool,mode),err));
  auto options=plan(state,pool,mode); if (which==1) options.max_nodes=13; if (which==2) options.max_edges=20;
  merge_dag owner{}; REQUIRE(owner.initialize(options,err) && owner.add(base,err)); void* held{};
  if (!which) {
    const auto before=state.current(); auto* probe=state.allocate(1,err); REQUIRE(probe);
    const auto overhead=state.current()-before-1; state.deallocate(probe);
    held=state.allocate(size_t(state.limit()-state.current()-overhead),err); REQUIRE(held); CHECK(state.current()==state.limit());
  }
  subdag_context_report report{}; CHECK(!owner.add_subdag_contexts(donor,1,report,err) && !owner.usable() &&
    err.code==errc::resource_limit && report.fragment.stage_attempted==1 && !report.fragment.complete);
  if (!which) CHECK(!report.source_validated && !report.selection_complete);
  if (which==1) CHECK(report.selection_complete && !report.fragment.staged && !report.fragment.attach_attempted);
  if (which==2) CHECK(report.fragment.staged && report.fragment.attach_attempted && !report.fragment.attached);
  if (held) state.deallocate(held);
}
void bound_maps(storage_backend pool,genome_mode mode) {
  memory_budget sources{32*sd::mib},atlas_memory{32*sd::mib},fragment_memory{16*sd::mib},state{64*sd::mib},out_memory{32*sd::mib},scratch{32*sd::mib};
  graph base{},donor{},original{},output{}; error err{}; const auto literal=sd::without_second_parent(sd::base());
  REQUIRE(sd::tiny::emit(literal,base,plan(sources,pool,mode),err) && sd::tiny::emit(sd::donor(),donor,plan(sources,pool,mode),err));
  anchored_source atlas{}; merge_dag owner{}; anchor_handle old{},after{}; anchored_extraction_metrics extracted{};
  REQUIRE(atlas.initialize(base,77,plan(atlas_memory,pool,mode),err) && owner.initialize(plan(state,pool,mode),err) &&
    owner.bind_source(atlas,err) && owner.prepare_anchor(4,old,err) && atlas.extract(old,original,plan(fragment_memory,pool,mode),extracted,err));
  prefix saved{}; REQUIRE(capture(owner,literal,saved)); subdag_context_report report{};
  REQUIRE(owner.add_subdag_contexts(donor,1,report,err) && owner.prepare_anchor(4,after,err) && owner.add_anchored(old,original,err));
  for (uint64_t n=0;n<literal.nodes;++n) CHECK(saved.nodes[n]==&owner.node_at(saved.ids[n]));
  for (uint64_t e=0;e<literal.edges;++e) CHECK(saved.arcs[e]==&owner.edge_at(saved.edges[e]));
  REQUIRE(owner.snapshot(output,plan(out_memory,pool,mode),err)); CHECK(sd::science(output,sd::without_second_parent(sd::expected()),scratch,err));
}
} // namespace
int main() {
  constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra}; constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};
  for (auto pool:pools) for (auto mode:modes) {
    for (unsigned flags=0;flags<4;++flags) successful(pool,mode,flags&1,flags&2,false);
    successful(pool,mode,false,false,true); successful(pool,mode,true,false,true);
    constexpr unsigned variants[]{1,2,3,4,5,6,7,8}; for (auto variant:variants) failed(pool,mode,variant);
    failed(pool,mode,0,1); failed(pool,mode,3,2); invalid_and_old(pool,mode);
    for (unsigned which=0;which<3;++which) bounded(pool,mode,which); bound_maps(pool,mode);
  }
  if (!failures) puts("direct subdag literal alternatives/occurrences/boundary/poison/map/lifetime tests passed"); return failures ? 1 : 0;
}
