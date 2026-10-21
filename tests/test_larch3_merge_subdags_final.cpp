#include "subdags_final_context_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <unistd.h>
using namespace ogi_phylo;
namespace sf=subdags_test;
namespace sd=subdag_test;
namespace {
int failures{};
void check(bool value,int line) { if (!value) { fprintf(stderr,"resident final subdags assertion at %d\n",line); ++failures; } }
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
struct inputs { larch3::object_handle base{},a{},b{}; };
bool prepare(larch3::workspace& workspace,const char* const* paths,inputs& input,error& err) {
  return workspace.load("base",paths[0],input.base,err) && workspace.load("a",paths[1],input.a,err) && workspace.load("b",paths[2],input.b,err);
}
uint64_t selected(larch3::workspace& workspace,larch3::object_handle donor,bool first,error& err) {
  const auto* graph=workspace.graph_view(donor,err); if (!graph) return sd::none;
  for (uint64_t e=0;e<graph->edges.size();++e) {
    const auto n=graph->edges[e].child;
    if (first ? fitch_test::base(*graph,n,1)==0 && fitch_test::base(*graph,n,2)==0 && fitch_test::base(*graph,n,3)==3 :
                fitch_test::base(*graph,n,1)==0 && fitch_test::base(*graph,n,2)==1 && fitch_test::base(*graph,n,3)==0) return e;
  }
  return sd::none;
}
void reported(const larch3::resident_subdag_final_report& report,larch3::object_handle base,const larch3::resident_subdag_request* requests,size_t count,uint32_t workers) {
  const auto& c=report.common; const auto& s=report.subdags; const auto& b=s.fragment; uint64_t unique{},duration{};
  CHECK(c.count==count+1 && c.added==count+1 && c.published==1 && c.workers_requested==workers && c.workers_used==1 &&
    c.snapshot_attempted && c.snapshot_complete && c.validated && !c.cancelled && !c.merger.current_bytes &&
    c.merge.graphs_added==1 && c.merge.source_nodes==11 && c.merge.source_edges==12 && c.merge.add_calls==1 && c.merge.add_successes==1 &&
    c.merge.snapshot_calls==1 && !c.merge.fragment_calls && !c.merge.fragment_local_nodes && !c.merge.anchored_calls);
  CHECK(equal(c.inputs[0].source,base) && c.inputs[0].attempted && c.inputs[0].added && b.attempted && b.complete && b.count==count &&
    b.stage_attempted==count && b.staged==count && b.attach_attempted==count && b.attached==count && sd::tiny::timing(b));
  for (size_t i=0;i<count;++i) {
    size_t first=i; for (size_t j=0;j<i;++j) if (equal(requests[j].donor,requests[i].donor)) { first=j; break; }
    const auto& row=s.inputs[i]; unique+=first==i; duration+=row.donor_validation_ns;
    CHECK(row.source_edge==requests[i].source_edge && row.validation_input==first && row.validation_attempted==(first==i) && row.validation_reused==(first!=i) && row.source_validated && row.selection_complete);
    if (first!=i) CHECK(!row.donor_validation_ns);
    CHECK(equal(c.inputs[i+1].source,requests[i].donor) && c.inputs[i+1].attempted && c.inputs[i+1].added &&
      c.inputs[i+1].add_ns==b.inputs[i].stage_ns+b.inputs[i].attach_ns && b.inputs[i].stage_attempted && b.inputs[i].staged && b.inputs[i].attach_attempted && b.inputs[i].attached);
  }
  CHECK(s.unique_donors==unique && s.donor_validation_attempts==unique && s.donors_validated==unique && s.donor_validation_reuses==count-unique && s.donor_validation_ns==duration && duration<=b.work.validation_ns);
}
void scientific(const char* const* paths,const char* saved,storage_backend pool,uint32_t workers,bool reverse) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*sd::mib},scratch{32*sd::mib}; error err{};
  { larch3::workspace workspace{main,options}; inputs input{}; REQUIRE(prepare(workspace,paths,input,err));
    fitch_test::frozen base{*workspace.graph_view(input.base,err)},a{*workspace.graph_view(input.a,err)},b{*workspace.graph_view(input.b,err)};
    larch3::resident_subdag_request requests[]{{input.a,selected(workspace,input.a,true,err)},{input.b,selected(workspace,input.b,false,err)}};
    if (reverse) { const auto swap=requests[0]; requests[0]=requests[1]; requests[1]=swap; }
    const auto reservation=workspace.reserved_bytes(); auto output=input.base; larch3::resident_subdag_final_report report{};
    REQUIRE(workspace.merge_subdags_final("joined",output,requests,2,output,report,err)); reported(report,input.base,requests,2,workers);
    CHECK(report.common.reserved_bytes==reservation+options.merge_bytes+options.output_bytes && report.common.output_nodes==15 && report.common.output_edges==23 && report.common.output_mutations==23 && report.common.output_alleles==23 &&
      report.subdags.fragment.work.local_nodes==9 && report.subdags.fragment.work.internal_edges==9 && report.subdags.fragment.work.context_attachments==2 && report.subdags.fragment.final_prefix_nodes==15 && report.subdags.fragment.work.context_node_scans==28);
    CHECK(sd::science(*workspace.graph_view(output,err),sf::expected(),scratch,err) && unchanged(*workspace.graph_view(input.base,err),base) && unchanged(*workspace.graph_view(input.a,err),a) && unchanged(*workspace.graph_view(input.b,err),b));
    REQUIRE(workspace.drop_graph(input.base,err) && workspace.drop_graph(input.a,err) && workspace.drop_graph(input.b,err));
    CHECK(sd::science(*workspace.graph_view(output,err),sf::expected(),scratch,err)); larch3::resident_validation_report validation{}; REQUIRE(workspace.validate_graphs(&output,1,validation,err));
    larch3::object_handle sample{}; REQUIRE(workspace.sample("sample",output,1979,12,sample,err)); CHECK(larch3_test::independent_sample(*workspace.graph_view(output,err),*workspace.graph_view(sample,err),1979,12)); REQUIRE(workspace.drop_graph(sample,err));
    if (pool==storage_backend::chain && workers==1) {
      memory_budget writer{128*1024},reload{32*sd::mib}; native_save_metrics metrics{}; input_source source{}; graph loaded{}; const load_options plan{.memory=&reload};
      REQUIRE(workspace.save_graph(output,saved,writer,err,metrics) && source.open(saved,{},reload,err) && load_native(source.view(),plan,loaded,err) && finalize_graph(loaded,plan,err));
      CHECK(sd::science(loaded,sf::expected(),scratch,err)); CHECK(!unlink(saved));
    }
    workspace.clear();
  }
  CHECK(!main.current() && !scratch.current());
}
errc cheap(larch3::workspace& workspace,memory_budget& main,const char* name,larch3::object_handle base,const larch3::resident_subdag_request* requests,size_t count) {
  const auto history=observe(main); const auto owned=workspace.owned_bytes(),reserved=workspace.reserved_bytes(); error err{};
  larch3::object_handle result=sentinel; larch3::resident_subdag_final_report report{}; report.common.added=99; report.subdags.fragment.complete=true;
  CHECK(!workspace.merge_subdags_final(name,base,requests,count,result,report,err) && equal(result,sentinel) &&
    report.common.count==(requests && count && count<=3 ? count+1 : 0) && !report.common.added && !report.common.published && !report.common.workers_used &&
    !report.subdags.fragment.attempted && !report.subdags.fragment.complete && !report.subdags.unique_donors && !report.common.merger.current_bytes && !report.common.output.current_bytes &&
    same(history,observe(main)) && workspace.owned_bytes()==owned && workspace.reserved_bytes()==reserved);
  for (const auto& row:report.common.inputs) CHECK(!row.attempted && !row.added); return err.code;
}
void preflight_and_failures(const char* const* paths,storage_backend pool,uint32_t workers) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*sd::mib},other_main{64*sd::mib}; error err{};
  { larch3::workspace workspace{main,options},other{other_main,options}; inputs input{},foreign{}; REQUIRE(prepare(workspace,paths,input,err) && prepare(other,paths,foreign,err));
    const larch3::resident_subdag_request requests[]{{input.a,selected(workspace,input.a,true,err)},{input.b,selected(workspace,input.b,false,err)},{input.b,selected(workspace,input.b,false,err)}};
    constexpr size_t counts[]{0,4,__SIZE_MAX__}; for (auto count:counts) CHECK(cheap(workspace,main,"out",input.base,requests,count)==errc::resource_limit);
    CHECK(cheap(workspace,main,"out",input.base,nullptr,1)==errc::resource_limit); const char* names[]{nullptr,"","bad-name","base"}; for (auto name:names) cheap(workspace,main,name,input.base,requests,3);
    larch3::object_handle stale{}; REQUIRE(workspace.load("stale",paths[0],stale,err) && workspace.drop_graph(stale,err));
    const larch3::object_handle invalid[]{{},stale,foreign.b,{99,1,&workspace}};
    for (auto handle:invalid) { cheap(workspace,main,"out",handle,requests,3); for (unsigned at=0;at<3;++at) { auto copied=requests[0]; larch3::resident_subdag_request all[]{requests[0],requests[1],requests[2]}; copied.donor=handle; all[at]=copied; cheap(workspace,main,"out",input.base,all,3); } }
    constexpr uint64_t edges[]{0,sd::none}; for (auto edge:edges) for (unsigned at=0;at<3;++at) { larch3::resident_subdag_request all[]{requests[0],requests[1],requests[2]}; all[at].source_edge=edge; cheap(workspace,main,"out",input.base,all,3); }
    larch3::object_handle tree{},fragment{}; larch3::resident_extraction_report extracted{}; REQUIRE(workspace.sample("tree",input.base,1979,12,tree,err));
    const auto* sample=workspace.graph_view(tree,err); REQUIRE(sample); uint64_t root=sd::none; for (uint64_t n=1;n<sample->nodes.size();++n) if (sample->nodes[n].kind==node_kind::inner) root=n;
    REQUIRE(root!=sd::none && workspace.extract_clade("fragment",tree,root,fragment,extracted,err)); cheap(workspace,main,"out",fragment,requests,3);
    for (unsigned at=0;at<3;++at) { larch3::resident_subdag_request all[]{requests[0],requests[1],requests[2]}; all[at].donor=fragment; cheap(workspace,main,"out",input.base,all,3); }
    larch3::object_handle old{}; REQUIRE(workspace.load("old",paths[4],old,err));
    for (unsigned kind=0;kind<4;++kind) {
      larch3::object_handle bad{}; REQUIRE(workspace.load("bad",paths[kind==1 ? 3 : 2],bad,err));
      if (!kind) { auto* graph=const_cast<ogi_phylo::graph*>(workspace.graph_view(bad,err)); REQUIRE(graph); const auto& mutation=graph->mutations[graph->edges[13].mutation_begin]; graph->alleles[mutation.alleles_begin]=2; }
      larch3::resident_subdag_request all[]{{input.a,requests[0].source_edge},{bad,selected(workspace,bad,false,err)},{bad,selected(workspace,bad,false,err)}}; size_t count=3;
      if (kind>=2) { all[1]={old,1}; count=2; if (kind==3) { const auto swap=all[0]; all[0]=all[1]; all[1]=swap; } }
      const auto current=main.current(),owned=workspace.owned_bytes(),reserved=workspace.reserved_bytes(); fitch_test::frozen frozen{*workspace.graph_view(bad,err)};
      larch3::object_handle output=sentinel; larch3::resident_subdag_final_report report{};
      CHECK(!workspace.merge_subdags_final("retry",input.base,all,count,output,report,err) && equal(output,sentinel) && !report.common.published && !report.common.snapshot_attempted &&
        !report.common.merger.current_bytes && !report.common.output.current_bytes && main.current()==current && workspace.owned_bytes()==owned && workspace.reserved_bytes()==reserved && report.subdags.fragment.problem==err.code);
      const auto& batch=report.subdags.fragment;
      CHECK(report.subdags.unique_donors==2 && report.subdags.donor_validation_attempts==2 && report.subdags.donors_validated==(!kind ? 1u : 2u) && !report.subdags.donor_validation_reuses);
      if (kind<2) CHECK(batch.stage_attempted==2 && batch.staged==1 && !batch.attach_attempted && !batch.final_prefix_nodes && !report.common.inputs[3].attempted && report.subdags.inputs[2].validation_input==1 && !report.subdags.inputs[2].validation_reused);
      else CHECK(batch.staged==2 && batch.attach_attempted==(kind==2 ? 1u : 2u) && batch.attached==(kind==2 ? 0u : 1u));
      CHECK(report.common.added==1+batch.attached && unchanged(*workspace.graph_view(bad,err),frozen));
      for (size_t i=0;i<count;++i) CHECK(report.common.inputs[i+1].attempted==batch.inputs[i].stage_attempted && report.common.inputs[i+1].added==batch.inputs[i].attached && report.common.inputs[i+1].add_ns==batch.inputs[i].stage_ns+batch.inputs[i].attach_ns);
      larch3::object_handle absent{}; CHECK(!workspace.lookup("retry",absent,err)); REQUIRE(workspace.merge_subdags_final("retry",input.base,requests,3,output,report,err) && workspace.drop_graph(output,err) && workspace.drop_graph(bad,err));
    }
    while (workspace.object_count()<16) { char name[32]{}; snprintf(name,sizeof(name),"fill_%llu",(unsigned long long)workspace.object_count()); larch3::object_handle filled{}; REQUIRE(workspace.load(name,paths[0],filled,err)); }
    cheap(workspace,main,"full",input.base,requests,3); workspace.clear(); other.clear();
  }
  CHECK(!main.current() && !other_main.current());
}
void limits_and_alias(const char* const* paths,storage_backend pool,uint32_t workers) {
  for (unsigned mode=0;mode<10;++mode) {
    auto options=larch3_test::options(pool,workers); options.controller_bytes=0; options.aggregate_bytes=sd::none; const auto exact=64*sd::mib+options.merge_bytes+options.output_bytes;
    if (mode<=1) options.aggregate_bytes=exact-(mode==1); if (mode==2 || mode==3) options.merge_bytes=sd::none-64*sd::mib-options.output_bytes+(mode==3);
    if (mode==4) options.merge_bytes=0; if (mode==5) options.merge_bytes=1; if (mode==6) options.output_bytes=1; if (mode==7) options.max_nodes=14; if (mode==8) options.max_edges=22;
    memory_budget main{64*sd::mib}; error err{};
    { larch3::workspace workspace{main,options}; inputs input{}; REQUIRE(prepare(workspace,paths,input,err));
      const larch3::resident_subdag_request requests[]{{input.a,selected(workspace,input.a,true,err)},{input.b,selected(workspace,input.b,false,err)}};
      if (mode==1 || mode==3 || mode==4) CHECK(cheap(workspace,main,"out",input.base,requests,2)==(mode==3 ? errc::overflow : errc::resource_limit));
      else if (mode>=5 && mode<=8) {
        const auto current=main.current(),reserved=workspace.reserved_bytes(); larch3::object_handle output=sentinel; larch3::resident_subdag_final_report report{};
        CHECK(!workspace.merge_subdags_final("out",input.base,requests,2,output,report,err) && equal(output,sentinel) && !report.common.published && !report.common.merger.current_bytes && !report.common.output.current_bytes && main.current()==current && workspace.reserved_bytes()==reserved && err.code==errc::resource_limit);
        if (mode==6) CHECK(report.subdags.fragment.complete && report.common.added==3 && report.common.snapshot_attempted && !report.common.snapshot_complete);
        if (mode==7) CHECK(report.subdags.fragment.staged==1 && !report.subdags.fragment.attach_attempted);
        if (mode==8) CHECK(report.subdags.fragment.staged==2 && report.subdags.fragment.attached==1 && report.common.added==2 && !report.common.snapshot_attempted);
      } else {
        auto output=input.base; larch3::resident_subdag_final_report report{}; REQUIRE(workspace.merge_subdags_final("out",output,requests,2,output,report,err)); reported(report,input.base,requests,2,workers);
        CHECK(report.common.reserved_bytes==(mode==2 ? sd::none : exact)); if (!mode) CHECK(cheap(workspace,main,"held",input.base,requests,2)==errc::resource_limit);
        const auto old=output; REQUIRE(workspace.drop_graph(output,err) && workspace.merge_subdags_final("out",input.base,requests,2,output,report,err)); CHECK(output.slot==old.slot && output.generation>old.generation && !workspace.graph_view(old,err)); REQUIRE(workspace.drop_graph(output,err));
        if (mode==9) {
          const larch3::resident_subdag_request alias[]{{input.base,1}}; REQUIRE(workspace.merge_subdags_final("alias",input.base,alias,1,output,report,err)); reported(report,input.base,alias,1,workers);
          CHECK(report.subdags.unique_donors==1 && report.subdags.donor_validation_attempts==1 && !report.subdags.donor_validation_reuses);
          auto expected=sd::base(); expected.arcs[4].weight=13; memory_budget scratch{32*sd::mib}; CHECK(sd::science(*workspace.graph_view(output,err),expected,scratch,err));
        }
      }
      workspace.clear();
    }
    CHECK(!main.current());
  }
  // Same pointer, distinct runtime boundaries, and all three legal arities.
  auto options=larch3_test::options(pool,workers); memory_budget main{64*sd::mib},scratch{32*sd::mib}; error err{};
  { larch3::workspace workspace{main,options}; inputs input{}; larch3::object_handle donor{}; REQUIRE(prepare(workspace,paths,input,err) && workspace.load("old",paths[4],donor,err));
    const larch3::resident_subdag_request requests[]{{donor,1},{donor,4},{donor,1}};
    for (size_t count=1;count<=3;++count) {
      larch3::object_handle output{}; larch3::resident_subdag_final_report report{}; REQUIRE(workspace.merge_subdags_final("repeated",input.base,requests,count,output,report,err)); reported(report,input.base,requests,count,workers);
      CHECK(report.subdags.unique_donors==1 && report.subdags.donor_validation_reuses==count-1 && report.subdags.fragment.work.local_nodes==8*count && report.subdags.fragment.work.internal_edges==9*count && report.subdags.fragment.work.context_attachments==2*count);
      CHECK(sd::science(*workspace.graph_view(output,err),sd::expected(count>1 ? -3.5f : -0.0f),scratch,err)); REQUIRE(workspace.drop_graph(output,err));
    }
    workspace.clear();
  }
  CHECK(!main.current() && !scratch.current());
}
void retained_and_stop(const char* const* paths,storage_backend pool,uint32_t workers) {
  for (unsigned phase=0;phase<5;++phase) {
    auto options=larch3_test::options(pool,workers); if (phase==3) options.max_node_site_work=1; memory_budget main{64*sd::mib}; error err{};
    { larch3::workspace workspace{main,options}; inputs input{}; larch3::object_handle tree{}; REQUIRE(prepare(workspace,paths,input,err) && workspace.sample("tree",input.base,1979,12,tree,err));
      constexpr uint64_t roots[]{1,1,1,1}; larch3::run_handle run{}; REQUIRE(workspace.begin_run("run",tree,roots,4,2,1,2718,run,err));
      if (phase==3) CHECK(!workspace.advance(run,err)); else { if (phase) REQUIRE(workspace.advance(run,err)); if (phase==2 || phase==4) REQUIRE(workspace.advance(run,err)); }
      larch3::object_handle finished{}; if (phase==4) REQUIRE(workspace.finish("finished",run,finished,err)); const auto* view=workspace.search_view(run,err); REQUIRE(view && view->atlas());
      larch3::run_stats before{},after{}; REQUIRE(workspace.inspect(run,before,err)); charge history[14]{}; const graph* projections[4]{},*outputs[4]{};
      history[0]=observe(*view->atlas()->memory()); history[1]=observe(view->metrics().merge_budget);
      for (unsigned i=0;i<4;++i) { projections[i]=view->projection(i); outputs[i]=view->output(i); for (unsigned p=0;p<3;++p) history[2+i*3+p]=observe(view->graph_budget(i,p)); }
      const auto current=main.current(),reserved=workspace.reserved_bytes(); const larch3::resident_subdag_request requests[]{{input.a,selected(workspace,input.a,true,err)},{input.b,selected(workspace,input.b,false,err)}};
      larch3::object_handle output{}; larch3::resident_subdag_final_report report{}; REQUIRE(workspace.merge_subdags_final("held",input.base,requests,2,output,report,err));
      CHECK(report.common.reserved_bytes==reserved+options.merge_bytes+options.output_bytes && workspace.search_view(run,err)==view && same(history[0],observe(*view->atlas()->memory())) && same(history[1],observe(view->metrics().merge_budget)));
      REQUIRE(workspace.inspect(run,after,err)); CHECK(before.phase==after.phase && before.completed_waves==after.completed_waves && before.completed_trials==after.completed_trials && before.query_count==after.query_count && before.problem==after.problem && before.committed_publications==after.committed_publications && after.reserved_bytes==before.reserved_bytes+options.output_bytes && after.owned_bytes==before.owned_bytes+(main.current()-current)+report.common.output.current_bytes);
      for (unsigned i=0;i<4;++i) { CHECK(view->projection(i)==projections[i] && view->output(i)==outputs[i]); for (unsigned p=0;p<3;++p) CHECK(same(history[2+i*3+p],observe(view->graph_budget(i,p)))); }
      REQUIRE(workspace.retire_run(run,err)); workspace.clear();
    }
    CHECK(!main.current());
  }
  auto options=larch3_test::options(pool,workers); ogi::stop_source stop{}; options.cancellation=stop.get_token(); memory_budget main{64*sd::mib}; error err{};
  { larch3::workspace workspace{main,options}; inputs input{}; REQUIRE(prepare(workspace,paths,input,err)); const larch3::resident_subdag_request requests[]{{input.a,selected(workspace,input.a,true,err)},{input.b,selected(workspace,input.b,false,err)}};
    REQUIRE(stop.request_stop()); const auto history=observe(main); larch3::object_handle output=sentinel; larch3::resident_subdag_final_report report{};
    CHECK(!workspace.merge_subdags_final("stopped",input.base,requests,2,output,report,err) && equal(output,sentinel) && report.common.cancelled && !report.common.workers_used && !report.common.added && !report.subdags.fragment.attempted && same(history,observe(main))); workspace.clear(); }
  CHECK(!main.current());
}
void commands(const char* const* paths,storage_backend pool,uint32_t workers) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*sd::mib},arena{16*sd::mib}; error err{};
  { larch3::workspace workspace{main,options}; inputs input{}; REQUIRE(prepare(workspace,paths,input,err)); const auto a=selected(workspace,input.a,true,err),b=selected(workspace,input.b,false,err);
    larch3::command_frontend frontend{arena}; larch3::dispatch_result result{}; char command[512]{},tail[64]{};
    snprintf(command,sizeof(command),"const prior=1; merge_subdags_final(joined,base,a,%llu,b,",(unsigned long long)a); const auto history=observe(main); REQUIRE(frontend.begin(text(command),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input && !frontend.dispatch(workspace,nullptr,result,err) && !result.committed_commands && same(history,observe(main)));
    const auto pending=frontend.metrics(); snprintf(tail,sizeof(tail),"%llu);",(unsigned long long)b); REQUIRE(frontend.append(text(tail),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready && frontend.metrics().reused_regions>pending.reused_regions && frontend.metrics().invalidated_regions>pending.invalidated_regions);
    REQUIRE(frontend.dispatch(workspace,nullptr,result,err)); CHECK(result.committed_commands==1); larch3::object_handle output{}; REQUIRE(workspace.lookup("joined",output,err) && workspace.drop_graph(output,err)); const auto replay=observe(main);
    REQUIRE(frontend.dispatch(workspace,nullptr,result,err)); CHECK(result.committed_commands==1 && same(replay,observe(main)) && !workspace.lookup("joined",output,err));
    snprintf(command,sizeof(command),"merge_subdags_final(failed,base,a,%llu,b,0); drop(base);",(unsigned long long)a); REQUIRE(frontend.begin(text(command),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready && !frontend.dispatch(workspace,nullptr,result,err) && !result.committed_commands && workspace.graph_view(input.base,err)); const auto failed=observe(main);
    CHECK(!frontend.dispatch(workspace,nullptr,result,err) && same(failed,observe(main)));
    snprintf(command,sizeof(command),"merge_subdags_final(written,base,a,%llu,b,%llu); drop(base);",(unsigned long long)a,(unsigned long long)b); REQUIRE(frontend.begin(text(command),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    FILE* full=fopen("/dev/full","w"); REQUIRE(full); CHECK(!setvbuf(full,nullptr,_IONBF,0)); CHECK(!frontend.dispatch(workspace,full,result,err) && result.committed_commands==1 && err.code==errc::io && workspace.graph_view(input.base,err)); CHECK(!fclose(full));
    REQUIRE(workspace.lookup("written",output,err) && workspace.drop_graph(output,err)); const auto written=observe(main); CHECK(!frontend.dispatch(workspace,nullptr,result,err) && result.committed_commands==1 && same(written,observe(main)) && !workspace.lookup("written",output,err)); workspace.clear();
  }
  CHECK(!main.current() && !arena.current());
}
} // namespace
int main() {
  char directory[]="/tmp/ogi-subdags-final-resident-XXXXXX"; if (!mkdtemp(directory)) { perror("mkdtemp"); return 1; }
  char names[5][512]{},saved[512]{}; const char* paths[5]{};
  for (unsigned i=0;i<5;++i) { snprintf(names[i],sizeof(names[i]),"%s/input%u.pb",directory,i); paths[i]=names[i]; memory_budget memory{32*sd::mib}; graph graph{}; error err{};
    auto literal=i==0 ? sd::base() : i==1 ? sf::first() : i==4 ? sd::donor() : sf::second(); if (i==3) literal.state[7][0]=2;
    if (!sd::tiny::emit(literal,graph,{.memory=&memory},err) || !save_native(graph,paths[i],memory,err)) return 1; }
  snprintf(saved,sizeof(saved),"%s/saved.pb",directory); constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra}; constexpr uint32_t workers[]{1,4}; constexpr bool orders[]{false,true};
  for (auto pool:pools) for (auto count:workers) { for (auto reverse:orders) scientific(paths,saved,pool,count,reverse); preflight_and_failures(paths,pool,count); limits_and_alias(paths,pool,count); retained_and_stop(paths,pool,count); commands(paths,pool,count); }
  for (auto path:paths) CHECK(!unlink(path)); CHECK(!rmdir(directory)); if (!failures) puts("resident final multi-donor DAG science/reuse/report/ownership/quota/run/effects tests passed"); return failures ? 1 : 0;
}
