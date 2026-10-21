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
void check(bool value,int line) { if (!value) { fprintf(stderr,"resident prepared merger assertion at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
constexpr larch3::object_handle sentinel{99,777,nullptr};
bool equal(larch3::object_handle a,larch3::object_handle b) { return a.slot==b.slot && a.generation==b.generation && a.owner==b.owner; }
bool same(larch3::resident_merge_budget a,larch3::resident_merge_budget b) { return a.limit_bytes==b.limit_bytes && a.current_bytes==b.current_bytes && a.peak_bytes==b.peak_bytes && a.scratch_peak_bytes==b.scratch_peak_bytes && a.allocations==b.allocations && a.tracked_copy_bytes==b.tracked_copy_bytes; }
bool same(retained_subdag_state a,retained_subdag_state b) { return a.intent_count==b.intent_count && a.matched_intents==b.matched_intents && a.reconciled_prefix_nodes==b.reconciled_prefix_nodes && a.dirty==b.dirty; }
bool same_native(const larch3::merger_stats& a,const larch3::merger_stats& b) { return a.handle.generation==b.handle.generation && a.handle.owner==b.handle.owner && a.phase==b.phase && same(a.retained,b.retained) && a.nodes==b.nodes && a.edges==b.edges && same(a.merger,b.merger) && a.problem==b.problem && a.problem_offset==b.problem_offset; }
struct charge { uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{}; };
charge observe(const memory_budget& m) { return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()}; }
charge observe(anchored_budget_observation m) { return {m.current,m.peak,m.allocations,m.copies,0,m.scratch_peak}; }
bool same(charge a,charge b) { return a.current==b.current && a.peak==b.peak && a.allocations==b.allocations && a.copies==b.copies && a.scratch==b.scratch && a.scratch_peak==b.scratch_peak; }
byte_view text(const char* value) { return {reinterpret_cast<const uint8_t*>(value),strlen(value)}; }
bool source_unchanged(const graph& graph,const fitch_test::frozen& before) {
  bool same=fitch_test::frozen::size(graph)==before.count; if (same) before.transfer(graph,nullptr,same);
  return same && !memcmp(&graph.metrics,&before.metrics,sizeof(graph.metrics)) && !memcmp(&graph.genome_storage.metrics(),&before.genomes,sizeof(before.genomes));
}
struct inputs { larch3::object_handle base{},a{},b{},c{}; };
bool prepare(larch3::workspace& w,const char* const* paths,inputs& input,error& err) { return w.load("base",paths[0],input.base,err) && w.load("a",paths[1],input.a,err) && w.load("b",paths[2],input.b,err) && w.load("c",paths[3],input.c,err); }
uint64_t edge_for(larch3::workspace& w,larch3::object_handle source,unsigned kind,error& err) {
  const auto* graph=w.graph_view(source,err); if (!graph) return sd::none;
  for (uint64_t e=0;e<graph->edges.size();++e) { const auto& edge=graph->edges[e]; const auto n=edge.child;
    if (kind==0 && fitch_test::base(*graph,n,1)==0 && fitch_test::base(*graph,n,2)==0 && fitch_test::base(*graph,n,3)==3) return e;
    if (kind==1 && fitch_test::base(*graph,n,1)==0 && fitch_test::base(*graph,n,2)==1 && fitch_test::base(*graph,n,3)==0) return e;
    if (kind==2 && fitch_test::base(*graph,n,1)==3 && fitch_test::base(*graph,n,2)==1 && fitch_test::base(*graph,edge.parent,1)==2) return e;
  } return sd::none;
}
bool begin(larch3::workspace& w,larch3::object_handle base,larch3::merger_handle& handle,error& err) { larch3::resident_merger_begin_report report{}; return w.begin_merger("builder",base,handle,report,err); }
bool stage(larch3::workspace& w,larch3::merger_handle handle,larch3::object_handle donor,unsigned kind,error& err) {
  const auto edge=edge_for(w,donor,kind,err); const auto* source=w.graph_view(donor,err); if (edge==sd::none || !source) return false;
  fitch_test::frozen frozen{*source}; larch3::resident_merger_stage_report report{}; const auto result=w.stage_merger(handle,donor,edge,report,err);
  CHECK(source_unchanged(*source,frozen)); if (result) CHECK(report.stage.attempted && report.stage.local_staged && report.stage.retained && report.stage.selection.source_validated && report.stage.selection.selection_complete && !report.stage.work.context_attachments); return result;
}
void inventory(larch3::workspace& w,memory_budget& main,larch3::merger_handle handle) {
  error err{}; larch3::workspace_snapshot all{}; larch3::merger_stats status{}; const auto history=observe(main); REQUIRE(w.list_objects(all,err) && w.inspect_merger(handle,status,err));
  CHECK(all.has_merger && !strcmp(all.merger.name,"builder") && same_native(all.merger.status,status) && all.graph_count==w.object_count() &&
    all.owned_bytes==all.main_owned_bytes+all.private_owned_bytes+all.run_owned_bytes+status.merger.current_bytes &&
    all.reserved_bytes==all.main_reserved_bytes+all.private_reserved_bytes+all.run_reserved_bytes+status.merger.limit_bytes &&
    all.owned_bytes==status.owned_bytes && all.reserved_bytes==status.reserved_bytes && all.owned_bytes==w.owned_bytes() && all.reserved_bytes==w.reserved_bytes() &&
    status.owned_peak_upper_bound_bytes>=status.owned_bytes && same(history,observe(main)));
}
void published(larch3::workspace& w,larch3::object_handle result,const larch3::resident_merger_prepared_publish_report& report,bool hit,uint64_t nodes,uint64_t edges,uint64_t mutations,uint64_t attachments) {
  error err{}; const auto* graph=w.graph_view(result,err); REQUIRE(graph); const auto& common=report.common; const auto& plan=report.plan;
  CHECK(common.published && common.snapshot_attempted && common.snapshot_complete && common.validated && !common.cancelled && equal(common.result,result) && common.status.phase==larch3::merger_phase::ready && !common.status.retained.dirty &&
    common.reconciliation.ready && !common.reconciliation.waiting && common.reconciliation.work.context_attachments==attachments && common.output_nodes==nodes && common.output_edges==edges && common.output_mutations==mutations && common.output_alleles==mutations &&
    common.validation.nodes_checked==nodes && common.validation.edges_checked==edges && common.output.current_bytes==graph->memory->current() && common.merge.graphs_added==1 && common.merge.add_calls==1 && common.merge.source_nodes==11 && common.merge.source_edges==12);
  CHECK(plan.attempted && plan.hit==hit && plan.built==!hit && plan.valid && plan.source_nodes==nodes && plan.source_edges==edges && plan.active_edges==edges && plan.mutations==mutations && plan.plan_bytes>=nodes*8+edges*32 && plan.plan_bytes<common.status.merger.current_bytes &&
    plan.mutation_write_edges==edges && plan.transfer_calls==1 && plan.transfer_roots==nodes && plan.problem==errc::none && plan.total_ns<=common.snapshot_ns && plan.prepare_ns<=plan.total_ns && plan.transfer_plan_ns<=plan.transfer_ns && plan.seed_check_ns<=plan.finalize_ns);
  if (hit) CHECK(!plan.key_ns && !plan.order_ns && !plan.clade_ns && !plan.edge_sort_ns && !plan.mutation_count_ns && !plan.clade_assignments && !plan.sort_calls && !plan.mutation_count_edges);
  else CHECK(plan.clade_assignments==edges && plan.mutation_count_edges==edges);
}
errc cheap_publish(larch3::workspace& w,memory_budget& main,const char* name,larch3::merger_handle handle) {
  error err{}; larch3::merger_stats before{},after{}; if (!w.inspect_merger(handle,before,err)) { check(false,__LINE__); return err.code; }
  const auto history=observe(main); const auto owned=w.owned_bytes(),reserved=w.reserved_bytes(); auto result=sentinel; larch3::resident_merger_prepared_publish_report report{};
  CHECK(!w.publish_merger_prepared(name,handle,result,report,err) && equal(result,sentinel) && !report.common.published && !report.common.snapshot_attempted && !report.common.reconciliation.attempted && !report.plan.attempted && !report.plan.valid && !report.plan.plan_bytes && !report.common.output.current_bytes && same(history,observe(main)) && w.owned_bytes()==owned && w.reserved_bytes()==reserved);
  const auto problem=err.code; if (!w.inspect_merger(handle,after,err)) { check(false,__LINE__); return err.code; } CHECK(same_native(before,after)); return problem;
}
void scientific(const char* const* paths,const char* saved,storage_backend pool,uint32_t workers) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*sd::mib},scratch{32*sd::mib}; error err{};
  { larch3::workspace w{main,options}; inputs input{}; REQUIRE(prepare(w,paths,input,err)); larch3::merger_handle handle{}; REQUIRE(begin(w,input.base,handle,err) && w.drop_graph(input.base,err) && stage(w,handle,input.a,0,err) && w.drop_graph(input.a,err));
    larch3::merger_stats before{},after{}; REQUIRE(w.inspect_merger(handle,before,err)); const auto waiting_history=observe(main); const auto reserved=w.reserved_bytes(); larch3::resident_merger_prepared_publish_report waiting{};
    waiting.common.result=sentinel; REQUIRE(w.publish_merger_prepared("first",handle,waiting.common.result,waiting,err));
    CHECK(equal(waiting.common.result,sentinel) && !waiting.common.published && !waiting.common.snapshot_attempted && waiting.common.reconciliation.waiting && !waiting.common.reconciliation.ready && !waiting.plan.attempted && !waiting.plan.valid && !waiting.plan.plan_bytes && !waiting.common.output.current_bytes && same(waiting_history,observe(main)) && w.reserved_bytes()==reserved);
    larch3::object_handle absent{}; CHECK(!w.lookup("first",absent,err)); REQUIRE(w.inspect_merger(handle,after,err)); CHECK(same(before.retained,after.retained) && same(before.merger,after.merger));
    REQUIRE(stage(w,handle,input.b,1,err) && w.drop_graph(input.b,err) && w.inspect_merger(handle,before,err)); auto first=sentinel; larch3::resident_merger_prepared_publish_report first_report{};
    REQUIRE(w.publish_merger_prepared("first",handle,first,first_report,err)); published(w,first,first_report,false,15,23,23,2);
    CHECK(first_report.common.status.merger.current_bytes>=before.merger.current_bytes+first_report.plan.plan_bytes && w.reserved_bytes()==reserved+options.output_bytes && sd::science(*w.graph_view(first,err),rt::ab(),scratch,err)); fitch_test::frozen frozen{*w.graph_view(first,err)};
    // Uncached publication stays independent and does not replace the owner's plan.
    larch3::object_handle ordinary{}; larch3::resident_merger_publish_report old{}; REQUIRE(w.inspect_merger(handle,before,err) && w.publish_merger("ordinary",handle,ordinary,old,err));
    CHECK(old.published && old.validated && same(before.merger,old.status.merger) && frozen.unchanged(*w.graph_view(first,err)) && sd::science(*w.graph_view(ordinary,err),rt::ab(),scratch,err)); REQUIRE(w.drop_graph(ordinary,err));
    larch3::object_handle twin{}; larch3::resident_merger_prepared_publish_report hit{}; REQUIRE(w.publish_merger_prepared("twin",handle,twin,hit,err)); published(w,twin,hit,true,15,23,23,0);
    CHECK(hit.plan.plan_bytes==first_report.plan.plan_bytes && same(before.merger,hit.common.status.merger) && w.graph_view(twin,err)->memory!=w.graph_view(first,err)->memory && frozen.unchanged(*w.graph_view(first,err)) && sd::science(*w.graph_view(twin,err),rt::ab(),scratch,err)); REQUIRE(w.drop_graph(twin,err));
    REQUIRE(stage(w,handle,input.c,2,err) && w.drop_graph(input.c,err)); larch3::object_handle last{}; larch3::resident_merger_prepared_publish_report grown{};
    REQUIRE(w.publish_merger_prepared("last",handle,last,grown,err)); published(w,last,grown,false,17,32,38,4); CHECK(grown.plan.invalidated && frozen.unchanged(*w.graph_view(first,err)) && sd::science(*w.graph_view(last,err),rt::abc(),scratch,err)); fitch_test::frozen last_frozen{*w.graph_view(last,err)};
    for (unsigned lowering=0;lowering<2;++lowering) {
      larch3::object_handle donor{}; REQUIRE(w.load("repeat",paths[lowering ? 4 : 1],donor,err) && stage(w,handle,donor,0,err) && w.drop_graph(donor,err)); larch3::object_handle fresh{}; larch3::resident_merger_prepared_publish_report reused{};
      REQUIRE(w.publish_merger_prepared("fresh",handle,fresh,reused,err)); published(w,fresh,reused,true,17,32,38,2);
      CHECK(reused.plan.plan_bytes==grown.plan.plan_bytes && !reused.plan.invalidated && frozen.unchanged(*w.graph_view(first,err)) && last_frozen.unchanged(*w.graph_view(last,err)) && sd::science(*w.graph_view(fresh,err),rt::abc(lowering ? -3.5f : 19),scratch,err)); REQUIRE(w.drop_graph(fresh,err));
    }
    inventory(w,main,handle); larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(handle,retired,err)); CHECK(retired.status.merger.current_bytes>=grown.plan.plan_bytes && !retired.released.current_bytes && retired.released.peak_bytes==retired.status.merger.peak_bytes);
    // Dense scientific validation charges its source copy ledger: freeze first.
    CHECK(frozen.unchanged(*w.graph_view(first,err)) && last_frozen.unchanged(*w.graph_view(last,err)) && sd::science(*w.graph_view(first,err),rt::ab(),scratch,err) && sd::science(*w.graph_view(last,err),rt::abc(),scratch,err));
    const larch3::object_handle requests[]{first,last}; larch3::resident_validation_report validation{}; REQUIRE(w.validate_graphs(requests,2,validation,err)); larch3::object_handle sample{};
    REQUIRE(w.sample("sample",last,1979,12,sample,err)); CHECK(larch3_test::independent_sample(*w.graph_view(last,err),*w.graph_view(sample,err),1979,12)); REQUIRE(w.drop_graph(sample,err));
    if (pool==storage_backend::chain && workers==1) { memory_budget writer{128*1024},reload{32*sd::mib}; input_source source{}; graph loaded{}; native_save_metrics metrics{};
      REQUIRE(w.save_graph(last,saved,writer,err,metrics) && source.open(saved,{},reload,err) && load_native(source.view(),{.memory=&reload},loaded,err) && finalize_graph(loaded,{.memory=&reload},err)); CHECK(sd::science(loaded,rt::abc(),scratch,err)); CHECK(!unlink(saved)); }
    w.clear();
  } CHECK(!main.current() && !scratch.current());
}
void quotas(const char* const* paths,storage_backend pool,uint32_t workers,bool enough) {
  auto options=larch3_test::options(pool,workers); options.controller_bytes=0; options.aggregate_bytes=128*sd::mib-!enough; memory_budget main{64*sd::mib}; error err{};
  { larch3::workspace w{main,options}; inputs input{}; REQUIRE(prepare(w,paths,input,err)); larch3::merger_handle handle{}; REQUIRE(begin(w,input.base,handle,err) && stage(w,handle,input.a,0,err));
    CHECK(w.reserved_bytes()==96*sd::mib); if (!enough) { CHECK(cheap_publish(w,main,"first",handle)==errc::resource_limit); }
    else { auto result=sentinel; larch3::resident_merger_prepared_publish_report waiting{}; REQUIRE(w.publish_merger_prepared("first",handle,result,waiting,err)); CHECK(waiting.common.reconciliation.waiting && !waiting.plan.attempted && equal(result,sentinel) && w.reserved_bytes()==96*sd::mib);
      REQUIRE(stage(w,handle,input.b,1,err)); larch3::resident_merger_prepared_publish_report first{}; REQUIRE(w.publish_merger_prepared("first",handle,result,first,err)); published(w,result,first,false,15,23,23,2); CHECK(w.reserved_bytes()==128*sd::mib); inventory(w,main,handle);
      REQUIRE(stage(w,handle,input.a,0,err)); CHECK(cheap_publish(w,main,"second",handle)==errc::resource_limit); const auto old=result; REQUIRE(w.drop_graph(old,err)); larch3::resident_merger_prepared_publish_report hit{};
      REQUIRE(w.publish_merger_prepared("first",handle,result,hit,err)); published(w,result,hit,true,15,23,23,1); CHECK(result.slot==old.slot && result.generation>old.generation && !w.graph_view(old,err) && hit.plan.plan_bytes==first.plan.plan_bytes && w.reserved_bytes()==128*sd::mib);
    } w.clear();
  } CHECK(!main.current());
}
void output_failure(const char* const* paths,storage_backend pool,uint32_t workers) {
  auto options=larch3_test::options(pool,workers); options.output_bytes=1; memory_budget main{64*sd::mib}; error err{};
  { larch3::workspace w{main,options}; inputs input{}; REQUIRE(prepare(w,paths,input,err)); larch3::merger_handle handle{}; REQUIRE(begin(w,input.base,handle,err) && stage(w,handle,input.a,0,err) && stage(w,handle,input.b,1,err));
    const auto current=main.current(),reserved=w.reserved_bytes(); uint64_t payload{};
    for (unsigned attempt=0;attempt<3;++attempt) { if (attempt==2) REQUIRE(stage(w,handle,input.c,2,err)); auto result=sentinel; larch3::resident_merger_prepared_publish_report report{};
      CHECK(!w.publish_merger_prepared("short",handle,result,report,err) && err.code==errc::resource_limit && equal(result,sentinel) && !report.common.published && report.common.reconciliation.ready && report.common.snapshot_attempted && !report.common.snapshot_complete && !report.common.validated && !report.common.output.current_bytes && report.common.status.phase==larch3::merger_phase::ready && report.plan.attempted && report.plan.valid && report.plan.hit==(attempt==1) && report.plan.built==(attempt!=1) && report.plan.invalidated==(attempt==2) && report.plan.problem==errc::resource_limit && main.current()==current && w.reserved_bytes()==reserved);
      if (attempt==1) CHECK(report.plan.plan_bytes==payload); payload=report.plan.plan_bytes; CHECK(payload && report.common.status.merger.current_bytes>=payload); larch3::object_handle absent{}; CHECK(!w.lookup("short",absent,err));
    } inventory(w,main,handle); larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(handle,retired,err)); CHECK(!retired.released.current_bytes); w.clear();
  } CHECK(!main.current());
}
void cheap_guards(const char* const* paths,storage_backend pool,uint32_t workers) {
  auto options=larch3_test::options(pool,workers); ogi::stop_source stop{}; options.cancellation=stop.get_token(); memory_budget main{64*sd::mib},scratch{32*sd::mib}; error err{};
  { larch3::workspace w{main,options}; inputs input{}; REQUIRE(prepare(w,paths,input,err)); larch3::merger_handle handle{}; REQUIRE(begin(w,input.base,handle,err) && stage(w,handle,input.a,0,err) && stage(w,handle,input.b,1,err));
    larch3::object_handle first{}; larch3::resident_merger_prepared_publish_report built{}; REQUIRE(w.publish_merger_prepared("first",handle,first,built,err)); fitch_test::frozen frozen{*w.graph_view(first,err)};
    const char* bad_names[]{nullptr,"","bad-name","base","builder"}; for (auto name:bad_names) cheap_publish(w,main,name,handle);
    const larch3::merger_handle bad_handles[]{{},{handle.generation,nullptr},{handle.generation+1,&w}}; for (auto bad:bad_handles) { const auto history=observe(main); auto result=sentinel; larch3::resident_merger_prepared_publish_report report{}; CHECK(!w.publish_merger_prepared("invalid",bad,result,report,err) && equal(result,sentinel) && !report.plan.attempted && !report.common.reconciliation.attempted && same(history,observe(main))); }
    larch3::object_handle filler{}; while (w.object_count()<16) { char name[32]{}; snprintf(name,sizeof(name),"fill_%llu",(unsigned long long)w.object_count()); REQUIRE(w.load(name,paths[0],filler,err)); } cheap_publish(w,main,"full",handle); REQUIRE(w.drop_graph(filler,err));
    REQUIRE(stage(w,handle,input.a,0,err)); larch3::merger_stats before{},after{}; REQUIRE(w.inspect_merger(handle,before,err) && stop.request_stop()); const auto history=observe(main); auto result=sentinel; larch3::resident_merger_prepared_publish_report stopped{};
    CHECK(!w.publish_merger_prepared("stopped",handle,result,stopped,err) && stopped.common.cancelled && equal(result,sentinel) && !stopped.common.reconciliation.attempted && !stopped.plan.attempted && same(history,observe(main))); REQUIRE(w.inspect_merger(handle,after,err)); CHECK(same_native(before,after));
    larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(handle,retired,err)); CHECK(!retired.released.current_bytes && frozen.unchanged(*w.graph_view(first,err)) && sd::science(*w.graph_view(first,err),rt::ab(),scratch,err));
    auto stale_result=sentinel; larch3::resident_merger_prepared_publish_report stale{}; CHECK(!w.publish_merger_prepared("stale",handle,stale_result,stale,err) && equal(stale_result,sentinel) && !stale.plan.attempted); w.clear();
  } CHECK(!main.current() && !scratch.current());
}
void poisoned(const char* const* paths,storage_backend pool,uint32_t workers) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*sd::mib},scratch{32*sd::mib}; error err{};
  { larch3::workspace w{main,options}; inputs input{}; REQUIRE(prepare(w,paths,input,err)); larch3::merger_handle handle{}; REQUIRE(begin(w,input.base,handle,err) && stage(w,handle,input.a,0,err) && stage(w,handle,input.b,1,err));
    larch3::object_handle first{},bad{}; larch3::resident_merger_prepared_publish_report built{}; REQUIRE(w.publish_merger_prepared("first",handle,first,built,err) && w.load("bad",paths[5],bad,err)); fitch_test::frozen frozen{*w.graph_view(first,err)};
    larch3::resident_merger_stage_report failed{}; CHECK(!w.stage_merger(handle,bad,edge_for(w,bad,0,err),failed,err) && failed.stage.attempted && failed.status.phase==larch3::merger_phase::failed && failed.status.merger.current_bytes>=built.plan.plan_bytes);
    cheap_publish(w,main,"failed",handle); inventory(w,main,handle); larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(handle,retired,err)); CHECK(!retired.released.current_bytes && frozen.unchanged(*w.graph_view(first,err)) && sd::science(*w.graph_view(first,err),rt::ab(),scratch,err)); const auto old=handle;
    REQUIRE(begin(w,input.base,handle,err)); CHECK(handle.generation>old.generation); auto result=sentinel; larch3::resident_merger_prepared_publish_report stale{}; CHECK(!w.publish_merger_prepared("stale",old,result,stale,err) && equal(result,sentinel) && !stale.plan.attempted); w.clear();
  } CHECK(!main.current() && !scratch.current());
}
void held_run(const char* const* paths,storage_backend pool,uint32_t workers,bool finalized) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*sd::mib}; error err{};
  { larch3::workspace w{main,options}; inputs input{}; larch3::object_handle tree{}; REQUIRE(prepare(w,paths,input,err) && w.sample("tree",input.base,1979,12,tree,err)); constexpr uint64_t roots[]{1,1,1,1}; larch3::run_handle run{}; REQUIRE(w.begin_run("run",tree,roots,4,2,1,2718,run,err));
    if (finalized) { larch3::object_handle finished{}; REQUIRE(w.advance(run,err) && w.advance(run,err) && w.finish("finished",run,finished,err)); } const auto* view=w.search_view(run,err); REQUIRE(view && view->atlas());
    larch3::run_stats before{},after{}; REQUIRE(w.inspect(run,before,err)); charge history[14]{}; const graph* projections[4]{},*outputs[4]{}; history[0]=observe(*view->atlas()->memory()); history[1]=observe(view->metrics().merge_budget);
    for (unsigned i=0;i<4;++i) { projections[i]=view->projection(i); outputs[i]=view->output(i); for (unsigned p=0;p<3;++p) history[2+i*3+p]=observe(view->graph_budget(i,p)); }
    const auto current=main.current(); larch3::merger_handle handle{}; REQUIRE(begin(w,input.base,handle,err) && stage(w,handle,input.a,0,err) && stage(w,handle,input.b,1,err)); larch3::object_handle first{},last{}; larch3::resident_merger_prepared_publish_report built{},hit{};
    REQUIRE(w.publish_merger_prepared("first",handle,first,built,err) && w.publish_merger_prepared("last",handle,last,hit,err)); published(w,first,built,false,15,23,23,2); published(w,last,hit,true,15,23,23,0); inventory(w,main,handle);
    REQUIRE(w.inspect(run,after,err)); CHECK(w.search_view(run,err)==view && before.phase==after.phase && before.completed_waves==after.completed_waves && before.completed_trials==after.completed_trials && before.query_count==after.query_count && before.problem==after.problem && before.committed_publications==after.committed_publications &&
      after.reserved_bytes==before.reserved_bytes+options.merge_bytes+2*options.output_bytes && after.owned_bytes==before.owned_bytes+(main.current()-current)+hit.common.status.merger.current_bytes+built.common.output.current_bytes+hit.common.output.current_bytes && after.owned_peak_upper_bound_bytes>=after.owned_bytes);
    CHECK(same(history[0],observe(*view->atlas()->memory())) && same(history[1],observe(view->metrics().merge_budget))); for (unsigned i=0;i<4;++i) { CHECK(projections[i]==view->projection(i) && outputs[i]==view->output(i)); for (unsigned p=0;p<3;++p) CHECK(same(history[2+i*3+p],observe(view->graph_budget(i,p)))); } w.clear();
  } CHECK(!main.current());
}
void commands(const char* const* paths,storage_backend pool,uint32_t workers) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*sd::mib},arena{16*sd::mib},scratch{32*sd::mib}; error err{};
  { larch3::workspace w{main,options}; inputs input{}; REQUIRE(prepare(w,paths,input,err)); const auto a=edge_for(w,input.a,0,err),b=edge_for(w,input.b,1,err),c=edge_for(w,input.c,2,err); char command[768]{},tail[256]{}; larch3::command_frontend frontend{arena}; larch3::dispatch_result result{};
    snprintf(command,sizeof(command),"const prior=1; merger_begin(builder,base); merger_stage(builder,a,%llu); merger_publish_prepared(early,builder); drop(a);",(unsigned long long)a); REQUIRE(frontend.begin(text(command),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready); REQUIRE(frontend.dispatch(w,nullptr,result,err)); CHECK(result.committed_commands==4);
    larch3::object_handle absent{}; larch3::merger_handle handle{}; REQUIRE(w.lookup_merger("builder",handle,err)); CHECK(!w.lookup("early",absent,err)); larch3::resident_merger_stage_report native_stage{}; REQUIRE(w.stage_merger(handle,input.b,b,native_stage,err)); larch3::merger_stats before{},after{}; REQUIRE(w.inspect_merger(handle,before,err)); const auto replay=observe(main);
    REQUIRE(frontend.dispatch(w,nullptr,result,err)); CHECK(result.committed_commands==4 && same(replay,observe(main)) && !w.lookup("early",absent,err)); REQUIRE(w.inspect_merger(handle,after,err)); CHECK(same_native(before,after));
    REQUIRE(frontend.begin(text("const earlier=2; merger_publish_prepared(early,builder);"),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready); REQUIRE(frontend.dispatch(w,nullptr,result,err)); larch3::object_handle first{}; REQUIRE(w.lookup("early",first,err)); fitch_test::frozen frozen{*w.graph_view(first,err)};
    REQUIRE(frontend.begin(text("const predecessor=3; merger_stage(builder,c,"),err)); const auto history=observe(main); CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input && !frontend.dispatch(w,nullptr,result,err) && !result.committed_commands && same(history,observe(main))); const auto pending=frontend.metrics();
    snprintf(tail,sizeof(tail),"%llu); merger_publish_prepared(last,builder); merger_retire(builder); drop(base); drop(b); drop(c);",(unsigned long long)c); REQUIRE(frontend.append(text(tail),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready && frontend.metrics().reused_regions>pending.reused_regions && frontend.metrics().invalidated_regions>pending.invalidated_regions);
    REQUIRE(frontend.dispatch(w,nullptr,result,err)); CHECK(result.committed_commands==6); larch3::object_handle last{}; REQUIRE(w.lookup("last",last,err));
    // Check exclusive-output history BEFORE the intentionally materializing oracle.
    CHECK(frozen.unchanged(*w.graph_view(first,err)) && sd::science(*w.graph_view(first,err),rt::ab(),scratch,err) && sd::science(*w.graph_view(last,err),rt::abc(),scratch,err)); const auto completed=observe(main); REQUIRE(frontend.dispatch(w,nullptr,result,err)); CHECK(result.committed_commands==6 && same(completed,observe(main)));
    w.clear(); REQUIRE(prepare(w,paths,input,err) && begin(w,input.base,handle,err)); REQUIRE(frontend.begin(text("merger_publish_prepared(written,builder); merger_retire(builder);"),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    FILE* full=fopen("/dev/full","w"); REQUIRE(full); CHECK(!setvbuf(full,nullptr,_IONBF,0)); CHECK(!frontend.dispatch(w,full,result,err) && result.committed_commands==1 && err.code==errc::io); CHECK(!fclose(full)); larch3::object_handle written{}; REQUIRE(w.lookup("written",written,err) && w.inspect_merger(handle,after,err)); CHECK(after.phase==larch3::merger_phase::ready);
    larch3::resident_merger_retire_report retired{}; REQUIRE(w.drop_graph(written,err) && w.retire_merger(handle,retired,err)); const auto failed_replay=observe(main); CHECK(!frontend.dispatch(w,nullptr,result,err) && result.committed_commands==1 && same(failed_replay,observe(main)) && !w.lookup("written",written,err)); w.clear();
  } CHECK(!main.current() && !arena.current() && !scratch.current());
}
} // namespace
int main() {
  char directory[]="/tmp/ogi-prepared-merger-XXXXXX"; if (!mkdtemp(directory)) { perror("mkdtemp"); return 1; }
  char names[6][512]{},saved[512]{}; const char* paths[6]{};
  for (unsigned i=0;i<6;++i) { snprintf(names[i],sizeof(names[i]),"%s/input%u.pb",directory,i); paths[i]=names[i]; memory_budget memory{32*sd::mib}; graph graph{}; error err{};
    auto literal=i==0 ? sd::base() : i==1 || i>=4 ? sf::first() : i==2 ? sf::second() : rt::third(); if (i==4) literal.arcs[8].weight=-3.5f; if (i==5) literal.state[6][0]=2;
    if (!sd::tiny::emit(literal,graph,{.memory=&memory},err) || !save_native(graph,paths[i],memory,err)) return 1;
  } snprintf(saved,sizeof(saved),"%s/saved.pb",directory); constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra}; constexpr uint32_t workers[]{1,4};
  for (auto pool:pools) for (auto count:workers) {
    scientific(paths,saved,pool,count); quotas(paths,pool,count,false); quotas(paths,pool,count,true); output_failure(paths,pool,count); poisoned(paths,pool,count);
    // Old worker tests retain the exhaustive slot/run/stop matrix. These are
    // only useful cache-specific crossings, not another full Cartesian replay.
    if (pool==storage_backend::chain && count==1) cheap_guards(paths,pool,count);
    if ((pool==storage_backend::chain && count==1) || (pool==storage_backend::cdra && count==4)) { held_run(paths,pool,count,false); held_run(paths,pool,count,true); commands(paths,pool,count); }
  }
  for (auto path:paths) CHECK(!unlink(path)); CHECK(!rmdir(directory)); if (!failures) puts("resident prepared merger cache/science/lifecycle/budget/replay tests passed"); return failures ? 1 : 0;
}
