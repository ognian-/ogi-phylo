#include "larch3_science_fixture.hpp"
#include "../src/larch3_workspace_detail.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"resident drop assertion failed at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
#define REQUIRE(x) do{if(!(x)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t small_roots[4]{2,3,2,3};
using larch3::detail::next_graph_generation;
using larch3::detail::graph_generation_reusable;
static_assert(next_graph_generation(1)==2&&graph_generation_reusable(1));
static_assert(next_graph_generation(__UINT64_MAX__-2)==__UINT64_MAX__-1&&graph_generation_reusable(__UINT64_MAX__-1));
static_assert(next_graph_generation(__UINT64_MAX__-1)==__UINT64_MAX__&&!graph_generation_reusable(__UINT64_MAX__));
static_assert(next_graph_generation(__UINT64_MAX__)==__UINT64_MAX__);

bool read_source(const char* path,graph& source,memory_budget& memory,storage_backend backing,uint32_t workers,error& err) {
  input_source input{};load_options o{.memory=&memory,.storage=backing,.workers=workers};
  return input.open(path,{},memory,err)&&load_native(input.view(),o,source,err)&&finalize_graph(source,o,err);
}
bool independent_sample(const graph& source,graph& output,memory_budget& memory,storage_backend backing,uint32_t workers,error& err) {
  tree_sampler sampler{};sampling_metrics metrics{};load_options o{.memory=&memory,.storage=backing,.workers=workers};
  return sampler.initialize(source,o,err)&&sampler.sample(1979,12,output,o,metrics,err)&&larch3_test::independent_sample(source,output,1979,12);
}
bool unchanged_run(const anchored_retained_session& actual,const anchored_retained_session& direct) {
  if(!larch3_test::same_session(actual,direct))return false;
  for(unsigned i=0;i<4;++i){const auto* p=actual.projection(i);const auto* q=direct.projection(i);const auto* a=actual.output(i);const auto* b=direct.output(i);
    if(!p||!q||!a||!b||!larch3_test::same_graph(*p,*q)||!larch3_test::same_graph(*a,*b))return false;}
  return true;
}
void bad_drop(larch3::workspace& w,larch3::object_handle handle,memory_budget& memory,error& err) {
  const auto current=memory.current(),owned=w.owned_bytes(),reserved=w.reserved_bytes(),allocations=memory.allocation_count();
  const auto copies=memory.tracked_copy_bytes();
  const auto objects=w.object_count(),loads=w.load_count(),inspections=w.inspection_count();
  CHECK(!w.drop_graph(handle,err));
  CHECK(memory.current()==current&&w.owned_bytes()==owned&&w.reserved_bytes()==reserved&&memory.allocation_count()==allocations&&
    memory.tracked_copy_bytes()==copies&&w.object_count()==objects&&w.load_count()==loads&&w.inspection_count()==inspections);
}

void protected_phase(const char* path,storage_backend backing,uint32_t workers,larch3::run_phase wanted) {
  memory_budget memory{uint64_t{64}<<20},source_memory{uint64_t{32}<<20},sample_memory{uint64_t{32}<<20};
  memory_budget control{uint64_t{64}<<20},output_memory{uint64_t{32}<<20};graph reference{},sample{},expected_result{};error err{};
  auto o=larch3_test::options(backing,workers);if(wanted==larch3::run_phase::failed)o.max_node_site_work=30;
  REQUIRE(read_source(path,reference,source_memory,backing,workers,err)&&independent_sample(reference,sample,sample_memory,backing,workers,err));
  {
    larch3::workspace w{memory,o},foreign{memory,o};larch3::object_handle parent{},tree{},result{},replacement_parent{},replacement_tree{};larch3::run_handle run{};
    REQUIRE(w.load("parent",path,parent,err)&&w.sample("tree",parent,1979,12,tree,err));
    const auto* source=w.graph_view(tree,err);const auto* loaded=w.graph_view(parent,err);REQUIRE(source&&loaded);
    REQUIRE(w.begin_run("run",tree,larch3_test::roots,4,2,1,2718,run,err));
    anchored_retained_session direct{};auto d=larch3_test::session_options(control,o,tree.generation);d.operation.trials=1;
    REQUIRE(direct.initialize(sample,d,err));
    if(wanted==larch3::run_phase::failed){CHECK(!w.advance(run,err));CHECK(!direct.run_wave(err));}
    else if(wanted!=larch3::run_phase::ready){REQUIRE(w.advance(run,err)&&direct.run_wave(err));
      if(wanted==larch3::run_phase::exhausted)REQUIRE(w.advance(run,err)&&direct.run_wave(err));
      if(wanted==larch3::run_phase::finalized){REQUIRE(w.finish("saved",run,result,err));
        REQUIRE(direct.snapshot_merged(expected_result,{.memory=&output_memory,.storage=backing,.workers=workers,.max_nodes=o.max_nodes,.max_edges=o.max_edges},err));}}
    larch3::run_stats state{};REQUIRE(w.inspect(run,state,err));CHECK(state.phase==wanted);
    const auto* session=w.search_view(run,err);REQUIRE(session);CHECK(unchanged_run(*session,direct));
    const graph* views[8]{};for(unsigned i=0;i<4;++i){views[i]=session->projection(i);views[4+i]=session->output(i);}
    const graph* saved=wanted==larch3::run_phase::finalized?w.graph_view(result,err):nullptr;
    if(saved)CHECK(larch3_test::same_graph(*saved,expected_result));
    bad_drop(w,tree,memory,err);CHECK(w.search_view(run,err)==session&&unchanged_run(*session,direct));
    CHECK(larch3_test::same_graph(*source,sample)&&larch3_test::same_graph(*loaded,reference));
    for(unsigned i=0;i<4;++i)CHECK(session->projection(i)==views[i]&&session->output(i)==views[4+i]);
    auto stale=tree;++stale.generation;bad_drop(w,stale,memory,err);
    auto other=tree;other.owner=&foreign;bad_drop(w,other,memory,err);
    bad_drop(w,{16,1,&w},memory,err);bad_drop(w,{},memory,err);
    larch3::object_handle unknown{};CHECK(!w.lookup("unknown",unknown,err)&&!w.lookup("run",unknown,err));bad_drop(w,unknown,memory,err);
    CHECK(unchanged_run(*session,direct)&&w.inspect(run,state,err)&&state.phase==wanted);
    // The run borrows the independently owned sample, not its loaded parent.
    // Dropping the parent is allowed in EVERY phase, including failed/finalized.
    const auto before_parent=memory.current(),reservation=w.reserved_bytes();REQUIRE(w.drop_graph(parent,err));
    CHECK(memory.current()<before_parent&&w.reserved_bytes()==reservation&&w.load_count()==1&&!w.graph_view(parent,err)&&!w.lookup("parent",unknown,err));
    CHECK(w.graph_view(tree,err)==source&&larch3_test::same_graph(*source,sample)&&unchanged_run(*session,direct));
    if(saved)CHECK(w.graph_view(result,err)==saved&&larch3_test::same_graph(*saved,expected_result));
    // Reusing the freed parent name/slot changes only that graph's generation.
    REQUIRE(w.load("parent",path,replacement_parent,err));
    CHECK(replacement_parent.slot==parent.slot&&replacement_parent.generation!=parent.generation&&w.load_count()==2);
    bad_drop(w,parent,memory,err);CHECK(unchanged_run(*session,direct)&&w.graph_view(tree,err)==source);
    bad_drop(w,tree,memory,err);REQUIRE(w.retire_run(run,err));
    CHECK(!w.search_view(run,err));REQUIRE(w.drop_graph(tree,err));
    CHECK(!w.graph_view(tree,err)&&!w.lookup("tree",unknown,err)&&w.load_count()==2);
    REQUIRE(w.sample("tree",replacement_parent,1979,12,replacement_tree,err));
    CHECK(replacement_tree.slot==tree.slot&&replacement_tree.generation!=tree.generation);
    const auto* current=w.graph_view(replacement_tree,err);REQUIRE(current);CHECK(larch3_test::same_graph(*current,sample));
    bad_drop(w,tree,memory,err);CHECK(w.graph_view(replacement_tree,err)==current);
    larch3::object_handle named{};CHECK(w.lookup("tree",named,err)&&named.slot==replacement_tree.slot&&named.generation==replacement_tree.generation);
    if(saved){CHECK(larch3_test::same_graph(*saved,expected_result));REQUIRE(w.drop_graph(result,err));}
    REQUIRE(w.drop_graph(replacement_tree,err)&&w.drop_graph(replacement_parent,err));
    CHECK(w.object_count()==0&&w.owned_bytes()==0&&memory.current()==0&&w.reserved_bytes()==memory.limit()&&w.load_count()==2);
    CHECK(!w.graph_view(replacement_tree,err)&&!w.graph_view(replacement_parent,err));w.clear();CHECK(memory.current()==0);
  }
  CHECK(memory.current()==0&&control.current()==0);
  printf("resident_drop backing=%s workers=%u phase=%u source_protected=1 independent_parent=1 exact_payload_genomes=1 slot_reuse=1 zero_owned=1\n",
    backing==storage_backend::chain?"chain":"cdra",workers,unsigned(wanted));
}

bool finish_pair(larch3::workspace& w,larch3::object_handle tree,const graph& source,const larch3::workspace_options& o,
    memory_budget& control,memory_budget& output_memory,const char* destination,uint64_t seed,
    graph& expected,larch3::object_handle& result,error& err) {
  larch3::run_handle run{};if(!w.begin_run("run",tree,small_roots,4,1,2,seed,run,err))return false;
  anchored_retained_session direct{};auto d=larch3_test::session_options(control,o,tree.generation);
  d.roots=small_roots;d.waves=1;d.operation.trials=2;d.operation.seed=seed;
  if(!direct.initialize(source,d,err)||!w.advance(run,err)||!direct.run_wave(err))return false;
  const auto* actual=w.search_view(run,err);if(!actual||!unchanged_run(*actual,direct))return false;
  for(unsigned i=0;i<4;++i)if(!larch3_test::exact_assignment(*actual->projection(i),*actual->output(i)))return false;
  if(!w.finish(destination,run,result,err)||!direct.snapshot_merged(expected,
      {.memory=&output_memory,.storage=o.storage,.workers=o.workers,.max_nodes=o.max_nodes,.max_edges=o.max_edges},err))return false;
  const auto* output=w.graph_view(result,err);return output&&larch3_test::same_graph(*output,expected)&&w.retire_run(run,err);
}

void quota_and_result_reuse(const char* path,storage_backend backing,uint32_t workers) {
  memory_budget memory{uint64_t{64}<<20},source_memory{uint64_t{32}<<20},sample_memory{uint64_t{32}<<20},control{uint64_t{64}<<20},child_memory{uint64_t{32}<<20};
  memory_budget result_memory[3]{memory_budget{uint64_t{32}<<20},memory_budget{uint64_t{32}<<20},memory_budget{uint64_t{32}<<20}};
  graph reference{},sample{},expected[3]{},expected_child{};error err{};auto o=larch3_test::options(backing,workers);
  const auto run_quota=o.controller_bytes+4*(o.seed_bytes+o.working_bytes+o.score_bytes)+o.merge_bytes+o.output_bytes;
  o.aggregate_bytes=memory.limit()+run_quota+o.output_bytes;
  REQUIRE(read_source(path,reference,source_memory,backing,workers,err)&&independent_sample(reference,sample,sample_memory,backing,workers,err));
  {
    larch3::workspace w{memory,o};larch3::object_handle parent{},tree{},results[3]{};larch3::run_handle rejected{};
    REQUIRE(w.load("parent",path,parent,err)&&w.sample("tree",parent,1979,12,tree,err));
    REQUIRE(finish_pair(w,tree,sample,o,control,result_memory[0],"a",2718,expected[0],results[0],err));
    REQUIRE(finish_pair(w,tree,sample,o,control,result_memory[1],"b",31415,expected[1],results[1],err));
    CHECK(control.current()==0&&w.reserved_bytes()==memory.limit()+2*o.output_bytes);
    const auto* b=w.graph_view(results[1],err);REQUIRE(b);CHECK(larch3_test::same_graph(*b,expected[1]));
    const auto main_before=memory.current(),owned_before=w.owned_bytes(),allocations=memory.allocation_count();
    CHECK(!w.begin_run("run",tree,small_roots,4,1,2,161803,rejected,err)&&err.code==errc::resource_limit);
    CHECK(memory.current()==main_before&&w.owned_bytes()==owned_before&&memory.allocation_count()==allocations);
    const auto* a=w.graph_view(results[0],err);REQUIRE(a);const auto private_bytes=a->memory->current();CHECK(private_bytes>0);
    REQUIRE(w.drop_graph(results[0],err));const auto main_after=memory.current();
    CHECK(main_after<main_before&&w.owned_bytes()==owned_before-private_bytes-(main_before-main_after)&&
      w.reserved_bytes()==memory.limit()+o.output_bytes&&memory.allocation_count()==allocations&&w.load_count()==1);
    CHECK(!w.graph_view(results[0],err)&&w.graph_view(results[1],err)==b&&larch3_test::same_graph(*b,expected[1]));
    REQUIRE(finish_pair(w,tree,sample,o,control,result_memory[2],"a",161803,expected[2],results[2],err));
    CHECK(results[2].slot==results[0].slot&&results[2].generation!=results[0].generation);
    const auto* c=w.graph_view(results[2],err);REQUIRE(c);bad_drop(w,results[0],memory,err);
    CHECK(w.graph_view(results[2],err)==c&&larch3_test::same_graph(*c,expected[2])&&w.graph_view(results[1],err)==b&&larch3_test::same_graph(*b,expected[1]));
    CHECK(w.reserved_bytes()==memory.limit()+2*o.output_bytes&&w.load_count()==1);
    // Exercise the other ownership direction explicitly: sample a fresh owned
    // tree from a private-budget MERGED parent, then destroy that parent.
    tree_sampler child_sampler{};sampling_metrics child_work{};larch3::object_handle child{};
    load_options child_options{.memory=&child_memory,.storage=backing,.workers=workers};
    REQUIRE(child_sampler.initialize(expected[1],child_options,err)&&
      child_sampler.sample(1979,12,expected_child,child_options,child_work,err)&&child_sampler.verify(expected_child,child_options,err));
    REQUIRE(w.sample("child",results[1],1979,12,child,err));const auto* owned_child=w.graph_view(child,err);REQUIRE(owned_child);
    CHECK(larch3_test::same_graph(*owned_child,expected_child)&&owned_child->memory!=b->memory);
    // Both sampled and merged outputs own payloads independently of their
    // loaded/sample parents. They remain usable after those parents are gone.
    REQUIRE(w.drop_graph(parent,err)&&w.drop_graph(tree,err));
    CHECK(larch3_test::same_graph(*b,expected[1])&&larch3_test::same_graph(*c,expected[2]));
    REQUIRE(w.drop_graph(results[1],err)&&w.drop_graph(results[2],err));
    CHECK(w.graph_view(child,err)==owned_child&&larch3_test::same_graph(*owned_child,expected_child));
    REQUIRE(w.drop_graph(child,err));
    CHECK(w.owned_bytes()==0&&memory.current()==0&&w.object_count()==0&&w.reserved_bytes()==memory.limit()&&w.load_count()==1);
  }
  CHECK(memory.current()==0&&control.current()==0);
}

void slot_cycles(const char* path,storage_backend backing,uint32_t workers) {
  memory_budget memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {
    larch3::workspace w{memory,o};larch3::object_handle parent{},history[17]{};
    REQUIRE(w.load("parent",path,parent,err));
    for(unsigned i=0;i<17;++i){REQUIRE(w.sample("reused",parent,1979,12,history[i],err));
      CHECK(history[i].slot==1&&history[i].generation==uint64_t(i)+1);
      for(unsigned j=0;j<i;++j){bad_drop(w,history[j],memory,err);CHECK(!w.graph_view(history[j],err));}
      REQUIRE(w.drop_graph(history[i],err));CHECK(w.object_count()==1&&w.load_count()==1);}
    larch3::object_handle slots[15]{},replacement{};char name[32]{};
    for(unsigned i=0;i<15;++i){snprintf(name,sizeof(name),"slot_%u",i);REQUIRE(w.sample(name,parent,1979,12,slots[i],err));}
    CHECK(w.object_count()==16);const auto allocations=memory.allocation_count(),owned=w.owned_bytes();
    CHECK(!w.sample("overflow",parent,1979,12,replacement,err)&&err.code==errc::resource_limit&&memory.allocation_count()==allocations&&w.owned_bytes()==owned);
    REQUIRE(w.drop_graph(slots[6],err)&&w.sample("slot_6",parent,1979,12,replacement,err));
    CHECK(replacement.slot==slots[6].slot&&replacement.generation!=slots[6].generation);bad_drop(w,slots[6],memory,err);
    for(unsigned i=0;i<15;++i)REQUIRE(w.drop_graph(i==6?replacement:slots[i],err));
    REQUIRE(w.drop_graph(parent,err));CHECK(memory.current()==0&&w.owned_bytes()==0&&w.reserved_bytes()==memory.limit());
  }
}

void stopped_cleanup(const char* path,storage_backend backing,uint32_t workers) {
  memory_budget memory{uint64_t{64}<<20};ogi::stop_source stop{};auto o=larch3_test::options(backing,workers);o.cancellation=stop.get_token();error err{};
  {
    larch3::workspace w{memory,o};larch3::object_handle parent{},tree{};larch3::run_handle run{};
    REQUIRE(w.load("parent",path,parent,err)&&w.sample("tree",parent,1979,12,tree,err));
    REQUIRE(w.begin_run("run",tree,small_roots,4,2,1,2718,run,err)&&w.advance(run,err)&&stop.request_stop());
    CHECK(!w.advance(run,err));larch3::run_stats state{};REQUIRE(w.inspect(run,state,err));CHECK(state.phase==larch3::run_phase::failed);
    bad_drop(w,tree,memory,err);REQUIRE(w.drop_graph(parent,err)&&w.retire_run(run,err)&&w.drop_graph(tree,err));
    CHECK(memory.current()==0&&w.owned_bytes()==0&&w.reserved_bytes()==memory.limit()&&w.load_count()==1&&!w.search_view(run,err)&&stop.stop_requested());
  }
}
} // namespace

int main() {
  char path[]="/tmp/ogi-resident-drop-XXXXXX";const auto fd=mkstemp(path);
  if(fd<0){perror("mkstemp");return 1;}close(fd);unlink(path);
  {memory_budget memory{uint64_t{32}<<20};graph source{};error err{};
    if(!larch3_test::fixture(source,{.memory=&memory},err)||!save_native(source,path,memory,err)){
      fprintf(stderr,"cannot create resident drop fixture: %s\n",err.message);unlink(path);return 1;}}
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t workers[]{1,4};
  constexpr larch3::run_phase phases[]{larch3::run_phase::ready,larch3::run_phase::active,larch3::run_phase::exhausted,larch3::run_phase::failed,larch3::run_phase::finalized};
  for(auto backing:backings)for(auto count:workers){for(auto phase:phases)protected_phase(path,backing,count,phase);
    quota_and_result_reuse(path,backing,count);slot_cycles(path,backing,count);stopped_cleanup(path,backing,count);}
  unlink(path);return failures?1:0;
}
