#include "optimizer_source_fixture.hpp"
#include "optimizer_sampling_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace os=optimizer_source_test;
namespace fc=final_context_test;
namespace wr=weighted_radii_test;
namespace near=optimizer_sampling_test;

namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool value,int line) {
  if (!value) { fprintf(stderr,"script weight science assertion at %d\n",line); ++failures; }
}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)

byte_view text(const char* source) {
  return {reinterpret_cast<const uint8_t*>(source),strlen(source)};
}
fc::model negative_source(bool enriched=false) {
  auto model=enriched ? os::enriched() : os::source();
  model.arcs[1].weight=-41;
  return model;
}
fc::model near_source() {
  auto model=near::model();
  for (uint64_t e=0;e<model.edges;++e) model.arcs[e].weight=0;
  model.arcs[0].weight=-0.f;
  model.arcs[1].weight=model.arcs[15].weight=1e-10f;
  model.arcs[16].weight=3e-10f;
  return model;
}
larch3::workspace_options options(unsigned workers) {
  auto result=larch3_test::options(workers==1 ? storage_backend::chain : storage_backend::cdra,workers);
  result.aggregate_bytes=2048*mib;
  return result;
}
bool open(larch3::workspace& workspace,const char* path,larch3::merger_handle& merger,error& err) {
  larch3::object_handle input{};
  larch3::resident_merger_begin_report begin{};
  return workspace.load("source",path,input,err) &&
    workspace.begin_merger("builder",input,merger,begin,err) && workspace.drop_graph(input,err);
}
bool submit(larch3::command_frontend& front,larch3::workspace& workspace,const char* source,
            unsigned workers,FILE* output,larch3::dispatch_result& dispatched,error& err) {
  return front.begin(text(source),err) && front.refine(workers,err)==larch3::parse_status::ready &&
    front.dispatch(workspace,output,dispatched,err);
}
bool find_row(FILE* file,const char* tag,uint64_t index,char (&line)[16384]) {
  if (fflush(file) || fseek(file,0,SEEK_SET)) return false;
  const auto size=strlen(tag);
  while (fgets(line,sizeof line,file)) {
    if (!strchr(line,'\n')) return false;
    if (!strncmp(line,tag,size) && line[size]==' ' && !index--) return true;
  }
  return false;
}
const char* value(const char* row,const char* key) {
  char pattern[128]{};
  if (snprintf(pattern,sizeof pattern," %s=",key)<=0) return nullptr;
  const auto* found=strstr(row,pattern);
  return found ? found+strlen(pattern) : nullptr;
}
bool integer(const char* row,const char* key,uint64_t expected) {
  const auto* begin=value(row,key);
  if (!begin || *begin<'0' || *begin>'9') return false;
  char* end{};
  const auto actual=strtoull(begin,&end,10);
  return actual==expected && end>begin && (*end==' ' || *end=='\n' || !*end);
}
bool real(const char* row,const char* key,double expected) {
  const auto* begin=value(row,key);
  if (!begin) return false;
  char* end{};
  const auto actual=strtod(begin,&end);
  return actual==expected && end>begin && (*end==' ' || *end=='\n' || !*end);
}

enum class fixture { negative, near_tie, refresh };
bool science(const graph& graph,fixture kind,memory_budget& scratch,error& err) {
  if (kind==fixture::refresh)
    return all_collect_test::science(graph,weighted_refresh_test::complete()) &&
      validate_semantics(graph,{.memory=&scratch},err) && validate_semantics_dense(graph,{.memory=&scratch},err);
  return wr::science(graph,kind==fixture::negative ? negative_source(true) : near_source(),scratch,err);
}

// Retire MERGE, save/reload, drop the first publication and consume the DAG.
// No original graph owner survives any optimizer call in this test.
void source_free(larch3::workspace& workspace,larch3::command_frontend& front,
                 const char* path,unsigned workers,fixture kind) {
  error err{};
  larch3::dispatch_result dispatched{};
  char command[2048]{};
  snprintf(command,sizeof command,
    "merger_publish(owned,builder);merger_retire(builder);save(owned,\"%s\");load(restored,\"%s\");",path,path);
  REQUIRE(submit(front,workspace,command,workers,nullptr,dispatched,err));
  CHECK(dispatched.committed_commands==4 && workspace.object_count()==2);
  memory_budget scratch{16*mib};
  larch3::object_handle owned{},restored{};
  REQUIRE(workspace.lookup("owned",owned,err) && workspace.lookup("restored",restored,err));
  const auto* first=workspace.graph_view(owned,err);
  const auto* again=workspace.graph_view(restored,err);
  REQUIRE(first && again);
  CHECK(science(*first,kind,scratch,err) && science(*again,kind,scratch,err));
  sampling_consumer_metrics before{},after{};
  REQUIRE(consume_graph(*first,before,err) && consume_graph(*again,after,err));
  CHECK(before.signature==after.signature && !scratch.current());
  REQUIRE(submit(front,workspace,"drop(owned);validate(restored);",workers,nullptr,dispatched,err));
  again=workspace.graph_view(restored,err);
  REQUIRE(again);
  CHECK(dispatched.committed_commands==2 && science(*again,kind,scratch,err));
  REQUIRE(consume_graph(*again,after,err));
  CHECK(before.signature==after.signature && workspace.object_count()==1 && !scratch.current());
  CHECK(!unlink(path));
}

// Initial negative winner: raw records3, fresh Fitch0, stored-edge sum -0.5.
// Its copied Fitch alternative creates two weight-minimum completions.
void one_shot(const char* path,const char* saved,fixture kind,unsigned workers) {
  memory_budget memory{64*mib},parse{16*mib};
  error err{};
  {
    larch3::workspace workspace{memory,options(workers)};
    larch3::merger_handle merger{};
    REQUIRE(open(workspace,path,merger,err));
    CHECK(!workspace.object_count());
    larch3::command_frontend front{parse};
    larch3::dispatch_result dispatched{};
    const char* command=kind==fixture::negative
      ? "const unit=1048576;merger_optimize(builder,1900+79,0,1,sampling(edge_weight,32*unit,32*unit),rounds(4,1,1,64,1));"
      : kind==fixture::near_tie
      ? "merger_optimize(builder,1979,18,1,sampling(edge_weight,33554432,33554432),rounds(4,2,1,64,1));"
      : "merger_optimize(builder,1979,12,1,sampling(edge_weight_uniform,33554432,33554432),rounds(1,1,2,64,1));";
    const auto split=size_t(strstr(command,"rounds(")-command)+7;
    REQUIRE(front.begin({reinterpret_cast<const uint8_t*>(command),split},err));
    CHECK(front.refine(workers,err)==larch3::parse_status::need_input && !workspace.object_count());
    REQUIRE(front.append({reinterpret_cast<const uint8_t*>(command+split),strlen(command)-split},err));
    REQUIRE(front.refine(workers,err)==larch3::parse_status::ready);
    FILE* output=tmpfile();
    REQUIRE(output);
    REQUIRE(front.dispatch(workspace,output,dispatched,err));
    CHECK(dispatched.committed_commands==1 && !workspace.object_count());
    char line[16384]{};
    REQUIRE(find_row(output,"merger_optimize",0,line));
    const uint64_t count=kind==fixture::negative ? 2 : kind==fixture::near_tie ? 4 : 1;
    CHECK(integer(line,"completed",1) && integer(line,"completed_iterations",count) &&
      integer(line,"sampling_domain",uint64_t(tree_sampling_domain::minimum_edge_weight)) &&
      integer(line,"sampling_policy",uint64_t(kind==fixture::refresh)) &&
      integer(line,"observed_pre_iteration_objective",0) && integer(line,"best_observed_objective",0) &&
      integer(line,"patience_triggered",kind!=fixture::refresh) && integer(line,"last_initial_prepared",0));
    const double d=double(1e-10f);
    CHECK(real(line,"observed_sampled_edge_weight",kind==fixture::negative ? -.5 : kind==fixture::near_tie ? 2*d : 44) &&
      real(line,"best_sampled_edge_weight",kind==fixture::negative ? -.5 : kind==fixture::near_tie ? 0 : 44) &&
      integer(line,"last_initial_weight_prepared",1) &&
      real(line,"last_initial_strict_minimum_edge_weight",kind==fixture::negative ? -.5 : kind==fixture::near_tie ? 0 : 44));
    constexpr unsigned multiples[]{2,0,1,2};
    for (uint64_t i=0;i<count;++i) {
      REQUIRE(find_row(output,"merger_optimize_iteration",i,line));
      const auto start=(kind==fixture::negative ? 0 : kind==fixture::near_tie ? 18 : 12)+i;
      const auto raw=kind==fixture::negative ? (i ? (os::first_raw(i)%2 ? 3u : 0u) : 3u) : kind==fixture::refresh ? 5u : 0u;
      const double observed=kind==fixture::negative ? -.5 : kind==fixture::near_tie ? multiples[i]*d : 44;
      const double best=kind==fixture::negative ? -.5 : kind==fixture::near_tie ? (i ? 0 : 2*d) : 44;
      CHECK(integer(line,"iteration",i) && integer(line,"start",start) && integer(line,"completed",1) &&
        integer(line,"sampled_mutations_0",raw) && integer(line,"fitch_score_0",kind==fixture::refresh ? 4 : 0) &&
        integer(line,"idle_iterations",kind==fixture::negative ? i : kind==fixture::near_tie && i>1 ? i-1 : 0) &&
        real(line,"observed_sampled_edge_weight",observed) && real(line,"best_sampled_edge_weight",best));
    }
    if (kind==fixture::refresh) {
      REQUIRE(find_row(output,"merger_optimize",0,line));
      CHECK(real(line,"last_refresh_strict_minimum_edge_weight",30) && integer(line,"refresh_completed",1));
      REQUIRE(find_row(output,"merger_optimize_refresh_input",0,line));
      CHECK(integer(line,"sampled_mutations",3) && integer(line,"fitch_score",3) && real(line,"sampled_edge_weight",30));
    }
    fclose(output);
    larch3::merger_stats before{},after{};
    REQUIRE(workspace.inspect_merger(merger,before,err));
    const auto allocations=memory.allocation_count(),copies=memory.tracked_copy_bytes(),live=memory.current();
    REQUIRE(front.refine(workers,err)==larch3::parse_status::ready && front.dispatch(workspace,nullptr,dispatched,err));
    REQUIRE(workspace.inspect_merger(merger,after,err));
    CHECK(dispatched.committed_commands==1 && before.nodes==after.nodes && before.edges==after.edges &&
      allocations==memory.allocation_count() && copies==memory.tracked_copy_bytes() && live==memory.current());
    source_free(workspace,front,saved,workers,kind);
  }
  CHECK(!memory.current() && !parse.current());
}

void session(const char* path,const char* saved) {
  constexpr unsigned workers=4;
  memory_budget memory{64*mib},parse{16*mib};
  error err{};
  {
    larch3::workspace workspace{memory,options(workers)};
    larch3::merger_handle merger{};
    REQUIRE(open(workspace,path,merger,err));
    larch3::command_frontend front{parse};
    larch3::dispatch_result dispatched{};
    FILE* output=tmpfile();
    REQUIRE(output);
    REQUIRE(submit(front,workspace,
      "const bytes=33554432;merger_optimize_begin(builder,1979,0,0,sampling(edge_weight_uniform,bytes,bytes),rounds(4,4,1,64,0));merger_optimize_status(builder);",
      workers,output,dispatched,err));
    larch3::resident_merger_optimize_status_report before{},now{};
    REQUIRE(workspace.inspect_merger_automatic(merger,before,err));
    CHECK(dispatched.committed_commands==1 && before.initialized && before.ready && before.usable && !before.stale &&
      before.state.operation.rounds.sampling_domain==tree_sampling_domain::minimum_edge_weight &&
      before.state.operation.rounds.sampling_policy==minimum_sampling_policy::full_minimum_trees &&
      !before.state.operation.drift.enabled && before.state.count==1 && before.state.progress.next_iteration==1 &&
      before.state.progress.observed_sampled_edge_weight==-.5 && before.state.progress.best_sampled_edge_weight==-.5);
    const auto live=memory.current(),allocations=memory.allocation_count();
    REQUIRE(submit(front,workspace,"merger_optimize_status(builder);",workers,nullptr,dispatched,err));
    REQUIRE(workspace.inspect_merger_automatic(merger,now,err));
    CHECK(!dispatched.committed_commands && now.current_revision==before.current_revision &&
      now.state.progress.next_iteration==1 && memory.current()==live && memory.allocation_count()==allocations);
    REQUIRE(submit(front,workspace,"const chunk=2;merger_optimize_step(builder,chunk);merger_optimize_status(builder);",workers,output,dispatched,err));
    REQUIRE(workspace.inspect_merger_automatic(merger,now,err));
    CHECK(dispatched.committed_commands==1 && now.state.progress.next_iteration==3 && now.state.progress.idle_iterations==2 &&
      now.state.progress.observed_sampled_edge_weight==-.5 && now.state.progress.best_sampled_edge_weight==-.5);
    const auto revision=now.current_revision;
    REQUIRE(front.dispatch(workspace,nullptr,dispatched,err) && workspace.inspect_merger_automatic(merger,now,err));
    CHECK(dispatched.committed_commands==1 && now.state.progress.next_iteration==3 && now.current_revision==revision);
    REQUIRE(submit(front,workspace,"merger_optimize_step(builder,1);merger_optimize_status(builder);",workers,output,dispatched,err));
    REQUIRE(workspace.inspect_merger_automatic(merger,now,err));
    CHECK(now.state.progress.next_iteration==4 && now.state.progress.terminal && now.state.progress.iteration_limit_reached &&
      !now.state.progress.patience_triggered && !now.state.progress.failed && !now.state.progress.best_observed_objective &&
      before.state.progress.next_iteration==1 && !before.state.progress.terminal);
    char line[16384]{};
    for (uint64_t i=0;i<4;++i) {
      REQUIRE(find_row(output,"optimizer_iteration",i,line));
      CHECK(integer(line,"iteration",i) && integer(line,"start",i) && integer(line,"pre_objective",0) &&
        integer(line,"best_objective",0) && integer(line,"idle_iterations",i) &&
        real(line,"observed_sampled_edge_weight",-.5) && real(line,"best_sampled_edge_weight",-.5));
    }
    REQUIRE(find_row(output,"merger_optimize_begin",0,line));
    CHECK(integer(line,"last_initial_weight_minimum_trees",1));
    REQUIRE(find_row(output,"merger_optimize_step",0,line));
    CHECK(integer(line,"last_initial_weight_minimum_trees",2));
    fclose(output);
    // Proper selection must retain the original whole sample's -0.5.
    output=tmpfile();
    REQUIRE(output);
    REQUIRE(submit(front,workspace,
      "merger_optimize_begin(builder,1979,0,2,sampling(edge_weight,33554432,33554432),rounds(1,1,2,64,2));",
      workers,output,dispatched,err));
    REQUIRE(workspace.inspect_merger_automatic(merger,now,err));
    CHECK(now.state.progress.next_iteration==1 && now.state.progress.terminal &&
      now.state.progress.observed_sampled_edge_weight==-.5 && now.state.progress.best_sampled_edge_weight==-.5);
    REQUIRE(find_row(output,"merger_optimize_begin",0,line));
    CHECK(integer(line,"last_proper",1) && integer(line,"last_selected_leaves",2));
    fclose(output);
    source_free(workspace,front,saved,workers,fixture::negative);
  }
  CHECK(!memory.current() && !parse.current());
}

// Typed control also distinguishes configured pool width from COUNT1 work.
void typed_counted_control(const char* path) {
  memory_budget memory{64*mib};
  error err{};
  {
    larch3::workspace workspace{memory,options(4)};
    larch3::merger_handle merger{};
    REQUIRE(open(workspace,path,merger,err));
    larch3::automatic_round_options policy{};
    policy.sampling_domain=tree_sampling_domain::minimum_edge_weight;
    policy.sampling_policy=minimum_sampling_policy::full_minimum_trees;
    policy.sample_seed=1979; policy.max_iterations=2; policy.patience=1;
    policy.source_bytes=policy.initial_tree_bytes=32*mib;
    policy.selection.switch_after=__UINT64_MAX__; policy.selection.selection_seed=1979;
    policy.selection.radius=2; policy.selection.pair_cap=64;
    policy.radii.max_stages=1; policy.radii.refresh_whole=true;
    policy.radii.refresh_source_bytes=32*mib; policy.radii.refresh_seed=1979;
    policy.radii.scoring.parsimony_coefficient=1; policy.radii.scoring.novelty_coefficient=0;
    policy.radii.scoring.delta_ceiling=-1; policy.radii.scoring.max_moves=1;
    larch3::resident_merger_auto_rounds_report report{};
    REQUIRE(workspace.collect_merger_auto_rounds(merger,0,1,policy,report,err));
    CHECK(report.completed_iterations==2 && report.patience_triggered && report.observed_sampled_edge_weight==-.5 &&
      report.best_sampled_edge_weight==-.5 && report.iterations[0].initial_sampled_mutations[0]==3 &&
      !report.iterations[0].initial_score[0] && report.iterations[0].initial_minimum_trees==1 &&
      report.iterations[1].initial_minimum_trees==2 && !report.initial.preparation.attempted &&
      report.initial.weight_preparation.minimum_weight==-.5 && report.initial.weight_preparation.minimum_trees==2);
    CHECK(report.initial.sampling.workers_used==4 && report.initial.sampling.submitted==1 && report.initial.sampling.succeeded==1 &&
      !report.initial_source.current_bytes && !report.initial_trees[0].current_bytes && !workspace.object_count());
  }
  CHECK(!memory.current());
}
} // namespace

int main() {
  char directory[]="/tmp/ogi-script-weight-XXXXXX";
  if (!mkdtemp(directory)) return 1;
  char paths[3][512]{},saved[512]{};
  for (unsigned i=0;i<3;++i) {
    snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);
    memory_budget memory{32*mib},writer{8*mib};
    graph input{}; error err{};
    const bool emitted=i==2 ? all_collect_test::ct::emit(input,{.memory=&memory},err)
      : fc::emit(i ? near_source() : negative_source(),input,{.memory=&memory},err);
    if (!emitted || !save_native(input,paths[i],writer,err)) return 1;
  }
  snprintf(saved,sizeof saved,"%s/owned.pb",directory);
  typed_counted_control(paths[0]);
  one_shot(paths[0],saved,fixture::negative,1);
  session(paths[0],saved);
  one_shot(paths[1],saved,fixture::near_tie,1);
  one_shot(paths[2],saved,fixture::refresh,4);
  for (const auto* path:paths) CHECK(!unlink(path));
  CHECK(!rmdir(directory));
  if (!failures) puts("script weight local/counted negative and near-tie patience, fresh sessions/proper selection, refresh44to30 and source-free full payload passed");
  return failures ? 1 : 0;
}
