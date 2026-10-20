#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"resident science assertion failed at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
#define REQUIRE(x) do{if(!(x)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* value){return {reinterpret_cast<const uint8_t*>(value),strlen(value),0};}

bool execute(larch3::workspace& workspace,memory_budget& memory,uint32_t workers,
             const char* source,uint64_t commands,error& err) {
  // Each invocation deliberately retires its source/refinement owner. No
  // application owner or checked handle is kept alive by command facts.
  larch3::command_frontend frontend{memory};larch3::dispatch_result dispatched{};
  if(!frontend.begin(text(source),err)||frontend.refine(workers,err)!=larch3::parse_status::ready)return false;
  const auto calls=frontend.metrics().rule_runs;
  if(frontend.refine(workers,err)!=larch3::parse_status::ready||frontend.metrics().rule_runs!=calls)return false;
  if(!frontend.dispatch(workspace,nullptr,dispatched,err)||dispatched.committed_commands!=commands)return false;
  const auto loads=workspace.load_count(),objects=workspace.object_count();
  larch3::run_handle run{};larch3::run_stats before{},after{};error lookup{};
  const bool has_run=workspace.lookup_run("run",run,lookup)&&workspace.inspect(run,before,lookup);
  if(!frontend.dispatch(workspace,nullptr,dispatched,err)||dispatched.committed_commands!=commands||
      workspace.load_count()!=loads||workspace.object_count()!=objects)return false;
  if(has_run&&(!workspace.inspect(run,after,lookup)||after.completed_waves!=before.completed_waves||
      after.completed_trials!=before.completed_trials||after.committed_publications!=before.committed_publications||after.phase!=before.phase))return false;
  return true;
}
bool load_direct(const char* path,graph& source,memory_budget& memory,
                 storage_backend backing,uint32_t workers,error& err) {
  input_source input{};load_options o{.memory=&memory,.storage=backing,.workers=workers};
  return input.open(path,{},memory,err)&&load_native(input.view(),o,source,err)&&finalize_graph(source,o,err);
}
retained_spr_trial canonical_trials[32]{};
anchored_retained_session_job_record canonical_jobs[8]{};
bool canonical_ready{};

void successful(const char* path,storage_backend backing,uint32_t workers) {
  memory_budget memory{uint64_t{64}<<20},source_memory{uint64_t{32}<<20},sample_memory{uint64_t{32}<<20};
  memory_budget control{uint64_t{64}<<20},final_memory{uint64_t{32}<<20};
  graph source{},sample{},expected_final{};error err{};
  REQUIRE(load_direct(path,source,source_memory,backing,workers,err));
  auto o=larch3_test::options(backing,workers);
  {
    larch3::workspace workspace{memory,o};char command[1024]{};
    snprintf(command,sizeof(command),"load(dag, \"%s\");",path);
    REQUIRE(execute(workspace,memory,workers,command,1,err));
    larch3::object_handle dag{},tree{},result{};
    REQUIRE(workspace.lookup("dag",dag,err));const auto* loaded=workspace.graph_view(dag,err);
    REQUIRE(loaded&&larch3_test::same_graph(source,*loaded));const auto* first_node=&loaded->nodes[0];
    // A generic loaded DAG is never silently admitted as a tree search source.
    larch3::run_handle run{};
    CHECK(!workspace.begin_run("run",dag,larch3_test::roots,4,2,4,larch3_test::search_seed,run,err));
    CHECK(workspace.object_count()==1&&workspace.load_count()==1);

    tree_sampler sampler{};load_options sample_options{.memory=&sample_memory,.storage=backing,.workers=workers};
    REQUIRE(sampler.initialize(source,sample_options,err));sampling_metrics sampled{};
    REQUIRE(sampler.sample(larch3_test::sample_seed,larch3_test::sample_id,sample,sample_options,sampled,err));
    REQUIRE(sampler.verify(sample,sample_options,err));
    REQUIRE(execute(workspace,memory,workers,"sample(tree, dag, 1979, 12);",1,err));
    REQUIRE(workspace.lookup("tree",tree,err));const auto* actual_sample=workspace.graph_view(tree,err);
    REQUIRE(actual_sample&&larch3_test::same_graph(sample,*actual_sample));
    CHECK(larch3_test::independent_sample(source,*actual_sample,larch3_test::sample_seed,larch3_test::sample_id));
    CHECK(actual_sample!=loaded&& &actual_sample->nodes[0]!=first_node);
    larch3::object_stats object{};CHECK(workspace.inspect(tree,object,err)&&object.kind==larch3::object_kind::sampled_tree);
    CHECK(workspace.load_count()==1&&workspace.object_count()==2&& &loaded->nodes[0]==first_node);
    REQUIRE(execute(workspace,memory,workers,"begin(run, tree, 1, 2, 3, 1, 2, 4, 2718);",1,err));
    REQUIRE(workspace.lookup_run("run",run,err));
    anchored_retained_session direct{};auto direct_options=larch3_test::session_options(control,o,tree.generation);
    REQUIRE(direct.initialize(sample,direct_options,err));
    larch3::run_stats state{};
    REQUIRE(workspace.inspect(run,state,err));
    CHECK(state.phase==larch3::run_phase::ready&&state.planned_waves==2&&state.planned_trials==32&&state.planned_publications==8);
    const auto before_premature=memory.current(),before_reservation=workspace.reserved_bytes();
    CHECK(!workspace.finish("too_soon",run,result,err));
    CHECK(memory.current()==before_premature&&workspace.reserved_bytes()==before_reservation&&workspace.object_count()==2);

    for(unsigned wave=0;wave<2;++wave){
      REQUIRE(execute(workspace,memory,workers,"advance(run); inspect(run); inspect(run);",3,err));
      REQUIRE(direct.run_wave(err));const auto* resident=workspace.search_view(run,err);REQUIRE(resident);
      CHECK(larch3_test::same_session(direct,*resident));
      CHECK(resident->source()==actual_sample&&larch3_test::same_graph(source,*loaded)&& &loaded->nodes[0]==first_node);
      for(unsigned slot=0;slot<4;++slot){const auto* projection=resident->projection(slot);const auto* publication=resident->output(slot);
        REQUIRE(projection&&publication&&publication->finalized);
        CHECK(larch3_test::same_graph(*direct.projection(slot),*projection));
        CHECK(larch3_test::same_graph(*direct.output(slot),*publication));
        CHECK(larch3_test::exact_assignment(*projection,*publication));}
      REQUIRE(workspace.inspect(run,state,err));
      CHECK(state.completed_waves==wave+1&&state.completed_trials==(wave+1)*16&&state.query_count==(wave+1)*20&&
        state.committed_publications==(wave+1)*4&&state.exhausted==0&&state.accepted+state.ties+state.worse==state.completed_trials);
      CHECK(state.owned_bytes<=state.owned_peak_upper_bound_bytes&&state.owned_peak_upper_bound_bytes<=state.reserved_bytes);
      const auto current=memory.current(),allocations=memory.allocation_count();
      larch3::run_stats again{};CHECK(workspace.inspect(run,again,err)&&workspace.inspect(run,state,err));
      CHECK(memory.current()==current&&memory.allocation_count()==allocations&&again.completed_trials==state.completed_trials&&again.phase==state.phase);
    }
    const auto* resident=workspace.search_view(run,err);REQUIRE(resident);
    size_t count{};const auto* history=resident->job_journal(count);REQUIRE(history&&count==8);
    size_t trials_count{};const auto* trials=resident->trials(trials_count);REQUIRE(trials&&trials_count==32);
    if(!canonical_ready){for(unsigned i=0;i<8;++i)canonical_jobs[i]=history[i];for(unsigned i=0;i<32;++i)canonical_trials[i]=trials[i];canonical_ready=true;}
    else{for(unsigned i=0;i<8;++i)CHECK(larch3_test::same_job(canonical_jobs[i],history[i]));for(unsigned i=0;i<32;++i)CHECK(larch3_test::same_trial(canonical_trials[i],trials[i]));}
    CHECK(resident->merge_observations().graphs_added==9&&state.phase==larch3::run_phase::exhausted);
    const auto before_over=memory.current();CHECK(!workspace.advance(run,err)&&memory.current()==before_over);
    CHECK(larch3_test::same_session(direct,*resident));
    REQUIRE(execute(workspace,memory,workers,"finish(result, run); stats(result);",2,err));
    REQUIRE(workspace.lookup("result",result,err));const auto* finished=workspace.graph_view(result,err);REQUIRE(finished);
    load_options output_options{.memory=&final_memory,.storage=backing,.workers=workers,.max_nodes=o.max_nodes,.max_edges=o.max_edges};
    REQUIRE(direct.snapshot_merged(expected_final,output_options,err));
    CHECK(larch3_test::same_graph(expected_final,*finished));
    CHECK(finished->memory!=&memory&&finished->memory!=actual_sample->memory&&finished->memory!=resident->source()->memory);
    CHECK(workspace.inspect(result,object,err)&&object.kind==larch3::object_kind::merged_result);
    CHECK(workspace.inspect(run,state,err)&&state.phase==larch3::run_phase::finalized);
    CHECK(!workspace.finish("twice",run,result,err)&&!workspace.advance(run,err));
    CHECK(workspace.object_count()==3&&workspace.load_count()==1&&larch3_test::same_graph(source,*loaded));

    // Cheap invalid replacement preserves the finalized run. Valid replacement
    // retires it, invalidating the old search handle but not owned results.
    larch3::run_handle replacement{};
    CHECK(!workspace.begin_run("next",tree,larch3_test::roots,4,0,4,2718,replacement,err));
    CHECK(workspace.inspect(run,state,err)&&state.phase==larch3::run_phase::finalized);
    REQUIRE(workspace.begin_run("next",tree,larch3_test::roots,4,1,1,2718,replacement,err));
    CHECK(replacement.generation!=run.generation&&!workspace.search_view(run,err));
    CHECK(workspace.graph_view(result,err)==finished&&larch3_test::same_graph(expected_final,*finished));
    CHECK(workspace.load_count()==1&&larch3_test::same_graph(source,*loaded));
    workspace.clear();CHECK(workspace.object_count()==0&&!workspace.graph_view(dag,err)&&!workspace.graph_view(tree,err)&&
      !workspace.graph_view(result,err)&&!workspace.search_view(replacement,err)&&memory.current()==0);
  }
  CHECK(memory.current()==0&&control.current()==0);
  printf("resident_science backing=%s workers=%u sample_nodes=16 trials=32 queries=40 publications=8 occurrences=9 exact_direct=1 exact_sampler=1 independent_assignments=8\n",
    backing==storage_backend::chain?"chain":"cdra",workers);
}

void sampled_choice_oracle(const char* path) {
  memory_budget source_memory{uint64_t{32}<<20};graph source{};error err{};
  REQUIRE(load_direct(path,source,source_memory,storage_backend::chain,1,err));tree_sampler sampler{};
  REQUIRE(sampler.initialize(source,{.memory=&source_memory},err));bool first{},second{};
  for(uint64_t id=0;id<32;++id){memory_budget output_memory{uint64_t{8}<<20};graph output{};sampling_metrics metrics{};
    REQUIRE(sampler.sample(larch3_test::sample_seed,id,output,{.memory=&output_memory},metrics,err));
    CHECK(larch3_test::independent_sample(source,output,larch3_test::sample_seed,id));
    first|=output.nodes[1].source_id==1;second|=output.nodes[1].source_id==8;CHECK(metrics.rng_draws==1);}
  CHECK(first&&second);
}

void rejected_and_failed(const char* path,storage_backend backing) {
  // Admission fails BEFORE a run is allocated, without touching named owners.
  memory_budget memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,4);o.aggregate_bytes=memory.limit();error err{};
  {
    larch3::workspace workspace{memory,o},foreign{memory,o};larch3::object_handle dag{},tree{},other{};
    REQUIRE(workspace.load("dag",path,dag,err));REQUIRE(workspace.sample("tree",dag,1979,12,tree,err));
    const auto current=memory.current(),allocations=memory.allocation_count();larch3::run_handle run{};
    CHECK(!workspace.begin_run("run",tree,larch3_test::roots,4,2,4,2718,run,err)&&err.code==errc::resource_limit);
    CHECK(memory.current()==current&&memory.allocation_count()==allocations&&workspace.object_count()==2&&workspace.load_count()==1);
    CHECK(!workspace.sample("tree",dag,1979,12,other,err));
    CHECK(!foreign.graph_view(dag,err)&&!foreign.sample("foreign",dag,1979,12,other,err));
    CHECK(!workspace.lookup_run("tree",run,err)&&!workspace.lookup("run",other,err));
    auto stale=tree;++stale.generation;CHECK(!workspace.graph_view(stale,err)&&!workspace.sample("bad",stale,1,1,other,err));
    const auto available=memory.limit()-memory.current();REQUIRE(available>64);
    auto* held=memory.allocate(size_t(available-32),err);REQUIRE(held);
    const auto held_current=memory.current();CHECK(!workspace.sample("failed_sample",dag,1979,12,other,err));
    CHECK(memory.current()==held_current&&workspace.object_count()==2&&workspace.load_count()==1);memory.deallocate(held);
    CHECK(workspace.graph_view(tree,err)&&workspace.graph_view(dag,err));
    workspace.clear();CHECK(memory.current()==0);
  }
  CHECK(memory.current()==0);

  // A joined accepted scoring failure is inspectable, terminal, and cannot be
  // converted into a misleading finished graph or replaced by a fresh search.
  o=larch3_test::options(backing,4);o.max_node_site_work=1;
  {
    larch3::workspace workspace{memory,o};larch3::object_handle dag{},tree{},out{};larch3::run_handle run{},replacement{};
    REQUIRE(workspace.load("dag",path,dag,err)&&workspace.sample("tree",dag,1979,12,tree,err));
    REQUIRE(workspace.begin_run("run",tree,larch3_test::roots,4,2,4,2718,run,err));
    CHECK(!workspace.advance(run,err));larch3::run_stats stats{};REQUIRE(workspace.inspect(run,stats,err));
    CHECK(stats.phase==larch3::run_phase::failed&&stats.problem==errc::resource_limit&&stats.attempted_waves==1&&stats.completed_waves==0&&stats.committed_publications==0);
    const auto* session=workspace.search_view(run,err);REQUIRE(session);
    for(unsigned slot=0;slot<4;++slot){const auto* working=session->working(slot);CHECK(working&&!working->trial_pending()&&working->validate(err));}
    CHECK(!workspace.finish("failed",run,out,err)&&!workspace.begin_run("replacement",tree,larch3_test::roots,4,2,4,2718,replacement,err));
    CHECK(workspace.inspect(run,stats,err)&&stats.phase==larch3::run_phase::failed&&workspace.object_count()==2&&workspace.load_count()==1);
    workspace.clear();CHECK(memory.current()==0&&!workspace.search_view(run,err));
  }
  CHECK(memory.current()==0);
}

void cancelled_prefix(const char* path,storage_backend backing) {
  memory_budget memory{uint64_t{64}<<20};ogi::stop_source stop{};auto o=larch3_test::options(backing,4);o.cancellation=stop.get_token();error err{};
  {
    larch3::workspace workspace{memory,o};larch3::object_handle dag{},tree{},out{};larch3::run_handle run{};
    REQUIRE(workspace.load("dag",path,dag,err)&&workspace.sample("tree",dag,1979,12,tree,err));
    REQUIRE(workspace.begin_run("run",tree,larch3_test::roots,4,2,4,2718,run,err)&&workspace.advance(run,err));
    const auto* session=workspace.search_view(run,err);REQUIRE(session);const auto prior=session->merge_observations().graphs_added;
    REQUIRE(stop.request_stop());CHECK(!workspace.advance(run,err));larch3::run_stats stats{};REQUIRE(workspace.inspect(run,stats,err));
    CHECK(stats.phase==larch3::run_phase::failed&&stats.completed_waves==1&&stats.completed_trials==16&&stats.committed_publications==4);
    CHECK(session->merge_observations().graphs_added==prior&&prior==5&&!workspace.finish("cancelled",run,out,err));
    for(unsigned slot=0;slot<4;++slot)CHECK(session->working(slot)&&!session->working(slot)->trial_pending());
    workspace.clear();CHECK(memory.current()==0);
  }
  CHECK(memory.current()==0);
}

void early_finish_and_failed_replacement(const char* path,storage_backend backing) {
  memory_budget memory{uint64_t{64}<<20},control{uint64_t{64}<<20},output_memory{uint64_t{32}<<20};
  auto o=larch3_test::options(backing,4);o.max_search_nodes=8;o.max_search_leaves=4;
  constexpr uint64_t small_roots[4]{2,3,2,3};error err{};graph expected{};
  {
    larch3::workspace workspace{memory,o};larch3::object_handle dag{},tree{},result{};larch3::run_handle run{},replacement{};
    REQUIRE(workspace.load("dag",path,dag,err)&&workspace.sample("tree",dag,1979,12,tree,err));
    const auto* source=workspace.graph_view(tree,err);REQUIRE(source);
    REQUIRE(workspace.begin_run("run",tree,small_roots,4,2,1,2718,run,err));
    {
    // This control borrows the workspace tree; retire it before clear() below
    // destroys that tree, including after the resident run is replaced.
    anchored_retained_session direct{};auto d=larch3_test::session_options(control,o,tree.generation);
    d.roots=small_roots;d.operation.trials=1;REQUIRE(direct.initialize(*source,d,err));
    REQUIRE(workspace.advance(run,err)&&direct.run_wave(err));
    REQUIRE(workspace.finish("early",run,result,err));
    REQUIRE(direct.snapshot_merged(expected,{.memory=&output_memory,.storage=backing,.workers=4,.max_nodes=o.max_nodes,.max_edges=o.max_edges},err));
    const auto* finished=workspace.graph_view(result,err);REQUIRE(finished);
    CHECK(larch3_test::same_graph(expected,*finished));larch3::run_stats stats{};
    CHECK(workspace.inspect(run,stats,err)&&stats.phase==larch3::run_phase::finalized&&stats.completed_waves==1&&
      stats.planned_waves==2&&stats.completed_trials==4&&stats.query_count==8&&stats.committed_publications==4);
    const auto current=memory.current();
    CHECK(!workspace.begin_run("replacement",tree,small_roots,4,0,1,2718,replacement,err)&&memory.current()==current);
    CHECK(workspace.search_view(run,err));
    // All roots are in range and non-UA, so replacement admission succeeds and
    // retires the old finalized owner. The larger local clade then exceeds the
    // explicit eight-node/four-leaf cap while constructing the new session.
    CHECK(!workspace.begin_run("replacement",tree,larch3_test::roots,4,2,1,2718,replacement,err)&&err.code==errc::resource_limit);
    CHECK(!workspace.search_view(run,err)&&!workspace.lookup_run("run",replacement,err)&&!workspace.lookup_run("replacement",replacement,err));
    CHECK(workspace.object_count()==3&&workspace.graph_view(result,err)==finished&&larch3_test::same_graph(expected,*finished));
    CHECK(workspace.graph_view(tree,err)==source&&workspace.load_count()==1);
    }
    CHECK(control.current()==0);
    workspace.clear();CHECK(memory.current()==0);
  }
  CHECK(memory.current()==0&&control.current()==0);
}

void existing_result_reservation(const char* path,storage_backend backing) {
  memory_budget memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,4);
  const auto run_quota=o.controller_bytes+4*(o.seed_bytes+o.working_bytes+o.score_bytes)+o.merge_bytes+o.output_bytes;
  o.aggregate_bytes=memory.limit()+run_quota;error err{};
  {
    larch3::workspace workspace{memory,o};larch3::object_handle dag{},tree{},result{};larch3::run_handle run{},replacement{};
    REQUIRE(workspace.load("dag",path,dag,err)&&workspace.sample("tree",dag,1979,12,tree,err));
    REQUIRE(workspace.begin_run("run",tree,larch3_test::roots,4,1,1,2718,run,err)&&workspace.advance(run,err));
    REQUIRE(workspace.finish("result",run,result,err));const auto* finished=workspace.graph_view(result,err);REQUIRE(finished);
    CHECK(workspace.reserved_bytes()==o.aggregate_bytes);
    const auto current=memory.current(),allocations=memory.allocation_count();
    // Reusing the run slots still needs the OLD independently owned result's
    // quota plus the NEW run's future-output quota. They cannot be conflated.
    CHECK(!workspace.begin_run("replacement",tree,larch3_test::roots,4,1,1,2718,replacement,err)&&err.code==errc::resource_limit);
    larch3::run_stats stats{};CHECK(workspace.inspect(run,stats,err)&&stats.phase==larch3::run_phase::finalized);
    CHECK(memory.current()==current&&memory.allocation_count()==allocations&&workspace.graph_view(result,err)==finished&&workspace.object_count()==3);
    workspace.clear();CHECK(memory.current()==0);
  }
  CHECK(memory.current()==0);
}
} // namespace

int main() {
  char path[]="/tmp/ogi-resident-science-XXXXXX";const auto fd=mkstemp(path);
  if(fd<0){perror("mkstemp");return 1;}close(fd);unlink(path);
  {memory_budget memory{uint64_t{32}<<20};graph source{};error err{};
    if(!larch3_test::fixture(source,{.memory=&memory},err)||!save_native(source,path,memory,err)){
      fprintf(stderr,"cannot create resident science fixture: %s\n",err.message);unlink(path);return 1;}}
  sampled_choice_oracle(path);
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t workers[]{1,4};
  for(auto backing:backings)for(auto count:workers)successful(path,backing,count);
  for(auto backing:backings){rejected_and_failed(path,backing);cancelled_prefix(path,backing);
    early_finish_and_failed_replacement(path,backing);existing_result_reservation(path,backing);}
  unlink(path);return failures?1:0;
}
