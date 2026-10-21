// Reuse literal scientific definitions, never the historical matrix/runner.
#define main context_fragment_matrix_not_invoked
#include "test_context_fragments.cpp"
#undef main
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <unistd.h>

namespace {
#define REQUIRE(value) do { if (!(value)) { check(false,__LINE__); return; } } while (false)
constexpr uint64_t bf_mib=uint64_t{1}<<20;
constexpr larch3::object_handle bf_sentinel{99,777,nullptr};
bool bf_equal(larch3::object_handle a,larch3::object_handle b) {
  return a.owner==b.owner && a.slot==b.slot && a.generation==b.generation;
}
byte_view bf_text(const char* text) { return {reinterpret_cast<const uint8_t*>(text),strlen(text)}; }
struct bf_charge { uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{}; };
bf_charge bf_observe(const memory_budget& memory) {
  return {memory.current(),memory.peak(),memory.allocation_count(),memory.tracked_copy_bytes(),
    memory.scratch_current(),memory.scratch_peak()};
}
bf_charge bf_observe(anchored_budget_observation memory) {
  return {memory.current,memory.peak,memory.allocations,memory.copies,0,memory.scratch_peak};
}
bool bf_same(bf_charge a,bf_charge b) {
  return a.current==b.current && a.peak==b.peak && a.allocations==b.allocations && a.copies==b.copies &&
    a.scratch==b.scratch && a.scratch_peak==b.scratch_peak;
}
bool bf_main_unchanged(const graph& source,const fitch_test::frozen& before) {
  bool equal=fitch_test::frozen::size(source)==before.count;
  if (equal) before.transfer(source,nullptr,equal);
  return equal && !memcmp(&before.metrics,&source.metrics,sizeof(source.metrics)) &&
    !memcmp(&before.genomes,&source.genome_storage.metrics(),sizeof(genome_metrics));
}
model bf_template(bool singleton) {
  auto result=base_model(1); result.state[2][0]=3; result.state[2][1]=1;
  result.arcs[1].weight=-0.0f; result.arcs[3].weight=singleton ? -0.0f : 5.0f;
  result.arcs[4].weight=6.0f; return result;
}
// Four-leaf prerequisite: BASE's abc node has ab|c; F0's new abc node has
// ac|b, thereby creating the child-clade context needed by F1's ac root.
model bf_four(unsigned variant) {
  model result{}; result.nodes=8; result.state[1][0]=1;
  result.name[4]='a'; result.name[5]='b'; result.name[6]='c'; result.name[7]='d';
  add_arc(result,0,1,0,11); add_arc(result,1,2,0,-0.0f); add_arc(result,1,7,1,14);
  add_arc(result,2,3,0,17); add_arc(result,2,6,1,18);
  add_arc(result,3,4,0,19); add_arc(result,3,5,1,20);
  if (variant && variant<=2) {
    result.state[2][0]=3; result.state[2][1]=1;
    result.name[5]='c'; result.name[6]='b'; result.state[3][0]=2;
    if (variant==2) { result.state[3][0]=0; result.state[3][2]=3; }
  } else if (variant>=3) {
    result.state[2][0]=3; result.state[2][1]=1;
    if (variant==4) result.state[3][2]=3;
  }
  return result;
}
model bf_four_expected() {
  auto result=bf_four(0); result.nodes=11;
  result.state[8][0]=3; result.state[8][1]=1; result.state[9][0]=2; result.state[10][2]=3;
  add_arc(result,1,8,0,-0.0f); add_arc(result,8,9,0,17); add_arc(result,8,5,1,18);
  add_arc(result,9,4,0,19); add_arc(result,9,6,1,20);
  add_arc(result,8,10,0,17); add_arc(result,10,4,0,19); add_arc(result,10,6,1,20);
  return result;
}
model bf_order_expected(bool forward) {
  auto result=bf_four(0); result.nodes=10;
  result.state[8][0]=3; result.state[8][1]=1; result.state[9][2]=3;
  add_arc(result,1,8,0,-0.0f); add_arc(result,8,3,0,17); add_arc(result,8,6,1,18);
  add_arc(result,2,9,0,17); add_arc(result,9,4,0,19); add_arc(result,9,5,1,20);
  if (forward) add_arc(result,8,9,0,17);
  return result;
}
// The reused older literal oracle intentionally admits only a..c. This small
// four-leaf oracle maps unique literal genome/leafset roles, then checks every
// arc, stored weight, clade and endpoint mutation independently of the merger.
bool bf_four_science(const graph& actual,const model& expected,memory_budget& scratch,error& err) {
  if (!actual.finalized || actual.nodes.size()!=expected.nodes || actual.edges.size()!=expected.edges ||
      actual.reference_sequence.size!=3) return false;
  for (unsigned p=0;p<3;++p) if (actual.strings[actual.reference_sequence.offset+p]!='A') return false;
  uint8_t wanted[node_cap]{},masks[node_cap]{}; uint64_t mapping[node_cap]{}; bool used[node_cap]{};
  model_masks(expected,wanted);
  for (uint64_t n=0;n<actual.nodes.size();++n) if (actual.nodes[n].kind==node_kind::leaf) {
    const auto name=named(actual,n); if (name<'a' || name>'d') return false;
    masks[n]=uint8_t(1u<<(name-'a'));
  }
  for (uint64_t pass=0;pass<actual.nodes.size();++pass) for (uint64_t e=0;e<actual.edges.size();++e)
    masks[actual.edges[e].parent]|=masks[actual.edges[e].child];
  for (uint64_t n=0;n<actual.nodes.size();++n) {
    mapping[n]=absent;
    for (uint64_t k=0;k<expected.nodes;++k) {
      const auto kind=!k ? node_kind::ua : expected.name[k] ? node_kind::leaf : node_kind::inner;
      if (used[k] || actual.nodes[n].kind!=kind || masks[n]!=wanted[k] ||
          (expected.name[k] && named(actual,n)!=expected.name[k])) continue;
      bool equal=true;
      for (int32_t p=1;p<=3;++p) equal&=fitch_test::base(actual,n,p)==expected.state[k][p-1];
      if (equal) { mapping[n]=k; used[k]=true; break; }
    }
    if (mapping[n]==absent) return false;
  }
  bool seen[edge_cap]{}; uint64_t mutations{};
  for (uint64_t e=0;e<actual.edges.size();++e) {
    const auto& edge=actual.edges[e]; uint64_t match=absent;
    for (uint64_t k=0;k<expected.edges;++k) if (expected.arcs[k].parent==mapping[edge.parent] &&
        expected.arcs[k].child==mapping[edge.child] && expected.arcs[k].clade==edge.clade &&
        bits(expected.arcs[k].weight)==bits(edge.weight) && !seen[k]) { match=k; break; }
    if (match==absent) return false; seen[match]=true;
    const auto& wanted_edge=expected.arcs[match]; uint64_t at{};
    for (int32_t p=1;p<=3;++p) {
      const auto from=expected.state[wanted_edge.parent][p-1],to=expected.state[wanted_edge.child][p-1];
      if (from==to) continue;
      if (at>=edge.mutation_count) return false; const auto& mutation=actual.mutations[edge.mutation_begin+at++];
      if (mutation.position!=p || mutation.parent!=from || mutation.has_reference || mutation.reference ||
          mutation.allele_count!=1 || actual.alleles[mutation.alleles_begin]!=to || mutation.chromosome.size) return false;
    }
    if (at!=edge.mutation_count) return false; mutations+=at;
  }
  return mutations==actual.mutations.size() && mutations==actual.alleles.size() &&
    validate_semantics(actual,{.memory=&scratch},err) && validate_semantics_dense(actual,{.memory=&scratch},err);
}
bool bf_fixture(const char* path,unsigned variant) {
  memory_budget memory{32*bf_mib}; graph output{}; error err{};
  const auto value=variant<3 ? variant ? bf_template(variant==2) : base_model() : bf_four(variant-3);
  return emit(value,output,{.memory=&memory},err) && save_native(output,path,memory,err);
}
uint64_t bf_find(const graph& graph,char name,uint8_t a=0,uint8_t b=0,uint8_t c=0) {
  for (uint64_t n=1;n<graph.nodes.size();++n) {
    if (name) { if (graph.nodes[n].kind==node_kind::leaf && named(graph,n)==name) return n; }
    else if (graph.nodes[n].kind==node_kind::inner && fitch_test::base(graph,n,1)==a &&
      fitch_test::base(graph,n,2)==b && fitch_test::base(graph,n,3)==c) return n;
  }
  return absent;
}
struct bf_inputs { larch3::object_handle base{},source[2]{},parent[2]{},fragment[2]{}; };
bool bf_prepare(larch3::workspace& workspace,const char* const* paths,bool four,bf_inputs& inputs,error& err) {
  const auto offset=four ? 3 : 0;
  if (!workspace.load("base",paths[offset],inputs.base,err)) return false;
  for (unsigned i=0;i<2;++i) {
    char source[16]{},parent[16]{},fragment[16]{};
    snprintf(source,sizeof(source),"s%u",i); snprintf(parent,sizeof(parent),"p%u",i); snprintf(fragment,sizeof(fragment),"f%u",i);
    if (!workspace.load(source,paths[offset+1+i],inputs.source[i],err) ||
        !workspace.sample(parent,inputs.source[i],1979,12,inputs.parent[i],err)) return false;
    const auto* graph=workspace.graph_view(inputs.parent[i],err); if (!graph) return false;
    const auto root=!i ? bf_find(*graph,0,3,1,0) : four ? bf_find(*graph,0,0,0,3) : bf_find(*graph,'a');
    larch3::resident_extraction_report report{};
    if (root==absent || !workspace.extract_clade(fragment,inputs.parent[i],root,inputs.fragment[i],report,err)) return false;
  }
  return true;
}
void bf_report(larch3::workspace& workspace,larch3::object_handle output,const bf_inputs& inputs,
               const larch3::object_handle* requests,size_t count,const larch3::resident_merge_report& report,
               uint32_t workers,uint64_t attachments) {
  error err{}; const auto* graph=workspace.graph_view(output,err); REQUIRE(graph);
  CHECK(report.count==count+1 && report.added==count+1 && report.published==1 && report.workers_requested==workers &&
    report.workers_used==1 && report.snapshot_attempted && report.snapshot_complete && report.validated && !report.cancelled);
  CHECK(report.merge.graphs_added==1 && report.merge.add_calls==1 && report.merge.add_successes==1 &&
    !report.merge.add_failures && report.merge.fragment_calls==count && report.merge.fragment_successes==count &&
    !report.merge.fragment_failures && report.merge.fragment_context_attachments==attachments &&
    report.merge.snapshot_calls==1 && !report.merge.anchored_calls && !report.merge.anchored_logical_nodes &&
    !report.merge.anchored_logical_edges && !report.merger.current_bytes &&
    report.output.current_bytes==graph->memory->current() && report.output_nodes==graph->nodes.size() &&
    report.output_edges==graph->edges.size() && report.validation.nodes_checked==graph->nodes.size());
  CHECK(bf_equal(report.inputs[0].source,inputs.base));
  for (size_t i=0;i<count+1;++i) CHECK(report.inputs[i].attempted && report.inputs[i].added &&
    report.inputs[i].problem==errc::none && (!i || bf_equal(report.inputs[i].source,requests[i-1])));
  for (size_t i=count+1;i<4;++i) CHECK(!report.inputs[i].attempted && !report.inputs[i].added);
  envelope(report.merge);
}
void bf_scientific(const char* const* paths,const char* saved,storage_backend pool,uint32_t workers) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*bf_mib},scratch{32*bf_mib}; error err{};
  {
    larch3::workspace workspace{main,options}; bf_inputs inputs{}; REQUIRE(bf_prepare(workspace,paths,false,inputs,err));
    fitch_test::frozen base_before{*workspace.graph_view(inputs.base,err)};
    fitch_test::frozen first_before{*workspace.graph_view(inputs.fragment[0],err)},second_before{*workspace.graph_view(inputs.fragment[1],err)};
    const larch3::object_handle recipes[3][3]{{inputs.fragment[0],inputs.fragment[1],inputs.fragment[0]},
      {inputs.fragment[1],inputs.fragment[0],inputs.fragment[1]},
      {inputs.fragment[0],inputs.fragment[0],inputs.fragment[0]}};
    larch3::object_handle survivor{};
    for (unsigned recipe=0;recipe<3;++recipe) for (size_t count=1;count<=3;++count) {
      auto expected=base_model(); uint64_t attachments{},local{},internal{},scans{}; bool have_first{};
      for (size_t i=0;i<count;++i) {
        scans+=have_first ? 7 : 6;
        const bool singleton=bf_equal(recipes[recipe][i],inputs.fragment[1]);
        if (singleton) { add_expected_fragment(expected,2,false,true); attachments+=have_first ? 2 : 1; ++local; }
        else {
          if (!have_first) add_expected_fragment(expected,2);
          have_first=true; attachments+=2; local+=3; internal+=2;
        }
      }
      larch3::object_handle output=bf_sentinel; larch3::resident_merge_report report{};
      const auto reservation=workspace.reserved_bytes();
      char destination[24]{}; snprintf(destination,sizeof(destination),"batch_%u_%u",recipe,unsigned(count));
      REQUIRE(workspace.merge_fragments(destination,inputs.base,recipes[recipe],count,output,report,err));
      bf_report(workspace,output,inputs,recipes[recipe],count,report,workers,attachments);
      CHECK(report.reserved_bytes==reservation+options.merge_bytes+options.output_bytes);
      CHECK(report.merge.fragment_local_nodes==local && report.merge.fragment_internal_edges==internal &&
        report.merge.fragment_context_node_scans==scans && report.merge.source_nodes==7 && report.merge.source_edges==8);
      CHECK(science(*workspace.graph_view(output,err),expected,scratch,err));
      // Secondary scientific-projection control ONLY: each materialized
      // snapshot loses occurrence ancestry and needs a distinct output LIMIT.
      auto chained=inputs.base;
      for (size_t i=0;i<count;++i) {
        char name[16]{}; snprintf(name,sizeof(name),"chain%u",unsigned(i));
        larch3::object_handle next{}; larch3::resident_merge_report single{};
        REQUIRE(workspace.merge_fragment(name,chained,recipes[recipe][i],next,single,err));
        if (i) REQUIRE(workspace.drop_graph(chained,err)); chained=next;
      }
      CHECK(science(*workspace.graph_view(chained,err),expected,scratch,err) &&
        larch3_test::same_graph(*workspace.graph_view(output,err),*workspace.graph_view(chained,err)));
      REQUIRE(workspace.drop_graph(chained,err));
      CHECK(bf_main_unchanged(*workspace.graph_view(inputs.base,err),base_before));
      CHECK(first_before.unchanged(*workspace.graph_view(inputs.fragment[0],err)));
      CHECK(second_before.unchanged(*workspace.graph_view(inputs.fragment[1],err)));
      if (!recipe && count==3) survivor=output;
      else REQUIRE(workspace.drop_graph(output,err));
    }
    auto alias=inputs.base; larch3::resident_merge_report aliased{};
    REQUIRE(workspace.merge_fragments("alias",alias,recipes[0],3,alias,aliased,err));
    CHECK(!bf_equal(alias,inputs.base)); REQUIRE(workspace.drop_graph(alias,err));
    const larch3::object_handle inputs_to_drop[]{inputs.base,inputs.source[0],inputs.parent[0],inputs.fragment[0],
      inputs.source[1],inputs.parent[1],inputs.fragment[1]};
    for (auto handle:inputs_to_drop) REQUIRE(workspace.drop_graph(handle,err));
    auto expected=base_model(); add_expected_fragment(expected,2); add_expected_fragment(expected,2,false,true);
    CHECK(science(*workspace.graph_view(survivor,err),expected,scratch,err));
    larch3::resident_validation_report validation{}; REQUIRE(workspace.validate_graphs(&survivor,1,validation,err));
    if (pool==storage_backend::chain && workers==1) {
      memory_budget writer{128*1024},reload{32*bf_mib}; native_save_metrics metrics{}; input_source input{}; graph graph{};
      const load_options loaded{.memory=&reload};
      REQUIRE(workspace.save_graph(survivor,saved,writer,err,metrics) && input.open(saved,{},reload,err) &&
        load_native(input.view(),loaded,graph,err) && finalize_graph(graph,loaded,err));
      CHECK(science(graph,expected,scratch,err)); CHECK(!unlink(saved));
    }
    workspace.clear();
  }
  CHECK(!main.current() && !scratch.current());
}
void bf_prerequisite(const char* const* paths,storage_backend pool,uint32_t workers) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*bf_mib},scratch{32*bf_mib}; error err{};
  {
    larch3::workspace workspace{main,options}; bf_inputs inputs{}; REQUIRE(bf_prepare(workspace,paths,true,inputs,err));
    const larch3::object_handle wrong[]{inputs.fragment[1],inputs.fragment[0]};
    const auto current=main.current(),reserved=workspace.reserved_bytes();
    larch3::object_handle output=bf_sentinel; larch3::resident_merge_report report{};
    CHECK(!workspace.merge_fragments("ordered",inputs.base,wrong,2,output,report,err) && bf_equal(output,bf_sentinel) &&
      report.count==3 && report.added==1 && report.inputs[0].added && report.inputs[1].attempted &&
      !report.inputs[1].added && !report.inputs[2].attempted && !report.snapshot_attempted && !report.published &&
      report.merge.fragment_calls==1 && report.merge.fragment_failures==1 && !report.merge.fragment_successes &&
      !report.merger.current_bytes && !report.output.current_bytes && main.current()==current && workspace.reserved_bytes()==reserved);
    larch3::object_handle missing{}; CHECK(!workspace.lookup("ordered",missing,err));
    const larch3::object_handle right[]{inputs.fragment[0],inputs.fragment[1],inputs.fragment[1]};
    REQUIRE(workspace.merge_fragments("ordered",inputs.base,right,3,output,report,err));
    bf_report(workspace,output,inputs,right,3,report,workers,3);
    CHECK(report.merge.fragment_local_nodes==11 && report.merge.fragment_internal_edges==8 &&
      report.merge.fragment_context_node_scans==26 && bf_four_science(*workspace.graph_view(output,err),bf_four_expected(),scratch,err));
    workspace.clear();
  }
  CHECK(!main.current() && !scratch.current());
}
void bf_both_orders(const char* const* paths,storage_backend pool,uint32_t workers) {
  const char* fixtures[]{paths[0],paths[1],paths[2],paths[3],paths[6],paths[7]};
  auto options=larch3_test::options(pool,workers); memory_budget main{64*bf_mib},scratch{32*bf_mib}; error err{};
  {
    larch3::workspace workspace{main,options}; bf_inputs inputs{}; REQUIRE(bf_prepare(workspace,fixtures,true,inputs,err));
    constexpr bool orders[]{true,false};
    for (bool forward:orders) {
      const larch3::object_handle requests[]{inputs.fragment[forward ? 0 : 1],inputs.fragment[forward ? 1 : 0]};
      larch3::object_handle output{}; larch3::resident_merge_report report{};
      REQUIRE(workspace.merge_fragments("ordered",inputs.base,requests,2,output,report,err));
      bf_report(workspace,output,inputs,requests,2,report,workers,forward ? 3 : 2);
      CHECK(report.output_nodes==10 && report.output_edges==(forward ? 14 : 13));
      CHECK(report.merge.fragment_local_nodes==8 && report.merge.fragment_internal_edges==6 &&
        report.merge.fragment_context_node_scans==15);
      CHECK(bf_four_science(*workspace.graph_view(output,err),bf_order_expected(forward),scratch,err));
      REQUIRE(workspace.drop_graph(output,err));
    }
    workspace.clear();
  }
  CHECK(!main.current() && !scratch.current());
}
errc bf_cheap(larch3::workspace& workspace,memory_budget& main,const char* name,larch3::object_handle base,
              const larch3::object_handle* fragments,size_t count) {
  const auto before=bf_observe(main); const auto owned=workspace.owned_bytes(),reserved=workspace.reserved_bytes();
  larch3::object_handle output=bf_sentinel; larch3::resident_merge_report report{}; error err{};
  report.added=report.published=99; report.workers_used=99;
  CHECK(!workspace.merge_fragments(name,base,fragments,count,output,report,err) && bf_equal(output,bf_sentinel) &&
    !report.added && !report.published && !report.workers_used && !report.snapshot_attempted &&
    !report.merger.current_bytes && !report.output.current_bytes && bf_same(before,bf_observe(main)) &&
    workspace.owned_bytes()==owned && workspace.reserved_bytes()==reserved);
  for (const auto& input:report.inputs) CHECK(!input.attempted && !input.added);
  if (!fragments || !count || count>3) CHECK(report.count==0);
  else CHECK(report.count==count+1);
  return err.code;
}
void bf_failures(const char* const* paths,storage_backend pool,uint32_t workers) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*bf_mib},other_main{64*bf_mib}; error err{};
  {
    larch3::workspace workspace{main,options},other{other_main,options}; bf_inputs inputs{},foreign{};
    REQUIRE(bf_prepare(workspace,paths,false,inputs,err) && bf_prepare(other,paths,false,foreign,err));
    const larch3::object_handle request[]{inputs.fragment[0],inputs.fragment[1],inputs.fragment[0]};
    constexpr size_t counts[]{0,4,__SIZE_MAX__};
    for (size_t count:counts) CHECK(bf_cheap(workspace,main,"out",inputs.base,request,count)==errc::resource_limit);
    CHECK(bf_cheap(workspace,main,"out",inputs.base,nullptr,1)==errc::resource_limit);
    const char* names[]{nullptr,"","bad-name","base"}; for (auto name:names) bf_cheap(workspace,main,name,inputs.base,request,3);
    larch3::object_handle stale{}; REQUIRE(workspace.load("stale",paths[0],stale,err) && workspace.drop_graph(stale,err));
    const larch3::object_handle bad[]{ {},stale,foreign.fragment[0],inputs.parent[0],{99,1,&workspace} };
    for (auto handle:bad) for (unsigned slot=0;slot<3;++slot) {
      larch3::object_handle copied[]{request[0],request[1],request[2]}; copied[slot]=handle;
      bf_cheap(workspace,main,"out",inputs.base,copied,3);
    }
    bf_cheap(workspace,main,"out",inputs.fragment[0],request,3);
    // The full-universe fragment is tagged correctly but fails native subset
    // validation. Every ordered prefix position is observed and discarded.
    larch3::object_handle full{}; larch3::resident_extraction_report extracted{};
    REQUIRE(workspace.extract_clade("full",inputs.parent[0],1,full,extracted,err));
    for (unsigned failed=0;failed<3;++failed) {
      larch3::object_handle copied[]{request[0],request[1],request[2]}; copied[failed]=full;
      const auto current=main.current(),reserved=workspace.reserved_bytes();
      larch3::object_handle output=bf_sentinel; larch3::resident_merge_report report{};
      CHECK(!workspace.merge_fragments("retry",inputs.base,copied,3,output,report,err) && bf_equal(output,bf_sentinel) &&
        report.count==4 && report.added==failed+1 && report.merge.graphs_added==1 && report.merge.add_calls==1 &&
        report.merge.fragment_calls==failed+1 && report.merge.fragment_successes==failed && report.merge.fragment_failures==1 &&
        !report.snapshot_attempted && !report.published && !report.merger.current_bytes && !report.output.current_bytes &&
        main.current()==current && workspace.reserved_bytes()==reserved);
      for (unsigned i=0;i<4;++i) CHECK(report.inputs[i].attempted==(i<=failed+1) && report.inputs[i].added==(i<=failed));
      CHECK(report.inputs[failed+1].problem!=errc::none);
      REQUIRE(workspace.merge_fragments("retry",inputs.base,request,3,output,report,err) && workspace.drop_graph(output,err));
    }
    while (workspace.object_count()<16) {
      char name[24]{}; snprintf(name,sizeof(name),"fill_%llu",(unsigned long long)workspace.object_count());
      larch3::object_handle output{}; REQUIRE(workspace.load(name,paths[0],output,err));
    }
    bf_cheap(workspace,main,"full_slot",inputs.base,request,3); workspace.clear(); other.clear();
  }
  CHECK(!main.current() && !other_main.current());
}
void bf_limits(const char* const* paths,storage_backend pool,uint32_t workers) {
  for (unsigned mode=0;mode<7;++mode) {
    auto options=larch3_test::options(pool,workers); options.controller_bytes=8*bf_mib; options.aggregate_bytes=absent;
    const auto exact=64*bf_mib+options.merge_bytes+3*options.output_bytes;
    if (mode<=1) options.aggregate_bytes=exact-(mode==1);
    if (mode==2 || mode==3) options.merge_bytes=absent-64*bf_mib-3*options.output_bytes+(mode==3);
    if (mode==4) options.merge_bytes=0; if (mode==5) options.merge_bytes=1; if (mode==6) options.max_nodes=7;
    memory_budget main{64*bf_mib}; error err{};
    {
      larch3::workspace workspace{main,options}; bf_inputs inputs{}; REQUIRE(bf_prepare(workspace,paths,false,inputs,err));
      const larch3::object_handle requests[]{inputs.fragment[0],inputs.fragment[1],inputs.fragment[0]};
      larch3::object_handle output=bf_sentinel; larch3::resident_merge_report report{};
      if (mode==1 || mode==3 || mode==4) CHECK(bf_cheap(workspace,main,"limited",inputs.base,requests,3)==
        (mode==3 ? errc::overflow : errc::resource_limit));
      else if (mode>=5) {
        const auto current=main.current(),reserved=workspace.reserved_bytes();
        CHECK(!workspace.merge_fragments("limited",inputs.base,requests,3,output,report,err) && bf_equal(output,bf_sentinel) &&
          !report.published && !report.merger.current_bytes && !report.output.current_bytes &&
          main.current()==current && workspace.reserved_bytes()==reserved);
      } else {
        REQUIRE(workspace.merge_fragments("limited",inputs.base,requests,3,output,report,err));
        bf_report(workspace,output,inputs,requests,3,report,workers,6);
        CHECK(report.reserved_bytes==(mode==2 ? absent : exact));
        if (!mode) CHECK(bf_cheap(workspace,main,"held",inputs.base,requests,1)==errc::resource_limit);
        const auto stale=output; REQUIRE(workspace.drop_graph(output,err) &&
          workspace.merge_fragments("limited",inputs.base,requests,3,output,report,err));
        CHECK(output.slot==stale.slot && output.generation>stale.generation && !workspace.graph_view(stale,err));
      }
      workspace.clear();
    }
    CHECK(!main.current());
  }
  auto options=larch3_test::options(pool,workers); ogi::stop_source stop{}; options.cancellation=stop.get_token();
  memory_budget main{64*bf_mib}; error err{};
  {
    larch3::workspace workspace{main,options}; bf_inputs inputs{}; REQUIRE(bf_prepare(workspace,paths,false,inputs,err) && stop.request_stop());
    const auto before=bf_observe(main); const larch3::object_handle request[]{inputs.fragment[0],inputs.fragment[1]};
    larch3::object_handle output=bf_sentinel; larch3::resident_merge_report report{};
    CHECK(!workspace.merge_fragments("stopped",inputs.base,request,2,output,report,err) && bf_equal(output,bf_sentinel) &&
      report.cancelled && !report.workers_used && !report.added && !report.inputs[0].attempted && bf_same(before,bf_observe(main)));
    workspace.clear();
  }
  CHECK(!main.current());
}
void bf_output_limit(const char* const* paths,storage_backend pool,uint32_t workers) {
  auto options=larch3_test::options(pool,workers); error err{}; uint64_t cap{};
  {
    memory_budget main{64*bf_mib}; larch3::workspace workspace{main,options}; bf_inputs inputs{};
    REQUIRE(bf_prepare(workspace,paths,false,inputs,err));
    for (auto handle:inputs.fragment) {
      const auto peak=workspace.graph_view(handle,err)->memory->peak(); if (peak>cap) cap=peak;
    }
  }
  options.output_bytes=cap; memory_budget main{64*bf_mib};
  {
    larch3::workspace workspace{main,options}; bf_inputs inputs{}; REQUIRE(bf_prepare(workspace,paths,false,inputs,err));
    const larch3::object_handle requests[]{inputs.fragment[0],inputs.fragment[1],inputs.fragment[0]};
    const auto current=main.current(),reserved=workspace.reserved_bytes(),owned=workspace.owned_bytes();
    larch3::object_handle output=bf_sentinel; larch3::resident_merge_report report{};
    CHECK(!workspace.merge_fragments("too_big",inputs.base,requests,3,output,report,err) && bf_equal(output,bf_sentinel) &&
      report.added==4 && report.snapshot_attempted && !report.published && err.code==errc::resource_limit &&
      !report.merger.current_bytes && !report.output.current_bytes && main.current()==current &&
      workspace.reserved_bytes()==reserved && workspace.owned_bytes()==owned);
    workspace.clear();
  }
  CHECK(!main.current());
}
void bf_retained(const char* const* paths,storage_backend pool,uint32_t workers) {
  for (unsigned phase=0;phase<5;++phase) {
    auto options=larch3_test::options(pool,workers); if (phase==3) options.max_node_site_work=1;
    memory_budget main{64*bf_mib}; error err{};
    {
      larch3::workspace workspace{main,options}; bf_inputs inputs{}; REQUIRE(bf_prepare(workspace,paths,false,inputs,err));
      constexpr uint64_t roots[]{1,1,1,1}; larch3::run_handle run{};
      REQUIRE(workspace.begin_run("run",inputs.parent[0],roots,4,2,1,2718,run,err));
      if (phase==3) CHECK(!workspace.advance(run,err));
      else { if (phase) REQUIRE(workspace.advance(run,err)); if (phase==2 || phase==4) REQUIRE(workspace.advance(run,err)); }
      larch3::object_handle finished{}; if (phase==4) REQUIRE(workspace.finish("finished",run,finished,err));
      const auto* view=workspace.search_view(run,err); REQUIRE(view && view->atlas());
      larch3::run_stats before{},after{}; REQUIRE(workspace.inspect(run,before,err));
      bf_charge history[14]{}; const graph* projections[4]{},*outputs[4]{};
      history[0]=bf_observe(*view->atlas()->memory()); history[1]=bf_observe(view->metrics().merge_budget);
      for (unsigned i=0;i<4;++i) {
        projections[i]=view->projection(i); outputs[i]=view->output(i);
        for (unsigned p=0;p<3;++p) history[2+i*3+p]=bf_observe(view->graph_budget(i,p));
      }
      const auto reserved=workspace.reserved_bytes(),current=main.current();
      const larch3::object_handle requests[]{inputs.fragment[0],inputs.fragment[1],inputs.fragment[0]};
      larch3::object_handle output{}; larch3::resident_merge_report report{};
      REQUIRE(workspace.merge_fragments("held",inputs.base,requests,3,output,report,err));
      bf_report(workspace,output,inputs,requests,3,report,workers,6);
      CHECK(report.reserved_bytes==reserved+options.merge_bytes+options.output_bytes && workspace.search_view(run,err)==view &&
        bf_same(history[0],bf_observe(*view->atlas()->memory())) && bf_same(history[1],bf_observe(view->metrics().merge_budget)));
      REQUIRE(workspace.inspect(run,after,err));
      CHECK(before.phase==after.phase && before.completed_waves==after.completed_waves && before.query_count==after.query_count &&
        before.completed_trials==after.completed_trials && before.problem==after.problem &&
        before.committed_publications==after.committed_publications);
      CHECK(after.reserved_bytes==before.reserved_bytes+options.output_bytes &&
        after.owned_bytes==before.owned_bytes+(main.current()-current)+report.output.current_bytes);
      for (unsigned i=0;i<4;++i) {
        CHECK(view->projection(i)==projections[i] && view->output(i)==outputs[i]);
        for (unsigned p=0;p<3;++p) CHECK(bf_same(history[2+i*3+p],bf_observe(view->graph_budget(i,p))));
      }
      REQUIRE(workspace.retire_run(run,err)); workspace.clear();
    }
    CHECK(!main.current());
  }
}
void bf_commands(const char* const* paths,storage_backend pool,uint32_t workers) {
  auto options=larch3_test::options(pool,workers); memory_budget main{64*bf_mib},arena{16*bf_mib}; error err{};
  {
    larch3::workspace workspace{main,options}; bf_inputs inputs{}; REQUIRE(bf_prepare(workspace,paths,false,inputs,err));
    larch3::command_frontend frontend{arena}; larch3::dispatch_result result{}; const auto before=bf_observe(main);
    REQUIRE(frontend.begin(bf_text("const prior=1; merge_fragments(joined,base,f0,f1,"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input &&
      !frontend.dispatch(workspace,nullptr,result,err) && !result.committed_commands && bf_same(before,bf_observe(main)));
    const auto pending=frontend.metrics(); REQUIRE(frontend.append(bf_text("f0);"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready && frontend.metrics().reused_regions>pending.reused_regions &&
      frontend.metrics().invalidated_regions>pending.invalidated_regions);
    REQUIRE(frontend.dispatch(workspace,nullptr,result,err)); CHECK(result.committed_commands==1);
    larch3::object_handle output{}; REQUIRE(workspace.lookup("joined",output,err)); const auto stale=output;
    REQUIRE(workspace.drop_graph(output,err)); larch3::resident_merge_report report{};
    const larch3::object_handle requests[]{inputs.fragment[0],inputs.fragment[1],inputs.fragment[0]};
    REQUIRE(workspace.merge_fragments("joined",inputs.base,requests,3,output,report,err));
    CHECK(output.slot==stale.slot && output.generation>stale.generation && !workspace.graph_view(stale,err));
    const auto replay=bf_observe(main); REQUIRE(frontend.dispatch(workspace,nullptr,result,err));
    CHECK(result.committed_commands==1 && bf_same(replay,bf_observe(main)));
    REQUIRE(frontend.begin(bf_text("merge_fragments(failed,base,f0,p1,f1); drop(base);"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready && !frontend.dispatch(workspace,nullptr,result,err) &&
      !result.committed_commands && workspace.graph_view(inputs.base,err));
    const auto failed=bf_observe(main); CHECK(!frontend.dispatch(workspace,nullptr,result,err) && bf_same(failed,bf_observe(main)));
    REQUIRE(frontend.begin(bf_text("merge_fragments(written,base,f0,f1,f0); drop(base);"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    FILE* full=fopen("/dev/full","w"); REQUIRE(full); CHECK(!setvbuf(full,nullptr,_IONBF,0));
    CHECK(!frontend.dispatch(workspace,full,result,err) && result.committed_commands==1 && err.code==errc::io &&
      workspace.graph_view(inputs.base,err)); CHECK(!fclose(full));
    REQUIRE(workspace.lookup("written",output,err) && workspace.drop_graph(output,err));
    const auto written=bf_observe(main); CHECK(!frontend.dispatch(workspace,nullptr,result,err) &&
      result.committed_commands==1 && bf_same(written,bf_observe(main)) && !workspace.lookup("written",output,err));
    workspace.clear();
  }
  CHECK(!main.current() && !arena.current());
}
} // namespace

int main() {
  char directory[]="/tmp/ogi-ordered-fragments-XXXXXX";
  if (!mkdtemp(directory)) { perror("mkdtemp"); return 1; }
  char files[8][512]{},saved[512]{}; const char* paths[8]{};
  for (unsigned i=0;i<8;++i) {
    snprintf(files[i],sizeof(files[i]),"%s/input%u.pb",directory,i); paths[i]=files[i];
    if (!bf_fixture(paths[i],i)) { fprintf(stderr,"ordered-fragment fixture%u failed\n",i); return 1; }
  }
  snprintf(saved,sizeof(saved),"%s/saved.pb",directory); constexpr uint32_t workers[]{1,4};
  for (auto pool:pools) for (auto count:workers) {
    bf_scientific(paths,saved,pool,count); bf_prerequisite(paths,pool,count); bf_both_orders(paths,pool,count);
    bf_failures(paths,pool,count); bf_limits(paths,pool,count); bf_output_limit(paths,pool,count);
    bf_retained(paths,pool,count); bf_commands(paths,pool,count);
  }
  for (auto path:paths) CHECK(!unlink(path)); CHECK(!rmdir(directory));
  if (!failures) puts("ordered resident fragments independent order/projection/lifetime/failure tests passed");
  return failures ? 1 : 0;
}
