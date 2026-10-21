#include "subdag_context_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <unistd.h>
using namespace ogi_phylo;
namespace sd=subdag_test;
namespace {
int failures{};
void check(bool value,int line) { if (!value) { fprintf(stderr,"resident subdag assertion at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
constexpr larch3::object_handle sentinel{99,777,nullptr};
bool equal(larch3::object_handle a,larch3::object_handle b) { return a.slot==b.slot && a.generation==b.generation && a.owner==b.owner; }
byte_view text(const char* value) { return {reinterpret_cast<const uint8_t*>(value),strlen(value)}; }
struct charge { uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{}; };
charge observe(const memory_budget& m) { return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()}; }
charge observe(anchored_budget_observation m) { return {m.current,m.peak,m.allocations,m.copies,0,m.scratch_peak}; }
bool same(charge a,charge b) { return a.current==b.current && a.peak==b.peak && a.allocations==b.allocations && a.copies==b.copies && a.scratch==b.scratch && a.scratch_peak==b.scratch_peak; }
bool unchanged(const graph& graph,const fitch_test::frozen& frozen) {
  bool equal=fitch_test::frozen::size(graph)==frozen.count; if (equal) frozen.transfer(graph,nullptr,equal);
  return equal && !memcmp(&graph.metrics,&frozen.metrics,sizeof(graph.metrics)) && !memcmp(&graph.genome_storage.metrics(),&frozen.genomes,sizeof(frozen.genomes));
}
struct inputs { larch3::object_handle base{},donor{}; };
bool prepare(larch3::workspace& workspace,const char* const* paths,inputs& input,error& err,unsigned variant=0) {
  return workspace.load("base",paths[0],input.base,err) && workspace.load("donor",paths[variant+1],input.donor,err);
}
uint64_t selected(larch3::workspace& workspace,larch3::object_handle donor,bool second,error& err) {
  const auto* graph=workspace.graph_view(donor,err); if (!graph) return sd::none;
  for (uint64_t e=0;e<graph->edges.size();++e) {
    const auto& arc=graph->edges[e]; const auto p=arc.parent,c=arc.child;
    if (fitch_test::base(*graph,p,1)==(second ? 1 : 2) && fitch_test::base(*graph,p,2)==(second ? 1 : 0) &&
        fitch_test::base(*graph,c,1)==3 && fitch_test::base(*graph,c,2)==1) return e;
  }
  return sd::none;
}
void reported(larch3::workspace& workspace,larch3::object_handle output,const inputs& input,uint64_t edge,
              const larch3::resident_subdag_merge_report& report,uint32_t workers,bool second) {
  error err{}; const auto* graph=workspace.graph_view(output,err); REQUIRE(graph); const auto& c=report.common; const auto& s=report.subdag; const auto& b=s.fragment;
  CHECK(c.count==2 && c.added==2 && c.published==1 && c.workers_requested==workers && c.workers_used==1 &&
    c.snapshot_attempted && c.snapshot_complete && c.validated && !c.cancelled && !c.merger.current_bytes &&
    c.output.current_bytes==graph->memory->current() && c.output_nodes==14 && c.output_edges==21 && c.output_mutations==22 && c.output_alleles==22 &&
    c.merge.graphs_added==1 && c.merge.source_nodes==11 && c.merge.source_edges==12 && c.merge.add_calls==1 && c.merge.add_successes==1 &&
    c.merge.snapshot_calls==1 && !c.merge.fragment_calls && !c.merge.fragment_local_nodes && !c.merge.anchored_calls &&
    c.validation.nodes_checked==14 && c.validation.edges_checked==21);
  CHECK(b.attempted && b.complete && b.count==1 && b.stage_attempted==1 && b.staged==1 && b.attach_attempted==1 && b.attached==1 &&
    b.final_prefix_nodes==14 && b.work.local_nodes==8 && b.work.internal_edges==9 && b.work.context_attachments==2 &&
    b.work.context_node_scans==13 && b.work.projection.edges==8 && sd::tiny::timing(b));
  CHECK(s.source_edge==edge && s.source_nodes==12 && s.source_edges==15 && s.selected_nodes==8 && s.selected_edges==10 &&
    s.selected_leaves==4 && s.boundary_entries==(second ? 2u : 1u) && s.source_validated && s.selection_complete &&
    s.source_node_scans==12 && s.selection_node_visits==8 && s.selection_edge_visits==9 && s.selection_scratch_bytes &&
    s.alternative_scanned_edges==10 && s.alternative_checks==2 && s.alternative_projection.edges==2);
  CHECK(equal(c.inputs[0].source,input.base) && equal(c.inputs[1].source,input.donor) && c.inputs[0].attempted && c.inputs[0].added &&
    c.inputs[1].attempted && c.inputs[1].added && c.inputs[1].add_ns==b.inputs[0].stage_ns+b.inputs[0].attach_ns &&
    b.inputs[0].stage_attempted && b.inputs[0].staged && b.inputs[0].attach_attempted && b.inputs[0].attached);
  CHECK(!c.inputs[2].attempted && !c.inputs[3].attempted);
}
void scientific(const char* const* paths,const char* saved,storage_backend pool,uint32_t workers,bool second) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*sd::mib},scratch{32*sd::mib}; error err{};
  { larch3::workspace workspace{main,options}; inputs input{}; REQUIRE(prepare(workspace,paths,input,err));
    fitch_test::frozen base{*workspace.graph_view(input.base,err)},donor{*workspace.graph_view(input.donor,err)};
    const auto reservation=workspace.reserved_bytes(),edge=selected(workspace,input.donor,second,err); REQUIRE(edge!=sd::none);
    larch3::object_handle output=sentinel; larch3::resident_subdag_merge_report report{};
    REQUIRE(workspace.merge_subdag("joined",input.base,input.donor,edge,output,report,err)); reported(workspace,output,input,edge,report,workers,second);
    CHECK(report.common.reserved_bytes==reservation+options.merge_bytes+options.output_bytes && unchanged(*workspace.graph_view(input.base,err),base) && unchanged(*workspace.graph_view(input.donor,err),donor));
    const auto expected=sd::expected(second ? -3.5f : -0.0f); CHECK(sd::science(*workspace.graph_view(output,err),expected,scratch,err));
    REQUIRE(workspace.drop_graph(input.base,err) && workspace.drop_graph(input.donor,err));
    CHECK(sd::science(*workspace.graph_view(output,err),expected,scratch,err)); larch3::resident_validation_report validation{};
    REQUIRE(workspace.validate_graphs(&output,1,validation,err)); larch3::object_handle sampled{};
    REQUIRE(workspace.sample("sample",output,1979,12,sampled,err)); CHECK(larch3_test::independent_sample(*workspace.graph_view(output,err),*workspace.graph_view(sampled,err),1979,12));
    REQUIRE(workspace.drop_graph(sampled,err));
    if (pool==storage_backend::chain && workers==1) {
      memory_budget writer{128*1024},reload{32*sd::mib}; native_save_metrics metrics{}; input_source source{}; graph loaded{}; const load_options plan{.memory=&reload};
      REQUIRE(workspace.save_graph(output,saved,writer,err,metrics) && source.open(saved,{},reload,err) && load_native(source.view(),plan,loaded,err) && finalize_graph(loaded,plan,err));
      CHECK(sd::science(loaded,expected,scratch,err)); CHECK(!unlink(saved));
    }
    const auto stale=output; REQUIRE(workspace.drop_graph(output,err));
    REQUIRE(prepare(workspace,paths,input,err)); const auto again=selected(workspace,input.donor,second,err);
    REQUIRE(workspace.merge_subdag("joined",input.base,input.donor,again,output,report,err)); CHECK(!workspace.graph_view(stale,err)); workspace.clear();
  }
  CHECK(!main.current() && !scratch.current());
}
errc cheap(larch3::workspace& workspace,memory_budget& main,const char* destination,larch3::object_handle base,larch3::object_handle donor,uint64_t edge) {
  const auto history=observe(main); const auto owned=workspace.owned_bytes(),reserved=workspace.reserved_bytes(); error err{};
  larch3::object_handle result=sentinel; larch3::resident_subdag_merge_report report{}; report.common.added=99; report.subdag.fragment.complete=true;
  CHECK(!workspace.merge_subdag(destination,base,donor,edge,result,report,err) && equal(result,sentinel) && report.common.count==2 &&
    !report.common.added && !report.common.published && !report.common.workers_used && !report.subdag.fragment.attempted &&
    !report.subdag.fragment.complete && !report.common.merger.current_bytes && !report.common.output.current_bytes &&
    same(history,observe(main)) && workspace.owned_bytes()==owned && workspace.reserved_bytes()==reserved);
  CHECK(!report.common.inputs[0].attempted && !report.common.inputs[1].attempted && equal(report.common.inputs[0].source,base) && equal(report.common.inputs[1].source,donor));
  return err.code;
}
void failed_and_cheap(const char* const* paths,storage_backend pool,uint32_t workers) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*sd::mib},other_main{64*sd::mib}; error err{};
  { larch3::workspace workspace{main,options},other{other_main,options}; inputs input{},foreign{};
    REQUIRE(prepare(workspace,paths,input,err) && prepare(other,paths,foreign,err)); const auto edge=selected(workspace,input.donor,false,err);
    const char* names[]{nullptr,"","bad-name","base"}; for (auto name:names) cheap(workspace,main,name,input.base,input.donor,edge);
    larch3::object_handle stale{}; REQUIRE(workspace.load("stale",paths[0],stale,err) && workspace.drop_graph(stale,err));
    const larch3::object_handle invalid[]{{},stale,foreign.base,{99,1,&workspace}};
    for (auto handle:invalid) { cheap(workspace,main,"out",handle,input.donor,edge); cheap(workspace,main,"out",input.base,handle,edge); }
    constexpr uint64_t edges[]{0,3,15,sd::none}; for (auto selected:edges) cheap(workspace,main,"out",input.base,input.donor,selected);
    larch3::object_handle tree{},fragment{}; larch3::resident_extraction_report extraction{};
    REQUIRE(workspace.sample("tree",input.base,1979,12,tree,err)); const auto* sampled=workspace.graph_view(tree,err); REQUIRE(sampled);
    uint64_t root=sd::none; for (uint64_t n=1;n<sampled->nodes.size();++n) if (sampled->nodes[n].kind==node_kind::inner && sampled->nodes[n].outgoing_count==2 &&
      sampled->edges[sampled->outgoing[sampled->nodes[n].outgoing_begin]].child!=sampled->root) root=n;
    REQUIRE(root!=sd::none && workspace.extract_clade("fragment",tree,root,fragment,extraction,err));
    cheap(workspace,main,"out",fragment,input.donor,edge); cheap(workspace,main,"out",input.base,fragment,0);
    // Changed leaf, new taxon, duplicate identity, and unmatched root: local
    // validation versus all-staged attachment failure must remain distinct.
    constexpr unsigned variants[]{1,2,6,8};
    for (auto variant:variants) {
      larch3::object_handle bad{}; REQUIRE(workspace.load("bad",paths[variant+1],bad,err)); const auto bad_edge=selected(workspace,bad,false,err);
      const auto current=main.current(),reserved=workspace.reserved_bytes(),owned=workspace.owned_bytes();
      fitch_test::frozen before{*workspace.graph_view(bad,err)}; larch3::object_handle output=sentinel; larch3::resident_subdag_merge_report report{};
      CHECK(!workspace.merge_subdag("retry",input.base,bad,bad_edge,output,report,err) && equal(output,sentinel) &&
        report.common.count==2 && report.common.added==1 && !report.common.published && !report.common.snapshot_attempted &&
        report.common.inputs[0].added && report.common.inputs[1].attempted && !report.common.inputs[1].added &&
        report.subdag.fragment.attempted && !report.subdag.fragment.complete && report.subdag.fragment.problem==err.code &&
        !report.common.merger.current_bytes && !report.common.output.current_bytes && main.current()==current && workspace.reserved_bytes()==reserved && workspace.owned_bytes()==owned);
      if (variant==8) CHECK(report.subdag.fragment.staged==1 && report.subdag.fragment.attach_attempted==1 && !report.subdag.fragment.attached);
      else CHECK(!report.subdag.fragment.staged && !report.subdag.fragment.attach_attempted);
      CHECK(unchanged(*workspace.graph_view(bad,err),before)); larch3::object_handle absent{}; CHECK(!workspace.lookup("retry",absent,err));
      REQUIRE(workspace.merge_subdag("retry",input.base,input.donor,edge,output,report,err) && workspace.drop_graph(output,err) && workspace.drop_graph(bad,err));
    }
    while (workspace.object_count()<16) { char name[32]{}; snprintf(name,sizeof(name),"fill_%llu",(unsigned long long)workspace.object_count()); larch3::object_handle added{}; REQUIRE(workspace.load(name,paths[0],added,err)); }
    cheap(workspace,main,"full",input.base,input.donor,edge); workspace.clear(); other.clear();
  }
  CHECK(!main.current() && !other_main.current());
}
void limits_and_alias(const char* const* paths,storage_backend pool,uint32_t workers) {
  for (unsigned mode=0;mode<10;++mode) {
    auto options=larch3_test::options(pool,workers); options.controller_bytes=0; options.aggregate_bytes=sd::none;
    const auto exact=64*sd::mib+options.merge_bytes+options.output_bytes;
    if (mode<=1) options.aggregate_bytes=exact-(mode==1);
    if (mode==2 || mode==3) options.merge_bytes=sd::none-64*sd::mib-options.output_bytes+(mode==3);
    if (mode==4) options.merge_bytes=0; if (mode==5) options.merge_bytes=1; if (mode==6) options.output_bytes=1;
    if (mode==7) options.max_nodes=13; if (mode==8) options.max_edges=20;
    memory_budget main{64*sd::mib}; error err{};
    { larch3::workspace workspace{main,options}; inputs input{}; REQUIRE(prepare(workspace,paths,input,err)); const auto edge=selected(workspace,input.donor,false,err);
      if (mode==1 || mode==3 || mode==4) CHECK(cheap(workspace,main,"out",input.base,input.donor,edge)==(mode==3 ? errc::overflow : errc::resource_limit));
      else if (mode>=5 && mode<=8) {
        const auto current=main.current(),reserved=workspace.reserved_bytes(); larch3::object_handle output=sentinel; larch3::resident_subdag_merge_report report{};
        CHECK(!workspace.merge_subdag("out",input.base,input.donor,edge,output,report,err) && equal(output,sentinel) && !report.common.published &&
          !report.common.merger.current_bytes && !report.common.output.current_bytes && main.current()==current && workspace.reserved_bytes()==reserved && err.code==errc::resource_limit);
        if (mode==6) CHECK(report.subdag.fragment.complete && report.common.added==2 && report.common.snapshot_attempted && !report.common.snapshot_complete);
        if (mode==7) CHECK(report.subdag.selection_complete && !report.subdag.fragment.staged && !report.common.snapshot_attempted);
        if (mode==8) CHECK(report.subdag.fragment.staged && report.subdag.fragment.attach_attempted && !report.subdag.fragment.attached && !report.common.snapshot_attempted);
      } else {
        // Result may alias the BASE handle variable; inputs are by-value.
        auto output=input.base; larch3::resident_subdag_merge_report report{};
        REQUIRE(workspace.merge_subdag("out",output,input.donor,edge,output,report,err)); reported(workspace,output,input,edge,report,workers,false);
        CHECK(report.common.reserved_bytes==(mode==2 ? sd::none : exact));
        if (!mode) CHECK(cheap(workspace,main,"held",input.base,input.donor,edge)==errc::resource_limit);
        const auto old=output; REQUIRE(workspace.drop_graph(output,err) && workspace.merge_subdag("out",input.base,input.donor,edge,output,report,err));
        CHECK(output.slot==old.slot && output.generation>old.generation && !workspace.graph_view(old,err));
        REQUIRE(workspace.drop_graph(output,err));
        if (mode==9) {
          const auto* base=workspace.graph_view(input.base,err); REQUIRE(base); uint64_t source_edge=sd::none;
          for (uint64_t e=0;e<base->edges.size();++e) if (base->edges[e].parent!=base->root && base->nodes[base->edges[e].child].kind==node_kind::inner && base->edges[e].weight==13) source_edge=e;
          REQUIRE(source_edge!=sd::none && workspace.merge_subdag("alias",input.base,input.base,source_edge,output,report,err));
          auto expected=sd::base(); expected.arcs[4].weight=13; memory_budget scratch{32*sd::mib}; CHECK(sd::science(*workspace.graph_view(output,err),expected,scratch,err));
          CHECK(report.common.merge.graphs_added==1 && report.subdag.selected_nodes==7 && report.subdag.selected_edges==7 && report.subdag.selected_leaves==4);
        }
      }
      workspace.clear();
    }
    CHECK(!main.current());
  }
}
void retained_and_stop(const char* const* paths,storage_backend pool,uint32_t workers) {
  for (unsigned phase=0;phase<5;++phase) {
    auto options=larch3_test::options(pool,workers); if (phase==3) options.max_node_site_work=1; memory_budget main{64*sd::mib}; error err{};
    { larch3::workspace workspace{main,options}; inputs input{}; larch3::object_handle tree{}; REQUIRE(prepare(workspace,paths,input,err) && workspace.sample("tree",input.base,1979,12,tree,err));
      constexpr uint64_t roots[]{1,1,1,1}; larch3::run_handle run{}; REQUIRE(workspace.begin_run("run",tree,roots,4,2,1,2718,run,err));
      if (phase==3) CHECK(!workspace.advance(run,err)); else { if (phase) REQUIRE(workspace.advance(run,err)); if (phase==2 || phase==4) REQUIRE(workspace.advance(run,err)); }
      larch3::object_handle finished{}; if (phase==4) REQUIRE(workspace.finish("finished",run,finished,err));
      const auto* view=workspace.search_view(run,err); REQUIRE(view && view->atlas()); larch3::run_stats before{},after{}; REQUIRE(workspace.inspect(run,before,err));
      charge history[14]{}; const graph* projections[4]{},*outputs[4]{}; history[0]=observe(*view->atlas()->memory()); history[1]=observe(view->metrics().merge_budget);
      for (unsigned i=0;i<4;++i) { projections[i]=view->projection(i); outputs[i]=view->output(i); for (unsigned p=0;p<3;++p) history[2+i*3+p]=observe(view->graph_budget(i,p)); }
      const auto current=main.current(),reserved=workspace.reserved_bytes(),edge=selected(workspace,input.donor,false,err); larch3::object_handle output{}; larch3::resident_subdag_merge_report report{};
      REQUIRE(workspace.merge_subdag("held",input.base,input.donor,edge,output,report,err));
      CHECK(report.common.reserved_bytes==reserved+options.merge_bytes+options.output_bytes && workspace.search_view(run,err)==view && same(history[0],observe(*view->atlas()->memory())) && same(history[1],observe(view->metrics().merge_budget)));
      REQUIRE(workspace.inspect(run,after,err)); CHECK(before.phase==after.phase && before.completed_waves==after.completed_waves && before.completed_trials==after.completed_trials && before.query_count==after.query_count &&
        before.problem==after.problem && before.committed_publications==after.committed_publications && after.reserved_bytes==before.reserved_bytes+options.output_bytes && after.owned_bytes==before.owned_bytes+(main.current()-current)+report.common.output.current_bytes);
      for (unsigned i=0;i<4;++i) { CHECK(view->projection(i)==projections[i] && view->output(i)==outputs[i]); for (unsigned p=0;p<3;++p) CHECK(same(history[2+i*3+p],observe(view->graph_budget(i,p)))); }
      REQUIRE(workspace.retire_run(run,err)); workspace.clear();
    }
    CHECK(!main.current());
  }
  auto options=larch3_test::options(pool,workers); ogi::stop_source stop{}; options.cancellation=stop.get_token(); memory_budget main{64*sd::mib}; error err{};
  { larch3::workspace workspace{main,options}; inputs input{}; REQUIRE(prepare(workspace,paths,input,err)); const auto edge=selected(workspace,input.donor,false,err); REQUIRE(stop.request_stop()); const auto history=observe(main);
    larch3::object_handle output=sentinel; larch3::resident_subdag_merge_report report{}; CHECK(!workspace.merge_subdag("stopped",input.base,input.donor,edge,output,report,err) && equal(output,sentinel) && report.common.cancelled && !report.common.workers_used && !report.common.added && !report.subdag.fragment.attempted && same(history,observe(main))); workspace.clear(); }
  CHECK(!main.current());
}
void commands(const char* const* paths,storage_backend pool,uint32_t workers) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*sd::mib},arena{16*sd::mib}; error err{};
  { larch3::workspace workspace{main,options}; inputs input{}; REQUIRE(prepare(workspace,paths,input,err)); const auto edge=selected(workspace,input.donor,false,err);
    larch3::command_frontend frontend{arena}; larch3::dispatch_result result{}; char tail[128]{},command[512]{};
    const auto history=observe(main); REQUIRE(frontend.begin(text("const prior=1; merge_subdag(joined,base,donor,"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input && !frontend.dispatch(workspace,nullptr,result,err) && !result.committed_commands && same(history,observe(main)));
    const auto pending=frontend.metrics(); snprintf(tail,sizeof(tail),"%llu);",(unsigned long long)edge); REQUIRE(frontend.append(text(tail),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready && frontend.metrics().reused_regions>pending.reused_regions && frontend.metrics().invalidated_regions>pending.invalidated_regions);
    REQUIRE(frontend.dispatch(workspace,nullptr,result,err)); CHECK(result.committed_commands==1); larch3::object_handle output{}; REQUIRE(workspace.lookup("joined",output,err) && workspace.drop_graph(output,err));
    const auto replay=observe(main); REQUIRE(frontend.dispatch(workspace,nullptr,result,err)); CHECK(result.committed_commands==1 && same(replay,observe(main)) && !workspace.lookup("joined",output,err));
    snprintf(command,sizeof(command),"merge_subdag(failed,base,donor,0); drop(base);"); REQUIRE(frontend.begin(text(command),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready && !frontend.dispatch(workspace,nullptr,result,err) && !result.committed_commands && workspace.graph_view(input.base,err)); const auto failed=observe(main);
    CHECK(!frontend.dispatch(workspace,nullptr,result,err) && same(failed,observe(main)));
    snprintf(command,sizeof(command),"merge_subdag(written,base,donor,%llu); drop(base);",(unsigned long long)edge); REQUIRE(frontend.begin(text(command),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    FILE* full=fopen("/dev/full","w"); REQUIRE(full); CHECK(!setvbuf(full,nullptr,_IONBF,0));
    CHECK(!frontend.dispatch(workspace,full,result,err) && result.committed_commands==1 && err.code==errc::io && workspace.graph_view(input.base,err)); CHECK(!fclose(full));
    REQUIRE(workspace.lookup("written",output,err) && workspace.drop_graph(output,err)); const auto written=observe(main);
    CHECK(!frontend.dispatch(workspace,nullptr,result,err) && result.committed_commands==1 && same(written,observe(main)) && !workspace.lookup("written",output,err)); workspace.clear();
  }
  CHECK(!main.current() && !arena.current());
}
} // namespace
int main() {
  char directory[]="/tmp/ogi-subdag-resident-XXXXXX"; if (!mkdtemp(directory)) { perror("mkdtemp"); return 1; }
  char names[10][512]{},saved[512]{}; const char* paths[10]{};
  for (unsigned i=0;i<10;++i) { snprintf(names[i],sizeof(names[i]),"%s/input%u.pb",directory,i); paths[i]=names[i]; memory_budget memory{32*sd::mib}; graph graph{}; error err{};
    if (!sd::tiny::emit(i ? sd::donor(i-1) : sd::base(),graph,{.memory=&memory},err) || !save_native(graph,paths[i],memory,err)) return 1; }
  snprintf(saved,sizeof(saved),"%s/saved.pb",directory); constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra}; constexpr uint32_t workers[]{1,4}; constexpr bool choices[]{false,true};
  for (auto pool:pools) for (auto count:workers) {
    for (auto second:choices) scientific(paths,saved,pool,count,second);
    failed_and_cheap(paths,pool,count); limits_and_alias(paths,pool,count); retained_and_stop(paths,pool,count); commands(paths,pool,count);
  }
  for (auto path:paths) CHECK(!unlink(path)); CHECK(!rmdir(directory));
  if (!failures) puts("resident direct subdag science/report/ownership/quota/run/command tests passed"); return failures ? 1 : 0;
}
