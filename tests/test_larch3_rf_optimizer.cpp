#include "rf_sampling_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace rf=rf_sampling_test;
namespace os=optimizer_source_test;
namespace fc=final_context_test;
namespace wr=weighted_radii_test;
namespace ac=all_collect_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using domain=tree_sampling_domain;
int failures{};
void check(bool value,int line) {
  if (!value) { fprintf(stderr,"RF optimizer science assertion at %d\n",line); ++failures; }
}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
larch3::workspace_options options(unsigned workers) {
  auto result=larch3_test::options(workers==1 ? storage_backend::chain : storage_backend::cdra,workers);
  result.aggregate_bytes=2048*mib; return result;
}
larch3::automatic_round_options policy(bool maximum,bool counted) {
  larch3::automatic_round_options p{};
  p.sampling_domain=maximum ? domain::maximum_rf_sum : domain::minimum_rf_sum;
  p.sampling_policy=counted ? minimum_sampling_policy::full_minimum_trees : minimum_sampling_policy::local_edges;
  p.sample_seed=1979; p.max_iterations=4; p.patience=2;
  p.source_bytes=p.initial_tree_bytes=32*mib;
  p.selection={.switch_after=100,.min_leaves=2,.max_leaves=8,.selection_seed=1,.radius=2,.pair_cap=64};
  p.radii.max_stages=1; p.radii.scoring.parsimony_coefficient=p.radii.scoring.novelty_coefficient=0;
  p.radii.scoring.query_bytes=0; return p;
}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& merger,error& err) {
  larch3::object_handle input{}; larch3::resident_merger_begin_report begin{};
  return w.load("input",path,input,err) && w.begin_merger("builder",input,merger,begin,err) && w.drop_graph(input,err);
}
bool unchanged(const fitch_test::frozen& saved,const graph& source) {
  bool same=saved.count==fitch_test::frozen::size(source); if (same) saved.transfer(source,nullptr,same);
  return same && saved.live==source.memory->current() && !memcmp(&saved.metrics,&source.metrics,sizeof saved.metrics) &&
    !memcmp(&saved.genomes,&source.genome_storage.metrics(),sizeof saved.genomes);
}
void retired(const larch3::resident_merger_auto_rounds_report& r,uint64_t count) {
  CHECK(!r.initial_source.current_bytes && !r.last.refresh_source.current_bytes && !r.last.last.common.controller.current_bytes);
  for (uint64_t i=0;i<count;++i) CHECK(!r.initial_trees[i].current_bytes && !r.last.last.common.working[i].current_bytes &&
    !r.last.last.common.extracted[i].current_bytes && !r.last.last.common.assigned[i].current_bytes && !r.last.last.query[i].current_bytes);
}
void factory(const larch3::resident_merger_auto_rounds_report& r,uint64_t count,unsigned workers,
             uint64_t nodes,uint64_t edges,uint64_t represented,int64_t sum,uint64_t optimal,bool counted) {
  const auto& initial=r.initial; const auto& p=initial.rf_preparation;
  CHECK(initial.complete && initial.count==count && initial.snapshot.validated && initial.snapshot.nodes==nodes && initial.snapshot.edges==edges &&
    !initial.preparation.attempted && !initial.weight_preparation.attempted);
  CHECK(p.prepared && p.source_nodes==nodes && p.source_edges==edges && p.dp_nodes==nodes && p.dp_edges==edges &&
    p.represented_trees==represented && p.optimal_sum==sum && p.optimal_unshifted_sum+p.shift_sum==sum &&
    p.optimal_trees==(counted ? optimal : 0) && p.payload_bytes>=2*nodes*sizeof(int64_t));
  CHECK(p.objective==(r.operation.sampling_domain==domain::maximum_rf_sum ? rf_sampling_objective::maximum_sum : rf_sampling_objective::minimum_sum) &&
    p.policy==(counted ? minimum_sampling_policy::full_minimum_trees : minimum_sampling_policy::local_edges));
  CHECK(initial.sampling.workers_used==workers && initial.sampling.submitted==count && initial.sampling.succeeded==count &&
    initial.assignment.submitted==count && initial.assignment.succeeded==count);
  for (uint64_t i=0;i<count;++i) CHECK(initial.rows[i].active && initial.rows[i].assigned &&
    initial.rows[i].sample_status==sampling_job_status::succeeded && initial.rows[i].sampling.selected_rf_sum==sum &&
    !initial.rows[i].sampling.selected_edge_weight && r.initial_trees[i].allocations);
  retired(r,count);
}
void rf_fields(const larch3::resident_merger_auto_rounds_report& r,int64_t last,int64_t best) {
  CHECK(r.objective_observed && r.observed_sampled_rf_sum==last && r.best_sampled_rf_sum==best &&
    !r.observed_pre_iteration_objective && !r.best_observed_objective && !r.observed_sampled_edge_weight && !r.best_sampled_edge_weight);
  for (uint64_t i=0;i<r.completed_iterations;++i) {
    const auto& t=r.iterations[i];
    CHECK(t.objective_observed && !t.observed_pre_iteration_objective && !t.best_observed_objective &&
      !t.observed_sampled_edge_weight && !t.best_sampled_edge_weight && !t.initial_minimum_trees &&
      !t.initial_all_trees && !t.initial_count_payload_bytes && !t.initial_count_nodes && !t.initial_count_edges &&
      t.initial_count_scope==tree_count_scope::none);
  }
}
uint64_t source_free(larch3::workspace& w,larch3::merger_handle merger,const char* saved,
                     const fc::model* model,const ac::projection* projection,error& err) {
  static uint64_t sequence{}; char unique[600]{};
  snprintf(unique,sizeof unique,"%s.%llu",saved,static_cast<unsigned long long>(sequence++));
  larch3::object_handle output{},restored{}; larch3::resident_merger_prepared_publish_report p{};
  larch3::resident_merger_retire_report retired{};
  if (!w.publish_merger_prepared("owned",merger,output,p,err) || !w.retire_merger(merger,retired,err)) { CHECK(false); return 0; }
  memory_budget scratch{16*mib},writer{8*mib}; const auto* graph=w.graph_view(output,err); if (!graph) { CHECK(false); return 0; }
  const auto science=[&](const ogi_phylo::graph& g) {
    return model ? wr::science(g,*model,scratch,err) : projection && ac::science(g,*projection) &&
      validate_semantics(g,{.memory=&scratch},err) && validate_semantics_dense(g,{.memory=&scratch},err);
  };
  CHECK(science(*graph)); sampling_consumer_metrics before{},after{}; native_save_metrics encoded{};
  if (!consume_graph(*graph,before,err) || !w.save_graph(output,unique,writer,err,encoded) ||
      !w.load("restored",unique,restored,err) || !w.drop_graph(output,err)) { CHECK(false); return 0; }
  graph=w.graph_view(restored,err); if (!graph) { CHECK(false); return 0; }
  CHECK(science(*graph) && consume_graph(*graph,after,err) && before.signature==after.signature && w.object_count()==1 &&
    !scratch.current() && !writer.current()); CHECK(!unlink(unique)); return after.signature;
}
void literal_objectives() {
  memory_budget memory{32*mib}; error err{};
  for (unsigned enriched=0;enriched<2;++enriched) {
    graph source{}; REQUIRE(rf::emit(enriched ? rf::enriched() : rf::two(),source,{.memory=&memory},err));
    for (unsigned maximum=0;maximum<2;++maximum) {
      rf::oracle all{}; REQUIRE(all.initialize(source,maximum ? rf_sampling_objective::maximum_sum : rf_sampling_objective::minimum_sum));
      CHECK(all.full.count==(enriched ? 3u : 2u) && all.shift==(enriched ? 21 : 14) &&
        all.optimal==(enriched && maximum ? 8 : 4) && all.count==(enriched && maximum ? 1u : 2u));
    }
  }
}
struct observations {
  int64_t sums[4]{},best[4]{}; uint64_t idle[4]{},signature{},last_selection{},last_draws{},iterations{};
};
void trajectory(const char* path,const char* saved,bool maximum,bool counted,uint64_t count,unsigned workers,
                bool chunks,observations& out) {
  memory_budget main{64*mib}; error err{};
  {
    larch3::workspace w{main,options(workers)}; larch3::merger_handle merger{}; REQUIRE(open(w,path,merger,err));
    // Keep a separately owned reference alive while CURRENT enriches. It is
    // never borrowed by the optimizer's private source/preparation owners.
    larch3::object_handle input{}; REQUIRE(w.load("kept",path,input,err)); const auto* original=w.graph_view(input,err); REQUIRE(original);
    fitch_test::frozen frozen{*original}; const auto current=main.current(),held=w.reserved_bytes();
    auto p=policy(maximum,counted); larch3::automatic_run_options run{}; run.rounds=p; run.total_iterations=4;
    larch3::automatic_run_state state{}; uint64_t done{};
    do {
      larch3::resident_merger_auto_rounds_report normal{}; larch3::resident_merger_auto_chunk_report chunk{};
      if (chunks) { run.rounds.max_iterations=done ? 3 : 1; REQUIRE(w.collect_merger_auto_chunk(merger,0,count,run,state,chunk,err)); }
      else REQUIRE(w.collect_merger_auto_rounds(merger,0,count,p,normal,err));
      const auto& r=chunks ? chunk.work.rounds : normal;
      REQUIRE(r.completed && r.completed_iterations);
      const auto last=done+r.completed_iterations-1; const int64_t natural=maximum && last ? 8 : 4;
      rf_fields(r,natural,natural);
      for (uint64_t i=0;i<r.completed_iterations;++i) {
        const auto global=done+i; const auto& t=r.iterations[i]; const int64_t expected=maximum && global ? 8 : 4;
        const auto idle=maximum ? (global ? global-1 : 0) : global;
        CHECK(t.iteration==global && t.start==global*count && t.completed && t.observed_sampled_rf_sum==expected &&
          t.best_sampled_rf_sum==expected && t.observed_rf_sample_id==t.start && t.idle_iterations==idle);
        for (uint64_t row=0;row<count;++row) {
          const auto id=global*count+row;
          const auto raw=global ? (maximum ? 0u : (os::first_raw(id)%2 ? 3u : 0u)) : (os::first_raw(id)%2 ? 3u : 0u);
          CHECK(t.initial_sampled_mutations[row]==raw && !t.initial_score[row] && !t.initial_ua_score[row]);
        }
        out.sums[global]=expected; out.best[global]=t.best_sampled_rf_sum; out.idle[global]=idle;
      }
      done+=r.completed_iterations;
      factory(r,count,workers,done>1 ? 12 : 11,done>1 ? 17 : 14,done>1 ? 3 : 2,natural,
        done>1 ? (maximum ? 1 : 2) : 2,counted);
      CHECK(r.initial.rf_preparation.shift_sum==(done>1 ? 21 : 14) && r.initial.rows[0].id==(done-1)*count &&
        r.status.nodes==12 && r.status.edges==17 && r.merge.graphs_added==1+done*count &&
        r.merge.source_nodes==11+8*done*count && r.merge.source_edges==14+7*done*count &&
        main.current()==current && w.reserved_bytes()==held && unchanged(frozen,*original));
      out.last_selection=r.initial.rows[0].sampling.selection_signature; out.last_draws=r.initial.rows[0].sampling.rng_draws;
      if (chunks) CHECK(chunk.after.next_iteration==done && chunk.after.observed_sampled_rf_sum==natural &&
        chunk.after.best_sampled_rf_sum==natural && chunk.after.idle_iterations==out.idle[done-1] && !chunk.after.failed &&
        !chunk.after.best_observed_objective && !chunk.after.observed_sampled_edge_weight && !chunk.after.best_sampled_edge_weight);
      if (r.patience_triggered) {
        CHECK(done==(maximum ? 4u : 3u)); if (chunks) CHECK(chunk.run_completed && chunk.after.terminal && chunk.after.patience_triggered); break;
      }
      REQUIRE(chunks);
    } while (done<4);
    CHECK(done==(maximum ? 4u : 3u)); out.iterations=done; state={}; REQUIRE(w.drop_graph(input,err));
    const auto expected=rf::enriched(); out.signature=source_free(w,merger,saved,&expected,nullptr,err);
  }
  CHECK(!main.current());
}
// Enumerate the mature five-tip role fixture by literal clade masks. Every
// duplicate bitset remains a distinct physical completion in this list.
bool role_worlds(const ac::projection& p,uint64_t node,uint64_t (&out)[16],uint64_t& count) {
  out[0]=node ? uint64_t{1}<<ac::mask(node) : 0; count=1;
  for (auto part:ac::roles[node].parts) {
    if (!part) continue; uint64_t choices[16]{},size{};
    for (uint64_t e=0;e<p.count;++e) if (p.edges[e].parent==node && ac::mask(p.edges[e].child)==part) {
      uint64_t child[16]{},children{}; if (!role_worlds(p,p.edges[e].child,child,children) || size+children>16) return false;
      for (uint64_t i=0;i<children;++i) choices[size++]=child[i];
    }
    if (!size || count>16/size) return false; uint64_t combined[16]{},at{};
    for (uint64_t i=0;i<count;++i) for (uint64_t j=0;j<size;++j) combined[at++]=out[i]|choices[j];
    count=at; for (uint64_t i=0;i<count;++i) out[i]=combined[i];
  }
  return true;
}
void refresh(const char* path,const char* saved,bool maximum,bool counted) {
  ac::projection before{}; for (auto arc:ac::base) before.add(arc); before.finish();
  auto refreshed=wr::fixed_expected(1); uint64_t worlds[16]{},count{};
  REQUIRE(role_worlds(before,0,worlds,count)); CHECK(count==2 && worlds[0]==worlds[1]);
  REQUIRE(role_worlds(refreshed,0,worlds,count)); CHECK(count==4);
  int64_t extreme{}; uint64_t optima{},shift{};
  for (uint64_t i=0;i<count;++i) {
    int64_t sum{}; shift+=uint64_t(__builtin_popcountll(worlds[i]));
    for (uint64_t j=0;j<count;++j) sum+=__builtin_popcountll(worlds[i]^worlds[j]);
    if (!i || (maximum ? sum>extreme : sum<extreme)) { extreme=sum; optima=1; } else optima+=sum==extreme;
  }
  CHECK(extreme==(maximum ? 6 : 2) && optima==(maximum ? 1u : 3u) && shift==36);
  memory_budget main{64*mib}; error err{};
  {
    larch3::workspace w{main,options(4)}; larch3::merger_handle merger{}; REQUIRE(open(w,path,merger,err));
    auto p=policy(maximum,counted); p.max_iterations=p.patience=1; p.radii.max_stages=2;
    p.radii.scoring.parsimony_coefficient=1; p.radii.refresh_whole=true; p.radii.refresh_seed=1979; p.radii.refresh_source_bytes=32*mib;
    // ID11 takes the original AAA DE genome (ticket0/2). Refresh ID12
    // takes the fresh Fitch baseline in both local (ticket1/2) and counted
    // (ticket2/3) modes, preserving the mature literal edge-weight oracle.
    CHECK(os::first_raw(11)%2==0 && os::first_raw(12)%2==1 && os::first_raw(12)%3==2);
    larch3::resident_merger_auto_rounds_report r{}; REQUIRE(w.collect_merger_auto_rounds(merger,11,1,p,r,err));
    factory(r,1,4,11,12,2,0,2,counted); rf_fields(r,0,0);
    const auto& next=r.last.last_refresh; const auto& original=r.initial.rows[0];
    CHECK(original.sampling.selected_mutations==5 && original.score==4 && original.sampling.selected_rf_sum==0);
    CHECK(r.last.refresh_completed==1 && r.last.completed_stages==2 && next.complete && !next.preparation.attempted && !next.weight_preparation.attempted &&
      next.rf_preparation.represented_trees==count && next.rf_preparation.shift_sum==int64_t(shift) &&
      next.rf_preparation.optimal_sum==extreme && next.rf_preparation.optimal_trees==(counted ? optima : 0));
    CHECK(next.rows[0].id==12 && next.rows[0].generation==1 && next.rows[0].sampling.selected_rf_sum==extreme &&
      next.rows[0].score==(maximum ? 3u : 4u) && r.observed_sampled_rf_sum!=next.rows[0].sampling.selected_rf_sum);
    CHECK(r.public_add_attempts==4 && r.baseline_added==2 && r.alternatives_added==2 && r.status.nodes==19 && r.status.edges==31);
    const auto expected=maximum ? weighted_refresh_test::complete() : wr::fixed_expected(2);
    CHECK(source_free(w,merger,saved,nullptr,&expected,err));
  }
  CHECK(!main.current());
}
void proper(const char* path,const char* saved,bool maximum,bool counted) {
  memory_budget main{64*mib}; error err{};
  {
    larch3::workspace w{main,options(1)}; larch3::merger_handle merger{}; REQUIRE(open(w,path,merger,err));
    auto p=policy(maximum,counted); p.max_iterations=p.patience=1; p.selection.switch_after=0;
    p.selection.min_leaves=p.selection.max_leaves=2; p.radii.max_stages=2; p.radii.refresh_whole=true;
    larch3::resident_merger_auto_rounds_report r{}; REQUIRE(w.collect_merger_auto_rounds(merger,0,1,p,r,err));
    const auto natural=maximum ? 8 : 4; factory(r,1,1,12,17,3,natural,maximum ? 1 : 2,counted); rf_fields(r,natural,natural);
    const auto& row=r.last.last.common.rows[0];
    CHECK(row.proper && row.extracted && row.selection.selected_leaves==2 && !r.last.refresh_attempts &&
      r.last.last.common.fragment_baselines_added==1 && r.public_add_attempts==1 && r.baseline_added==1 && !r.alternatives_added);
    CHECK(!r.initial.rows[0].score && r.initial.rows[0].sampling.selected_mutations==(maximum ? 0u : 3u));
    const auto expected=rf::enriched(); CHECK(source_free(w,merger,saved,&expected,nullptr,err));
  }
  CHECK(!main.current());
}
void stored_progress(const char* path,const char* saved,bool maximum,int64_t prior,int64_t expected_best,uint64_t expected_idle) {
  memory_budget main{64*mib}; error err{};
  {
    larch3::workspace w{main,options(1)}; larch3::merger_handle merger{}; REQUIRE(open(w,path,merger,err));
    larch3::automatic_run_options run{}; run.rounds=policy(maximum,true); run.rounds.max_iterations=1; run.rounds.patience=10; run.total_iterations=3;
    larch3::automatic_run_state state{}; larch3::resident_merger_auto_chunk_report r{};
    REQUIRE(w.collect_merger_auto_chunk(merger,0,1,run,state,r,err));
    // Restored history is a separate patience control, not an asserted
    // biological trajectory. LAST==BEST is valid for every signed prior.
    state.progress.observed_sampled_rf_sum=state.progress.best_sampled_rf_sum=prior;
    REQUIRE(w.collect_merger_auto_chunk(merger,0,1,run,state,r,err));
    CHECK(r.before.observed_sampled_rf_sum==prior && r.after.observed_sampled_rf_sum==(maximum ? 8 : 4) &&
      r.after.best_sampled_rf_sum==expected_best && r.after.idle_iterations==expected_idle && !r.after.failed);
    const auto expected=rf::enriched(); CHECK(source_free(w,merger,saved,&expected,nullptr,err));
  }
  CHECK(!main.current());
}
void resident(const char* path,const char* saved,bool maximum,bool counted) {
  memory_budget main{64*mib}; error err{};
  {
    larch3::workspace w{main,options(4)}; larch3::merger_handle merger{}; REQUIRE(open(w,path,merger,err));
    larch3::automatic_run_options run{}; run.rounds=policy(maximum,counted); run.rounds.patience=10; run.total_iterations=3;
    larch3::resident_merger_auto_chunk_report begun{},stepped{}; larch3::resident_merger_optimize_status_report status{};
    REQUIRE(w.begin_merger_automatic(merger,0,run,begun,err)); factory(begun.work.rounds,1,4,11,14,2,4,2,counted);
    REQUIRE(w.inspect_merger_automatic(merger,status,err));
    CHECK(status.initialized && status.state.count==1 && status.state.progress.next_iteration==1 && status.state.progress.observed_sampled_rf_sum==4);
    REQUIRE(w.step_merger_automatic(merger,2,stepped,err));
    CHECK(stepped.run_completed && stepped.count==1 && stepped.after.next_iteration==3 && stepped.after.observed_sampled_rf_sum==(maximum ? 8 : 4));
    REQUIRE(w.inspect_merger_automatic(merger,status,err)); CHECK(status.state.progress.terminal && !status.state.progress.failed &&
      status.state.progress.best_sampled_rf_sum==(maximum ? 8 : 4) && !status.stale);
    const auto expected=rf::enriched(); CHECK(source_free(w,merger,saved,&expected,nullptr,err));
  }
  CHECK(!main.current());
}
} // namespace
int main() {
  literal_objectives();
  char directory[]="/tmp/ogi-rf-optimizer-XXXXXX"; if (!mkdtemp(directory)) return 1;
  char paths[3][512]{},saved[512]{};
  for (unsigned i=0;i<3;++i) {
    snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);
    memory_budget memory{32*mib},writer{8*mib}; graph input{}; error err{};
    const bool ready=i==2 ? ac::ct::emit(input,{.memory=&memory},err) : rf::emit(i ? rf::enriched() : rf::two(),input,{.memory=&memory},err);
    if (!ready || !save_native(input,paths[i],writer,err)) return 1;
  }
  snprintf(saved,sizeof saved,"%s/owned.pb",directory);
  for (unsigned maximum=0;maximum<2;++maximum) for (unsigned counted=0;counted<2;++counted) {
    observations mono{},chunks{}; const uint64_t count=counted ? 4 : 2; const unsigned workers=counted ? 4 : 1;
    trajectory(paths[0],saved,maximum,counted,count,workers,false,mono);
    trajectory(paths[0],saved,maximum,counted,count,workers,true,chunks);
    CHECK(mono.iterations==chunks.iterations && mono.signature==chunks.signature && mono.last_selection==chunks.last_selection && mono.last_draws==chunks.last_draws);
    for (uint64_t i=0;i<mono.iterations;++i) CHECK(mono.sums[i]==chunks.sums[i] && mono.best[i]==chunks.best[i] && mono.idle[i]==chunks.idle[i]);
    proper(paths[1],saved,maximum,counted); refresh(paths[2],saved,maximum,counted); resident(paths[0],saved,maximum,counted);
  }
  stored_progress(paths[0],saved,false,8,4,0);
  stored_progress(paths[0],saved,false,-12,-12,1);
  stored_progress(paths[0],saved,true,-__INT64_MAX__-1,8,0);
  for (const auto* path:paths) CHECK(!unlink(path)); CHECK(!rmdir(directory)); return failures ? 1 : 0;
}
