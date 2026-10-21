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
void check(bool value,int line) { if (!value) { fprintf(stderr,"resident merger add assertion at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
constexpr larch3::object_handle sentinel{99,777,nullptr};
bool equal(larch3::object_handle a,larch3::object_handle b) { return a.slot==b.slot && a.generation==b.generation && a.owner==b.owner; }
bool same(larch3::resident_merge_budget a,larch3::resident_merge_budget b) { return a.limit_bytes==b.limit_bytes && a.current_bytes==b.current_bytes && a.peak_bytes==b.peak_bytes && a.scratch_peak_bytes==b.scratch_peak_bytes && a.allocations==b.allocations && a.tracked_copy_bytes==b.tracked_copy_bytes; }
bool same(retained_subdag_state a,retained_subdag_state b) { return a.intent_count==b.intent_count && a.matched_intents==b.matched_intents && a.reconciled_prefix_nodes==b.reconciled_prefix_nodes && a.dirty==b.dirty; }
bool same_native(const larch3::merger_stats& a,const larch3::merger_stats& b) { return a.handle.generation==b.handle.generation && a.handle.owner==b.handle.owner && a.phase==b.phase && a.nodes==b.nodes && a.edges==b.edges && same(a.retained,b.retained) && same(a.merger,b.merger) && a.problem==b.problem && a.problem_offset==b.problem_offset; }
struct charge { uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{}; };
charge observe(const memory_budget& m) { return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()}; }
charge observe(anchored_budget_observation m) { return {m.current,m.peak,m.allocations,m.copies,0,m.scratch_peak}; }
bool same(charge a,charge b) { return a.current==b.current && a.peak==b.peak && a.allocations==b.allocations && a.copies==b.copies && a.scratch==b.scratch && a.scratch_peak==b.scratch_peak; }
byte_view text(const char* value) { return {reinterpret_cast<const uint8_t*>(value),strlen(value)}; }
// Literal complete-C union: do NOT reuse selected-C's three wrong weights.
sd::model whole(float p2=-0.0f) { auto out=rt::abc(); out.arcs[3].weight=11; out.arcs[5].weight=14; out.arcs[28].weight=-3.5f; out.arcs[29].weight=p2; return out; }
bool payload(const graph& source,const fitch_test::frozen& frozen) { bool same=fitch_test::frozen::size(source)==frozen.count; if (same) frozen.transfer(source,nullptr,same); return same && !memcmp(&source.metrics,&frozen.metrics,sizeof(source.metrics)) && !memcmp(&source.genome_storage.metrics(),&frozen.genomes,sizeof(frozen.genomes)); }
struct inputs { larch3::object_handle base{},a{},b{},c{}; };
bool prepare(larch3::workspace& w,const char* const* paths,inputs& in,error& err) { return w.load("base",paths[0],in.base,err) && w.load("a",paths[1],in.a,err) && w.load("b",paths[2],in.b,err) && w.load("c",paths[3],in.c,err); }
uint64_t selected(larch3::workspace& w,larch3::object_handle source,bool first,error& err) { const auto* g=w.graph_view(source,err); if (!g) return sd::none;
  for (uint64_t e=0;e<g->edges.size();++e) { const auto child=g->edges[e].child; if (fitch_test::base(*g,child,1)==0 && fitch_test::base(*g,child,2)==(first ? 0 : 1) && fitch_test::base(*g,child,3)==(first ? 3 : 0)) return e; } return sd::none; }
bool begin(larch3::workspace& w,larch3::object_handle base,larch3::merger_handle& handle,error& err) { larch3::resident_merger_begin_report report{}; return w.begin_merger("builder",base,handle,report,err); }
bool ab(larch3::workspace& w,const inputs& in,larch3::merger_handle& handle,error& err) { larch3::resident_merger_stage_report staged{}; return begin(w,in.base,handle,err) && w.stage_merger(handle,in.a,selected(w,in.a,true,err),staged,err) && w.stage_merger(handle,in.b,selected(w,in.b,false,err),staged,err); }
bool add(larch3::workspace& w,memory_budget& main,larch3::merger_handle handle,larch3::object_handle source,larch3::resident_merger_add_report& report,error& err) {
  const auto* graph=w.graph_view(source,err); if (!graph) return false; const auto nodes=graph->nodes.size(),edges=graph->edges.size(); fitch_test::frozen frozen{*graph}; const auto history=observe(main); const auto count=w.object_count(),reserved=w.reserved_bytes();
  const auto result=w.add_merger(handle,source,report,err); CHECK(payload(*graph,frozen) && same(history,observe(main)) && w.object_count()==count && w.reserved_bytes()==reserved);
  if (result) CHECK(equal(report.input.source,source) && report.input.attempted && report.input.added && report.input.problem==errc::none && !report.cancelled && report.source_nodes==nodes && report.source_edges==edges && report.input.add_ns<=report.total_ns); return result;
}
void publication(larch3::workspace& w,larch3::object_handle result,const larch3::resident_merger_prepared_publish_report& report,bool hit,uint64_t nodes,uint64_t edges,uint64_t mutations,uint64_t complete_graphs,uint64_t source_nodes,uint64_t source_edges) {
  error err{}; const auto* graph=w.graph_view(result,err); REQUIRE(graph); const auto& common=report.common; const auto& plan=report.plan;
  CHECK(common.published && common.snapshot_attempted && common.snapshot_complete && common.validated && common.reconciliation.ready && !common.reconciliation.waiting && !common.status.retained.dirty && common.status.retained.intent_count==2 && equal(result,common.result) &&
    common.output_nodes==nodes && common.output_edges==edges && common.output_mutations==mutations && common.validation.nodes_checked==nodes && common.validation.edges_checked==edges && common.merge.graphs_added==complete_graphs && common.merge.add_calls==complete_graphs && common.merge.source_nodes==source_nodes && common.merge.source_edges==source_edges && common.output.current_bytes==graph->memory->current());
  CHECK(plan.attempted && plan.valid && plan.hit==hit && plan.built==!hit && plan.source_nodes==nodes && plan.source_edges==edges && plan.active_edges==edges && plan.mutations==mutations && plan.mutation_write_edges==edges && plan.transfer_calls==1 && plan.transfer_roots==nodes && plan.plan_bytes>0 && plan.plan_bytes<common.status.merger.current_bytes && plan.total_ns<=common.snapshot_ns);
  if (hit) CHECK(!plan.key_ns && !plan.order_ns && !plan.clade_ns && !plan.edge_sort_ns && !plan.mutation_count_ns && !plan.clade_assignments && !plan.mutation_count_edges);
}
void inventory(larch3::workspace& w,larch3::merger_handle handle) { error err{}; larch3::workspace_snapshot all{}; larch3::merger_stats status{}; REQUIRE(w.list_objects(all,err) && w.inspect_merger(handle,status,err));
  CHECK(all.has_merger && same_native(all.merger.status,status) && all.graph_count==w.object_count() && all.owned_bytes==all.main_owned_bytes+all.private_owned_bytes+all.run_owned_bytes+status.merger.current_bytes && all.reserved_bytes==all.main_reserved_bytes+all.private_reserved_bytes+all.run_reserved_bytes+status.merger.limit_bytes && all.owned_bytes==w.owned_bytes() && all.reserved_bytes==w.reserved_bytes() && status.owned_peak_upper_bound_bytes>=status.owned_bytes); }
void scientific(const char* const* paths,storage_backend pool,uint32_t workers) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*sd::mib},scratch{32*sd::mib}; error err{};
  { larch3::workspace w{main,options}; inputs in{}; REQUIRE(prepare(w,paths,in,err)); larch3::merger_handle handle{}; REQUIRE(ab(w,in,handle,err) && w.drop_graph(in.base,err) && w.drop_graph(in.a,err) && w.drop_graph(in.b,err));
    larch3::object_handle first{}; larch3::resident_merger_prepared_publish_report initial{}; REQUIRE(w.publish_merger_prepared("first",handle,first,initial,err)); publication(w,first,initial,false,15,23,23,1,11,12); CHECK(sd::science(*w.graph_view(first,err),rt::ab(),scratch,err)); fitch_test::frozen first_frozen{*w.graph_view(first,err)};
    larch3::resident_merger_add_report added{}; REQUIRE(add(w,main,handle,in.c,added,err)); CHECK(added.status.nodes==17 && added.status.edges==30 && added.status.phase==larch3::merger_phase::staged && added.status.retained.intent_count==2 && added.status.retained.matched_intents==2 && added.status.retained.reconciled_prefix_nodes==15 && added.status.retained.dirty); REQUIRE(w.drop_graph(in.c,err));
    larch3::object_handle last{}; larch3::resident_merger_prepared_publish_report grown{}; REQUIRE(w.publish_merger_prepared("last",handle,last,grown,err)); publication(w,last,grown,false,17,32,38,2,23,27);
    CHECK(grown.plan.invalidated && grown.common.reconciliation.processed_intents==2 && grown.common.reconciliation.work.context_attachments==2 && grown.common.reconciliation.work.context_node_scans==4 && first_frozen.unchanged(*w.graph_view(first,err)) && sd::science(*w.graph_view(last,err),whole(),scratch,err)); fitch_test::frozen last_frozen{*w.graph_view(last,err)};
    for (unsigned repeat=0;repeat<2;++repeat) { larch3::object_handle source{}; REQUIRE(w.load("again",paths[4+repeat],source,err) && add(w,main,handle,source,added,err)); CHECK(added.status.phase==larch3::merger_phase::ready && !added.status.retained.dirty && added.status.retained.intent_count==2 && added.status.nodes==17 && added.status.edges==32); REQUIRE(w.drop_graph(source,err));
      larch3::object_handle fresh{}; larch3::resident_merger_prepared_publish_report hit{}; REQUIRE(w.publish_merger_prepared("fresh",handle,fresh,hit,err)); publication(w,fresh,hit,true,17,32,38,3+repeat,35+12*repeat,42+15*repeat);
      CHECK(!hit.common.reconciliation.preflight_node_scans && !hit.common.reconciliation.work.context_attachments && hit.plan.plan_bytes==grown.plan.plan_bytes && first_frozen.unchanged(*w.graph_view(first,err)) && last_frozen.unchanged(*w.graph_view(last,err)) && sd::science(*w.graph_view(fresh,err),whole(repeat ? -7.0f : -0.0f),scratch,err)); REQUIRE(w.drop_graph(fresh,err));
    }
    // A published graph is ONE new complete input, never its lost ancestry.
    REQUIRE(add(w,main,handle,last,added,err)); CHECK(added.source_nodes==17 && added.source_edges==32 && last_frozen.unchanged(*w.graph_view(last,err))); larch3::object_handle feedback{}; larch3::resident_merger_prepared_publish_report imported{};
    REQUIRE(w.publish_merger_prepared("feedback",handle,feedback,imported,err)); publication(w,feedback,imported,true,17,32,38,5,64,89); CHECK(sd::science(*w.graph_view(feedback,err),whole(-7),scratch,err)); inventory(w,handle);
    larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(handle,retired,err)); CHECK(!retired.released.current_bytes && retired.status.merger.current_bytes>=grown.plan.plan_bytes);
    // These exclusive OUTPUT ledgers are checked BEFORE dense materialization.
    CHECK(first_frozen.unchanged(*w.graph_view(first,err)) && last_frozen.unchanged(*w.graph_view(last,err)) && sd::science(*w.graph_view(first,err),rt::ab(),scratch,err) && sd::science(*w.graph_view(last,err),whole(),scratch,err)); const larch3::object_handle requests[]{first,last,feedback}; larch3::resident_validation_report validated{}; REQUIRE(w.validate_graphs(requests,3,validated,err));
    larch3::object_handle sample{}; REQUIRE(w.sample("sample",feedback,1979,12,sample,err)); CHECK(larch3_test::independent_sample(*w.graph_view(feedback,err),*w.graph_view(sample,err),1979,12)); w.clear();
  } CHECK(!main.current() && !scratch.current());
}
void admission_and_slots(const char* const* paths,bool full) {
  auto options=larch3_test::options(storage_backend::chain,1); options.controller_bytes=0; if (!full) options.aggregate_bytes=96*sd::mib; memory_budget main{64*sd::mib},scratch{32*sd::mib}; error err{};
  { larch3::workspace w{main,options}; inputs in{}; REQUIRE(prepare(w,paths,in,err)); larch3::object_handle filler{};
    if (full) while (w.object_count()<16) { char name[32]{}; snprintf(name,sizeof(name),"fill_%llu",(unsigned long long)w.object_count()); REQUIRE(w.load(name,paths[0],filler,err)); }
    larch3::merger_handle handle{}; REQUIRE(ab(w,in,handle,err)); larch3::resident_merger_add_report report{}; const auto count=w.object_count(); REQUIRE(add(w,main,handle,in.c,report,err)); CHECK(w.object_count()==count && w.reserved_bytes()==96*sd::mib && report.status.nodes==17 && report.status.edges==28 && report.status.retained.intent_count==2 && report.status.retained.matched_intents==0);
    larch3::merger_stats before{},after{}; REQUIRE(w.inspect_merger(handle,before,err)); const auto history=observe(main); auto result=sentinel; larch3::resident_merger_prepared_publish_report refused{};
    CHECK(!w.publish_merger_prepared("out",handle,result,refused,err) && err.code==errc::resource_limit && equal(result,sentinel) && !refused.common.reconciliation.attempted && !refused.plan.attempted && same(history,observe(main))); REQUIRE(w.inspect_merger(handle,after,err)); CHECK(same_native(before,after));
    if (full) { REQUIRE(w.drop_graph(filler,err)); larch3::resident_merger_prepared_publish_report published{}; REQUIRE(w.publish_merger_prepared("out",handle,result,published,err)); publication(w,result,published,false,17,32,38,2,23,27); CHECK(published.common.reconciliation.work.context_attachments==4 && sd::science(*w.graph_view(result,err),whole(),scratch,err)); }
    inventory(w,handle); w.clear();
  } CHECK(!main.current() && !scratch.current());
}
void rejected_add(larch3::workspace& w,memory_budget& main,larch3::merger_handle handle,larch3::object_handle source,bool cancelled=false) {
  error err{}; larch3::merger_stats before{},after{}; REQUIRE(w.inspect_merger(handle,before,err)); const auto history=observe(main); const auto count=w.object_count(),reserved=w.reserved_bytes(); larch3::resident_merger_add_report report{};
  CHECK(!w.add_merger(handle,source,report,err) && equal(report.input.source,source) && !report.input.attempted && !report.input.added && report.cancelled==cancelled && !report.input.add_ns && same(history,observe(main)) && w.object_count()==count && w.reserved_bytes()==reserved); REQUIRE(w.inspect_merger(handle,after,err)); CHECK(same_native(before,after));
}
void cheap_and_cancel(const char* const* paths) {
  auto options=larch3_test::options(storage_backend::cdra,4); ogi::stop_source stop{}; options.cancellation=stop.get_token(); memory_budget main{64*sd::mib},other_memory{64*sd::mib}; error err{};
  { larch3::workspace w{main,options},other{other_memory,options}; inputs in{},foreign{}; REQUIRE(prepare(w,paths,in,err) && prepare(other,paths,foreign,err)); larch3::merger_handle handle{}; REQUIRE(ab(w,in,handle,err)); larch3::object_handle first{}; larch3::resident_merger_prepared_publish_report initial{}; REQUIRE(w.publish_merger_prepared("first",handle,first,initial,err));
    larch3::object_handle stale{}; REQUIRE(w.load("stale",paths[3],stale,err) && w.drop_graph(stale,err)); const larch3::object_handle invalid[]{{},stale,foreign.c,{99,1,&w}}; for (auto source:invalid) rejected_add(w,main,handle,source);
    larch3::object_handle tree{},fragment{}; REQUIRE(w.sample("tree",in.base,1979,12,tree,err)); const auto* sampled=w.graph_view(tree,err); REQUIRE(sampled); auto root=sd::none;
    for (uint64_t n=1;n<sampled->nodes.size();++n) if (sampled->nodes[n].kind==node_kind::inner && sampled->nodes[n].incoming_count==1) { const auto parent=sampled->edges[sampled->incoming[sampled->nodes[n].incoming_begin]].parent; if (parent!=sampled->root && !sampled->nodes[parent].genome.count) root=n; }
    larch3::resident_extraction_report extracted{}; REQUIRE(root!=sd::none && w.extract_clade("fragment",tree,root,fragment,extracted,err)); REQUIRE(!w.graph_view(fragment,err)->nodes[0].genome.count); rejected_add(w,main,handle,fragment);
    const larch3::merger_handle invalid_builders[]{{},{handle.generation,nullptr},{handle.generation+1,&w}}; for (auto invalid_handle:invalid_builders) { const auto history=observe(main); larch3::resident_merger_add_report report{}; CHECK(!w.add_merger(invalid_handle,in.c,report,err) && !report.input.attempted && same(history,observe(main))); }
    REQUIRE(stop.request_stop()); rejected_add(w,main,handle,in.c,true); larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(handle,retired,err)); const auto history=observe(main); larch3::resident_merger_add_report stale_builder{}; CHECK(!w.add_merger(handle,in.c,stale_builder,err) && !stale_builder.input.attempted && same(history,observe(main))); w.clear(); other.clear();
  } CHECK(!main.current() && !other_memory.current());
}
void failures_prefix(const char* const* paths,storage_backend pool,uint32_t workers,unsigned kind) {
  auto options=larch3_test::options(pool,workers); if (kind==1) options.max_nodes=16; if (kind==2) options.max_edges=31; memory_budget main{64*sd::mib},scratch{32*sd::mib}; error err{};
  { larch3::workspace w{main,options}; inputs in{}; REQUIRE(prepare(w,paths,in,err)); larch3::merger_handle handle{}; REQUIRE(ab(w,in,handle,err)); larch3::object_handle old{}; larch3::resident_merger_prepared_publish_report initial{}; REQUIRE(w.publish_merger_prepared("old",handle,old,initial,err)); fitch_test::frozen frozen{*w.graph_view(old,err)};
    auto source=in.c; if (!kind) REQUIRE(w.load("bad",paths[6],source,err)); larch3::resident_merger_add_report report{};
    if (kind==2) { REQUIRE(add(w,main,handle,source,report,err)); CHECK(report.status.edges==30 && report.status.phase==larch3::merger_phase::staged); auto output=sentinel; larch3::resident_merger_prepared_publish_report partial{}; CHECK(!w.publish_merger_prepared("failed",handle,output,partial,err) && err.code==errc::resource_limit && equal(output,sentinel) && partial.common.status.phase==larch3::merger_phase::failed && partial.common.status.edges==31 && partial.common.reconciliation.processed_intents==1 && partial.common.reconciliation.work.context_attachments==2 && !partial.plan.attempted && !partial.common.published); }
    else { const auto current=main.current(),reserved=w.reserved_bytes(); CHECK(!w.add_merger(handle,source,report,err) && report.input.attempted && !report.input.added && report.input.problem==err.code && report.input.problem_offset==err.offset && report.source_nodes==12 && report.source_edges==15 && report.status.phase==larch3::merger_phase::failed && main.current()==current && w.reserved_bytes()==reserved); if (kind==1) CHECK(report.status.nodes==16); }
    rejected_add(w,main,handle,in.c); auto result=sentinel; larch3::resident_merger_prepared_publish_report refused{}; CHECK(!w.publish_merger_prepared("failed",handle,result,refused,err) && equal(result,sentinel) && !refused.plan.attempted && !refused.common.reconciliation.attempted);
    inventory(w,handle); larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(handle,retired,err)); CHECK(!retired.released.current_bytes && frozen.unchanged(*w.graph_view(old,err)) && sd::science(*w.graph_view(old,err),rt::ab(),scratch,err)); const auto stale=handle; REQUIRE(begin(w,in.base,handle,err)); CHECK(handle.generation>stale.generation); w.clear();
  } CHECK(!main.current() && !scratch.current());
}
void held_run(const char* const* paths) {
  auto options=larch3_test::options(storage_backend::cdra,4); memory_budget main{64*sd::mib}; error err{};
  { larch3::workspace w{main,options}; inputs in{}; larch3::object_handle tree{}; REQUIRE(prepare(w,paths,in,err) && w.sample("tree",in.base,1979,12,tree,err)); constexpr uint64_t roots[]{1,1,1,1}; larch3::run_handle run{}; REQUIRE(w.begin_run("run",tree,roots,4,2,1,2718,run,err)); const auto* view=w.search_view(run,err); REQUIRE(view && view->atlas());
    larch3::run_stats before{},after{}; REQUIRE(w.inspect(run,before,err)); charge history[14]{}; const graph* projections[4]{},*outputs[4]{}; history[0]=observe(*view->atlas()->memory()); history[1]=observe(view->metrics().merge_budget); for (unsigned i=0;i<4;++i) { projections[i]=view->projection(i); outputs[i]=view->output(i); for (unsigned p=0;p<3;++p) history[2+i*3+p]=observe(view->graph_budget(i,p)); }
    const auto current=main.current(); larch3::merger_handle handle{}; REQUIRE(ab(w,in,handle,err)); larch3::resident_merger_add_report added{}; REQUIRE(add(w,main,handle,in.c,added,err)); larch3::object_handle result{}; larch3::resident_merger_prepared_publish_report report{}; REQUIRE(w.publish_merger_prepared("out",handle,result,report,err)); publication(w,result,report,false,17,32,38,2,23,27); inventory(w,handle);
    REQUIRE(w.inspect(run,after,err)); CHECK(w.search_view(run,err)==view && after.phase==before.phase && after.completed_waves==before.completed_waves && after.completed_trials==before.completed_trials && after.query_count==before.query_count && after.problem==before.problem && after.reserved_bytes==before.reserved_bytes+options.merge_bytes+options.output_bytes && after.owned_bytes==before.owned_bytes+(main.current()-current)+report.common.status.merger.current_bytes+report.common.output.current_bytes && after.owned_peak_upper_bound_bytes>=after.owned_bytes);
    CHECK(same(history[0],observe(*view->atlas()->memory())) && same(history[1],observe(view->metrics().merge_budget))); for (unsigned i=0;i<4;++i) { CHECK(projections[i]==view->projection(i) && outputs[i]==view->output(i)); for (unsigned p=0;p<3;++p) CHECK(same(history[2+i*3+p],observe(view->graph_budget(i,p)))); } w.clear();
  } CHECK(!main.current());
}
void commands(const char* const* paths) {
  auto options=larch3_test::options(storage_backend::chain,1); memory_budget main{64*sd::mib},arena{16*sd::mib},scratch{32*sd::mib}; error err{};
  { larch3::workspace w{main,options}; inputs in{}; REQUIRE(prepare(w,paths,in,err)); larch3::merger_handle handle{}; REQUIRE(ab(w,in,handle,err)); larch3::object_handle first{}; larch3::resident_merger_prepared_publish_report initial{}; REQUIRE(w.publish_merger_prepared("first",handle,first,initial,err)); fitch_test::frozen frozen{*w.graph_view(first,err)};
    larch3::command_frontend frontend{arena}; larch3::dispatch_result result{}; REQUIRE(frontend.begin(text("const prior=2; merger_add(builder,"),err)); const auto history=observe(main); CHECK(frontend.refine(4,err)==larch3::parse_status::need_input && !frontend.dispatch(w,nullptr,result,err) && !result.committed_commands && same(history,observe(main))); const auto pending=frontend.metrics();
    REQUIRE(frontend.append(text("c); drop(c); merger_publish_prepared(out,builder);"),err)); CHECK(frontend.refine(4,err)==larch3::parse_status::ready && frontend.metrics().reused_regions>pending.reused_regions && frontend.metrics().invalidated_regions>pending.invalidated_regions); REQUIRE(frontend.dispatch(w,nullptr,result,err)); CHECK(result.committed_commands==3); larch3::object_handle out{}; REQUIRE(w.lookup("out",out,err)); CHECK(frozen.unchanged(*w.graph_view(first,err)) && sd::science(*w.graph_view(out,err),whole(),scratch,err)); larch3::merger_stats before{},after{}; REQUIRE(w.inspect_merger(handle,before,err)); const auto replay=observe(main); REQUIRE(frontend.dispatch(w,nullptr,result,err)); CHECK(result.committed_commands==3 && same(replay,observe(main))); REQUIRE(w.inspect_merger(handle,after,err)); CHECK(same_native(before,after));
    larch3::object_handle c{}; REQUIRE(w.load("c",paths[3],c,err)); REQUIRE(frontend.begin(text("merger_add(builder,c); merger_retire(builder);"),err)); CHECK(frontend.refine(4,err)==larch3::parse_status::ready); FILE* full=fopen("/dev/full","w"); REQUIRE(full); CHECK(!setvbuf(full,nullptr,_IONBF,0)); CHECK(!frontend.dispatch(w,full,result,err) && result.committed_commands==1 && err.code==errc::io); CHECK(!fclose(full)); REQUIRE(w.inspect_merger(handle,after,err)); CHECK(after.retained.intent_count==2 && !after.retained.dirty && after.phase==larch3::merger_phase::ready);
    larch3::object_handle repeated{}; larch3::resident_merger_prepared_publish_report copied{}; REQUIRE(w.publish_merger_prepared("repeated",handle,repeated,copied,err)); publication(w,repeated,copied,true,17,32,38,3,35,42); larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(handle,retired,err)); const auto failed_replay=observe(main); CHECK(!frontend.dispatch(w,nullptr,result,err) && result.committed_commands==1 && same(failed_replay,observe(main))); w.clear();
  } CHECK(!main.current() && !arena.current() && !scratch.current());
}
} // namespace
int main() {
  char directory[]="/tmp/ogi-merger-add-XXXXXX"; if (!mkdtemp(directory)) { perror("mkdtemp"); return 1; } char names[7][512]{}; const char* paths[7]{};
  for (unsigned i=0;i<7;++i) { snprintf(names[i],sizeof(names[i]),"%s/input%u.pb",directory,i); paths[i]=names[i]; memory_budget memory{32*sd::mib}; graph source{}; error err{}; auto literal=i==0 ? sd::base() : i==1 ? sf::first() : i==2 ? sf::second() : rt::third(); if (i==4) literal.arcs[1].weight=0.0f; if (i==5) literal.arcs[1].weight=-7.0f; if (i==6) literal.state[7][0]=2;
    if (!sd::tiny::emit(literal,source,{.memory=&memory},err) || !save_native(source,paths[i],memory,err)) return 1; }
  constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra}; constexpr uint32_t workers[]{1,4}; for (auto pool:pools) for (auto count:workers) scientific(paths,pool,count);
  admission_and_slots(paths,false); admission_and_slots(paths,true); cheap_and_cancel(paths); for (unsigned kind=0;kind<3;++kind) failures_prefix(paths,storage_backend::cdra,4,kind); held_run(paths); commands(paths);
  for (auto path:paths) CHECK(!unlink(path)); CHECK(!rmdir(directory)); if (!failures) puts("resident merger whole-add science/history/lifetime/guards/replay tests passed"); return failures ? 1 : 0;
}
