#include "retained_subdag_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <unistd.h>
using namespace ogi_phylo;
namespace rt=retained_test;
namespace sf=subdags_test;
namespace sd=subdag_test;
namespace {
int failures{};
void check(bool value,int line) { if (!value) { fprintf(stderr,"resident retained merger assertion at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
constexpr larch3::object_handle sentinel{99,777,nullptr};
constexpr larch3::merger_handle merger_sentinel{777,nullptr};
bool equal(larch3::object_handle a,larch3::object_handle b) { return a.slot==b.slot && a.generation==b.generation && a.owner==b.owner; }
bool equal(larch3::merger_handle a,larch3::merger_handle b) { return a.generation==b.generation && a.owner==b.owner; }
byte_view text(const char* value) { return {reinterpret_cast<const uint8_t*>(value),strlen(value)}; }
struct charge { uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{}; };
charge observe(const memory_budget& m) { return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()}; }
charge observe(anchored_budget_observation m) { return {m.current,m.peak,m.allocations,m.copies,0,m.scratch_peak}; }
bool same(charge a,charge b) { return a.current==b.current && a.peak==b.peak && a.allocations==b.allocations && a.copies==b.copies && a.scratch==b.scratch && a.scratch_peak==b.scratch_peak; }
bool same(larch3::resident_merge_budget a,larch3::resident_merge_budget b) { return a.limit_bytes==b.limit_bytes && a.current_bytes==b.current_bytes && a.peak_bytes==b.peak_bytes && a.scratch_peak_bytes==b.scratch_peak_bytes && a.allocations==b.allocations && a.tracked_copy_bytes==b.tracked_copy_bytes; }
bool same(retained_subdag_state a,retained_subdag_state b) { return a.intent_count==b.intent_count && a.matched_intents==b.matched_intents && a.reconciled_prefix_nodes==b.reconciled_prefix_nodes && a.dirty==b.dirty; }
bool same_native(const larch3::merger_stats& a,const larch3::merger_stats& b) { return equal(a.handle,b.handle) && a.phase==b.phase && same(a.retained,b.retained) && a.nodes==b.nodes && a.edges==b.edges && same(a.merger,b.merger) && a.problem==b.problem && a.problem_offset==b.problem_offset; }
bool unchanged(const graph& graph,const fitch_test::frozen& before) {
  bool same=fitch_test::frozen::size(graph)==before.count; if (same) before.transfer(graph,nullptr,same);
  return same && !memcmp(&graph.metrics,&before.metrics,sizeof(graph.metrics)) && !memcmp(&graph.genome_storage.metrics(),&before.genomes,sizeof(before.genomes));
}
struct inputs { larch3::object_handle base{},a{},b{},c{}; };
bool prepare(larch3::workspace& w,const char* const* paths,inputs& input,error& err) {
  return w.load("base",paths[0],input.base,err) && w.load("a",paths[1],input.a,err) && w.load("b",paths[2],input.b,err) && w.load("c",paths[3],input.c,err);
}
uint64_t edge_for(larch3::workspace& w,larch3::object_handle source,unsigned kind,error& err) {
  const auto* graph=w.graph_view(source,err); if (!graph) return sd::none;
  for (uint64_t e=0;e<graph->edges.size();++e) {
    const auto& edge=graph->edges[e]; const auto n=edge.child;
    if (kind==0 && fitch_test::base(*graph,n,1)==0 && fitch_test::base(*graph,n,2)==0 && fitch_test::base(*graph,n,3)==3) return e;
    if (kind==1 && fitch_test::base(*graph,n,1)==0 && fitch_test::base(*graph,n,2)==1 && fitch_test::base(*graph,n,3)==0) return e;
    if (kind==2 && fitch_test::base(*graph,n,1)==3 && fitch_test::base(*graph,n,2)==1 && fitch_test::base(*graph,edge.parent,1)==2) return e;
  }
  return sd::none;
}
void inventory(larch3::workspace& w,memory_budget& main,larch3::merger_handle handle,const char* name) {
  error err{}; larch3::workspace_snapshot snapshot{}; larch3::merger_stats status{}; const auto history=observe(main);
  REQUIRE(w.list_objects(snapshot,err) && w.inspect_merger(handle,status,err));
  CHECK(snapshot.has_merger && !strcmp(snapshot.merger.name,name) && same_native(snapshot.merger.status,status) && snapshot.graph_count==w.object_count() &&
    snapshot.owned_bytes==snapshot.main_owned_bytes+snapshot.private_owned_bytes+snapshot.run_owned_bytes+status.merger.current_bytes &&
    snapshot.reserved_bytes==snapshot.main_reserved_bytes+snapshot.private_reserved_bytes+snapshot.run_reserved_bytes+status.merger.limit_bytes &&
    status.owned_bytes==snapshot.owned_bytes && status.reserved_bytes==snapshot.reserved_bytes && status.owned_peak_upper_bound_bytes>=status.owned_bytes &&
    snapshot.owned_bytes==w.owned_bytes() && snapshot.reserved_bytes==w.reserved_bytes() && same(history,observe(main)));
}
bool begin(larch3::workspace& w,larch3::object_handle base,larch3::merger_handle& handle,error& err) {
  larch3::resident_merger_begin_report report{};
  if (!w.begin_merger("builder",base,handle,report,err)) return false;
  CHECK(equal(report.source,base) && report.initialized && report.base_attempted && report.base_added && !report.cancelled && report.status.nodes==11 && report.status.edges==12 &&
    report.status.phase==larch3::merger_phase::ready && !report.status.retained.intent_count && !report.status.retained.dirty && report.status.merger.current_bytes && equal(report.status.handle,handle)); return true;
}
bool stage(larch3::workspace& w,larch3::merger_handle handle,larch3::object_handle donor,unsigned kind,uint64_t index,error& err) {
  const auto selected=edge_for(w,donor,kind,err); if (selected==sd::none) return false; fitch_test::frozen frozen{*w.graph_view(donor,err)}; larch3::resident_merger_stage_report report{};
  if (!w.stage_merger(handle,donor,selected,report,err)) return false;
  CHECK(equal(report.source,donor) && equal(report.status.handle,handle) && report.status.phase==larch3::merger_phase::staged && report.status.retained.dirty && report.stage.attempted && report.stage.local_staged && report.stage.retained &&
    report.stage.intent_index==index && report.stage.intent_count==index+1 && report.stage.selection.source_edge==selected && report.stage.selection.source_validated && report.stage.selection.selection_complete && !report.stage.work.context_attachments &&
    report.stage.work.local_nodes==(kind==0 ? 3u : kind==1 ? 6u : 8u) && report.stage.work.internal_edges==(kind==0 ? 2u : kind==1 ? 7u : 9u) && rt::stage_timing(report.stage) && unchanged(*w.graph_view(donor,err),frozen)); return true;
}
void published(larch3::workspace& w,larch3::object_handle output,larch3::merger_handle handle,const larch3::resident_merger_publish_report& report,uint64_t nodes,uint64_t edges,uint64_t mutations,uint64_t attachments) {
  error err{}; const auto* graph=w.graph_view(output,err); REQUIRE(graph);
  CHECK(report.published && report.snapshot_attempted && report.snapshot_complete && report.validated && !report.cancelled && equal(report.result,output) && equal(report.status.handle,handle) &&
    report.status.phase==larch3::merger_phase::ready && !report.status.retained.dirty && report.status.retained.reconciled_prefix_nodes==nodes &&
    report.reconciliation.ready && !report.reconciliation.waiting && report.reconciliation.work.context_attachments==attachments && rt::reconcile_timing(report.reconciliation) &&
    report.output_nodes==nodes && report.output_edges==edges && report.output_mutations==mutations && report.output_alleles==mutations &&
    report.validation.nodes_checked==nodes && report.validation.edges_checked==edges && report.output.current_bytes==graph->memory->current() &&
    report.merge.graphs_added==1 && report.merge.source_nodes==11 && report.merge.source_edges==12 && report.merge.add_calls==1 && !report.merge.fragment_calls && !report.merge.anchored_calls);
}
errc cheap_publish(larch3::workspace& w,memory_budget& main,const char* name,larch3::merger_handle handle) {
  error err{}; larch3::merger_stats before{},after{}; if (!w.inspect_merger(handle,before,err)) { check(false,__LINE__); return err.code; } const auto history=observe(main); const auto owned=w.owned_bytes(),reserved=w.reserved_bytes();
  larch3::object_handle output=sentinel; larch3::resident_merger_publish_report report{};
  CHECK(!w.publish_merger(name,handle,output,report,err) && equal(output,sentinel) && !report.published && !report.snapshot_attempted && !report.reconciliation.attempted && !report.output.current_bytes && same(history,observe(main)) && w.owned_bytes()==owned && w.reserved_bytes()==reserved);
  const auto problem=err.code; if (!w.inspect_merger(handle,after,err)) { check(false,__LINE__); return err.code; } CHECK(same_native(before,after)); return problem;
}
void scientific(const char* const* paths,const char* saved,storage_backend pool,uint32_t workers) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*sd::mib},scratch{32*sd::mib}; error err{};
  { larch3::workspace w{main,options}; inputs input{}; REQUIRE(prepare(w,paths,input,err)); larch3::merger_handle handle{}; REQUIRE(begin(w,input.base,handle,err) && w.drop_graph(input.base,err)); inventory(w,main,handle,"builder");
    REQUIRE(stage(w,handle,input.a,0,0,err) && w.drop_graph(input.a,err)); larch3::merger_stats before{},after{}; REQUIRE(w.inspect_merger(handle,before,err));
    const auto history=observe(main); const auto reserved=w.reserved_bytes(); larch3::object_handle output=sentinel; larch3::resident_merger_publish_report waiting{};
    REQUIRE(w.publish_merger("joined",handle,output,waiting,err)); CHECK(equal(output,sentinel) && !waiting.published && !waiting.snapshot_attempted && !waiting.output.current_bytes && waiting.reconciliation.waiting && !waiting.reconciliation.ready && waiting.status.phase==larch3::merger_phase::waiting && !waiting.reconciliation.work.context_attachments && same(history,observe(main)) && w.reserved_bytes()==reserved);
    larch3::object_handle absent{}; CHECK(!w.lookup("joined",absent,err)); REQUIRE(w.inspect_merger(handle,after,err)); CHECK(same(before.retained,after.retained) && same(before.merger,after.merger) && after.nodes==12 && after.edges==14);
    REQUIRE(stage(w,handle,input.b,1,1,err) && w.drop_graph(input.b,err)); cheap_publish(w,main,"c",handle);
    larch3::resident_merger_publish_report first_report{}; REQUIRE(w.publish_merger("joined",handle,output,first_report,err)); published(w,output,handle,first_report,15,23,23,2);
    CHECK(sd::science(*w.graph_view(output,err),rt::ab(),scratch,err)); fitch_test::frozen first{*w.graph_view(output,err)};
    larch3::object_handle copy{}; larch3::resident_merger_publish_report copy_report{}; REQUIRE(w.publish_merger("copy",handle,copy,copy_report,err)); published(w,copy,handle,copy_report,15,23,23,0);
    CHECK(!copy_report.reconciliation.preflight_node_scans && sd::science(*w.graph_view(copy,err),rt::ab(),scratch,err)); fitch_test::frozen copied{*w.graph_view(copy,err)};
    REQUIRE(stage(w,handle,input.c,2,2,err) && w.drop_graph(input.c,err)); larch3::object_handle last{}; larch3::resident_merger_publish_report last_report{};
    REQUIRE(w.publish_merger("last",handle,last,last_report,err)); published(w,last,handle,last_report,17,32,38,4);
    CHECK(sd::science(*w.graph_view(last,err),rt::abc(),scratch,err) && first.unchanged(*w.graph_view(output,err)) && copied.unchanged(*w.graph_view(copy,err))); inventory(w,main,handle,"builder");
    larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(handle,retired,err)); CHECK(equal(retired.status.handle,handle) && retired.status.nodes==17 && retired.status.edges==32 && retired.status.merger.current_bytes && !retired.released.current_bytes && retired.released.peak_bytes==retired.status.merger.peak_bytes);
    CHECK(!w.inspect_merger(handle,after,err) && first.unchanged(*w.graph_view(output,err)) && copied.unchanged(*w.graph_view(copy,err)) && sd::science(*w.graph_view(last,err),rt::abc(),scratch,err));
    larch3::workspace_snapshot inventory_after{}; REQUIRE(w.list_objects(inventory_after,err)); CHECK(!inventory_after.has_merger && inventory_after.graph_count==3);
    const larch3::object_handle validate[]{output,copy,last}; larch3::resident_validation_report validation{}; REQUIRE(w.validate_graphs(validate,3,validation,err)); larch3::object_handle sample{};
    REQUIRE(w.sample("sample",last,1979,12,sample,err)); CHECK(larch3_test::independent_sample(*w.graph_view(last,err),*w.graph_view(sample,err),1979,12)); REQUIRE(w.drop_graph(sample,err));
    if (pool==storage_backend::chain && workers==1) {
      memory_budget writer{128*1024},reload{32*sd::mib}; input_source source{}; graph loaded{}; native_save_metrics metrics{};
      REQUIRE(w.save_graph(last,saved,writer,err,metrics) && source.open(saved,{},reload,err) && load_native(source.view(),{.memory=&reload},loaded,err) && finalize_graph(loaded,{.memory=&reload},err)); CHECK(sd::science(loaded,rt::abc(),scratch,err)); CHECK(!unlink(saved));
    }
    w.clear();
  }
  CHECK(!main.current() && !scratch.current());
}
void names_handles_and_slots(const char* const* paths,storage_backend pool,uint32_t workers) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*sd::mib},foreign_main{64*sd::mib}; error err{};
  { larch3::workspace w{main,options},foreign{foreign_main,options}; inputs input{},other{}; REQUIRE(prepare(w,paths,input,err) && prepare(foreign,paths,other,err));
    const char* names[]{nullptr,"","bad-name","base"}; for (auto name:names) { const auto history=observe(main); auto handle=merger_sentinel; larch3::resident_merger_begin_report report{}; CHECK(!w.begin_merger(name,input.base,handle,report,err) && equal(handle,merger_sentinel) && !report.initialized && same(history,observe(main))); }
    larch3::merger_handle handle{},outside{}; REQUIRE(begin(w,input.base,handle,err) && begin(foreign,other.base,outside,err)); inventory(w,main,handle,"builder");
    auto untouched=merger_sentinel; larch3::resident_merger_begin_report begin_report{}; const auto occupied=observe(main); CHECK(!w.begin_merger("other",input.base,untouched,begin_report,err) && equal(untouched,merger_sentinel) && same(occupied,observe(main)));
    larch3::object_handle graph{}; CHECK(!w.load("builder",paths[0],graph,err) && same(occupied,observe(main)) && !w.lookup("builder",graph,err)); larch3::merger_handle wrong{}; CHECK(!w.lookup_merger("base",wrong,err));
    larch3::object_handle stale{}; REQUIRE(w.load("stale",paths[0],stale,err) && w.drop_graph(stale,err));
    const larch3::object_handle bad_graphs[]{{},stale,other.a,{99,1,&w}};
    for (auto bad:bad_graphs) { larch3::merger_stats before{},after{}; REQUIRE(w.inspect_merger(handle,before,err)); const auto history=observe(main); larch3::resident_merger_stage_report report{}; CHECK(!w.stage_merger(handle,bad,8,report,err) && !report.stage.attempted && same(history,observe(main))); REQUIRE(w.inspect_merger(handle,after,err)); CHECK(same_native(before,after)); }
    constexpr uint64_t bad_edges[]{0,12,sd::none}; for (auto edge:bad_edges) { larch3::merger_stats before{},after{}; REQUIRE(w.inspect_merger(handle,before,err)); const auto history=observe(main); larch3::resident_merger_stage_report report{}; CHECK(!w.stage_merger(handle,input.a,edge,report,err) && !report.stage.attempted && same(history,observe(main))); REQUIRE(w.inspect_merger(handle,after,err)); CHECK(same_native(before,after)); }
    const larch3::merger_handle invalid[]{{},outside,merger_sentinel}; for (auto bad:invalid) { const auto history=observe(main); larch3::resident_merger_stage_report sr{}; larch3::resident_merger_publish_report pr{}; larch3::resident_merger_retire_report rr{}; auto output=sentinel;
      CHECK(!w.stage_merger(bad,input.a,8,sr,err) && !w.publish_merger("absent",bad,output,pr,err) && equal(output,sentinel) && !w.retire_merger(bad,rr,err) && same(history,observe(main))); }
    REQUIRE(stage(w,handle,input.a,0,0,err) && stage(w,handle,input.b,1,1,err));
    larch3::object_handle tree{},fragment{}; larch3::resident_extraction_report extraction{}; REQUIRE(w.sample("tree",input.base,1979,12,tree,err));
    const auto* sampled=w.graph_view(tree,err); REQUIRE(sampled); uint64_t root=sd::none; for (uint64_t n=1;n<sampled->nodes.size();++n) if (sampled->nodes[n].kind==node_kind::inner) root=n;
    REQUIRE(root!=sd::none && w.extract_clade("fragment",tree,root,fragment,extraction,err)); larch3::resident_merger_stage_report fragment_report{}; const auto before_fragment=observe(main);
    CHECK(!w.stage_merger(handle,fragment,0,fragment_report,err) && !fragment_report.stage.attempted && same(before_fragment,observe(main)));
    while (w.object_count()<16) { char name[32]{}; snprintf(name,sizeof(name),"fill_%llu",(unsigned long long)w.object_count()); larch3::object_handle filled{}; REQUIRE(w.load(name,paths[0],filled,err)); }
    cheap_publish(w,main,"full",handle); larch3::merger_stats status{}; REQUIRE(w.inspect_merger(handle,status,err)); CHECK(status.retained.dirty && status.edges==21);
    larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(handle,retired,err)); const auto old=handle; REQUIRE(begin(w,input.base,handle,err)); CHECK(handle.generation>old.generation && !w.inspect_merger(old,status,err));
    REQUIRE(w.retire_merger(handle,retired,err) && w.retire_merger(handle,retired,err)==false); // Retiring never revives a stale generation.
    w.clear(); foreign.clear();
  }
  CHECK(!main.current() && !foreign_main.current());
}
void failure_paths(const char* const* paths,storage_backend pool,uint32_t workers,unsigned mode) {
  auto options=larch3_test::options(pool,workers); if (mode==1) options.max_nodes=16; if (mode==2) options.max_edges=31; if (mode==3) options.output_bytes=1;
  memory_budget main{64*sd::mib},scratch{32*sd::mib}; error err{};
  { larch3::workspace w{main,options}; inputs input{}; REQUIRE(prepare(w,paths,input,err)); larch3::merger_handle handle{}; REQUIRE(begin(w,input.base,handle,err) && stage(w,handle,input.a,0,0,err) && stage(w,handle,input.b,1,1,err));
    larch3::object_handle old=sentinel; larch3::resident_merger_publish_report first{};
    if (mode==3) {
      const auto current=main.current(),reserved=w.reserved_bytes(); CHECK(!w.publish_merger("short",handle,old,first,err) && err.code==errc::resource_limit && equal(old,sentinel) && first.reconciliation.ready && first.status.phase==larch3::merger_phase::ready && first.snapshot_attempted && !first.snapshot_complete && !first.published && !first.output.current_bytes && main.current()==current && w.reserved_bytes()==reserved);
      REQUIRE(stage(w,handle,input.c,2,2,err)); larch3::resident_merger_publish_report again{}; CHECK(!w.publish_merger("short",handle,old,again,err) && equal(old,sentinel) && again.reconciliation.ready && again.reconciliation.work.context_attachments==4 && again.status.phase==larch3::merger_phase::ready && !again.published && !again.output.current_bytes);
    } else {
      REQUIRE(w.publish_merger("old",handle,old,first,err)); fitch_test::frozen frozen{*w.graph_view(old,err)};
      if (mode==0) { larch3::object_handle changed{}; REQUIRE(w.load("changed",paths[4],changed,err)); larch3::resident_merger_stage_report rejected{}; CHECK(!w.stage_merger(handle,changed,8,rejected,err) && rejected.stage.attempted && !rejected.stage.retained && rejected.status.phase==larch3::merger_phase::failed); }
      else if (mode==1) { larch3::resident_merger_stage_report rejected{}; CHECK(!w.stage_merger(handle,input.c,edge_for(w,input.c,2,err),rejected,err) && err.code==errc::resource_limit && rejected.status.phase==larch3::merger_phase::failed); }
      else { REQUIRE(stage(w,handle,input.c,2,2,err)); auto output=sentinel; larch3::resident_merger_publish_report rejected{}; CHECK(!w.publish_merger("failed",handle,output,rejected,err) && equal(output,sentinel) && err.code==errc::resource_limit && rejected.status.phase==larch3::merger_phase::failed && rejected.status.edges==31 && !rejected.published); }
      larch3::merger_stats status{}; REQUIRE(w.inspect_merger(handle,status,err)); CHECK(status.phase==larch3::merger_phase::failed && status.problem!=errc::none && status.merger.current_bytes && status.merger.limit_bytes==options.merge_bytes);
      auto output=sentinel; larch3::resident_merger_publish_report refused{}; CHECK(!w.publish_merger("failed",handle,output,refused,err) && equal(output,sentinel) && !refused.reconciliation.attempted);
      larch3::merger_handle replacement=merger_sentinel; larch3::resident_merger_begin_report refused_begin{}; CHECK(!w.begin_merger("replacement",input.base,replacement,refused_begin,err) && equal(replacement,merger_sentinel));
      CHECK(frozen.unchanged(*w.graph_view(old,err)) && sd::science(*w.graph_view(old,err),rt::ab(),scratch,err));
    }
    inventory(w,main,handle,"builder"); larch3::resident_merger_retire_report retired{}; const auto stale=handle; REQUIRE(w.retire_merger(handle,retired,err)); CHECK(!retired.released.current_bytes && retired.released.peak_bytes);
    REQUIRE(begin(w,input.base,handle,err)); CHECK(handle.generation>stale.generation); larch3::merger_stats ignored{}; CHECK(!w.inspect_merger(stale,ignored,err)); w.clear();
  }
  CHECK(!main.current() && !scratch.current());
}
void exact_limits(const char* const* paths,storage_backend pool,uint32_t workers,unsigned mode) {
  auto options=larch3_test::options(pool,workers); options.controller_bytes=0; options.aggregate_bytes=(mode<=1 ? 96 : 128)*sd::mib-(mode==0); if (mode==3) options.merge_bytes=1;
  memory_budget main{64*sd::mib}; error err{};
  { larch3::workspace w{main,options}; inputs input{}; REQUIRE(prepare(w,paths,input,err)); auto handle=merger_sentinel; larch3::resident_merger_begin_report report{};
    if (mode==0 || mode==3) { const auto current=main.current(); CHECK(!w.begin_merger("builder",input.base,handle,report,err) && equal(handle,merger_sentinel) && main.current()==current && !report.status.merger.current_bytes && w.reserved_bytes()==64*sd::mib); larch3::merger_handle absent{}; CHECK(!w.lookup_merger("builder",absent,err)); }
    else {
      REQUIRE(begin(w,input.base,handle,err) && stage(w,handle,input.a,0,0,err)); inventory(w,main,handle,"builder"); CHECK(w.reserved_bytes()==96*sd::mib);
      if (mode==1) CHECK(cheap_publish(w,main,"out",handle)==errc::resource_limit);
      else {
        auto output=sentinel; larch3::resident_merger_publish_report waiting{}; const auto history=observe(main); REQUIRE(w.publish_merger("out",handle,output,waiting,err)); CHECK(waiting.reconciliation.waiting && !waiting.published && equal(output,sentinel) && same(history,observe(main)) && w.reserved_bytes()==96*sd::mib);
        REQUIRE(stage(w,handle,input.b,1,1,err)); larch3::resident_merger_publish_report published_report{}; REQUIRE(w.publish_merger("out",handle,output,published_report,err)); CHECK(w.reserved_bytes()==128*sd::mib);
        CHECK(cheap_publish(w,main,"second",handle)==errc::resource_limit); const auto old=output; REQUIRE(w.drop_graph(output,err) && w.publish_merger("out",handle,output,published_report,err)); CHECK(output.slot==old.slot && output.generation>old.generation && !w.graph_view(old,err));
      }
    }
    w.clear();
  }
  CHECK(!main.current());
}
void other_admissions(const char* const* paths,const char* forbidden,storage_backend pool,uint32_t workers,unsigned operation) {
  auto options=larch3_test::options(pool,workers); options.controller_bytes=8*sd::mib;
  const uint64_t required_mib[]{144,168,168,192,296,129}; options.aggregate_bytes=required_mib[operation]*sd::mib-1;
  memory_budget main{64*sd::mib}; error err{};
  { larch3::workspace w{main,options}; inputs input{}; REQUIRE(prepare(w,paths,input,err)); larch3::merger_handle handle{}; REQUIRE(begin(w,input.base,handle,err) && stage(w,handle,input.a,0,0,err) && stage(w,handle,input.b,1,1,err));
    larch3::object_handle output{}; larch3::resident_merger_publish_report publication{}; REQUIRE(w.publish_merger("out",handle,output,publication,err)); larch3::object_handle tree{}; REQUIRE(w.sample("tree",output,1979,12,tree,err));
    larch3::merger_stats before{},after{}; REQUIRE(w.inspect_merger(handle,before,err)); const auto history=observe(main); larch3::object_handle results[4]{sentinel,sentinel,sentinel,sentinel};
    if (!operation) { larch3::resident_validation_report report{}; CHECK(!w.validate_graphs(&output,1,report,err) && report.reserved_bytes==required_mib[operation]*sd::mib); }
    if (operation==1) { larch3::resident_sample_report report{}; CHECK(!w.sample_trees("samples",output,1979,12,1,results,report,err) && report.reserved_bytes==required_mib[operation]*sd::mib); }
    if (operation==2) { const larch3::resident_fitch_request requests[]{{tree,"assigned"}}; larch3::resident_fitch_report report{}; CHECK(!w.fitch_trees(requests,1,results,report,err) && report.reserved_bytes==required_mib[operation]*sd::mib); }
    if (operation==3) { auto result=sentinel; larch3::resident_merge_report report{}; CHECK(!w.merge_graphs("merged",&output,1,result,report,err) && equal(result,sentinel) && report.reserved_bytes==required_mib[operation]*sd::mib); }
    if (operation==4) { constexpr uint64_t roots[]{1,1,1,1}; larch3::run_handle run{777,nullptr}; CHECK(!w.begin_run("run",tree,roots,4,2,1,2718,run,err) && run.generation==777 && !run.owner); }
    if (operation==5) { memory_budget writer{sd::mib}; native_save_metrics metrics{}; CHECK(!w.save_graph(output,forbidden,writer,err,metrics) && !writer.current() && access(forbidden,F_OK)); }
    CHECK(err.code==errc::resource_limit && same(history,observe(main))); for (auto result:results) CHECK(equal(result,sentinel)); REQUIRE(w.inspect_merger(handle,after,err)); CHECK(same_native(before,after)); inventory(w,main,handle,"builder"); w.clear();
  }
  CHECK(!main.current());
}
void retained_runs(const char* const* paths,storage_backend pool,uint32_t workers,unsigned phase) {
  auto options=larch3_test::options(pool,workers); if (phase==3) options.max_node_site_work=1; memory_budget main{64*sd::mib}; error err{};
  { larch3::workspace w{main,options}; inputs input{}; larch3::object_handle tree{}; REQUIRE(prepare(w,paths,input,err) && w.sample("tree",input.base,1979,12,tree,err)); constexpr uint64_t roots[]{1,1,1,1}; larch3::run_handle run{}; REQUIRE(w.begin_run("run",tree,roots,4,2,1,2718,run,err));
    if (phase==3) CHECK(!w.advance(run,err)); else { if (phase) REQUIRE(w.advance(run,err)); if (phase==2 || phase==4) REQUIRE(w.advance(run,err)); }
    larch3::object_handle finished{}; if (phase==4) REQUIRE(w.finish("finished",run,finished,err)); const auto* view=w.search_view(run,err); REQUIRE(view && view->atlas());
    auto invalid=merger_sentinel; larch3::resident_merger_begin_report collision{}; const auto before_collision=observe(main); CHECK(!w.begin_merger("run",input.base,invalid,collision,err) && equal(invalid,merger_sentinel) && same(before_collision,observe(main)));
    larch3::run_stats before{},after{}; REQUIRE(w.inspect(run,before,err)); charge history[14]{}; const graph* projections[4]{},*outputs[4]{}; history[0]=observe(*view->atlas()->memory()); history[1]=observe(view->metrics().merge_budget);
    for (unsigned i=0;i<4;++i) { projections[i]=view->projection(i); outputs[i]=view->output(i); for (unsigned p=0;p<3;++p) history[2+i*3+p]=observe(view->graph_budget(i,p)); }
    const auto current=main.current(); larch3::merger_handle handle{}; REQUIRE(begin(w,input.base,handle,err) && stage(w,handle,input.a,0,0,err) && stage(w,handle,input.b,1,1,err));
    larch3::run_handle unchanged=run; const auto collision_history=observe(main); CHECK(!w.begin_run("builder",tree,roots,4,2,1,2718,unchanged,err) && unchanged.generation==run.generation && unchanged.owner==run.owner && same(collision_history,observe(main)));
    larch3::object_handle output{}; larch3::resident_merger_publish_report report{}; REQUIRE(w.publish_merger("out",handle,output,report,err)); inventory(w,main,handle,"builder");
    REQUIRE(w.inspect(run,after,err)); CHECK(w.search_view(run,err)==view && before.phase==after.phase && before.completed_waves==after.completed_waves && before.completed_trials==after.completed_trials && before.query_count==after.query_count && before.problem==after.problem && before.committed_publications==after.committed_publications &&
      after.reserved_bytes==before.reserved_bytes+options.merge_bytes+options.output_bytes && after.owned_bytes==before.owned_bytes+(main.current()-current)+report.status.merger.current_bytes+report.output.current_bytes && after.owned_peak_upper_bound_bytes>=after.owned_bytes);
    CHECK(same(history[0],observe(*view->atlas()->memory())) && same(history[1],observe(view->metrics().merge_budget))); for (unsigned i=0;i<4;++i) { CHECK(projections[i]==view->projection(i) && outputs[i]==view->output(i)); for (unsigned p=0;p<3;++p) CHECK(same(history[2+i*3+p],observe(view->graph_budget(i,p)))); }
    // clear retires BOTH independent owners before graph/private budgets.
    w.clear();
  }
  CHECK(!main.current());
}
void cancellation(const char* const* paths,storage_backend pool,uint32_t workers,unsigned phase) {
  auto options=larch3_test::options(pool,workers); ogi::stop_source stop{}; options.cancellation=stop.get_token(); memory_budget main{64*sd::mib}; error err{};
  { larch3::workspace w{main,options}; inputs input{}; REQUIRE(prepare(w,paths,input,err)); larch3::merger_handle handle{};
    if (!phase) { REQUIRE(stop.request_stop()); const auto history=observe(main); auto result=merger_sentinel; larch3::resident_merger_begin_report report{}; CHECK(!w.begin_merger("builder",input.base,result,report,err) && report.cancelled && equal(result,merger_sentinel) && same(history,observe(main))); }
    else {
      REQUIRE(begin(w,input.base,handle,err) && stage(w,handle,input.a,0,0,err)); if (phase==2) { REQUIRE(stage(w,handle,input.b,1,1,err)); larch3::object_handle first{}; larch3::resident_merger_publish_report report{}; REQUIRE(w.publish_merger("first",handle,first,report,err)); }
      larch3::merger_stats before{},after{}; REQUIRE(w.inspect_merger(handle,before,err) && stop.request_stop()); const auto history=observe(main); larch3::resident_merger_stage_report staged_report{};
      CHECK(!w.stage_merger(handle,input.c,edge_for(w,input.c,2,err),staged_report,err) && staged_report.cancelled && !staged_report.stage.attempted);
      auto result=sentinel; larch3::resident_merger_publish_report report{}; CHECK(!w.publish_merger("stopped",handle,result,report,err) && report.cancelled && equal(result,sentinel) && !report.reconciliation.attempted && !report.published && !report.snapshot_attempted && same(history,observe(main)));
      REQUIRE(w.inspect_merger(handle,after,err)); CHECK(same_native(before,after)); larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(handle,retired,err)); CHECK(!retired.released.current_bytes);
    }
    w.clear();
  }
  CHECK(!main.current());
}
void commands(const char* const* paths,storage_backend pool,uint32_t workers) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*sd::mib},arena{16*sd::mib},scratch{32*sd::mib}; error err{};
  { larch3::workspace w{main,options}; inputs input{}; REQUIRE(prepare(w,paths,input,err)); const auto a=edge_for(w,input.a,0,err),b=edge_for(w,input.b,1,err),c=edge_for(w,input.c,2,err); char command[768]{},tail[256]{}; larch3::command_frontend frontend{arena}; larch3::dispatch_result result{};
    snprintf(command,sizeof(command),"const prior=1; merger_begin(build,base); merger_stage(build,a,%llu); merger_publish(early,build); drop(a);",(unsigned long long)a); REQUIRE(frontend.begin(text(command),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready); REQUIRE(frontend.dispatch(w,nullptr,result,err)); CHECK(result.committed_commands==4);
    larch3::object_handle absent{}; CHECK(!w.lookup("early",absent,err) && !w.graph_view(input.a,err)); larch3::merger_handle handle{}; REQUIRE(w.lookup_merger("build",handle,err)); larch3::resident_merger_stage_report native_stage{}; REQUIRE(w.stage_merger(handle,input.b,b,native_stage,err));
    larch3::merger_stats before{},after{}; REQUIRE(w.inspect_merger(handle,before,err)); const auto replay=observe(main); REQUIRE(frontend.dispatch(w,nullptr,result,err)); CHECK(result.committed_commands==4 && same(replay,observe(main)) && !w.lookup("early",absent,err)); REQUIRE(w.inspect_merger(handle,after,err)); CHECK(same_native(before,after));
    REQUIRE(frontend.begin(text("merger_publish(early,build);"),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready); REQUIRE(frontend.dispatch(w,nullptr,result,err)); larch3::object_handle first{}; REQUIRE(w.lookup("early",first,err)); fitch_test::frozen frozen{*w.graph_view(first,err)};
    REQUIRE(frontend.begin(text("const earlier=2; merger_stage(build,c,"),err)); const auto pending_history=observe(main); CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input && !frontend.dispatch(w,nullptr,result,err) && !result.committed_commands && same(pending_history,observe(main))); const auto pending=frontend.metrics();
    snprintf(tail,sizeof(tail),"%llu); merger_publish(last,build); merger_retire(build); drop(base); drop(b); drop(c);",(unsigned long long)c); REQUIRE(frontend.append(text(tail),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready && frontend.metrics().reused_regions>pending.reused_regions && frontend.metrics().invalidated_regions>pending.invalidated_regions);
    // The dense AB oracle charges its SOURCE copy ledger (16 entries, 128B).
    REQUIRE(frontend.dispatch(w,nullptr,result,err)); CHECK(result.committed_commands==6); larch3::object_handle last{}; REQUIRE(w.lookup("last",last,err)); CHECK(frozen.unchanged(*w.graph_view(first,err)) && sd::science(*w.graph_view(first,err),rt::ab(),scratch,err) && sd::science(*w.graph_view(last,err),rt::abc(),scratch,err));
    const auto retired_replay=observe(main); REQUIRE(frontend.dispatch(w,nullptr,result,err)); CHECK(result.committed_commands==6 && same(retired_replay,observe(main)) && !w.lookup_merger("build",handle,err));
    REQUIRE(prepare(w,paths,input,err)); larch3::resident_merger_begin_report begun{}; REQUIRE(w.begin_merger("build",input.base,handle,begun,err));
    snprintf(command,sizeof(command),"merger_stage(build,b,0); merger_retire(build);"); REQUIRE(frontend.begin(text(command),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready && !frontend.dispatch(w,nullptr,result,err) && !result.committed_commands); const auto failed=observe(main); CHECK(!frontend.dispatch(w,nullptr,result,err) && same(failed,observe(main))); REQUIRE(w.inspect_merger(handle,after,err)); CHECK(after.phase==larch3::merger_phase::ready);
    REQUIRE(w.stage_merger(handle,input.a,a,native_stage,err) && w.stage_merger(handle,input.b,b,native_stage,err)); REQUIRE(frontend.begin(text("merger_publish(written,build); merger_retire(build);"),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    FILE* full=fopen("/dev/full","w"); REQUIRE(full); CHECK(!setvbuf(full,nullptr,_IONBF,0)); CHECK(!frontend.dispatch(w,full,result,err) && result.committed_commands==1 && err.code==errc::io); CHECK(!fclose(full));
    larch3::object_handle written{}; REQUIRE(w.lookup("written",written,err) && w.inspect_merger(handle,after,err)); CHECK(after.phase==larch3::merger_phase::ready); larch3::resident_merger_retire_report retired{}; REQUIRE(w.drop_graph(written,err) && w.retire_merger(handle,retired,err)); const auto output_replay=observe(main);
    CHECK(!frontend.dispatch(w,nullptr,result,err) && result.committed_commands==1 && same(output_replay,observe(main)) && !w.lookup("written",written,err)); w.clear();
  }
  CHECK(!main.current() && !arena.current() && !scratch.current());
}
} // namespace
int main() {
  char directory[]="/tmp/ogi-retained-merger-XXXXXX"; if (!mkdtemp(directory)) { perror("mkdtemp"); return 1; }
  char names[5][512]{},saved[512]{},forbidden[512]{}; const char* paths[5]{};
  for (unsigned i=0;i<5;++i) { snprintf(names[i],sizeof(names[i]),"%s/input%u.pb",directory,i); paths[i]=names[i]; memory_budget memory{32*sd::mib}; graph graph{}; error err{};
    auto literal=i==0 ? sd::base() : i==1 || i==4 ? sf::first() : i==2 ? sf::second() : rt::third(); if (i==4) literal.state[6][0]=2;
    if (!sd::tiny::emit(literal,graph,{.memory=&memory},err) || !save_native(graph,paths[i],memory,err)) return 1; }
  snprintf(saved,sizeof(saved),"%s/saved.pb",directory); snprintf(forbidden,sizeof(forbidden),"%s/forbidden.pb",directory); constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra}; constexpr uint32_t workers[]{1,4};
  for (auto pool:pools) for (auto count:workers) {
    scientific(paths,saved,pool,count); names_handles_and_slots(paths,pool,count); for (unsigned mode=0;mode<4;++mode) { failure_paths(paths,pool,count,mode); exact_limits(paths,pool,count,mode); }
    for (unsigned operation=0;operation<6;++operation) other_admissions(paths,forbidden,pool,count,operation); for (unsigned phase=0;phase<5;++phase) retained_runs(paths,pool,count,phase); for (unsigned phase=0;phase<3;++phase) cancellation(paths,pool,count,phase); commands(paths,pool,count);
  }
  for (auto path:paths) CHECK(!unlink(path)); CHECK(!rmdir(directory)); if (!failures) puts("resident retained merger waiting/backfill/lifecycle/quota/run/once-only tests passed"); return failures ? 1 : 0;
}
