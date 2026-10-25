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
  if (!value) { fprintf(stderr,"weight batch science assertion at %d\n",line); ++failures; }
}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)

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
larch3::automatic_round_options policy(bool counted) {
  larch3::automatic_round_options result{};
  result.sampling_domain=tree_sampling_domain::minimum_edge_weight;
  result.sampling_policy=counted ? minimum_sampling_policy::full_minimum_trees : minimum_sampling_policy::local_edges;
  result.sample_seed=1979; result.max_iterations=1; result.patience=1;
  result.source_bytes=result.initial_tree_bytes=32*mib;
  result.selection={.switch_after=100,.min_leaves=2,.max_leaves=8,.selection_seed=1,.radius=2,.pair_cap=64};
  result.radii.max_stages=1;
  result.radii.scoring.parsimony_coefficient=result.radii.scoring.novelty_coefficient=0;
  result.radii.scoring.query_bytes=0;
  return result;
}
bool open(larch3::workspace& workspace,const char* path,larch3::merger_handle& merger,error& err) {
  larch3::object_handle input{}; larch3::resident_merger_begin_report report{};
  return workspace.load("source",path,input,err) && workspace.begin_merger("builder",input,merger,report,err) &&
    workspace.drop_graph(input,err);
}
void released(const larch3::resident_merger_auto_rounds_report& report,uint64_t count) {
  CHECK(!report.initial_source.current_bytes && !report.last.refresh_source.current_bytes &&
    !report.last.last.common.controller.current_bytes);
  for (uint64_t i=0;i<count;++i) CHECK(!report.initial_trees[i].current_bytes &&
    !report.last.last.common.extracted[i].current_bytes && !report.last.last.common.working[i].current_bytes &&
    !report.last.last.common.assigned[i].current_bytes && !report.last.last.query[i].current_bytes);
}
void factory(const larch3::resident_merger_auto_rounds_report& report,uint64_t count,unsigned workers,
             uint64_t nodes,uint64_t edges) {
  const auto& initial=report.initial; const auto& prepared=initial.weight_preparation;
  CHECK(initial.complete && initial.count==count && initial.snapshot.complete && initial.snapshot.validated &&
    initial.snapshot.nodes==nodes && initial.snapshot.edges==edges && !initial.preparation.attempted);
  // The immutable DP and optional count table are prepared once for the
  // source, while each requested row runs sampling and fresh Fitch work.
  CHECK(prepared.prepared && prepared.source_nodes==nodes && prepared.source_edges==edges &&
    prepared.dp_nodes==nodes && prepared.dp_edges==edges && prepared.payload_bytes>=nodes*sizeof(double));
  CHECK(initial.sampling.workers_used==workers && initial.sampling.submitted==count && initial.sampling.succeeded==count &&
    initial.assignment.submitted==count && initial.assignment.succeeded==count);
  for (uint64_t i=0;i<count;++i) CHECK(initial.rows[i].active && initial.rows[i].assigned &&
    initial.rows[i].sample_status==sampling_job_status::succeeded && report.initial_trees[i].allocations &&
    report.initial_trees[i].limit_bytes==32*mib && report.last.last.common.working[i].allocations);
  released(report,count);
}
enum class fixture { negative, near_tie, refresh };
bool science(const graph& graph,fixture kind,memory_budget& scratch,error& err) {
  if (kind==fixture::refresh) return all_collect_test::science(graph,weighted_refresh_test::complete()) &&
    validate_semantics(graph,{.memory=&scratch},err) && validate_semantics_dense(graph,{.memory=&scratch},err);
  return wr::science(graph,kind==fixture::negative ? negative_source(true) : near_source(),scratch,err);
}
uint64_t source_free(larch3::workspace& workspace,larch3::merger_handle merger,const char* saved,fixture kind,error& err) {
  larch3::object_handle output{},restored{}; larch3::resident_merger_prepared_publish_report published{};
  larch3::resident_merger_retire_report retired{};
  if (!workspace.publish_merger_prepared("owned",merger,output,published,err) || !workspace.retire_merger(merger,retired,err)) {
    CHECK(false); return 0;
  }
  memory_budget scratch{16*mib},writer{8*mib};
  const auto* graph=workspace.graph_view(output,err); if (!graph) { CHECK(false); return 0; }
  CHECK(science(*graph,kind,scratch,err));
  sampling_consumer_metrics before{},after{}; native_save_metrics serialized{};
  if (!consume_graph(*graph,before,err) || !workspace.save_graph(output,saved,writer,err,serialized) ||
      !workspace.load("restored",saved,restored,err) || !workspace.drop_graph(output,err)) { CHECK(false); return 0; }
  graph=workspace.graph_view(restored,err); if (!graph) { CHECK(false); return 0; }
  CHECK(science(*graph,kind,scratch,err) && consume_graph(*graph,after,err) && before.signature==after.signature &&
    !scratch.current() && !writer.current() && workspace.object_count()==1);
  CHECK(!unlink(saved));
  return after.signature;
}

// Independent keyed CDF over literal eligible edges. Child6 has two admitted
// completions, so full sampling gives the UA alternatives weights1:2; local
// sampling gives them1:1. Edge16's3d deviation is outside its local tie.
bool near_choice(uint64_t id,bool counted,minimum_test::tree& out,double& weight) {
  const auto model=near_source(); out={}; weight=0;
  constexpr uint64_t prime=0x100000001b3ULL,step=0x9e3779b97f4a7c15ULL;
  uint64_t state=1979^minimum_test::mix(id+step);
  out.nodes[out.node_count++]=0; out.signature=0xcbf29ce484222325ULL*prime;
  for (uint64_t head=0;head<out.node_count;++head) for (unsigned clade=0;clade<4;++clade) {
    uint64_t candidates[4]{},completions[4]{},count{},examined{},total{};
    for (uint64_t e=0;e<model.edges;++e) if (model.arcs[e].parent==out.nodes[head] && model.arcs[e].clade==clade) {
      ++examined;
      if (e!=16) {
        candidates[count]=e; completions[count]=counted && e==1 ? 2 : 1;
        total+=completions[count++];
      }
    }
    if (!count) continue;
    ++out.clades; out.examined+=examined; uint64_t pick{};
    if (count>1) {
      ++out.choice_groups; auto ticket=uniform_minimum_test::draw(state,total,out.draws);
      while (ticket>=completions[pick]) ticket-=completions[pick++];
    }
    const auto edge=candidates[pick]; out.edges[out.edge_count++]=edge;
    out.nodes[out.node_count++]=model.arcs[edge].child;
    weight+=double(model.arcs[edge].weight); out.signature=(out.signature^edge)*prime;
  }
  return out.node_count==6 || out.node_count==8;
}
void near_batch(const char* path,const char* saved,bool counted,uint64_t count,unsigned workers,
                uint64_t& dp_payload,uint64_t& count_payload) {
  memory_budget memory{64*mib}; error err{};
  {
    larch3::workspace workspace{memory,options(workers)}; larch3::merger_handle merger{};
    REQUIRE(open(workspace,path,merger,err));
    auto operation=policy(counted); larch3::resident_merger_auto_rounds_report report{};
    // Full IDs18..21 give[0,2d,d,2d]. IDs48..51 instead give[2d,0,0,2d],
    // proving a non-row0 winner and a first-ID tie without changing the CDF.
    const uint64_t start=counted ? 48 : 18;
    REQUIRE(workspace.collect_merger_auto_rounds(merger,start,count,operation,report,err));
    factory(report,count,workers,13,22);
    const auto& preparation=report.initial.weight_preparation; const auto& trace=report.iterations[0];
    const double d=double(1e-10f);
    const unsigned multiples[2][4]{{2,0,1,2},{2,0,0,2}};
    CHECK(report.completed && report.completed_iterations==1 && report.objective_observed &&
      report.observed_sampled_edge_weight==0 && report.best_sampled_edge_weight==0 &&
      trace.observed_weight_sample_id==start+1 && !trace.observed_pre_iteration_objective && !trace.best_observed_objective &&
      preparation.minimum_weight==0 && preparation.minimum_trees==(counted ? 3u : 0u));
    uint64_t nodes=13,edges=22;
    for (uint64_t i=0;i<count;++i) {
      minimum_test::tree expected{}; double weight{};
      REQUIRE(near_choice(start+i,counted,expected,weight));
      const auto& row=report.initial.rows[i];
      CHECK(weight==multiples[counted][i]*d && row.id==start+i && row.sampling.selected_edge_weight==weight &&
        minimum_test::observations(row.sampling,expected) && !trace.initial_sampled_mutations[i] &&
        !trace.initial_score[i] && !trace.initial_ua_score[i]);
      nodes+=expected.node_count; edges+=expected.edge_count;
    }
    CHECK(report.initial.rows[0].sampling.selected_edge_weight==2*d && report.merge.graphs_added==1+count &&
      report.merge.source_nodes==nodes && report.merge.source_edges==edges && report.status.nodes==13 && report.status.edges==22);
    if (counted) CHECK(preparation.count_nodes==11 && preparation.count_mark_nodes==11);
    else CHECK(!preparation.count_payload_bytes && !preparation.count_nodes && !preparation.count_edges);
    dp_payload=preparation.payload_bytes; count_payload=preparation.count_payload_bytes;
    CHECK(source_free(workspace,merger,saved,fixture::near_tie,err));
  }
  CHECK(!memory.current());
}

struct trajectory {
  uint64_t iterations{},ids[4]{},raw[4][4]{},signature{};
  double weights[4]{};
};
void negative_batch(const char* path,const char* saved,bool counted,uint64_t count,unsigned workers,
                    bool chunks,trajectory& result) {
  memory_budget memory{64*mib}; error err{};
  {
    larch3::workspace workspace{memory,options(workers)}; larch3::merger_handle merger{};
    REQUIRE(open(workspace,path,merger,err));
    auto operation=policy(counted); operation.max_iterations=4; operation.patience=2;
    larch3::automatic_run_options run{}; run.rounds=operation; run.total_iterations=4;
    larch3::automatic_run_state state{}; uint64_t done{};
    do {
      larch3::resident_merger_auto_rounds_report whole{}; larch3::resident_merger_auto_chunk_report part{};
      if (chunks) {
        run.rounds.max_iterations=done ? 3 : 1;
        REQUIRE(workspace.collect_merger_auto_chunk(merger,0,count,run,state,part,err));
      } else REQUIRE(workspace.collect_merger_auto_rounds(merger,0,count,operation,whole,err));
      const auto& report=chunks ? part.work.rounds : whole;
      REQUIRE(report.completed && report.completed_iterations);
      factory(report,count,workers,done+report.completed_iterations>1 ? 12 : 11,
        done+report.completed_iterations>1 ? 17 : 14);
      for (uint64_t i=0;i<report.completed_iterations;++i) {
        const auto global=done+i; const auto& trace=report.iterations[i];
        CHECK(trace.iteration==global && trace.start==global*count && trace.observed_weight_sample_id==trace.start &&
          trace.observed_sampled_edge_weight==-.5 && trace.best_sampled_edge_weight==-.5 && trace.idle_iterations==global &&
          trace.initial_minimum_trees==(counted ? (global ? 2u : 1u) : 0u));
        result.ids[global]=trace.observed_weight_sample_id; result.weights[global]=trace.observed_sampled_edge_weight;
        for (uint64_t row=0;row<count;++row) {
          const auto raw=global ? (os::first_raw(trace.start+row)%2 ? 3u : 0u) : 3u;
          CHECK(trace.initial_sampled_mutations[row]==raw && !trace.initial_score[row] && !trace.initial_ua_score[row]);
          result.raw[global][row]=raw;
        }
      }
      done+=report.completed_iterations;
      CHECK(report.observed_sampled_edge_weight==-.5 && report.best_sampled_edge_weight==-.5 &&
        report.initial.weight_preparation.minimum_weight==-.5 && report.status.nodes==12 && report.status.edges==17 &&
        report.merge.graphs_added==1+done*count && report.merge.source_nodes==11+done*count*8 &&
        report.merge.source_edges==14+done*count*7 && !workspace.object_count());
      for (uint64_t row=0;row<count;++row) CHECK(report.initial.rows[row].id==(done-1)*count+row &&
        report.initial.rows[row].sampling.selected_edge_weight==-.5);
      if (chunks) CHECK(part.after.next_iteration==done && part.after.observed_sampled_edge_weight==-.5 &&
        part.after.best_sampled_edge_weight==-.5 && part.after.idle_iterations==done-1 && !part.after.failed);
      if (report.patience_triggered) {
        CHECK(done==3 && (chunks ? part.run_completed && part.after.terminal && part.after.patience_triggered : true));
        break;
      }
      REQUIRE(chunks);
    } while (done<4);
    CHECK(done==3); result.iterations=done; state={};
    result.signature=source_free(workspace,merger,saved,fixture::negative,err);
  }
  CHECK(!memory.current());
}
void original_rows(const char* path,const char* saved,bool refresh) {
  constexpr uint64_t count=4; constexpr unsigned workers=4;
  memory_budget memory{64*mib}; error err{};
  {
    larch3::workspace workspace{memory,options(workers)}; larch3::merger_handle merger{};
    REQUIRE(open(workspace,path,merger,err));
    auto operation=policy(true); operation.radii.max_stages=2;
    operation.radii.refresh_whole=true; operation.radii.refresh_seed=1979; operation.radii.refresh_source_bytes=32*mib;
    if (refresh) operation.radii.scoring.parsimony_coefficient=1;
    else {
      operation.selection.switch_after=0; operation.selection.min_leaves=operation.selection.max_leaves=2;
    }
    larch3::resident_merger_auto_rounds_report report{};
    const auto start=refresh ? 12u : 0u;
    REQUIRE(workspace.collect_merger_auto_rounds(merger,start,count,operation,report,err));
    // CT's CURRENT source is the literal BASE11N12E DAG. The selected and
    // freshly assigned TREE is10N9E; it is not the shared SOURCE geometry.
    factory(report,count,workers,11,refresh ? 12 : 14);
    CHECK(report.completed && report.iterations[0].observed_weight_sample_id==start &&
      report.observed_sampled_edge_weight==(refresh ? 44 : -.5) && report.best_sampled_edge_weight==(refresh ? 44 : -.5));
    for (uint64_t i=0;i<count;++i) CHECK(report.initial.rows[i].sampling.selected_edge_weight==(refresh ? 44 : -.5) &&
      report.initial.rows[i].sampling.selected_mutations==(refresh ? 5u : 3u) && report.initial.rows[i].score==(refresh ? 4u : 0u));
    if (refresh) {
      const auto& next=report.last.last_refresh;
      CHECK(report.last.refresh_completed==1 && next.complete && !next.preparation.attempted &&
        next.weight_preparation.minimum_weight==30 && next.weight_preparation.dp_nodes==17 && next.weight_preparation.dp_edges==26 &&
        next.sampling.submitted==count && next.assignment.submitted==count);
      for (uint64_t i=0;i<count;++i) CHECK(next.rows[i].id==start+count+i && next.rows[i].sampling.selected_edge_weight==30 &&
        next.rows[i].sampling.selected_mutations==3 && next.rows[i].score==3);
    } else {
      CHECK(!report.last.refresh_attempts && report.last.last.common.fragment_baselines_added==count);
      for (uint64_t i=0;i<count;++i) {
        const auto& row=report.last.last.common.rows[i];
        CHECK(row.proper && row.extracted && row.selection.selected_leaves==2 &&
          (row.selection.selected_node==2 || row.selection.selected_node==3));
      }
    }
    CHECK(source_free(workspace,merger,saved,refresh ? fixture::refresh : fixture::negative,err));
  }
  CHECK(!memory.current());
}
} // namespace

int main() {
  char directory[]="/tmp/ogi-weight-batches-XXXXXX";
  if (!mkdtemp(directory)) return 1;
  char paths[3][512]{},saved[512]{};
  for (unsigned i=0;i<3;++i) {
    snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);
    memory_budget memory{32*mib},writer{8*mib}; graph input{}; error err{};
    const bool emitted=i==2 ? all_collect_test::ct::emit(input,{.memory=&memory},err)
      : fc::emit(i ? near_source() : negative_source(),input,{.memory=&memory},err);
    if (!emitted || !save_native(input,paths[i],writer,err)) return 1;
  }
  snprintf(saved,sizeof saved,"%s/owned.pb",directory);
  for (unsigned counted=0;counted<2;++counted) {
    uint64_t two_dp{},two_count{},four_dp{},four_count{};
    near_batch(paths[1],saved,counted,2,1,two_dp,two_count);
    near_batch(paths[1],saved,counted,4,4,four_dp,four_count);
    CHECK(two_dp==four_dp && two_count==four_count);
    trajectory monolithic{},chunks{};
    const auto count=counted ? 2u : 4u,workers=counted ? 1u : 4u;
    negative_batch(paths[0],saved,counted,count,workers,false,monolithic);
    negative_batch(paths[0],saved,counted,count,workers,true,chunks);
    CHECK(monolithic.iterations==chunks.iterations && monolithic.signature==chunks.signature);
    for (uint64_t i=0;i<monolithic.iterations;++i) {
      CHECK(monolithic.ids[i]==chunks.ids[i] && monolithic.weights[i]==chunks.weights[i]);
      for (uint64_t row=0;row<count;++row) CHECK(monolithic.raw[i][row]==chunks.raw[i][row]);
    }
  }
  original_rows(paths[0],saved,false);
  original_rows(paths[2],saved,true);
  for (const auto* path:paths) CHECK(!unlink(path));
  CHECK(!rmdir(directory));
  if (!failures) puts("weight batches pass: exact local/full CDF, MIN original rows/first ID, one preparation, real COUNT4, chunks, proper/refresh and source-free payload");
  return failures ? 1 : 0;
}
