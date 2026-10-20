#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"resident objects assertion failed at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
#define REQUIRE(x) do{if(!(x)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t roots[4]{2,3,2,3};
struct expected_graph {char name[64]{};larch3::object_handle handle{};larch3::object_kind kind{};uint64_t load{};};
expected_graph entry(const char* name,larch3::object_handle handle,larch3::object_kind kind,uint64_t load=0) {
  expected_graph result{};memcpy(result.name,name,strlen(name)+1);result.handle=handle;result.kind=kind;result.load=load;return result;
}
bool same_handle(larch3::object_handle a,larch3::object_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
bool same_snapshot(const larch3::workspace_snapshot& a,const larch3::workspace_snapshot& b) {
  if(a.graph_count!=b.graph_count||a.has_run!=b.has_run)return false;
  for(uint64_t i=0;i<a.graph_count;++i){const auto& x=a.graphs[i];const auto& y=b.graphs[i];
    if(strcmp(x.name,y.name)||!same_handle(x.handle,y.handle)||x.kind!=y.kind||x.nodes!=y.nodes||x.edges!=y.edges||x.mutations!=y.mutations||
      x.load_number!=y.load_number||x.private_budget!=y.private_budget||x.private_owned_bytes!=y.private_owned_bytes||x.private_reserved_bytes!=y.private_reserved_bytes)return false;}
  if(a.has_run&&(strcmp(a.run.name,b.run.name)||a.run.handle.generation!=b.run.handle.generation||a.run.handle.owner!=b.run.handle.owner||
      a.run.phase!=b.run.phase||!same_handle(a.run.source,b.run.source)))return false;
#define FIELD(f) if(a.f!=b.f)return false
  FIELD(main_owned_bytes);FIELD(main_reserved_bytes);FIELD(private_owned_bytes);FIELD(private_reserved_bytes);FIELD(run_owned_bytes);FIELD(run_reserved_bytes);
  FIELD(owned_bytes);FIELD(reserved_bytes);FIELD(aggregate_limit_bytes);FIELD(load_count);FIELD(inspection_count);
#undef FIELD
  return true;
}
struct charge {uint64_t current{},peak{},allocations{},copies{};};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes()};}
charge observe(anchored_budget_observation m){return {m.current,m.peak,m.allocations,m.copies};}
struct effects {charge budgets[32]{};size_t count{};uint64_t loads{},inspections{},scratch{},scratch_peak{};};
effects observe(larch3::workspace& w,memory_budget& memory,const expected_graph* objects,size_t count,const anchored_retained_session* run) {
  effects result{};result.budgets[result.count++]=observe(memory);result.loads=w.load_count();result.inspections=w.inspection_count();
  result.scratch=memory.scratch_current();result.scratch_peak=memory.scratch_peak();error err{};
  for(size_t i=0;i<count;++i){const auto* g=w.graph_view(objects[i].handle,err);if(g&&g->memory!=&memory)result.budgets[result.count++]=observe(*g->memory);}
  if(run){result.budgets[result.count++]=observe(*run->atlas()->memory());result.budgets[result.count++]=observe(run->metrics().merge_budget);
    for(unsigned slot=0;slot<4;++slot)for(unsigned phase=0;phase<3;++phase)result.budgets[result.count++]=observe(run->graph_budget(slot,phase));}
  return result;
}
bool same_effects(const effects& a,const effects& b) {
  if(a.count!=b.count||a.loads!=b.loads||a.inspections!=b.inspections||a.scratch!=b.scratch||a.scratch_peak!=b.scratch_peak)return false;
  for(size_t i=0;i<a.count;++i){const auto& x=a.budgets[i];const auto& y=b.budgets[i];if(x.current!=y.current||x.peak!=y.peak||x.allocations!=y.allocations||x.copies!=y.copies)return false;}
  return true;
}
void verify(larch3::workspace& w,memory_budget& memory,const larch3::workspace_options& options,
    const expected_graph* objects,size_t count,const larch3::run_handle* handle,larch3::run_phase phase,
    larch3::workspace_snapshot& snapshot) {
  error err{};const auto* run=handle?w.search_view(*handle,err):nullptr;REQUIRE(!handle||run);
  const auto before=observe(w,memory,objects,count,run);const larch3::workspace& readonly=w;
  REQUIRE(readonly.list_objects(snapshot,err));larch3::workspace_snapshot again{};REQUIRE(readonly.list_objects(again,err));
  CHECK(same_snapshot(snapshot,again)&&same_effects(before,observe(w,memory,objects,count,run)));
  CHECK(snapshot.graph_count==count&&snapshot.has_run==(handle!=nullptr)&&snapshot.load_count==before.loads&&snapshot.inspection_count==before.inspections);
  uint64_t private_current{},private_limits{},run_current{},run_limit{};
  for(size_t i=0;i<count;++i){const auto& row=snapshot.graphs[i];const auto& expected=objects[i];const auto* graph=w.graph_view(expected.handle,err);REQUIRE(graph);
    CHECK(!strcmp(row.name,expected.name)&&same_handle(row.handle,expected.handle)&&row.kind==expected.kind&&row.load_number==expected.load&&
      row.nodes==graph->nodes.size()&&row.edges==graph->edges.size()&&row.mutations==graph->mutations.size());
    CHECK(i==0||snapshot.graphs[i-1].handle.slot<row.handle.slot);
    const bool owned=graph->memory!=&memory;CHECK(row.private_budget==owned);
    CHECK(row.private_owned_bytes==(owned?graph->memory->current():0)&&row.private_reserved_bytes==(owned?graph->memory->limit():0));
    if(owned){private_current+=graph->memory->current();private_limits+=graph->memory->limit();}}
  if(run){CHECK(!strcmp(snapshot.run.name,"run")&&snapshot.run.handle.generation==handle->generation&&snapshot.run.handle.owner==&w&&snapshot.run.phase==phase);
    larch3::object_handle source{};REQUIRE(w.lookup("tree",source,err));CHECK(same_handle(snapshot.run.source,source));
    // Independently sum the actual distinct controller/merge/private owners,
    // rather than using the production session-total-minus-source calculation.
    run_current=run->atlas()->memory()->current()+run->metrics().merge_budget.current;
    for(unsigned slot=0;slot<4;++slot)for(unsigned p=0;p<3;++p)run_current+=run->graph_budget(slot,p).current;
    run_limit=options.controller_bytes+4*(options.seed_bytes+options.working_bytes+options.score_bytes)+options.merge_bytes+options.output_bytes;
    if(phase==larch3::run_phase::finalized)run_limit-=options.output_bytes;}
  CHECK(snapshot.main_owned_bytes==memory.current()&&snapshot.main_reserved_bytes==memory.limit()&&snapshot.private_owned_bytes==private_current&&
    snapshot.private_reserved_bytes==private_limits&&snapshot.run_owned_bytes==run_current&&snapshot.run_reserved_bytes==run_limit&&
    snapshot.owned_bytes==memory.current()+private_current+run_current&&snapshot.reserved_bytes==memory.limit()+private_limits+run_limit&&snapshot.aggregate_limit_bytes==options.aggregate_bytes);
}
bool read_source(const char* path,graph& source,memory_budget& memory,storage_backend backing,uint32_t workers,error& err) {
  input_source input{};load_options o{.memory=&memory,.storage=backing,.workers=workers};
  return input.open(path,{},memory,err)&&load_native(input.view(),o,source,err)&&finalize_graph(source,o,err);
}
bool sample_reference(const graph& source,graph& sample,memory_budget& memory,storage_backend backing,uint32_t workers,error& err) {
  tree_sampler sampler{};sampling_metrics metrics{};load_options o{.memory=&memory,.storage=backing,.workers=workers};
  return sampler.initialize(source,o,err)&&sampler.sample(1979,12,sample,o,metrics,err)&&larch3_test::independent_sample(source,sample,1979,12);
}
bool same_working(const working_tree& a,const working_tree& b) {
  if(a.node_slots()!=b.node_slots()||a.edge_slots()!=b.edge_slots()||a.live_node_count()!=b.live_node_count()||a.live_edge_count()!=b.live_edge_count()||a.trial_pending()!=b.trial_pending())return false;
  for(uint64_t i=0;i<a.node_slots();++i){const auto& x=a.node_at(i);const auto& y=b.node_at(i);
    if(x.source_node!=y.source_node||x.parent_edge!=y.parent_edge||x.first_child!=y.first_child||x.last_child!=y.last_child||x.child_count!=y.child_count||x.kind!=y.kind||x.active!=y.active)return false;
    auto ac=a.source()->genome_storage.begin(x.genome),bc=b.source()->genome_storage.begin(y.genome);for(;;){genome_entry xg{},yg{};const auto ah=a.source()->genome_storage.next(ac,xg),bh=b.source()->genome_storage.next(bc,yg);if(ah!=bh)return false;if(!ah)break;if(xg.position!=yg.position||xg.base!=yg.base)return false;}}
  for(uint64_t i=0;i<a.edge_slots();++i){const auto& x=a.edge_at(i);const auto& y=b.edge_at(i);if(x.parent!=y.parent||x.child!=y.child||x.previous!=y.previous||x.next!=y.next||x.active!=y.active||larch3_test::float_bits(x.weight)!=larch3_test::float_bits(y.weight))return false;}
  return true;
}
void empty_extreme() {
  memory_budget memory{__UINT64_MAX__};larch3::workspace_options options{};options.aggregate_bytes=1;larch3::workspace w{memory,options};
  larch3::workspace_snapshot snapshot{};verify(w,memory,options,nullptr,0,nullptr,larch3::run_phase::ready,snapshot);
  CHECK(snapshot.reserved_bytes==__UINT64_MAX__&&snapshot.owned_bytes==0&&snapshot.reserved_bytes>snapshot.aggregate_limit_bytes);
  w.clear();verify(w,memory,options,nullptr,0,nullptr,larch3::run_phase::ready,snapshot);CHECK(memory.current()==0);
}

void phase_case(const char* path,storage_backend backing,uint32_t workers,larch3::run_phase wanted) {
  memory_budget memory{uint64_t{64}<<20},reference_memory{uint64_t{32}<<20},sample_memory{uint64_t{32}<<20},control{uint64_t{64}<<20},output_memory{uint64_t{32}<<20};
  graph reference{},sample{},expected_result{};error err{};auto o=larch3_test::options(backing,workers);if(wanted==larch3::run_phase::failed)o.max_node_site_work=30;
  REQUIRE(read_source(path,reference,reference_memory,backing,workers,err)&&sample_reference(reference,sample,sample_memory,backing,workers,err));
  {
    larch3::workspace w{memory,o};larch3::workspace_snapshot snapshot{};verify(w,memory,o,nullptr,0,nullptr,wanted,snapshot);
    larch3::object_handle parent{},tree{},result{};larch3::run_handle run{};
    REQUIRE(w.load("parent",path,parent,err)&&w.sample("tree",parent,1979,12,tree,err));larch3::object_stats inspection{};REQUIRE(w.inspect(parent,inspection,err));
    expected_graph objects[3]{entry("parent",parent,larch3::object_kind::loaded_dag,1),entry("tree",tree,larch3::object_kind::sampled_tree)};
    verify(w,memory,o,objects,2,nullptr,wanted,snapshot);
    REQUIRE(w.begin_run("run",tree,larch3_test::roots,4,2,1,2718,run,err));
    anchored_retained_session direct{};auto d=larch3_test::session_options(control,o,tree.generation);d.operation.trials=1;REQUIRE(direct.initialize(sample,d,err));
    if(wanted==larch3::run_phase::failed){CHECK(!w.advance(run,err));CHECK(!direct.run_wave(err));}
    else if(wanted!=larch3::run_phase::ready){REQUIRE(w.advance(run,err)&&direct.run_wave(err));
      if(wanted==larch3::run_phase::exhausted)REQUIRE(w.advance(run,err)&&direct.run_wave(err));
      if(wanted==larch3::run_phase::finalized){REQUIRE(w.finish("saved",run,result,err));
        REQUIRE(direct.snapshot_merged(expected_result,{.memory=&output_memory,.storage=backing,.workers=workers,.max_nodes=o.max_nodes,.max_edges=o.max_edges},err));objects[2]=entry("saved",result,larch3::object_kind::merged_result);}}
    larch3::run_stats state{};REQUIRE(w.inspect(run,state,err));CHECK(state.phase==wanted);const auto* resident=w.search_view(run,err);REQUIRE(resident);
    const graph* views[8]{};for(unsigned i=0;i<4;++i){views[i]=resident->projection(i);views[4+i]=resident->output(i);}
    for(unsigned repetition=0;repetition<3;++repetition){verify(w,memory,o,objects,result.owner?3:2,&run,wanted,snapshot);
      CHECK(larch3_test::same_session(*resident,direct)&&larch3_test::same_graph(*w.graph_view(parent,err),reference)&&larch3_test::same_graph(*w.graph_view(tree,err),sample));
      for(unsigned i=0;i<4;++i)CHECK(resident->projection(i)==views[i]&&resident->output(i)==views[4+i]&&
        larch3_test::same_graph(*views[i],*direct.projection(i))&&larch3_test::same_graph(*views[4+i],*direct.output(i))&&same_working(*resident->working(i),*direct.working(i)));
      if(result.owner)CHECK(larch3_test::same_graph(*w.graph_view(result,err),expected_result));}
    REQUIRE(w.retire_run(run,err));verify(w,memory,o,objects,result.owner?3:2,nullptr,wanted,snapshot);
    w.clear();verify(w,memory,o,nullptr,0,nullptr,wanted,snapshot);CHECK(memory.current()==0&&snapshot.load_count==1&&snapshot.inspection_count==1);
  }
  CHECK(memory.current()==0&&control.current()==0);
  printf("resident_objects backing=%s workers=%u phase=%u independent_owners=1 zero_effects=1 exact_science_views_genomes=1\n",backing==storage_backend::chain?"chain":"cdra",workers,unsigned(wanted));
}

void full_slots(const char* path,storage_backend backing,uint32_t workers) {
  memory_budget memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {
    larch3::workspace w{memory,o};larch3::object_handle parent{},tree{},saved{};larch3::run_handle run{};expected_graph objects[16]{};
    REQUIRE(w.load("parent",path,parent,err)&&w.sample("tree",parent,1979,12,tree,err));
    REQUIRE(w.begin_run("old",tree,roots,4,1,1,2718,run,err)&&w.advance(run,err)&&w.finish("saved",run,saved,err)&&w.retire_run(run,err));
    objects[0]=entry("parent",parent,larch3::object_kind::loaded_dag,1);objects[1]=entry("tree",tree,larch3::object_kind::sampled_tree);objects[2]=entry("saved",saved,larch3::object_kind::merged_result);
    for(unsigned i=3;i<16;++i){char name[32]{};snprintf(name,sizeof(name),"copy_%u",i);larch3::object_handle handle{};REQUIRE(w.sample(name,parent,1979,12,handle,err));objects[i]=entry(name,handle,larch3::object_kind::sampled_tree);}
    REQUIRE(w.begin_run("run",tree,roots,4,2,1,31415,run,err));larch3::workspace_snapshot snapshot{};
    verify(w,memory,o,objects,16,&run,larch3::run_phase::ready,snapshot);CHECK(snapshot.graph_count==16&&snapshot.has_run);
    const auto available=memory.limit()-memory.current();REQUIRE(available>64);void* held=memory.allocate(size_t(available-32),err);REQUIRE(held);
    verify(w,memory,o,objects,16,&run,larch3::run_phase::ready,snapshot);memory.deallocate(held);
    REQUIRE(w.retire_run(run,err));verify(w,memory,o,objects,16,nullptr,larch3::run_phase::ready,snapshot);
    // Occupied rows are physically ordered, not compact-index handles: a hole
    // does not renumber other graph owners or accidentally list retired names.
    REQUIRE(w.drop_graph(objects[6].handle,err));for(unsigned i=6;i<15;++i)objects[i]=objects[i+1];
    verify(w,memory,o,objects,15,nullptr,larch3::run_phase::ready,snapshot);w.clear();CHECK(memory.current()==0);
  }
}

void copied_values(const char* path,storage_backend backing,uint32_t workers) {
  memory_budget memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};
  char name[64]{};for(unsigned i=0;i<63;++i)name[i]=char('a'+i%26);
  larch3::workspace_snapshot old{},backup{};
  {
    larch3::workspace w{memory,o};larch3::object_handle parent{},tree{},result{};larch3::run_handle run{};
    REQUIRE(w.load(name,path,parent,err)&&w.sample("tree",parent,1979,12,tree,err)&&w.begin_run("run",tree,roots,4,1,1,2718,run,err)&&w.advance(run,err));
    expected_graph objects[2]{entry(name,parent,larch3::object_kind::loaded_dag,1),entry("tree",tree,larch3::object_kind::sampled_tree)};
    verify(w,memory,o,objects,2,&run,larch3::run_phase::exhausted,old);backup=old;
    REQUIRE(w.drop_graph(parent,err)&&w.finish(name,run,result,err));objects[0]=entry(name,result,larch3::object_kind::merged_result);
    larch3::workspace_snapshot current{};verify(w,memory,o,objects,2,&run,larch3::run_phase::finalized,current);
    CHECK(same_snapshot(old,backup)&&!strcmp(old.graphs[0].name,name)&&old.graphs[0].handle.generation!=current.graphs[0].handle.generation&&
      old.graphs[0].handle.slot==current.graphs[0].handle.slot&&old.graphs[0].kind==larch3::object_kind::loaded_dag&&current.graphs[0].kind==larch3::object_kind::merged_result);
    CHECK(!w.graph_view(old.graphs[0].handle,err)&&w.graph_view(current.graphs[0].handle,err));
    REQUIRE(w.retire_run(run,err));CHECK(!w.search_view(old.run.handle,err));
    REQUIRE(w.drop_graph(tree,err)&&w.drop_graph(result,err));verify(w,memory,o,nullptr,0,nullptr,larch3::run_phase::ready,current);
    CHECK(same_snapshot(old,backup)&&memory.current()==0&&current.main_reserved_bytes==memory.limit());
  }
  CHECK(same_snapshot(old,backup)&&!strcmp(old.graphs[0].name,name)); // No workspace/string storage is borrowed.
}

void stopped_reads(const char* path,storage_backend backing,uint32_t workers) {
  memory_budget memory{uint64_t{64}<<20};ogi::stop_source stop{};auto o=larch3_test::options(backing,workers);o.cancellation=stop.get_token();error err{};
  {
    larch3::workspace w{memory,o};larch3::object_handle parent{},tree{};larch3::run_handle run{};
    REQUIRE(w.load("parent",path,parent,err)&&w.sample("tree",parent,1979,12,tree,err)&&w.begin_run("run",tree,roots,4,2,1,2718,run,err)&&w.advance(run,err)&&stop.request_stop());
    expected_graph objects[2]{entry("parent",parent,larch3::object_kind::loaded_dag,1),entry("tree",tree,larch3::object_kind::sampled_tree)};
    larch3::workspace_snapshot snapshot{};verify(w,memory,o,objects,2,&run,larch3::run_phase::active,snapshot);
    CHECK(!w.advance(run,err));verify(w,memory,o,objects,2,&run,larch3::run_phase::failed,snapshot);
    REQUIRE(w.retire_run(run,err));verify(w,memory,o,objects,2,nullptr,larch3::run_phase::ready,snapshot);
    w.clear();verify(w,memory,o,nullptr,0,nullptr,larch3::run_phase::ready,snapshot);CHECK(memory.current()==0&&stop.stop_requested());
  }
}
} // namespace

int main() {
  char path[]="/tmp/ogi-resident-objects-XXXXXX";const auto fd=mkstemp(path);
  if(fd<0){perror("mkstemp");return 1;}close(fd);unlink(path);
  {memory_budget memory{uint64_t{32}<<20};graph source{};error err{};
    if(!larch3_test::fixture(source,{.memory=&memory},err)||!save_native(source,path,memory,err)){
      fprintf(stderr,"cannot create resident objects fixture: %s\n",err.message);unlink(path);return 1;}}
  empty_extreme();constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t workers[]{1,4};
  constexpr larch3::run_phase phases[]{larch3::run_phase::ready,larch3::run_phase::active,larch3::run_phase::exhausted,larch3::run_phase::failed,larch3::run_phase::finalized};
  for(auto backing:backings)for(auto count:workers){for(auto phase:phases)phase_case(path,backing,count,phase);
    full_slots(path,backing,count);copied_values(path,backing,count);stopped_reads(path,backing,count);}
  unlink(path);return failures?1:0;
}
