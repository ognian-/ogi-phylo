#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"resident lifecycle assertion failed at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
#define REQUIRE(x) do{if(!(x)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t small_roots[4]{2,3,2,3};

bool read_source(const char* path,graph& source,memory_budget& memory,storage_backend backing,uint32_t workers,error& err) {
  input_source input{};load_options o{.memory=&memory,.storage=backing,.workers=workers};
  return input.open(path,{},memory,err)&&load_native(input.view(),o,source,err)&&finalize_graph(source,o,err);
}
bool independent_copy(const graph& source,graph& sample,memory_budget& memory,storage_backend backing,uint32_t workers,error& err) {
  tree_sampler sampler{};sampling_metrics metrics{};load_options o{.memory=&memory,.storage=backing,.workers=workers};
  return sampler.initialize(source,o,err)&&sampler.sample(1979,12,sample,o,metrics,err)&&larch3_test::independent_sample(source,sample,1979,12);
}

// Bounded independent tiny topology oracle. It follows actual ordered edges,
// deriving preorder and subtree counts itself, without constructing/querying
// an anchored_source or using production inventory results as expected values.
struct topology {
  uint64_t begin[64]{},end[64]{},nodes[64]{},leaves[64]{},parent[64]{},edge[64]{},rank{};
  bool seen[64]{};
  bool visit(const graph& g,uint64_t n) {
    if(n>=g.nodes.size()||n>=64||seen[n])return false;seen[n]=true;begin[n]=rank++;nodes[n]=1;
    const auto& node=g.nodes[n];leaves[n]=node.outgoing_count?0:1;
    for(uint64_t i=0;i<node.outgoing_count;++i){const auto e=g.outgoing[node.outgoing_begin+i];if(e>=g.edges.size()||g.edges[e].parent!=n)return false;
      const auto child=g.edges[e].child;if(child>=64)return false;parent[child]=n;edge[child]=e;
      if(!visit(g,child))return false;nodes[n]+=nodes[child];leaves[n]+=leaves[child];}
    end[n]=rank;return true;
  }
  bool initialize(const graph& g){return g.nodes.size()<=64&&visit(g,g.root)&&rank==g.nodes.size();}
  larch3::clade_row row(const graph& g,uint64_t n) const {
    return {n,parent[n],edge[n],g.nodes[n].source_id,begin[n],end[n],nodes[n],leaves[n],nodes[n]+1};
  }
};
bool same_row(const larch3::clade_row& a,const larch3::clade_row& b) {
  return a.node==b.node&&a.parent==b.parent&&a.edge==b.edge&&a.source_id==b.source_id&&
    a.preorder_begin==b.preorder_begin&&a.preorder_end==b.preorder_end&&a.subtree_nodes==b.subtree_nodes&&
    a.subtree_leaves==b.subtree_leaves&&a.fragment_nodes==b.fragment_nodes;
}
bool same_page(const larch3::clade_page& a,const larch3::clade_page& b) {
  return a.source.slot==b.source.slot&&a.source.generation==b.source.generation&&a.source.owner==b.source.owner&&
    a.source_nodes==b.source_nodes&&a.source_edges==b.source_edges&&a.prepared_nodes==b.prepared_nodes&&a.prepared_edges==b.prepared_edges&&
    a.examined==b.examined&&a.row_count==b.row_count&&a.next_cursor==b.next_cursor&&a.index_bytes==b.index_bytes&&
    a.prepare_ns==b.prepare_ns&&a.scan_ns==b.scan_ns&&a.done==b.done&&a.reused_atlas==b.reused_atlas;
}
uint64_t expected_page(const graph& g,const topology& model,const larch3::workspace_options& o,
    const larch3::clade_query& q,larch3::clade_row* rows,uint64_t& next,uint64_t& examined) {
  uint64_t count{};next=q.cursor;examined=0;
  const auto maximum=q.max_leaves<o.max_search_leaves?q.max_leaves:o.max_search_leaves;
  while(next<g.nodes.size()&&examined<q.scan_nodes&&count<q.limit){const auto n=next++;++examined;
    if(n==g.root||g.nodes[n].kind!=node_kind::inner||model.leaves[n]<q.min_leaves||model.leaves[n]>maximum||model.nodes[n]+1>o.max_search_nodes)continue;
    rows[count++]=model.row(g,n);}
  return count;
}
void check_inventory(larch3::workspace& workspace,larch3::object_handle tree,const graph& source,const topology& model,
    const larch3::workspace_options& options,larch3::clade_query query,bool reuse) {
  larch3::clade_row actual[64]{},expected[64]{};larch3::clade_page page{};error err{};uint64_t next{},examined{};
  const auto count=expected_page(source,model,options,query,expected,next,examined);
  const auto before=workspace.owned_bytes();
  REQUIRE(workspace.inventory(tree,query,actual,64,page,err));
  CHECK(page.source.slot==tree.slot&&page.source.generation==tree.generation&&page.source.owner==tree.owner);
  CHECK(page.source_nodes==source.nodes.size()&&page.source_edges==source.edges.size()&&page.row_count==count&&
    page.examined==examined&&page.next_cursor==next&&page.done==(next==source.nodes.size())&&page.reused_atlas==reuse);
  CHECK(page.index_bytes==source.nodes.size()*4*sizeof(uint64_t));
  CHECK(page.prepared_nodes==(reuse?0:source.nodes.size())&&page.prepared_edges==(reuse?0:source.edges.size()));
  CHECK(workspace.owned_bytes()==before);
  for(uint64_t i=0;i<count;++i)CHECK(same_row(actual[i],expected[i]));
}
void rejected_inventory(larch3::workspace& workspace,larch3::object_handle source,larch3::clade_query query,
    larch3::clade_row* rows,size_t capacity,larch3::clade_page& page,error& err) {
  larch3::clade_row before[64]{};if(rows&&capacity<=64)for(size_t i=0;i<capacity;++i)before[i]=rows[i];
  const auto summary=page;const auto current=workspace.owned_bytes();
  CHECK(!workspace.inventory(source,query,rows,capacity,page,err));
  CHECK(workspace.owned_bytes()==current&&same_page(summary,page));
  if(rows&&capacity<=64)for(size_t i=0;i<capacity;++i)CHECK(same_row(before[i],rows[i]));
}

void inventory_cases(const char* path,storage_backend backing,uint32_t workers) {
  memory_budget memory{uint64_t{64}<<20},reference_memory{uint64_t{32}<<20},sample_memory{uint64_t{32}<<20};
  graph reference{},sample{};error err{};auto o=larch3_test::options(backing,workers);
  REQUIRE(read_source(path,reference,reference_memory,backing,workers,err)&&independent_copy(reference,sample,sample_memory,backing,workers,err));
  topology model{};REQUIRE(model.initialize(sample));
  CHECK(model.nodes[1]==15&&model.leaves[1]==8&&model.nodes[2]==7&&model.leaves[2]==4&&model.nodes[3]==7&&model.leaves[3]==4);
  {
    larch3::workspace workspace{memory,o},foreign{memory,o};larch3::object_handle dag{},tree{},second{};
    REQUIRE(workspace.load("dag",path,dag,err)&&workspace.sample("tree",dag,1979,12,tree,err));
    REQUIRE(workspace.sample("second",dag,1979,12,second,err));
    const auto* original=workspace.graph_view(dag,err);const auto* selected=workspace.graph_view(tree,err);REQUIRE(original&&selected);
    const auto initial=memory.current();
    constexpr uint64_t scans[]{1,2,3,64,__UINT64_MAX__},limits[]{1,2,3,64};
    for(auto scan:scans)for(auto limit:limits){uint64_t cursor{},count{};
      do{larch3::clade_query q{cursor,2,8,scan,limit};larch3::clade_row rows[64]{};larch3::clade_page page{};
        check_inventory(workspace,tree,sample,model,o,q,false);
        REQUIRE(workspace.inventory(tree,q,rows,64,page,err));
        for(uint64_t i=0;i<page.row_count;++i)CHECK(rows[i].node==++count);
        CHECK(page.next_cursor>cursor||page.done);cursor=page.next_cursor;
      }while(cursor<sample.nodes.size());CHECK(count==7&&memory.current()==initial);}
    // Filters can produce many empty NONTERMINAL pages, which must still
    // advance the raw-ID cursor. A row limit must not discard later matches.
    check_inventory(workspace,tree,sample,model,o,{0,4,4,1,1},false);
    check_inventory(workspace,tree,sample,model,o,{1,4,4,1,1},false);
    check_inventory(workspace,tree,sample,model,o,{2,4,4,16,1},false);
    check_inventory(workspace,tree,sample,model,o,{3,4,4,16,1},false);
    check_inventory(workspace,tree,sample,model,o,{sample.nodes.size(),2,8,1,1},false);
    larch3::clade_row rows[64]{};for(auto& row:rows)row={99,98,97,-96,95,94,93,92,91};
    larch3::clade_page page{{14,123,&workspace},89,88,87,86,85,84,83,82,81,80,true,true};
    constexpr larch3::clade_query bad[]{
      {0,0,8,1,1},{0,1,8,1,1},{0,4,3,1,1},{0,2,8,0,1},{0,2,8,1,0},{0,2,8,1,65},
      {17,2,8,1,1},{__UINT64_MAX__,2,8,1,1}};
    for(auto q:bad)rejected_inventory(workspace,tree,q,rows,64,page,err);
    rejected_inventory(workspace,dag,{},rows,64,page,err);
    auto stale=tree;++stale.generation;rejected_inventory(workspace,stale,{},rows,64,page,err);
    auto other=tree;other.owner=&foreign;rejected_inventory(workspace,other,{},rows,64,page,err);
    rejected_inventory(workspace,tree,{},nullptr,0,page,err);
    rejected_inventory(workspace,tree,{0,2,8,1,2},rows,1,page,err);
    // A failed temporary preparation publishes no rows/summary. Releasing an
    // external reservation permits an ordinary retry, with no poisoned cache.
    const auto available=memory.limit()-memory.current();REQUIRE(available>64);
    void* held=memory.allocate(size_t(available-32),err);REQUIRE(held);
    rejected_inventory(workspace,tree,{0,2,8,1,1},rows,64,page,err);memory.deallocate(held);
    check_inventory(workspace,tree,sample,model,o,{0,2,8,16,64},false);
    CHECK(memory.current()==initial&&workspace.load_count()==1&&larch3_test::same_graph(reference,*original)&&larch3_test::same_graph(sample,*selected));

    larch3::run_handle run{};REQUIRE(workspace.begin_run("run",tree,larch3_test::roots,4,2,1,2718,run,err)&&workspace.advance(run,err));
    const auto* session=workspace.search_view(run,err);REQUIRE(session);const graph* views[8]{};
    for(unsigned i=0;i<4;++i){views[i]=session->projection(i);views[4+i]=session->output(i);}
    size_t count{};const auto* history=session->job_journal(count);REQUIRE(history&&count==4);
    anchored_retained_session_job_record saved[4]{};for(unsigned i=0;i<4;++i)saved[i]=history[i];
    const auto current=memory.current(),allocations=memory.allocation_count();
    check_inventory(workspace,tree,sample,model,o,{0,2,8,16,64},true);
    CHECK(memory.current()==current&&memory.allocation_count()==allocations);
    // A different sampled owner cannot reuse the first tree's atlas even when
    // its value is identical. Failed preflight must not retire current views.
    check_inventory(workspace,second,sample,model,o,{0,2,8,3,2},false);
    rejected_inventory(workspace,tree,{0,2,8,0,1},rows,64,page,err);
    for(unsigned i=0;i<4;++i){CHECK(session->projection(i)==views[i]&&session->output(i)==views[4+i]&&
      larch3_test::same_job(saved[i],history[i])&&larch3_test::exact_assignment(*views[i],*views[4+i]));}
    CHECK(workspace.retire_run(run,err));
    check_inventory(workspace,tree,sample,model,o,{0,2,8,3,2},false);
    CHECK(memory.current()==initial&&workspace.load_count()==1&&larch3_test::same_graph(reference,*original)&&larch3_test::same_graph(sample,*selected));
    workspace.clear();CHECK(memory.current()==0);
  }
  CHECK(memory.current()==0);
  // Leaf and fragment caps filter individual clades; they do not silently
  // change runtime cursor meaning or turn min>effective-max into an error.
  o.max_search_nodes=8;o.max_search_leaves=4;
  {
    larch3::workspace workspace{memory,o};larch3::object_handle dag{},tree{};
    REQUIRE(workspace.load("dag",path,dag,err)&&workspace.sample("tree",dag,1979,12,tree,err));
    check_inventory(workspace,tree,sample,model,o,{0,2,8,64,64},false);
    check_inventory(workspace,tree,sample,model,o,{0,5,8,3,64},false);
    workspace.clear();CHECK(memory.current()==0);
  }
  printf("resident_inventory backing=%s workers=%u independent_topology=1 raw_pagination=1 local_caps=1 temporary_retry=1 atlas_reuse=1\n",backing==storage_backend::chain?"chain":"cdra",workers);
}

void retire_phase(const char* path,storage_backend backing,uint32_t workers,larch3::run_phase wanted) {
  memory_budget memory{uint64_t{64}<<20},source_memory{uint64_t{32}<<20},sample_memory{uint64_t{32}<<20};
  memory_budget control{uint64_t{64}<<20},output_memory{uint64_t{32}<<20},held_output_memory{uint64_t{32}<<20};
  graph reference{},sample{},expected{},held_expected{};error err{};
  auto o=larch3_test::options(backing,workers);if(wanted==larch3::run_phase::failed)o.max_node_site_work=30;
  REQUIRE(read_source(path,reference,source_memory,backing,workers,err)&&independent_copy(reference,sample,sample_memory,backing,workers,err));topology model{};REQUIRE(model.initialize(sample));
  {
    larch3::workspace workspace{memory,o},foreign{memory,o};larch3::object_handle dag{},tree{},held{},result{};larch3::run_handle run{},next{};
    REQUIRE(workspace.load("dag",path,dag,err)&&workspace.sample("tree",dag,1979,12,tree,err));
    const auto* original=workspace.graph_view(dag,err);const auto* source=workspace.graph_view(tree,err);REQUIRE(original&&source);
    const auto baseline=memory.current();REQUIRE(workspace.begin_run("run",tree,larch3_test::roots,4,2,1,2718,run,err));
    if(wanted==larch3::run_phase::failed)CHECK(!workspace.advance(run,err));
    else if(wanted!=larch3::run_phase::ready){REQUIRE(workspace.advance(run,err));
      if(wanted==larch3::run_phase::exhausted)REQUIRE(workspace.advance(run,err));
      if(wanted==larch3::run_phase::finalized)REQUIRE(workspace.finish("held",run,held,err));}
    larch3::run_stats state{};REQUIRE(workspace.inspect(run,state,err));CHECK(state.phase==wanted);
    const auto* session=workspace.search_view(run,err);REQUIRE(session);
    const auto trials=state.completed_trials,committed=state.committed_publications;
    check_inventory(workspace,tree,sample,model,o,{0,2,8,16,64},true);
    const auto current=memory.current(),reserved=workspace.reserved_bytes();
    auto stale=run;++stale.generation;CHECK(!workspace.retire_run(stale,err)&&memory.current()==current&&workspace.reserved_bytes()==reserved);
    auto other=run;other.owner=&foreign;CHECK(!workspace.retire_run(other,err));
    REQUIRE(workspace.inspect(run,state,err));CHECK(state.phase==wanted&&state.completed_trials==trials&&state.committed_publications==committed);
    const graph* saved_result=wanted==larch3::run_phase::finalized?workspace.graph_view(held,err):nullptr;
    const auto private_result=saved_result?saved_result->memory->current():0;
    if(saved_result){
      anchored_retained_session direct{};auto d=larch3_test::session_options(control,o,tree.generation);d.operation.trials=1;
      REQUIRE(direct.initialize(sample,d,err)&&direct.run_wave(err));
      REQUIRE(direct.snapshot_merged(held_expected,{.memory=&held_output_memory,.storage=backing,.workers=workers,.max_nodes=o.max_nodes,.max_edges=o.max_edges},err));
      CHECK(larch3_test::same_graph(held_expected,*saved_result));
    }
    REQUIRE(workspace.retire_run(run,err));
    CHECK(!workspace.search_view(run,err)&&!workspace.lookup_run("run",next,err)&&!workspace.retire_run(run,err));
    CHECK(workspace.graph_view(dag,err)==original&&workspace.graph_view(tree,err)==source&&workspace.load_count()==1&&
      larch3_test::same_graph(reference,*original)&&larch3_test::same_graph(sample,*source));
    CHECK(workspace.reserved_bytes()==memory.limit()+(saved_result?o.output_bytes:0));
    CHECK(workspace.owned_bytes()==memory.current()+private_result);
    if(!saved_result)CHECK(memory.current()==baseline);else CHECK(workspace.graph_view(held,err)==saved_result&&larch3_test::same_graph(held_expected,*saved_result));
    // Retirement permits recovery from a real accepted scoring failure. The
    // same immutable cap30 rejected root1's16*3 DP cells; roots2/3 need8*3.
    REQUIRE(workspace.begin_run("run",tree,small_roots,4,1,1,31415,next,err));CHECK(next.generation!=run.generation);
    REQUIRE(workspace.advance(next,err));const auto* recovered=workspace.search_view(next,err);REQUIRE(recovered);
    {
      anchored_retained_session direct{};auto d=larch3_test::session_options(control,o,tree.generation);
      d.roots=small_roots;d.waves=1;d.operation.trials=1;d.operation.seed=31415;
      REQUIRE(direct.initialize(sample,d,err)&&direct.run_wave(err));CHECK(larch3_test::same_session(*recovered,direct));
      for(unsigned i=0;i<4;++i)CHECK(larch3_test::exact_assignment(*recovered->projection(i),*recovered->output(i)));
      REQUIRE(workspace.finish("recovered",next,result,err));
      REQUIRE(direct.snapshot_merged(expected,{.memory=&output_memory,.storage=backing,.workers=workers,.max_nodes=o.max_nodes,.max_edges=o.max_edges},err));
      const auto* actual=workspace.graph_view(result,err);REQUIRE(actual);CHECK(larch3_test::same_graph(expected,*actual));
    }
    REQUIRE(workspace.retire_run(next,err));CHECK(control.current()==0);
    CHECK(workspace.reserved_bytes()==memory.limit()+o.output_bytes*(saved_result?2:1));
    CHECK(workspace.graph_view(tree,err)==source&&workspace.graph_view(dag,err)==original&&workspace.load_count()==1);
    if(saved_result)CHECK(workspace.graph_view(held,err)==saved_result&&larch3_test::same_graph(held_expected,*saved_result));
    larch3::object_handle looked{};CHECK(workspace.lookup("tree",looked,err)&&looked.slot==tree.slot&&looked.generation==tree.generation&&looked.owner==tree.owner);
    workspace.clear();CHECK(memory.current()==0&&!workspace.graph_view(tree,err)&&!workspace.graph_view(result,err)&&!workspace.search_view(next,err));
  }
  CHECK(memory.current()==0&&control.current()==0);
  printf("resident_retirement backing=%s workers=%u phase=%u source_loaded_once=1 stale_run=1 recovered_exact=1 zero_cleanup=1\n",backing==storage_backend::chain?"chain":"cdra",workers,unsigned(wanted));
}

void held_quotas(const char* path,storage_backend backing,uint32_t workers) {
  memory_budget memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};
  const auto run_quota=o.controller_bytes+4*(o.seed_bytes+o.working_bytes+o.score_bytes)+o.merge_bytes+o.output_bytes;
  o.aggregate_bytes=memory.limit()+run_quota+o.output_bytes;
  {
    larch3::workspace workspace{memory,o};larch3::object_handle dag{},tree{},results[2]{};larch3::run_handle run{},stale{};
    REQUIRE(workspace.load("dag",path,dag,err)&&workspace.sample("tree",dag,1979,12,tree,err));
    for(unsigned i=0;i<2;++i){REQUIRE(workspace.begin_run("run",tree,small_roots,4,1,1,2718+i,run,err));
      CHECK(workspace.reserved_bytes()==memory.limit()+run_quota+i*o.output_bytes);
      REQUIRE(workspace.advance(run,err)&&workspace.finish(i?"second":"first",run,results[i],err)&&workspace.retire_run(run,err));
      CHECK(workspace.reserved_bytes()==memory.limit()+(i+1)*o.output_bytes);stale=run;}
    const auto current=memory.current(),allocations=memory.allocation_count();
    CHECK(!workspace.begin_run("run",tree,small_roots,4,1,1,2718,run,err)&&err.code==errc::resource_limit);
    CHECK(memory.current()==current&&memory.allocation_count()==allocations&&!workspace.search_view(stale,err));
    CHECK(workspace.graph_view(results[0],err)&&workspace.graph_view(results[1],err)&&workspace.load_count()==1&&workspace.object_count()==4);
    larch3::clade_row rows[64]{};larch3::clade_page page{};rejected_inventory(workspace,results[0],{},rows,64,page,err);
    workspace.clear();CHECK(memory.current()==0);
  }
}

void cancelled_retirement(const char* path,storage_backend backing,uint32_t workers) {
  memory_budget memory{uint64_t{64}<<20};ogi::stop_source stop{};auto o=larch3_test::options(backing,workers);o.cancellation=stop.get_token();error err{};
  {
    larch3::workspace workspace{memory,o};larch3::object_handle dag{},tree{};larch3::run_handle run{},replacement{};
    REQUIRE(workspace.load("dag",path,dag,err)&&workspace.sample("tree",dag,1979,12,tree,err));const auto baseline=memory.current();
    REQUIRE(workspace.begin_run("run",tree,small_roots,4,2,1,2718,run,err)&&workspace.advance(run,err)&&stop.request_stop());
    CHECK(!workspace.advance(run,err));larch3::run_stats state{};REQUIRE(workspace.inspect(run,state,err));
    CHECK(state.phase==larch3::run_phase::failed&&state.completed_waves==1&&state.committed_publications==4);
    REQUIRE(workspace.retire_run(run,err));CHECK(memory.current()==baseline&&workspace.reserved_bytes()==memory.limit()&&!workspace.search_view(run,err));
    CHECK(workspace.graph_view(dag,err)&&workspace.graph_view(tree,err)&&workspace.load_count()==1);
    // An external stop request is sticky. Retirement is cleanup, not permission
    // to silently reset its owner or promise a successful next scientific wave.
    const bool initialized=workspace.begin_run("again",tree,small_roots,4,1,1,2718,replacement,err);
    if(initialized){CHECK(!workspace.advance(replacement,err));REQUIRE(workspace.retire_run(replacement,err));}
    CHECK(memory.current()==baseline&&workspace.reserved_bytes()==memory.limit());
    workspace.clear();CHECK(memory.current()==0);
  }
}
bool write_unary(const char* path,error& err) {
  memory_budget memory{uint64_t{8}<<20};graph source{};load_options o{.memory=&memory};
  if(!source.initialize({.nodes=3,.edges=2,.strings=2,.samples=1},o,err))return false;
  source.strings[0]='A';source.strings[1]='x';source.reference_sequence={0,1};source.samples[0]={1,1};
  source.nodes[2].samples_begin=0;source.nodes[2].sample_count=1;source.nodes[2].compat_sample_present=true;source.nodes[2].compat_sample={1,1};
  source.edges[0]={.parent=0,.child=1,.weight=1};source.edges[1]={.parent=1,.child=2,.weight=1};
  return finalize_graph(source,o,err)&&save_native(source,path,memory,err);
}
void unsupported_inventory(const char* path,storage_backend backing,uint32_t workers) {
  memory_budget memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {
    larch3::workspace workspace{memory,o};larch3::object_handle dag{},tree{};larch3::run_handle run{};
    REQUIRE(workspace.load("dag",path,dag,err)&&workspace.sample("tree",dag,1979,12,tree,err));
    const auto baseline=memory.current();larch3::clade_row rows[64]{};larch3::clade_page page{};
    rejected_inventory(workspace,tree,{0,2,8,16,64},rows,64,page,err);CHECK(err.code==errc::unsupported);
    // A verified sample is a tree, not automatically anchored-SPR eligible.
    // Inventory and begin must both reject its unary inner node honestly.
    constexpr uint64_t unary_roots[4]{1,1,1,1};
    CHECK(!workspace.begin_run("run",tree,unary_roots,4,1,1,2718,run,err)&&err.code==errc::unsupported);
    CHECK(memory.current()==baseline&&workspace.load_count()==1&&workspace.object_count()==2&&workspace.graph_view(tree,err));
    workspace.clear();CHECK(memory.current()==0);
  }
}
} // namespace

int main() {
  char path[]="/tmp/ogi-resident-lifecycle-XXXXXX";const auto fd=mkstemp(path);
  if(fd<0){perror("mkstemp");return 1;}close(fd);unlink(path);
  {memory_budget memory{uint64_t{32}<<20};graph source{};error err{};
    if(!larch3_test::fixture(source,{.memory=&memory},err)||!save_native(source,path,memory,err)){
      fprintf(stderr,"cannot create resident lifecycle fixture: %s\n",err.message);unlink(path);return 1;}}
  char unary[128]{};snprintf(unary,sizeof(unary),"%s.unary",path);error err{};
  if(!write_unary(unary,err)){fprintf(stderr,"cannot create unary fixture: %s\n",err.message);unlink(path);return 1;}
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t workers[]{1,4};
  constexpr larch3::run_phase phases[]{larch3::run_phase::ready,larch3::run_phase::active,larch3::run_phase::exhausted,larch3::run_phase::failed,larch3::run_phase::finalized};
  for(auto backing:backings)for(auto count:workers){inventory_cases(path,backing,count);
    for(auto phase:phases)retire_phase(path,backing,count,phase);held_quotas(path,backing,count);cancelled_retirement(path,backing,count);
    unsupported_inventory(unary,backing,count);}
  unlink(unary);unlink(path);return failures?1:0;
}
