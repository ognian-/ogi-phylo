// Reuse the reviewed literal scientific model, never its old matrix/runner.
#define main context_fragment_matrix_not_invoked
#include "test_context_fragments.cpp"
#undef main
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <unistd.h>

namespace {
#define REQUIRE(value) do { if (!(value)) { check(false, __LINE__); return; } } while (false)
constexpr uint64_t cf_mib = uint64_t{1} << 20;
constexpr larch3::object_handle cf_sentinel{99, 777, nullptr};
bool cf_equal(larch3::object_handle a, larch3::object_handle b) {
  return a.slot == b.slot && a.generation == b.generation && a.owner == b.owner;
}
byte_view cf_text(const char* value) {
  return {reinterpret_cast<const uint8_t*>(value), strlen(value)};
}
load_options cf_options(memory_budget& memory, const larch3::workspace_options& options) {
  return {.memory=&memory, .storage=options.storage, .workers=1,
    .max_nodes=options.max_nodes, .max_edges=options.max_edges};
}
struct cf_charge { uint64_t current{}, peak{}, allocations{}, copies{}, scratch{}, scratch_peak{}; };
cf_charge cf_observe(const memory_budget& memory) {
  return {memory.current(), memory.peak(), memory.allocation_count(), memory.tracked_copy_bytes(),
    memory.scratch_current(), memory.scratch_peak()};
}
bool cf_same(cf_charge a, cf_charge b) {
  return a.current==b.current && a.peak==b.peak && a.allocations==b.allocations &&
    a.copies==b.copies && a.scratch==b.scratch && a.scratch_peak==b.scratch_peak;
}
cf_charge cf_observe(anchored_budget_observation memory) {
  return {memory.current,memory.peak,memory.allocations,memory.copies,0,memory.scratch_peak};
}
bool cf_main_graph_unchanged(const graph& source, const fitch_test::frozen& before) {
  // A loaded graph shares MAIN with every resident wrapper. New independent
  // output descriptors change MAIN history, not this graph's bytes or metrics.
  bool equal=fitch_test::frozen::size(source)==before.count;
  if (equal) before.transfer(source,nullptr,equal);
  return equal && !memcmp(&before.metrics,&source.metrics,sizeof(source.metrics)) &&
    !memcmp(&before.genomes,&source.genome_storage.metrics(),sizeof(genome_metrics));
}
model cf_template(unsigned variant=0) {
  auto result=base_model(1);
  result.state[2][0]=3; result.state[2][1]=1; // T is absent from BASE.
  result.arcs[1].weight=-0.0f;
  result.arcs[3].weight=5.0f; result.arcs[4].weight=6.0f;
  if (variant==1) result.name[3]='d'; // Unknown identity.
  if (variant==2) result.state[3][0]=2; // Known identity, different fixed genome.
  if (variant==3) { // Proper {a,c} fragment; BASE has no matching partition.
    result.name[4]='c'; result.name[5]='b';
  }
  if (variant==5) { // Existing canonical root, not a new-structure promise.
    result.state[2][0]=0; result.state[2][1]=0;
  }
  return result;
}
bool cf_fixture(const char* path, unsigned variant) {
  memory_budget memory{32*cf_mib}; graph input{}; error err{};
  auto value=variant==0 ? base_model() : cf_template(variant-1);
  if (!emit(value,input,{.memory=&memory},err)) return false;
  // Cached genomes are not serialized. The changed reference is loaded and
  // projected afresh by the real loader; no resident const view is mutated.
  if (variant==5) input.strings[2]='C';
  return save_native(input,path,memory,err);
}
struct cf_inputs { larch3::object_handle base{}, source{}, parent{}, fragment{}; };
bool cf_prepare(larch3::workspace& workspace, const char* base, const char* source,
                cf_inputs& inputs, error& err, uint64_t node=2) {
  larch3::resident_extraction_report report{};
  larch3::resident_sample_report sampled{}; larch3::object_handle outputs[4]{};
  if (!workspace.load("base",base,inputs.base,err) ||
      !workspace.load("template",source,inputs.source,err) ||
      !workspace.sample_trees("parent",inputs.source,1979,12,1,outputs,sampled,err)) return false;
  inputs.parent=outputs[0];
  return workspace.extract_clade("fragment",inputs.parent,node,inputs.fragment,report,err);
}
bool cf_kind(const larch3::workspace& workspace, larch3::object_handle handle,
             larch3::object_kind expected) {
  larch3::workspace_snapshot inventory{}; error err{};
  if (!workspace.list_objects(inventory,err)) return false;
  for (uint64_t i=0;i<inventory.graph_count;++i)
    if (cf_equal(inventory.graphs[i].handle,handle)) return inventory.graphs[i].kind==expected;
  return false;
}
void cf_report(larch3::workspace& workspace, larch3::object_handle output,
               const cf_inputs& inputs, const larch3::resident_merge_report& report,
               uint32_t workers, uint64_t attachments=2) {
  error err{}; const auto* graph=workspace.graph_view(output,err); REQUIRE(graph);
  CHECK(report.count==2 && report.added==2 && report.published==1 && report.workers_requested==workers &&
    report.workers_used==1 && report.snapshot_attempted && report.snapshot_complete && report.validated &&
    !report.cancelled && cf_equal(report.inputs[0].source,inputs.base) &&
    cf_equal(report.inputs[1].source,inputs.fragment));
  for (unsigned i=0;i<2;++i) CHECK(report.inputs[i].attempted && report.inputs[i].added &&
    report.inputs[i].problem==errc::none && !report.inputs[i].problem_offset &&
    report.inputs[i].add_ns<=report.total_ns);
  CHECK(!report.inputs[2].attempted && !report.inputs[3].attempted &&
    report.merge.graphs_added==1 && report.merge.add_calls==1 && report.merge.add_successes==1 &&
    !report.merge.add_failures && report.merge.fragment_calls==1 && report.merge.fragment_successes==1 &&
    !report.merge.fragment_failures && report.merge.fragment_context_attachments==attachments &&
    !report.merge.anchored_calls && !report.merge.anchored_logical_nodes && !report.merge.anchored_logical_edges &&
    report.merge.snapshot_calls==1 && !report.merger.current_bytes &&
    report.output.current_bytes==graph->memory->current() && report.output.current_bytes>0 &&
    report.output_nodes==graph->nodes.size() && report.output_edges==graph->edges.size() &&
    report.output_mutations==graph->mutations.size() && report.output_alleles==graph->alleles.size() &&
    report.validation.nodes_checked==graph->nodes.size() && report.validation.edges_checked==graph->edges.size() &&
    cf_kind(workspace,output,larch3::object_kind::merged_result));
  envelope(report.merge);
}
void cf_scientific(const char* const* paths, const char* saved, storage_backend pool, uint32_t workers) {
  auto options=larch3_test::options(pool,workers);
  memory_budget main{64*cf_mib},scratch{32*cf_mib}; error err{};
  {
    larch3::workspace workspace{main,options}; cf_inputs inputs{};
    REQUIRE(cf_prepare(workspace,paths[0],paths[1],inputs,err));
    const auto* base=workspace.graph_view(inputs.base,err);
    const auto* fragment=workspace.graph_view(inputs.fragment,err); REQUIRE(base && fragment);
    CHECK(science(*base,base_model(),scratch,err) && fragment->nodes.size()==4 &&
      fitch_test::base(*fragment,0,1)==1 && fitch_test::base(*fragment,1,1)==3 &&
      fitch_test::base(*fragment,1,2)==1);
    fitch_test::frozen base_before{*base}, fragment_before{*fragment};
    const auto history=cf_observe(*fragment->memory); const auto reserved=workspace.reserved_bytes();
    auto expected=base_model(); add_expected_fragment(expected,2);
    larch3::object_handle output=cf_sentinel; larch3::resident_merge_report report{};
    REQUIRE(workspace.merge_fragment("joined",inputs.base,inputs.fragment,output,report,err));
    cf_report(workspace,output,inputs,report,workers);
    CHECK(report.reserved_bytes==reserved+options.merge_bytes+options.output_bytes);
    CHECK(workspace.reserved_bytes()==reserved+options.output_bytes);
    CHECK(report.merge.source_nodes==7); CHECK(report.merge.source_edges==8);
    CHECK(report.merge.fragment_local_nodes==3); CHECK(report.merge.fragment_internal_edges==2);
    CHECK(report.merge.fragment_context_node_scans==6);
    CHECK(report.output_nodes==8); CHECK(report.output_edges==12);
    CHECK(science(*workspace.graph_view(output,err),expected,scratch,err));
    CHECK(cf_main_graph_unchanged(*base,base_before));
    CHECK(fragment_before.unchanged(*fragment));
    CHECK(cf_same(history,cf_observe(*fragment->memory)));
    // Repeated ingestion is scientific idempotence, with new LOCAL history.
    auto repeated=inputs; repeated.base=output; larch3::object_handle again{};
    REQUIRE(workspace.merge_fragment("again",repeated.base,repeated.fragment,again,report,err));
    cf_report(workspace,again,repeated,report,workers);
    CHECK(science(*workspace.graph_view(again,err),expected,scratch,err) &&
      report.merge.source_nodes==8 && report.merge.source_edges==12);
    REQUIRE(workspace.drop_graph(again,err));
    // By-value input permits natural caller result-variable reuse.
    auto alias=inputs.base;
    REQUIRE(workspace.merge_fragment("alias",alias,inputs.fragment,alias,report,err));
    CHECK(!cf_equal(alias,inputs.base) && science(*workspace.graph_view(alias,err),expected,scratch,err));
    REQUIRE(workspace.drop_graph(alias,err));
    const larch3::object_handle drops[]{inputs.base,inputs.source,inputs.parent,inputs.fragment};
    for (auto handle:drops) REQUIRE(workspace.drop_graph(handle,err));
    CHECK(science(*workspace.graph_view(output,err),expected,scratch,err));
    larch3::resident_validation_report validated{};
    REQUIRE(workspace.validate_graphs(&output,1,validated,err));
    for (uint64_t id=0;id<8;++id) {
      larch3::object_handle sample{};
      REQUIRE(workspace.sample("sample",output,1979,id,sample,err));
      CHECK(larch3_test::independent_sample(*workspace.graph_view(output,err),
        *workspace.graph_view(sample,err),1979,id));
      REQUIRE(workspace.drop_graph(sample,err));
    }
    if (pool==storage_backend::chain && workers==1) {
      memory_budget writer{128*1024},loaded_memory{32*cf_mib}; native_save_metrics metrics{};
      input_source input{}; graph reloaded{};
      REQUIRE(workspace.save_graph(output,saved,writer,err,metrics) &&
        input.open(saved,{},loaded_memory,err) &&
        load_native(input.view(),cf_options(loaded_memory,options),reloaded,err) &&
        finalize_graph(reloaded,cf_options(loaded_memory,options),err));
      CHECK(science(reloaded,expected,scratch,err) && !writer.current()); CHECK(!unlink(saved));
    }
    workspace.clear();
  }
  CHECK(!main.current() && !scratch.current());
}
errc cf_cheap(larch3::workspace& workspace, memory_budget& main, const char* name,
              larch3::object_handle base, larch3::object_handle fragment) {
  const auto history=cf_observe(main); const auto owned=workspace.owned_bytes();
  const auto reserved=workspace.reserved_bytes(), count=workspace.object_count();
  larch3::object_handle result=cf_sentinel; larch3::resident_merge_report report{}; error err{};
  report.added=report.published=99; report.workers_used=99;
  CHECK(!workspace.merge_fragment(name,base,fragment,result,report,err) && cf_equal(result,cf_sentinel) &&
    report.count==2 && !report.added && !report.published && !report.workers_used &&
    !report.inputs[0].attempted && !report.inputs[1].attempted && !report.snapshot_attempted &&
    !report.merger.current_bytes && !report.output.current_bytes && cf_same(history,cf_observe(main)) &&
    workspace.owned_bytes()==owned && workspace.reserved_bytes()==reserved && workspace.object_count()==count);
  return err.code;
}
void cf_failures(const char* const* paths, storage_backend pool, uint32_t workers) {
  auto options=larch3_test::options(pool,workers);
  memory_budget main{64*cf_mib},foreign_main{64*cf_mib}; error err{};
  {
    larch3::workspace workspace{main,options},foreign{foreign_main,options}; cf_inputs inputs{},other{};
    REQUIRE(cf_prepare(workspace,paths[0],paths[1],inputs,err) &&
      cf_prepare(foreign,paths[0],paths[1],other,err));
    const char* names[]{nullptr,"","bad-name","base"};
    for (auto name:names) cf_cheap(workspace,main,name,inputs.base,inputs.fragment);
    char long_name[65]{}; memset(long_name,'x',64); cf_cheap(workspace,main,long_name,inputs.base,inputs.fragment);
    larch3::object_handle stale{}; REQUIRE(workspace.load("stale",paths[0],stale,err) && workspace.drop_graph(stale,err));
    const larch3::object_handle wrong[]{ {}, stale, other.base, {99,1,&workspace},
      {inputs.base.slot,inputs.base.generation+1,&workspace} };
    for (auto handle:wrong) {
      cf_cheap(workspace,main,"out",handle,inputs.fragment);
      cf_cheap(workspace,main,"out",inputs.base,handle);
    }
    cf_cheap(workspace,main,"out",inputs.fragment,inputs.fragment);
    cf_cheap(workspace,main,"out",inputs.base,inputs.parent);
    // Each failure is entered AFTER the successful ordinary BASE ingestion.
    for (unsigned variant=2;variant<=5;++variant) {
      larch3::object_handle source{},parent{},fragment{}; larch3::resident_extraction_report extracted{};
      REQUIRE(workspace.load("bad_source",paths[variant],source,err) &&
        workspace.sample("bad_parent",source,1979,12,parent,err) &&
        workspace.extract_clade("bad_fragment",parent,2,fragment,extracted,err));
      const auto owned=workspace.owned_bytes(), reserved=workspace.reserved_bytes();
      const auto current=main.current(); const auto history=cf_observe(*workspace.graph_view(fragment,err)->memory);
      larch3::object_handle output=cf_sentinel; larch3::resident_merge_report report{};
      CHECK(!workspace.merge_fragment("retry",inputs.base,fragment,output,report,err) &&
        cf_equal(output,cf_sentinel) && report.count==2 && report.added==1 && !report.published &&
        report.workers_used==1 && report.inputs[0].attempted && report.inputs[0].added &&
        report.inputs[1].attempted && !report.inputs[1].added && report.inputs[1].problem!=errc::none &&
        report.merge.graphs_added==1 && report.merge.add_calls==1 && report.merge.add_successes==1 &&
        report.merge.fragment_calls==1 && report.merge.fragment_failures==1 &&
        !report.snapshot_attempted && !report.merger.current_bytes && !report.output.current_bytes &&
        workspace.owned_bytes()==owned && workspace.reserved_bytes()==reserved && main.current()==current &&
        cf_same(history,cf_observe(*workspace.graph_view(fragment,err)->memory)));
      larch3::object_handle absent{}; CHECK(!workspace.lookup("retry",absent,err));
      REQUIRE(workspace.merge_fragment("retry",inputs.base,inputs.fragment,output,report,err) &&
        workspace.drop_graph(output,err) && workspace.drop_graph(fragment,err) &&
        workspace.drop_graph(parent,err) && workspace.drop_graph(source,err));
    }
    // Preexisting fragment root exercises minimum/first-equal signed zero.
    larch3::object_handle source{},parent{},fragment{},output{}; larch3::resident_extraction_report extracted{};
    REQUIRE(workspace.load("existing_source",paths[6],source,err) &&
      workspace.sample("existing_parent",source,1979,12,parent,err) &&
      workspace.extract_clade("existing_fragment",parent,2,fragment,extracted,err));
    larch3::resident_merge_report report{}; REQUIRE(workspace.merge_fragment("existing",inputs.base,fragment,output,report,err));
    auto expected=base_model(); add_expected_fragment(expected,2,true);
    memory_budget scratch{32*cf_mib}; CHECK(science(*workspace.graph_view(output,err),expected,scratch,err));
    while (workspace.object_count()<16) {
      char name[32]{}; snprintf(name,sizeof(name),"fill_%llu",(unsigned long long)workspace.object_count());
      larch3::object_handle handle{}; REQUIRE(workspace.load(name,paths[0],handle,err));
    }
    cf_cheap(workspace,main,"full",inputs.base,inputs.fragment);
    workspace.clear(); foreign.clear();
  }
  CHECK(!main.current() && !foreign_main.current());
}
void cf_limits(const char* const* paths, storage_backend pool, uint32_t workers) {
  for (unsigned mode=0;mode<8;++mode) {
    auto options=larch3_test::options(pool,workers); options.aggregate_bytes=absent;
    // Earlier extraction needs a real controller. Keep it smaller than this
    // operation's merger so exact-1 fails HERE, not during fixture preparation.
    options.controller_bytes=8*cf_mib;
    // Source, parent and fragment consume two output LIMITs before composition.
    const auto exact=64*cf_mib+options.merge_bytes+3*options.output_bytes;
    if (mode==0 || mode==1) options.aggregate_bytes=exact-(mode==1);
    if (mode==2 || mode==3) options.merge_bytes=absent-64*cf_mib-3*options.output_bytes+(mode==3);
    if (mode==4) options.merge_bytes=0;
    if (mode==5) options.merge_bytes=1;
    if (mode==6) options.max_nodes=7;
    if (mode==7) options.max_edges=8;
    memory_budget main{64*cf_mib}; error err{};
    {
      larch3::workspace workspace{main,options}; cf_inputs inputs{};
      REQUIRE(cf_prepare(workspace,paths[0],paths[1],inputs,err));
      larch3::object_handle output=cf_sentinel; larch3::resident_merge_report report{};
      const auto reserved=workspace.reserved_bytes(), owned=workspace.owned_bytes(), current=main.current();
      if (mode==1 || mode==3 || mode==4) {
        CHECK(cf_cheap(workspace,main,"limited",inputs.base,inputs.fragment)==
          (mode==3 ? errc::overflow : errc::resource_limit));
      } else if (mode>=5) {
        CHECK(!workspace.merge_fragment("limited",inputs.base,inputs.fragment,output,report,err) &&
          cf_equal(output,cf_sentinel) && !report.published && !report.merger.current_bytes &&
          !report.output.current_bytes && workspace.reserved_bytes()==reserved &&
          workspace.owned_bytes()==owned && main.current()==current);
        if (mode>=6) CHECK(report.added==1 && report.inputs[0].added &&
          report.inputs[1].attempted && !report.inputs[1].added && !report.snapshot_attempted);
      } else {
        REQUIRE(workspace.merge_fragment("limited",inputs.base,inputs.fragment,output,report,err));
        cf_report(workspace,output,inputs,report,workers);
        CHECK(report.reserved_bytes==(mode==2 ? absent : options.aggregate_bytes));
        if (mode==0) CHECK(cf_cheap(workspace,main,"held",inputs.base,inputs.fragment)==errc::resource_limit);
        const auto stale=output; REQUIRE(workspace.drop_graph(output,err) &&
          workspace.merge_fragment("limited",inputs.base,inputs.fragment,output,report,err));
        CHECK(output.slot==stale.slot && output.generation>stale.generation && !workspace.graph_view(stale,err));
      }
      workspace.clear();
    }
    CHECK(!main.current());
  }
  auto options=larch3_test::options(pool,workers); ogi::stop_source stop{};
  options.cancellation=stop.get_token(); memory_budget main{64*cf_mib}; error err{};
  {
    larch3::workspace workspace{main,options}; cf_inputs inputs{};
    REQUIRE(cf_prepare(workspace,paths[0],paths[1],inputs,err) && stop.request_stop());
    const auto before=cf_observe(main); const auto reserved=workspace.reserved_bytes();
    larch3::object_handle output=cf_sentinel; larch3::resident_merge_report report{};
    CHECK(!workspace.merge_fragment("stopped",inputs.base,inputs.fragment,output,report,err) &&
      cf_equal(output,cf_sentinel) && report.cancelled && !report.workers_used && !report.added &&
      !report.published && !report.inputs[0].attempted && !report.inputs[1].attempted &&
      cf_same(before,cf_observe(main)) && workspace.reserved_bytes()==reserved);
    workspace.clear();
  }
  CHECK(!main.current());
}
void cf_output_limit(const char* const* paths, storage_backend pool, uint32_t workers) {
  auto options=larch3_test::options(pool,workers); error err{}; uint64_t cap{};
  {
    memory_budget main{64*cf_mib}; larch3::workspace workspace{main,options}; cf_inputs inputs{};
    REQUIRE(cf_prepare(workspace,paths[0],paths[1],inputs,err));
    cap=workspace.graph_view(inputs.parent,err)->memory->peak();
    const auto fragment_peak=workspace.graph_view(inputs.fragment,err)->memory->peak();
    if (fragment_peak>cap) cap=fragment_peak;
  }
  options.output_bytes=cap; memory_budget main{64*cf_mib};
  {
    larch3::workspace workspace{main,options}; cf_inputs inputs{};
    REQUIRE(cf_prepare(workspace,paths[0],paths[1],inputs,err));
    const auto owned=workspace.owned_bytes(),reserved=workspace.reserved_bytes(),current=main.current();
    larch3::object_handle output=cf_sentinel; larch3::resident_merge_report report{};
    CHECK(!workspace.merge_fragment("too_big",inputs.base,inputs.fragment,output,report,err) &&
      cf_equal(output,cf_sentinel) && report.added==2 && report.snapshot_attempted && !report.published &&
      !report.merger.current_bytes && !report.output.current_bytes && err.code==errc::resource_limit &&
      workspace.owned_bytes()==owned && workspace.reserved_bytes()==reserved && main.current()==current);
    workspace.clear();
  }
  CHECK(!main.current());
}
void cf_retained(const char* const* paths, storage_backend pool, uint32_t workers) {
  for (unsigned phase=0;phase<5;++phase) {
    auto options=larch3_test::options(pool,workers);
    if (phase==3) options.max_node_site_work=1;
    memory_budget main{64*cf_mib}; error err{};
    {
      larch3::workspace workspace{main,options}; cf_inputs inputs{};
      REQUIRE(cf_prepare(workspace,paths[0],paths[1],inputs,err));
      constexpr uint64_t roots[]{1,1,1,1}; larch3::run_handle run{};
      REQUIRE(workspace.begin_run("run",inputs.parent,roots,4,2,1,2718,run,err));
      if (phase==3) CHECK(!workspace.advance(run,err));
      else {
        if (phase) REQUIRE(workspace.advance(run,err));
        if (phase==2 || phase==4) REQUIRE(workspace.advance(run,err));
      }
      larch3::object_handle finished{};
      if (phase==4) REQUIRE(workspace.finish("finished",run,finished,err));
      const auto* view=workspace.search_view(run,err); REQUIRE(view && view->atlas());
      larch3::run_stats before{},after{}; REQUIRE(workspace.inspect(run,before,err));
      const graph* projections[4]{},*outputs[4]{}; cf_charge history[14]{};
      history[0]=cf_observe(*view->atlas()->memory()); history[1]=cf_observe(view->metrics().merge_budget);
      for (unsigned i=0;i<4;++i) {
        projections[i]=view->projection(i); outputs[i]=view->output(i);
        for (unsigned p=0;p<3;++p) history[2+i*3+p]=cf_observe(view->graph_budget(i,p));
      }
      const auto reserved=workspace.reserved_bytes(),main_current=main.current();
      larch3::object_handle output{};
      larch3::resident_merge_report report{};
      REQUIRE(workspace.merge_fragment("joined",inputs.base,inputs.fragment,output,report,err));
      cf_report(workspace,output,inputs,report,workers);
      CHECK(report.reserved_bytes==reserved+options.merge_bytes+options.output_bytes &&
        workspace.search_view(run,err)==view && cf_same(history[0],cf_observe(*view->atlas()->memory())) &&
        cf_same(history[1],cf_observe(view->metrics().merge_budget)));
      REQUIRE(workspace.inspect(run,after,err));
      CHECK(before.phase==after.phase && before.completed_waves==after.completed_waves &&
        before.completed_trials==after.completed_trials && before.query_count==after.query_count &&
        before.problem==after.problem && before.committed_publications==after.committed_publications);
      // run_stats documents WHOLE-workspace ownership, not just this run. The
      // new independent output and its MAIN descriptors legitimately appear.
      CHECK(after.reserved_bytes==before.reserved_bytes+options.output_bytes);
      CHECK(after.owned_bytes==before.owned_bytes+(main.current()-main_current)+report.output.current_bytes);
      for (unsigned i=0;i<4;++i) {
        CHECK(view->projection(i)==projections[i] && view->output(i)==outputs[i]);
        for (unsigned p=0;p<3;++p) CHECK(cf_same(history[2+i*3+p],cf_observe(view->graph_budget(i,p))));
      }
      REQUIRE(workspace.retire_run(run,err)); workspace.clear();
    }
    CHECK(!main.current());
  }
}
void cf_commands(const char* const* paths, storage_backend pool, uint32_t workers) {
  auto options=larch3_test::options(pool,workers);
  memory_budget main{64*cf_mib},arena{16*cf_mib}; error err{};
  {
    larch3::workspace workspace{main,options}; cf_inputs inputs{};
    REQUIRE(cf_prepare(workspace,paths[0],paths[1],inputs,err));
    larch3::command_frontend frontend{arena}; larch3::dispatch_result result{};
    const auto before=cf_observe(main);
    REQUIRE(frontend.begin(cf_text("const prior=1; merge_fragment(\njoined,base,"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input &&
      !frontend.dispatch(workspace,nullptr,result,err) && !result.committed_commands &&
      cf_same(before,cf_observe(main)));
    const auto pending=frontend.metrics(); REQUIRE(frontend.append(cf_text("\nfragment);"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready &&
      frontend.metrics().reused_regions>pending.reused_regions &&
      frontend.metrics().invalidated_regions>pending.invalidated_regions);
    REQUIRE(frontend.dispatch(workspace,nullptr,result,err)); CHECK(result.committed_commands==1);
    larch3::object_handle joined{}; REQUIRE(workspace.lookup("joined",joined,err));
    auto expected=base_model(); add_expected_fragment(expected,2); memory_budget scratch{32*cf_mib};
    CHECK(science(*workspace.graph_view(joined,err),expected,scratch,err));
    const auto stale=joined; REQUIRE(workspace.drop_graph(joined,err));
    larch3::resident_merge_report report{};
    REQUIRE(workspace.merge_fragment("joined",inputs.base,inputs.fragment,joined,report,err));
    CHECK(joined.slot==stale.slot && joined.generation>stale.generation && !workspace.graph_view(stale,err));
    const auto replay=cf_observe(main); REQUIRE(frontend.dispatch(workspace,nullptr,result,err));
    CHECK(result.committed_commands==1 && cf_same(replay,cf_observe(main)));
    REQUIRE(frontend.begin(cf_text("merge_fragment(failed,base,parent_0); drop(base);"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready &&
      !frontend.dispatch(workspace,nullptr,result,err) && !result.committed_commands &&
      workspace.graph_view(inputs.base,err));
    const auto failed=cf_observe(main); CHECK(!frontend.dispatch(workspace,nullptr,result,err) &&
      cf_same(failed,cf_observe(main)) && workspace.graph_view(inputs.base,err));
    REQUIRE(frontend.begin(cf_text("merge_fragment(written,base,fragment); drop(base);"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    FILE* full=fopen("/dev/full","w"); REQUIRE(full); CHECK(!setvbuf(full,nullptr,_IONBF,0));
    CHECK(!frontend.dispatch(workspace,full,result,err) && result.committed_commands==1 &&
      err.code==errc::io && workspace.graph_view(inputs.base,err)); CHECK(!fclose(full));
    REQUIRE(workspace.lookup("written",joined,err) && workspace.drop_graph(joined,err));
    const auto written=cf_observe(main);
    CHECK(!frontend.dispatch(workspace,nullptr,result,err) && result.committed_commands==1 &&
      cf_same(written,cf_observe(main)) && !workspace.lookup("written",joined,err));
    workspace.clear();
  }
  CHECK(!main.current() && !arena.current());
}
} // namespace

int main() {
  char directory[]="/tmp/ogi-resident-fragment-XXXXXX";
  if (!mkdtemp(directory)) { perror("mkdtemp"); return 1; }
  char files[7][512]{},saved[512]{}; const char* paths[7]{};
  for (unsigned i=0;i<7;++i) {
    snprintf(files[i],sizeof(files[i]),"%s/input_%u.pb",directory,i); paths[i]=files[i];
    if (!cf_fixture(paths[i],i)) { fprintf(stderr,"resident fragment fixture %u failed\n",i); return 1; }
  }
  snprintf(saved,sizeof(saved),"%s/saved.pb",directory);
  constexpr uint32_t workers[]{1,4};
  for (auto pool:pools) for (auto count:workers) {
    cf_scientific(paths,saved,pool,count); cf_failures(paths,pool,count);
    cf_limits(paths,pool,count); cf_output_limit(paths,pool,count); cf_retained(paths,pool,count);
    cf_commands(paths,pool,count);
  }
  for (auto path:paths) CHECK(!unlink(path)); CHECK(!rmdir(directory));
  if (!failures) puts("resident fragment-context independent science/lifetime/failure/command tests passed");
  return failures ? 1 : 0;
}
