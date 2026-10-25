#include "optimizer_source_fixture.hpp"
#include "optimizer_sampling_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <stdio.h>
#include <stdlib.h>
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
  if (!value) { fprintf(stderr,"weight domain assertion at %d\n",line); ++failures; }
}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)

fc::model source(bool enriched=false) {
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
struct inventory { larch3::object_handle held[16]{}; };
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& merger,
          inventory& held,error& err) {
  larch3::object_handle input{}; larch3::resident_merger_begin_report begin{};
  if (!w.load("input",path,input,err) || !w.begin_merger("builder",input,merger,begin,err) || !w.drop_graph(input,err)) return false;
  for (unsigned i=0;i<16;++i) {
    char name[24]{}; snprintf(name,sizeof name,"held%u",i);
    if (!w.load(name,path,held.held[i],err)) return false;
  }
  return w.object_count()==16;
}
const graph* owned(larch3::workspace& w,larch3::merger_handle merger,
                   const inventory& held,error& err) {
  for (auto input:held.held) if (!w.drop_graph(input,err)) return nullptr;
  larch3::object_handle output{}; larch3::resident_merger_prepared_publish_report published{};
  larch3::resident_merger_retire_report retired{};
  if (!w.publish_merger_prepared("owned",merger,output,published,err) || !w.retire_merger(merger,retired,err)) return nullptr;
  return w.graph_view(output,err);
}
bool unchanged(const fitch_test::frozen& before,const graph& source) {
  bool same=before.count==fitch_test::frozen::size(source);
  if (same) before.transfer(source,nullptr,same);
  return same && before.live==source.memory->current() && !memcmp(&before.metrics,&source.metrics,sizeof before.metrics) &&
    !memcmp(&before.genomes,&source.genome_storage.metrics(),sizeof before.genomes);
}
larch3::automatic_round_options policy(bool counted=false) {
  larch3::automatic_round_options p{};
  p.sampling_domain=tree_sampling_domain::minimum_edge_weight;
  p.sampling_policy=counted ? minimum_sampling_policy::full_minimum_trees : minimum_sampling_policy::local_edges;
  p.sample_seed=1979; p.source_bytes=p.initial_tree_bytes=32*mib;
  p.max_iterations=p.patience=4;
  p.selection={.switch_after=100,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=2,.pair_cap=64};
  p.radii.max_stages=1; p.radii.scoring.parsimony_coefficient=0;
  p.radii.scoring.novelty_coefficient=0; p.radii.scoring.query_bytes=0;
  return p;
}
struct observations {
  uint64_t count{},records[4]{},last_signature{},last_draws{},output_signature{};
  double weights[4]{};
};

void ordinary(const char* path,storage_backend storage,uint32_t workers,bool counted,
              bool chunked,observations& result,uint64_t patience=4) {
  memory_budget main{64*mib},scratch{16*mib}; error err{};
  auto options=larch3_test::options(storage,workers); options.aggregate_bytes=2048*mib;
  {
    larch3::workspace w{main,options}; larch3::merger_handle merger{}; inventory held{};
    REQUIRE(open(w,path,merger,held,err));
    const auto* original=w.graph_view(held.held[0],err); REQUIRE(original);
    fitch_test::frozen frozen{*original}; const auto current=main.current(),reservation=w.reserved_bytes();
    auto p=policy(counted); p.patience=patience;
    larch3::automatic_run_options operation{}; operation.rounds=p; operation.total_iterations=4; operation.drift.enabled=false;
    larch3::automatic_run_state state{}; uint64_t done{};
    do {
      larch3::resident_merger_auto_rounds_report monolithic{};
      larch3::resident_merger_auto_chunk_report chunk{};
      if (chunked) {
        operation.rounds.max_iterations=done ? 3 : 1;
        REQUIRE(w.collect_merger_auto_chunk(merger,0,1,operation,state,chunk,err));
      } else REQUIRE(w.collect_merger_auto_rounds(merger,0,1,p,monolithic,err));
      const auto& r=chunked ? chunk.work.rounds : monolithic;
      CHECK(r.completed && r.objective_observed && !r.observed_pre_iteration_objective && !r.best_observed_objective);
      CHECK(r.observed_sampled_edge_weight==-.5 && r.best_sampled_edge_weight==-.5);
      for (uint64_t i=0;i<r.completed_iterations;++i) {
        const auto global=done+i; const auto& t=r.iterations[i];
        const auto raw=global ? (os::first_raw(global)%2 ? 3u : 0u) : 3u;
        CHECK(t.iteration==global && t.start==global && t.completed && t.objective_observed);
        CHECK(t.observed_sampled_edge_weight==-.5 && t.best_sampled_edge_weight==-.5 && t.idle_iterations==global);
        CHECK(!t.observed_pre_iteration_objective && !t.best_observed_objective && t.initial_sampled_mutations[0]==raw && !t.initial_score[0] && !t.initial_ua_score[0]);
        CHECK(t.initial_minimum_trees==(counted ? (global ? 2u : 1u) : 0u));
        result.records[global]=raw; result.weights[global]=t.observed_sampled_edge_weight;
      }
      done+=r.completed_iterations;
      const auto& initial=r.initial; const auto& prepared=initial.weight_preparation;
      CHECK(!initial.preparation.attempted && prepared.prepared && prepared.minimum_weight==-.5);
      CHECK(prepared.minimum_trees==(counted ? (done>1 ? 2u : 1u) : 0u));
      CHECK(initial.snapshot.nodes==(done>1 ? 12u : 11u) && initial.snapshot.edges==(done>1 ? 17u : 14u));
      CHECK(initial.rows[0].id==done-1 && initial.rows[0].sampling.selected_edge_weight==-.5);
      CHECK(initial.rows[0].sampling.rng_draws==uint64_t(done>1));
      // Sampling preserves the executor's configured-width observation; the
      // submitted/succeeded counters describe this COUNT1 batch's actual work.
      CHECK(initial.sampling.workers_used==workers && initial.sampling.submitted==1 && initial.sampling.succeeded==1);
      CHECK(r.merge.graphs_added==1+done && r.merge.source_nodes==11+8*done && r.merge.source_edges==14+7*done);
      CHECK(r.status.nodes==12 && r.status.edges==17 && r.merge.duplicate_nodes==11+8*done-(1+done)-11 && r.merge.duplicate_edges==14+7*done-17);
      CHECK(!r.initial_source.current_bytes && !r.initial_trees[0].current_bytes && !r.last.last.common.controller.current_bytes &&
        !r.last.last.common.working[0].current_bytes && w.object_count()==16 && w.reserved_bytes()==reservation && main.current()==current && unchanged(frozen,*original));
      result.last_signature=initial.rows[0].sampling.selection_signature; result.last_draws=initial.rows[0].sampling.rng_draws;
      if (chunked) CHECK(chunk.after.next_iteration==done && chunk.after.objective_observed && chunk.after.observed_sampled_edge_weight==-.5 &&
        chunk.after.best_sampled_edge_weight==-.5 && !chunk.after.best_observed_objective && chunk.after.idle_iterations==done-1 && !chunk.after.failed);
      if (r.patience_triggered || done==4) {
        CHECK(r.patience_triggered==(patience==1) && done==(patience==1 ? 2u : 4u));
        if (chunked) CHECK(chunk.run_completed && chunk.after.terminal && chunk.after.patience_triggered==(patience==1));
        break;
      }
      REQUIRE(chunked);
    } while (done<4);
    result.count=done; state={}; const auto* output=owned(w,merger,held,err); REQUIRE(output);
    CHECK(wr::science(*output,source(true),scratch,err));
    sampling_consumer_metrics consumed{}; REQUIRE(consume_graph(*output,consumed,err)); result.output_signature=consumed.signature;
  }
  CHECK(!main.current() && !scratch.current());
}

bool near_choice(uint64_t id,minimum_test::tree& out,double& weight) {
  const auto model=near_source(); out={}; weight=0;
  constexpr uint64_t prime=0x100000001b3ULL,step=0x9e3779b97f4a7c15ULL;
  uint64_t state=1979^minimum_test::mix(id+step);
  out.nodes[out.node_count++]=0; out.signature=0xcbf29ce484222325ULL*prime;
  for (uint64_t head=0;head<out.node_count;++head) {
    for (unsigned clade=0;clade<4;++clade) {
      uint64_t candidates[4]{},count{},examined{};
      for (uint64_t e=0;e<model.edges;++e) if (model.arcs[e].parent==out.nodes[head] && model.arcs[e].clade==clade) {
        ++examined; if (e!=16) candidates[count++]=e; // 3d is outside the local tie.
      }
      if (!count) continue;
      ++out.clades; out.examined+=examined; uint64_t ticket{};
      if (count>1) { ++out.choice_groups; ticket=uniform_minimum_test::draw(state,count,out.draws); }
      const auto edge=candidates[ticket]; out.edges[out.edge_count++]=edge;
      out.nodes[out.node_count++]=model.arcs[edge].child;
      weight+=double(model.arcs[edge].weight); out.signature=(out.signature^edge)*prime;
    }
  }
  return out.node_count==6 || out.node_count==8;
}

void nested_tolerance(const char* path) {
  memory_budget main{64*mib},scratch{16*mib}; error err{};
  auto options=larch3_test::options(storage_backend::chain,1); options.aggregate_bytes=2048*mib;
  {
    larch3::workspace w{main,options}; larch3::merger_handle merger{}; inventory held{};
    REQUIRE(open(w,path,merger,held,err)); auto p=policy(); p.patience=2;
    larch3::resident_merger_auto_rounds_report r{};
    REQUIRE(w.collect_merger_auto_rounds(merger,18,1,p,r,err));
    const double d=double(1e-10f); CHECK(2*d>2e-10);
    constexpr unsigned multiples[]{2,0,1,2}; uint64_t nodes=13,edges=22;
    CHECK(r.completed && r.completed_iterations==4 && r.patience_triggered && r.best_sampled_edge_weight==0);
    CHECK(!r.observed_pre_iteration_objective && !r.best_observed_objective);
    for (unsigned i=0;i<4;++i) {
      minimum_test::tree expected{}; double weight{}; REQUIRE(near_choice(18+i,expected,weight));
      CHECK(weight==multiples[i]*d); nodes+=expected.node_count; edges+=expected.edge_count;
      const auto& trace=r.iterations[i];
      CHECK(trace.start==18+i && trace.observed_sampled_edge_weight==weight && trace.best_sampled_edge_weight==(i ? 0 : 2*d));
      CHECK(trace.idle_iterations==(i<2 ? 0u : i-1) && !trace.initial_sampled_mutations[0] && !trace.initial_score[0]);
    }
    minimum_test::tree last{}; double weight{}; REQUIRE(near_choice(21,last,weight));
    CHECK(r.initial.weight_preparation.minimum_weight==0 && !r.initial.preparation.attempted);
    CHECK(r.initial.rows[0].sampling.selected_edge_weight==2*d && minimum_test::observations(r.initial.rows[0].sampling,last));
    CHECK(r.merge.graphs_added==5 && r.merge.source_nodes==nodes && r.merge.source_edges==edges && r.status.nodes==13 && r.status.edges==22);
    const auto* output=owned(w,merger,held,err); REQUIRE(output);
    CHECK(wr::science(*output,near_source(),scratch,err));
  }
  CHECK(!main.current() && !scratch.current());
}

void proper(const char* path) {
  memory_budget main{64*mib},scratch{16*mib}; error err{};
  auto options=larch3_test::options(storage_backend::chain,1); options.aggregate_bytes=2048*mib;
  {
    larch3::workspace w{main,options}; larch3::merger_handle merger{}; inventory held{};
    REQUIRE(open(w,path,merger,held,err)); auto p=policy(true); p.max_iterations=p.patience=1;
    p.selection.switch_after=0; p.selection.min_leaves=p.selection.max_leaves=2; p.selection.selection_seed=1;
    p.radii.refresh_whole=true; p.radii.max_stages=2; p.radii.refresh_source_bytes=32*mib;
    larch3::resident_merger_auto_rounds_report r{}; REQUIRE(w.collect_merger_auto_rounds(merger,0,1,p,r,err));
    const auto& common=r.last.last.common; const auto& row=common.rows[0];
    CHECK(r.completed && r.observed_sampled_edge_weight==-.5 && r.best_sampled_edge_weight==-.5);
    CHECK(r.initial.rows[0].sampling.selected_edge_weight==-.5 && r.initial.rows[0].sampling.selected_mutations==3 && !r.initial.rows[0].score);
    // The selected AC fragment carries weights -3.5+11+0 = 7.5. It is not
    // the original whole-sample patience observation (-0.5).
    CHECK(row.proper && row.extracted && row.selection.selected_node==2 && row.selection.selected_leaves==2 && !row.boundary_entries);
    CHECK(!r.last.refresh_attempts && common.fragment_baselines_added==1 && common.merge.fragment_context_attachments==1);
    CHECK(r.public_add_attempts==1 && r.baseline_added==1 && !r.alternatives_added);
    const auto* output=owned(w,merger,held,err); REQUIRE(output);
    CHECK(wr::science(*output,source(true),scratch,err));
  }
  CHECK(!main.current() && !scratch.current());
}

void refresh(const char* path) {
  namespace ac=all_collect_test;
  memory_budget main{64*mib},scratch{16*mib}; error err{};
  auto options=larch3_test::options(storage_backend::cdra,4); options.aggregate_bytes=2048*mib;
  {
    larch3::workspace w{main,options}; larch3::merger_handle merger{}; inventory held{};
    REQUIRE(open(w,path,merger,held,err)); auto p=policy(true); p.max_iterations=p.patience=1;
    p.radii.scoring.parsimony_coefficient=1; p.radii.max_stages=2; p.radii.refresh_whole=true;
    p.radii.refresh_seed=1979; p.radii.refresh_source_bytes=32*mib;
    larch3::resident_merger_auto_rounds_report r{}; REQUIRE(w.collect_merger_auto_rounds(merger,12,1,p,r,err));
    const auto& ladder=r.last; const auto& refreshed=ladder.last_refresh; const auto& row=refreshed.rows[0];
    CHECK(r.completed && r.observed_sampled_edge_weight==44 && r.best_sampled_edge_weight==44 && !r.initial.preparation.attempted);
    CHECK(r.initial.weight_preparation.minimum_weight==44 && r.initial.weight_preparation.minimum_trees==1);
    CHECK(r.initial.rows[0].sampling.selected_edge_weight==44 && r.initial.rows[0].sampling.selected_mutations==5 && r.initial.rows[0].score==4);
    CHECK(ladder.refresh_completed==1 && ladder.source_generation[0]==1 && ladder.completed_stages==2);
    CHECK(refreshed.complete && !refreshed.preparation.attempted && refreshed.weight_preparation.minimum_weight==30 && refreshed.weight_preparation.minimum_trees==1);
    CHECK(row.id==13 && row.generation==1 && row.sampling.selected_edge_weight==30 && row.sampling.selected_mutations==3 && row.score==3);
    CHECK(ladder.stages[0].selected==1 && ladder.stages[1].selected==1 && r.public_add_attempts==4 && r.baseline_added==2 && r.alternatives_added==2);
    CHECK(r.merge.graphs_added==5 && r.merge.source_nodes==51 && r.merge.source_edges==48 && r.status.nodes==19 && r.status.edges==31);
    CHECK(!r.initial_source.current_bytes && !ladder.refresh_source.current_bytes && !ladder.last.common.controller.current_bytes && !ladder.last.common.working[0].current_bytes);
    const auto* output=owned(w,merger,held,err); REQUIRE(output);
    CHECK(ac::science(*output,weighted_refresh_test::complete()) && validate_semantics(*output,{.memory=&scratch},err) && validate_semantics_dense(*output,{.memory=&scratch},err));
  }
  CHECK(!main.current() && !scratch.current());
}
} // namespace

int main() {
  char directory[]="/tmp/ogi-weight-domain-XXXXXX";
  if (!mkdtemp(directory)) return 1;
  char paths[3][512]{};
  for (unsigned i=0;i<3;++i) {
    snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);
    memory_budget memory{32*mib},writer{8*mib}; graph graph{}; error err{};
    const bool emitted=i==2 ? all_collect_test::ct::emit(graph,{.memory=&memory},err)
      : fc::emit(i ? near_source() : source(),graph,{.memory=&memory},err);
    if (!emitted || !save_native(graph,paths[i],writer,err)) return 1;
  }
  observations local_monolithic{},local_chunks{},counted_monolithic{},counted_chunks{},negative{};
  ordinary(paths[0],storage_backend::chain,1,false,false,local_monolithic);
  ordinary(paths[0],storage_backend::chain,1,false,true,local_chunks);
  ordinary(paths[0],storage_backend::cdra,4,true,false,counted_monolithic);
  ordinary(paths[0],storage_backend::cdra,4,true,true,counted_chunks);
  ordinary(paths[0],storage_backend::chain,1,true,true,negative,1);
  CHECK(local_monolithic.count==4 && local_chunks.count==4 && counted_monolithic.count==4 && counted_chunks.count==4 && negative.count==2);
  for (unsigned i=0;i<4;++i) CHECK(local_monolithic.records[i]==local_chunks.records[i] && counted_monolithic.records[i]==counted_chunks.records[i] &&
    local_monolithic.weights[i]==local_chunks.weights[i] && counted_monolithic.weights[i]==counted_chunks.weights[i]);
  CHECK(local_monolithic.last_signature==local_chunks.last_signature && counted_monolithic.last_signature==counted_chunks.last_signature &&
    local_monolithic.output_signature==local_chunks.output_signature && counted_monolithic.output_signature==counted_chunks.output_signature);
  CHECK(local_monolithic.output_signature==counted_monolithic.output_signature && local_monolithic.last_draws==counted_monolithic.last_draws);
  nested_tolerance(paths[1]); proper(paths[0]); refresh(paths[2]);
  for (const auto* path:paths) CHECK(!unlink(path)); CHECK(!rmdir(directory));
  return failures ? 1 : 0;
}
