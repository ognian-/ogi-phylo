#include "final_context_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
int failures{};
void check(bool value,int line) { if (!value) { fprintf(stderr,"resident final-context assertion at %d\n",line); ++failures; } }
#define CHECK(value) check(bool(value),__LINE__)
#define REQUIRE(value) do { if (!(value)) { check(false,__LINE__); return; } } while (false)
constexpr larch3::object_handle sentinel{99,777,nullptr};
bool equal(larch3::object_handle a,larch3::object_handle b) { return a.owner==b.owner && a.slot==b.slot && a.generation==b.generation; }
byte_view text(const char* source) { return {reinterpret_cast<const uint8_t*>(source),strlen(source)}; }
struct charge { uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{}; };
charge observe(const memory_budget& m) { return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()}; }
charge observe(anchored_budget_observation m) { return {m.current,m.peak,m.allocations,m.copies,0,m.scratch_peak}; }
bool same(charge a,charge b) { return a.current==b.current && a.peak==b.peak && a.allocations==b.allocations &&
  a.copies==b.copies && a.scratch==b.scratch && a.scratch_peak==b.scratch_peak; }
bool main_graph_unchanged(const graph& source,const fitch_test::frozen& before) {
  bool same=fitch_test::frozen::size(source)==before.count; if (same) before.transfer(source,nullptr,same);
  return same && !memcmp(&before.metrics,&source.metrics,sizeof(source.metrics)) &&
    !memcmp(&before.genomes,&source.genome_storage.metrics(),sizeof(genome_metrics));
}
uint64_t find(const graph& source,uint8_t a,uint8_t b,uint8_t c) {
  for (uint64_t n=1;n<source.nodes.size();++n) if (source.nodes[n].kind==node_kind::inner &&
    fitch_test::base(source,n,1)==a && fitch_test::base(source,n,2)==b && fitch_test::base(source,n,3)==c) return n;
  return fc::none;
}
struct owned_input { larch3::object_handle source{},parent{},fragment{}; };
bool load_fragment(larch3::workspace& workspace,const char* path,const char* prefix,uint8_t a,uint8_t b,uint8_t c,
                   owned_input& input,error& err) {
  char source[32]{},parent[32]{},fragment[32]{};
  snprintf(source,sizeof(source),"%s_s",prefix); snprintf(parent,sizeof(parent),"%s_p",prefix); snprintf(fragment,sizeof(fragment),"%s",prefix);
  if (!workspace.load(source,path,input.source,err) || !workspace.sample(parent,input.source,1979,12,input.parent,err)) return false;
  const auto* graph=workspace.graph_view(input.parent,err); if (!graph) return false;
  const auto root=find(*graph,a,b,c); larch3::resident_extraction_report report{};
  return root!=fc::none && workspace.extract_clade(fragment,input.parent,root,input.fragment,report,err);
}
struct inputs { larch3::object_handle base{}; owned_input first{},second{}; };
bool prepare(larch3::workspace& workspace,const char* const* paths,bool prerequisite,inputs& input,error& err) {
  return workspace.load("base",paths[0],input.base,err) &&
    load_fragment(workspace,paths[prerequisite ? 3 : 1],"f0",3,1,0,input.first,err) &&
    load_fragment(workspace,paths[prerequisite ? 4 : 2],"f1",0,0,3,input.second,err);
}
void reported(larch3::workspace& workspace,larch3::object_handle output,const inputs& input,
              const larch3::object_handle* requested,size_t count,const larch3::resident_fragment_final_report& report,
              uint32_t workers,uint64_t attachments) {
  const auto& common=report.common; const auto& batch=report.fragments; error err{}; const auto* graph=workspace.graph_view(output,err); REQUIRE(graph);
  CHECK(common.count==count+1 && common.added==count+1 && common.published==1 && common.workers_requested==workers &&
    common.workers_used==1 && common.snapshot_attempted && common.snapshot_complete && common.validated && !common.cancelled &&
    common.merge.graphs_added==1 && common.merge.add_calls==1 && common.merge.add_successes==1 && common.merge.snapshot_calls==1 &&
    !common.merge.fragment_calls && !common.merge.fragment_successes && !common.merge.fragment_context_attachments &&
    !common.merge.anchored_calls && !common.merger.current_bytes && common.output.current_bytes==graph->memory->current());
  CHECK(batch.attempted && batch.complete && batch.count==count && batch.stage_attempted==count && batch.staged==count &&
    batch.attach_attempted==count && batch.attached==count && batch.final_prefix_nodes==graph->nodes.size() &&
    batch.work.context_attachments==attachments && batch.work.context_node_scans==count*(graph->nodes.size()-1) &&
    batch.problem==errc::none && fc::timing(batch));
  CHECK(equal(common.inputs[0].source,input.base) && common.inputs[0].attempted && common.inputs[0].added);
  for (size_t i=0;i<count;++i) CHECK(equal(common.inputs[i+1].source,requested[i]) && common.inputs[i+1].attempted &&
    common.inputs[i+1].added && batch.inputs[i].stage_attempted && batch.inputs[i].staged && batch.inputs[i].attach_attempted &&
    batch.inputs[i].attached && common.inputs[i+1].add_ns==batch.inputs[i].stage_ns+batch.inputs[i].attach_ns);
  for (size_t i=count+1;i<4;++i) CHECK(!common.inputs[i].attempted && !common.inputs[i].added);
  CHECK(common.output_nodes==graph->nodes.size() && common.output_edges==graph->edges.size() &&
    common.validation.nodes_checked==graph->nodes.size() && common.validation.edges_checked==graph->edges.size());
}
void scientific(const char* const* paths,const char* saved,storage_backend pool,uint32_t workers,bool prerequisite,bool reverse) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*fc::mib},scratch{32*fc::mib}; error err{};
  {
    larch3::workspace workspace{main,options}; inputs input{}; REQUIRE(prepare(workspace,paths,prerequisite,input,err));
    fitch_test::frozen base_before{*workspace.graph_view(input.base,err)},a{*workspace.graph_view(input.first.fragment,err)},b{*workspace.graph_view(input.second.fragment,err)};
    const larch3::object_handle requested[]{reverse ? input.second.fragment : input.first.fragment,reverse ? input.first.fragment : input.second.fragment};
    const auto reserved=workspace.reserved_bytes(); larch3::object_handle output=sentinel; larch3::resident_fragment_final_report report{};
    REQUIRE(workspace.merge_fragments_final("joined",input.base,requested,2,output,report,err)); reported(workspace,output,input,requested,2,report,workers,prerequisite ? 2 : 3);
    CHECK(report.common.reserved_bytes==reserved+options.merge_bytes+options.output_bytes && report.common.merge.source_nodes==8 && report.common.merge.source_edges==7);
    const auto expected=prerequisite ? fc::prerequisite_expected() : fc::order_expected();
    CHECK(fc::science(*workspace.graph_view(output,err),expected,scratch,err));
    CHECK(main_graph_unchanged(*workspace.graph_view(input.base,err),base_before));
    CHECK(a.unchanged(*workspace.graph_view(input.first.fragment,err)) && b.unchanged(*workspace.graph_view(input.second.fragment,err)));
    const larch3::object_handle drops[]{input.base,input.first.source,input.first.parent,input.first.fragment,input.second.source,input.second.parent,input.second.fragment};
    for (auto handle:drops) REQUIRE(workspace.drop_graph(handle,err));
    CHECK(fc::science(*workspace.graph_view(output,err),expected,scratch,err)); larch3::resident_validation_report validation{};
    REQUIRE(workspace.validate_graphs(&output,1,validation,err));
    larch3::object_handle sample{}; REQUIRE(workspace.sample("sample",output,1979,12,sample,err));
    CHECK(larch3_test::independent_sample(*workspace.graph_view(output,err),*workspace.graph_view(sample,err),1979,12));
    REQUIRE(workspace.drop_graph(sample,err));
    if (pool==storage_backend::chain && workers==1 && !reverse && !prerequisite) {
      memory_budget writer{128*1024},reload{32*fc::mib}; native_save_metrics metrics{}; input_source source{}; graph loaded{}; const load_options plan{.memory=&reload};
      REQUIRE(workspace.save_graph(output,saved,writer,err,metrics) && source.open(saved,{},reload,err) && load_native(source.view(),plan,loaded,err) && finalize_graph(loaded,plan,err));
      CHECK(fc::science(loaded,expected,scratch,err)); CHECK(!unlink(saved));
    }
    workspace.clear();
  }
  CHECK(!main.current() && !scratch.current());
}
errc cheap(larch3::workspace& workspace,memory_budget& main,const char* destination,larch3::object_handle base,
            const larch3::object_handle* requested,size_t count) {
  const auto before=observe(main); const auto owned=workspace.owned_bytes(),reserved=workspace.reserved_bytes();
  larch3::object_handle output=sentinel; larch3::resident_fragment_final_report report{}; report.common.added=99; report.fragments.complete=true; error err{};
  CHECK(!workspace.merge_fragments_final(destination,base,requested,count,output,report,err) && equal(output,sentinel) &&
    !report.common.added && !report.common.published && !report.common.workers_used && !report.fragments.attempted && !report.fragments.complete &&
    !report.common.merger.current_bytes && !report.common.output.current_bytes && same(before,observe(main)) && workspace.owned_bytes()==owned && workspace.reserved_bytes()==reserved);
  for (const auto& row:report.common.inputs) CHECK(!row.attempted && !row.added);
  return err.code;
}
void failures_and_preflight(const char* const* paths,storage_backend pool,uint32_t workers) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*fc::mib},other_main{64*fc::mib}; error err{};
  {
    larch3::workspace workspace{main,options},other{other_main,options}; inputs input{},foreign{};
    REQUIRE(prepare(workspace,paths,false,input,err) && prepare(other,paths,false,foreign,err));
    const larch3::object_handle requested[]{input.first.fragment,input.second.fragment,input.second.fragment};
    constexpr size_t counts[]{0,4,__SIZE_MAX__}; for (auto count:counts) CHECK(cheap(workspace,main,"out",input.base,requested,count)==errc::resource_limit);
    CHECK(cheap(workspace,main,"out",input.base,nullptr,1)==errc::resource_limit);
    const char* names[]{nullptr,"","bad-name","base"}; for (auto name:names) cheap(workspace,main,name,input.base,requested,3);
    larch3::object_handle stale{}; REQUIRE(workspace.load("stale",paths[0],stale,err) && workspace.drop_graph(stale,err));
    const larch3::object_handle invalid[]{ {},stale,foreign.first.fragment,input.first.parent,{99,1,&workspace} };
    for (auto handle:invalid) for (size_t position=0;position<3;++position) {
      larch3::object_handle copied[]{requested[0],requested[1],requested[2]}; copied[position]=handle; cheap(workspace,main,"out",input.base,copied,3);
    }
    cheap(workspace,main,"out",input.first.fragment,requested,3);
    owned_input invalid_genome{},unmatched{};
    REQUIRE(load_fragment(workspace,paths[5],"bad",3,1,0,invalid_genome,err) && load_fragment(workspace,paths[6],"missing",2,1,0,unmatched,err));
    fitch_test::frozen frozen_a{*workspace.graph_view(input.first.fragment,err)},frozen_b{*workspace.graph_view(input.second.fragment,err)},
      frozen_bad{*workspace.graph_view(invalid_genome.fragment,err)},frozen_unmatched{*workspace.graph_view(unmatched.fragment,err)};
    for (unsigned phase=0;phase<2;++phase) for (size_t failed=0;failed<3;++failed) {
      larch3::object_handle copied[]{requested[0],requested[1],requested[2]}; copied[failed]=phase ? unmatched.fragment : invalid_genome.fragment;
      const auto current=main.current(),reserved=workspace.reserved_bytes(),owned=workspace.owned_bytes();
      larch3::object_handle output=sentinel; larch3::resident_fragment_final_report report{};
      CHECK(!workspace.merge_fragments_final("retry",input.base,copied,3,output,report,err) && equal(output,sentinel) &&
        report.common.count==4 && !report.common.published && !report.common.snapshot_attempted && !report.common.merger.current_bytes &&
        !report.common.output.current_bytes && report.fragments.attempted && !report.fragments.complete &&
        report.fragments.problem!=errc::none && report.fragments.problem==err.code && main.current()==current &&
        workspace.reserved_bytes()==reserved && workspace.owned_bytes()==owned);
      const auto& batch=report.fragments;
      if (!phase) CHECK(batch.stage_attempted==failed+1 && batch.staged==failed && !batch.final_prefix_nodes && !batch.attach_attempted &&
        !batch.attached && report.common.added==1);
      else CHECK(batch.stage_attempted==3 && batch.staged==3 && batch.final_prefix_nodes && batch.attach_attempted==failed+1 &&
        batch.attached==failed && report.common.added==1+failed);
      for (size_t i=0;i<3;++i) {
        CHECK(report.common.inputs[i+1].attempted==(phase || i<=failed));
        CHECK(report.common.inputs[i+1].added==(phase && i<failed));
        CHECK(report.common.inputs[i+1].add_ns==batch.inputs[i].stage_ns+batch.inputs[i].attach_ns);
      }
      CHECK(frozen_a.unchanged(*workspace.graph_view(input.first.fragment,err)) && frozen_b.unchanged(*workspace.graph_view(input.second.fragment,err)) &&
        frozen_bad.unchanged(*workspace.graph_view(invalid_genome.fragment,err)) && frozen_unmatched.unchanged(*workspace.graph_view(unmatched.fragment,err)));
      larch3::object_handle absent{}; CHECK(!workspace.lookup("retry",absent,err));
      REQUIRE(workspace.merge_fragments_final("retry",input.base,requested,3,output,report,err) && workspace.drop_graph(output,err));
    }
    while (workspace.object_count()<16) {
      char name[24]{}; snprintf(name,sizeof(name),"fill_%llu",(unsigned long long)workspace.object_count());
      larch3::object_handle output{}; REQUIRE(workspace.load(name,paths[0],output,err));
    }
    cheap(workspace,main,"full",input.base,requested,3); workspace.clear(); other.clear();
  }
  CHECK(!main.current() && !other_main.current());
}
void limits_and_counts(const char* const* paths,storage_backend pool,uint32_t workers) {
  for (unsigned mode=0;mode<7;++mode) {
    auto options=larch3_test::options(pool,workers); options.controller_bytes=8*fc::mib; options.aggregate_bytes=fc::none;
    const auto exact=64*fc::mib+options.merge_bytes+3*options.output_bytes;
    if (mode<=1) options.aggregate_bytes=exact-(mode==1);
    if (mode==2 || mode==3) options.merge_bytes=fc::none-64*fc::mib-3*options.output_bytes+(mode==3);
    if (mode==4) options.merge_bytes=0; if (mode==5) options.merge_bytes=1; if (mode==6) options.max_nodes=9;
    memory_budget main{64*fc::mib}; error err{};
    {
      larch3::workspace workspace{main,options}; inputs input{}; REQUIRE(prepare(workspace,paths,false,input,err));
      const larch3::object_handle requested[]{input.first.fragment,input.second.fragment,input.second.fragment};
      if (mode==1 || mode==3 || mode==4) CHECK(cheap(workspace,main,"out",input.base,requested,3)==(mode==3 ? errc::overflow : errc::resource_limit));
      else if (mode>=5) {
        larch3::object_handle output=sentinel; larch3::resident_fragment_final_report report{}; const auto current=main.current(),reserved=workspace.reserved_bytes();
        CHECK(!workspace.merge_fragments_final("out",input.base,requested,3,output,report,err) && equal(output,sentinel) &&
          !report.common.published && !report.common.merger.current_bytes && !report.common.output.current_bytes && main.current()==current && workspace.reserved_bytes()==reserved);
        if (mode==6) CHECK(report.fragments.staged==1 && !report.fragments.attach_attempted && report.common.added==1);
      } else {
        for (size_t count=1;count<=3;++count) {
          auto output=input.base; larch3::resident_fragment_final_report report{};
          REQUIRE(workspace.merge_fragments_final("out",output,requested,count,output,report,err));
          reported(workspace,output,input,requested,count,report,workers,count==1 ? 1 : count==2 ? 3 : 5);
          CHECK(report.common.reserved_bytes==(mode==2 ? fc::none : exact));
          if (!mode) CHECK(cheap(workspace,main,"held",input.base,requested,count)==errc::resource_limit);
          const auto old=output; REQUIRE(workspace.drop_graph(output,err) && workspace.merge_fragments_final("out",input.base,requested,count,output,report,err));
          CHECK(output.slot==old.slot && output.generation>old.generation && !workspace.graph_view(old,err)); REQUIRE(workspace.drop_graph(output,err));
        }
      }
      workspace.clear();
    }
    CHECK(!main.current());
  }
  auto options=larch3_test::options(pool,workers); uint64_t cap{}; error err{};
  { memory_budget main{64*fc::mib}; larch3::workspace workspace{main,options}; inputs input{}; REQUIRE(prepare(workspace,paths,false,input,err));
    cap=workspace.graph_view(input.first.fragment,err)->memory->peak(); const auto other=workspace.graph_view(input.second.fragment,err)->memory->peak(); if (other>cap) cap=other; }
  options.output_bytes=cap; memory_budget main{64*fc::mib};
  { larch3::workspace workspace{main,options}; inputs input{}; REQUIRE(prepare(workspace,paths,false,input,err));
    const larch3::object_handle requested[]{input.second.fragment,input.first.fragment}; larch3::object_handle output=sentinel; larch3::resident_fragment_final_report report{};
    const auto current=main.current(),reserved=workspace.reserved_bytes();
    CHECK(!workspace.merge_fragments_final("large",input.base,requested,2,output,report,err) && equal(output,sentinel) &&
      report.fragments.complete && report.common.added==3 && report.common.snapshot_attempted && !report.common.published &&
      !report.common.merger.current_bytes && !report.common.output.current_bytes && err.code==errc::resource_limit && main.current()==current && workspace.reserved_bytes()==reserved);
    workspace.clear(); }
  CHECK(!main.current());
}
void retained_and_stop(const char* const* paths,storage_backend pool,uint32_t workers) {
  for (unsigned phase=0;phase<5;++phase) {
    auto options=larch3_test::options(pool,workers); if (phase==3) options.max_node_site_work=1; memory_budget main{64*fc::mib}; error err{};
    { larch3::workspace workspace{main,options}; inputs input{}; REQUIRE(prepare(workspace,paths,false,input,err));
      constexpr uint64_t roots[]{1,1,1,1}; larch3::run_handle run{}; REQUIRE(workspace.begin_run("run",input.first.parent,roots,4,2,1,2718,run,err));
      if (phase==3) CHECK(!workspace.advance(run,err)); else { if (phase) REQUIRE(workspace.advance(run,err)); if (phase==2 || phase==4) REQUIRE(workspace.advance(run,err)); }
      larch3::object_handle finished{}; if (phase==4) REQUIRE(workspace.finish("finished",run,finished,err));
      const auto* view=workspace.search_view(run,err); REQUIRE(view && view->atlas()); larch3::run_stats before{},after{}; REQUIRE(workspace.inspect(run,before,err));
      charge history[14]{}; const graph* projections[4]{},*outputs[4]{}; history[0]=observe(*view->atlas()->memory()); history[1]=observe(view->metrics().merge_budget);
      for (unsigned i=0;i<4;++i) { projections[i]=view->projection(i); outputs[i]=view->output(i); for (unsigned p=0;p<3;++p) history[2+i*3+p]=observe(view->graph_budget(i,p)); }
      const auto current=main.current(),reserved=workspace.reserved_bytes(); const larch3::object_handle requested[]{input.second.fragment,input.first.fragment};
      larch3::object_handle output{}; larch3::resident_fragment_final_report report{}; REQUIRE(workspace.merge_fragments_final("held",input.base,requested,2,output,report,err));
      CHECK(report.common.reserved_bytes==reserved+options.merge_bytes+options.output_bytes && workspace.search_view(run,err)==view && same(history[0],observe(*view->atlas()->memory())) && same(history[1],observe(view->metrics().merge_budget)));
      REQUIRE(workspace.inspect(run,after,err)); CHECK(before.phase==after.phase && before.completed_waves==after.completed_waves && before.completed_trials==after.completed_trials &&
        before.query_count==after.query_count && before.problem==after.problem && before.committed_publications==after.committed_publications &&
        after.reserved_bytes==before.reserved_bytes+options.output_bytes && after.owned_bytes==before.owned_bytes+(main.current()-current)+report.common.output.current_bytes);
      for (unsigned i=0;i<4;++i) { CHECK(view->projection(i)==projections[i] && view->output(i)==outputs[i]); for (unsigned p=0;p<3;++p) CHECK(same(history[2+i*3+p],observe(view->graph_budget(i,p)))); }
      REQUIRE(workspace.retire_run(run,err)); workspace.clear(); }
    CHECK(!main.current());
  }
  auto options=larch3_test::options(pool,workers); ogi::stop_source stop{}; options.cancellation=stop.get_token(); memory_budget main{64*fc::mib}; error err{};
  { larch3::workspace workspace{main,options}; inputs input{}; REQUIRE(prepare(workspace,paths,false,input,err) && stop.request_stop()); const auto before=observe(main);
    const larch3::object_handle requested[]{input.second.fragment,input.first.fragment}; larch3::object_handle output=sentinel; larch3::resident_fragment_final_report report{};
    CHECK(!workspace.merge_fragments_final("stopped",input.base,requested,2,output,report,err) && equal(output,sentinel) && report.common.cancelled &&
      !report.common.workers_used && !report.common.added && !report.fragments.attempted && same(before,observe(main))); workspace.clear(); }
  CHECK(!main.current());
}
void commands(const char* const* paths,storage_backend pool,uint32_t workers) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*fc::mib},arena{16*fc::mib}; error err{};
  { larch3::workspace workspace{main,options}; inputs input{}; REQUIRE(prepare(workspace,paths,false,input,err)); larch3::command_frontend frontend{arena}; larch3::dispatch_result result{};
    const auto before=observe(main); REQUIRE(frontend.begin(text("const prior=1; merge_fragments_final(joined,base,f1,"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input && !frontend.dispatch(workspace,nullptr,result,err) && !result.committed_commands && same(before,observe(main)));
    const auto pending=frontend.metrics(); REQUIRE(frontend.append(text("f0,f1);"),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready &&
      frontend.metrics().reused_regions>pending.reused_regions && frontend.metrics().invalidated_regions>pending.invalidated_regions);
    REQUIRE(frontend.dispatch(workspace,nullptr,result,err)); CHECK(result.committed_commands==1); larch3::object_handle output{}; REQUIRE(workspace.lookup("joined",output,err));
    const auto stale=output; REQUIRE(workspace.drop_graph(output,err)); const larch3::object_handle requested[]{input.second.fragment,input.first.fragment,input.second.fragment};
    larch3::resident_fragment_final_report report{}; REQUIRE(workspace.merge_fragments_final("joined",input.base,requested,3,output,report,err));
    CHECK(output.slot==stale.slot && output.generation>stale.generation && !workspace.graph_view(stale,err)); const auto replay=observe(main);
    REQUIRE(frontend.dispatch(workspace,nullptr,result,err)); CHECK(result.committed_commands==1 && same(replay,observe(main)));
    REQUIRE(frontend.begin(text("merge_fragments_final(failed,base,f0,f1_p,f1); drop(base);"),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready &&
      !frontend.dispatch(workspace,nullptr,result,err) && !result.committed_commands && workspace.graph_view(input.base,err)); const auto failed=observe(main);
    CHECK(!frontend.dispatch(workspace,nullptr,result,err) && same(failed,observe(main)));
    REQUIRE(frontend.begin(text("merge_fragments_final(written,base,f1,f0,f1); drop(base);"),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    FILE* full=fopen("/dev/full","w"); REQUIRE(full); CHECK(!setvbuf(full,nullptr,_IONBF,0));
    CHECK(!frontend.dispatch(workspace,full,result,err) && result.committed_commands==1 && err.code==errc::io && workspace.graph_view(input.base,err)); CHECK(!fclose(full));
    REQUIRE(workspace.lookup("written",output,err) && workspace.drop_graph(output,err)); const auto written=observe(main);
    CHECK(!frontend.dispatch(workspace,nullptr,result,err) && result.committed_commands==1 && same(written,observe(main)) && !workspace.lookup("written",output,err)); workspace.clear(); }
  CHECK(!main.current() && !arena.current());
}
} // namespace
int main() {
  char directory[]="/tmp/ogi-final-context-resident-XXXXXX"; if (!mkdtemp(directory)) { perror("mkdtemp"); return 1; }
  char names[7][512]{},saved[512]{}; const char* paths[7]{};
  const unsigned variants[]{0,3,4,1,2,5};
  for (unsigned i=0;i<7;++i) {
    snprintf(names[i],sizeof(names[i]),"%s/input%u.pb",directory,i); paths[i]=names[i]; memory_budget memory{32*fc::mib}; graph graph{}; error err{};
    if (!fc::emit(i==6 ? fc::unmatched() : fc::four(variants[i]),graph,{.memory=&memory},err) || !save_native(graph,paths[i],memory,err)) return 1;
  }
  snprintf(saved,sizeof(saved),"%s/saved.pb",directory); constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra}; constexpr uint32_t workers[]{1,4}; constexpr bool orders[]{false,true};
  for (auto pool:pools) for (auto count:workers) {
    for (bool reverse:orders) { scientific(paths,saved,pool,count,false,reverse); scientific(paths,saved,pool,count,true,reverse); }
    failures_and_preflight(paths,pool,count); limits_and_counts(paths,pool,count); retained_and_stop(paths,pool,count); commands(paths,pool,count);
  }
  for (auto path:paths) CHECK(!unlink(path)); CHECK(!rmdir(directory));
  if (!failures) puts("resident request-final contexts literal/report/ownership/failure/command tests passed"); return failures ? 1 : 0;
}
