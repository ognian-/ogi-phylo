#include "scored_spr_fixture.hpp"
#include <ogi_phylo/anchored_retained.hpp>
#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/sampling_view.hpp>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value,int line){if(!value){printf("Anchored retained assertion failed at %d\n",line);++failures;}}
#define CHECK(value) check(bool(value),__LINE__)
struct slot {
  memory_budget seed_memory{uint64_t{16}<<20},working_memory{uint64_t{16}<<20},score_memory{uint64_t{16}<<20};
  graph seed{},projection{},output{};working_tree working{};retained_spr_trial trials[8]{};
};
anchored_retained_job job(slot& s,const anchor_handle& h,uint64_t id,storage_backend pool,
                          genome_mode genomes,anchored_working_initialization init,working_fitch_leaf_access access) {
  return {.id=id,.anchor=&h,.initialization=init,.seed=&s.seed,.working=&s.working,.projection=&s.projection,.output=&s.output,
    .seed_options={.memory=&s.seed_memory,.storage=pool,.genomes=genomes,.force_hash_collisions=true},
    .working_options={.memory=&s.working_memory,.storage=pool,.genomes=genomes,.force_hash_collisions=true},
    .score_options={.memory=&s.score_memory,.storage=pool,.genomes=genomes,.force_hash_collisions=true},
    .algorithm={.tile_sites=3},.leaf_access=access,.trials=s.trials,.trial_capacity=8};
}
retained_spr_trial expected[4][8]{};uint64_t expected_score[4]{},expected_ua[4]{},expected_signature{};
uint64_t total_improvements{};
bool equal_trial(const retained_spr_trial& a,const retained_spr_trial& b) {
#define SAME(name) if(a.name!=b.name)return false
  SAME(state_before);SAME(state_after);SAME(attempts);SAME(invalid_proposals);SAME(incumbent_score);SAME(incumbent_ua_score);
  SAME(candidate_score);SAME(candidate_ua_score);SAME(accepted);SAME(node_slots);SAME(edge_slots);
  SAME(candidate_nodes);SAME(candidate_edges);SAME(retained_nodes);SAME(retained_edges);
#undef SAME
  const auto& x=a.move;const auto& y=b.move;
  if(x.src!=y.src||x.dst!=y.dst||x.old_parent!=y.old_parent||x.old_destination_parent!=y.old_destination_parent||
      x.new_parent!=y.new_parent||x.bridge_child!=y.bridge_child||x.suppressed!=y.suppressed||
      x.removed_count!=y.removed_count||x.new_count!=y.new_count)return false;
  for(unsigned i=0;i<4;++i)if(x.removed_edges[i]!=y.removed_edges[i]||x.new_edges[i]!=y.new_edges[i])return false;
  return true;
}
void identity(storage_backend pool,genome_mode genomes,anchored_working_initialization init,
              working_fitch_leaf_access access,uint32_t workers,bool reference) {
  memory_budget source_memory{uint64_t{32}<<20},atlas_memory{uint64_t{16}<<20},controller{uint64_t{16}<<20},
    merge_memory{uint64_t{32}<<20},output_memory{uint64_t{16}<<20};
  {
    graph source{};error err{};CHECK(scored_spr_test::scored_fixture(source,{.memory=&source_memory},err));
    fitch_test::frozen saved{source};anchored_source atlas{};
    CHECK(atlas.initialize(source,17,{.memory=&atlas_memory},err));
    merge_dag merger{};CHECK(merger.initialize({.memory=&merge_memory,.storage=pool,.genomes=genomes},err)&&merger.bind_source(atlas,err));
    anchor_handle handles[4]{};slot slots[4]{};anchored_retained_job jobs[4]{};
    for(size_t i=0;i<4;++i){CHECK(merger.prepare_anchor(1,handles[i],err));jobs[i]=job(slots[i],handles[i],12+i,pool,genomes,init,access);}
    sampling_executor executor{};CHECK(executor.initialize(4,{.memory=&controller,.workers=workers,
      .aggregate_owned_bytes=uint64_t{512}<<20},err));const auto roots=controller.current(),allocations=controller.allocation_count();
    sampling_spr_batch_metrics batch{};CHECK(executor.run_anchored_retained(jobs,4,batch,err));
    CHECK(batch.started&&batch.submitted==4&&batch.succeeded==4&&!batch.failed&&!batch.cancelled&&batch.workers_used==workers);
    CHECK(controller.current()==roots&&controller.allocation_count()==allocations&&saved.unchanged(source));
    for(size_t i=0;i<4;++i) {
      const auto& j=jobs[i];const auto& s=slots[i];const auto& r=j.search;total_improvements+=r.accepted;
      CHECK(j.status==sampling_job_status::succeeded&&r.status==sampling_job_status::succeeded&&r.completed_trials==8&&r.query_count==9);
      CHECK(j.initialization==init&&r.leaf_access==access&&!s.working.trial_pending()&&s.working.validate(err));
      CHECK(j.original_score==2&&r.initial.score==2&&r.final_score<=2&&j.publication.score==r.final_score);
      CHECK(j.publication.ua_score==r.final_ua_score&&j.publication.mode==working_fitch_mode::compact_snapshot);
      CHECK(j.extraction_ns+j.initialization_ns+j.original_score_ns+j.trajectory_ns+j.publication_ns<=j.total_ns);
      CHECK(j.publication.reassignment.dp_passes==2&&j.publication.validation.score==r.final_score&&
        j.publication.compact.nodes==s.working.live_node_count()&&j.publication.compact.edges==s.working.live_edge_count());
      CHECK(s.working.verify_snapshot(s.projection,err));
      auto output_options=j.score_options;output_options.root_boundary={&s.output.genome_storage,s.output.nodes[s.output.root].genome};
      CHECK(validate_semantics(s.output,output_options,err));
      if(init==anchored_working_initialization::borrowed) {
        CHECK(!s.seed.memory&&!s.seed_memory.current()&&!s.seed_memory.allocation_count()&&!j.extraction.payload_copied_bytes);
        CHECK(s.working.source()==&source&&s.working.anchor_provenance());
        auto& ua=const_cast<spr_node&>(s.working.node_at(s.working.root()));
        const auto provenance=ua.source_node;ua.source_node=source.root;
        CHECK(!s.working.validate(err));ua.source_node=provenance;err={};CHECK(s.working.validate(err));
      } else CHECK(s.seed.finalized&&s.working.source()==&s.seed&&!s.working.anchor_provenance()&&j.extraction.nodes==8);
      for(unsigned t=0;t<8;++t) {
        if(reference)expected[i][t]=r.trials[t];else CHECK(equal_trial(r.trials[t],expected[i][t]));
        CHECK(r.trials[t].query.direct.dp_passes==1&&!r.trials[t].query.copy_delta);
      }
      if(reference){expected_score[i]=r.final_score;expected_ua[i]=r.final_ua_score;}
      else CHECK(r.final_score==expected_score[i]&&r.final_ua_score==expected_ua[i]);
      CHECK(merger.add_anchored(handles[i],s.output,err));
    }
    graph out{};load_options oo{.memory=&output_memory,.storage=pool,.genomes=genomes};
    CHECK(merger.metrics.graphs_added==5&&merger.snapshot(out,oo,err)&&validate_semantics(out,oo,err));
    sampling_consumer_metrics consumed{};CHECK(consume_graph(out,consumed,err));
    if(reference)expected_signature=consumed.signature;else CHECK(consumed.signature==expected_signature);
  }
  CHECK(!source_memory.current()&&!atlas_memory.current()&&!controller.current()&&!merge_memory.current()&&!output_memory.current());
}
void preflight_and_failure() {
  memory_budget source_memory{uint64_t{32}<<20},atlas_memory{uint64_t{16}<<20};graph source{};error err{};
  CHECK(scored_spr_test::scored_fixture(source,{.memory=&source_memory},err));fitch_test::frozen saved{source};
  anchored_source atlas{};CHECK(atlas.initialize(source,1,{.memory=&atlas_memory},err));anchor_handle anchor{};
  CHECK(atlas.prepare_anchor(1,anchor,err));
  for(unsigned which=0;which<13;++which) {
    memory_budget controller{uint64_t{16}<<20};slot slots[2]{};
    anchored_retained_job jobs[]{job(slots[0],anchor,12,storage_backend::chain,genome_mode::shared,
      anchored_working_initialization::borrowed,working_fitch_leaf_access::stream),
      job(slots[1],anchor,13,storage_backend::chain,genome_mode::shared,
      anchored_working_initialization::borrowed,working_fitch_leaf_access::stream)};
    anchor_handle empty{};sampling_batch_options bo{.memory=&controller,.workers=4,.aggregate_owned_bytes=uint64_t{256}<<20};
    if(which==0)jobs[0].seed_options.memory=jobs[0].working_options.memory;
    if(which==1)jobs[0].seed=jobs[0].projection;
    if(which==2)jobs[1].id=jobs[0].id;
    if(which==3)jobs[1].trials=jobs[0].trials;
    if(which==4)jobs[0].initialization=static_cast<anchored_working_initialization>(99);
    if(which==5)jobs[0].score_options.root_boundary={&source.genome_storage,source.nodes[5].genome};
    if(which==6)jobs[0].anchor=&empty;
    if(which==7)bo.aggregate_owned_bytes=uint64_t{16}<<20;
    if(which==8)jobs[0].working_options.max_nodes=2;
    if(which==9)jobs[0].score_options.memory=&source_memory;
    if(which==10)jobs[0].trial_capacity=__SIZE_MAX__;
    if(which==11)jobs[0].anchor=reinterpret_cast<const anchor_handle*>(jobs);
    if(which==12)jobs[0].leaf_access=static_cast<working_fitch_leaf_access>(99);
    jobs[0].original_score=777;const auto before=jobs[0];sampling_executor executor{};
    CHECK(executor.initialize(2,bo,err));sampling_spr_batch_metrics batch{};
    CHECK(!executor.run_anchored_retained(jobs,2,batch,err)&&!batch.started&&!batch.submitted);
    CHECK(jobs[0].original_score==777&&jobs[0].status==before.status&&!slots[0].working.memory()&&!slots[1].working.memory());
    CHECK(saved.unchanged(source));
  }
  // A private scoring cap failure retains successful siblings and reusable
  // executor roots; pre-requested cancellation initializes no private owners.
  for(bool cancel:fitch_test::booleans) {
    memory_budget controller{uint64_t{16}<<20};slot slots[2]{};ogi::stop_source stop{};
    if(cancel)CHECK(stop.request_stop());
    auto a=job(slots[0],anchor,18,storage_backend::chain,genome_mode::shared,
      anchored_working_initialization::borrowed,working_fitch_leaf_access::stream);
    auto b=job(slots[1],anchor,17,storage_backend::chain,genome_mode::shared,
      anchored_working_initialization::borrowed,working_fitch_leaf_access::stream);
    if(!cancel)a.algorithm.max_node_site_work=0;
    anchored_retained_job jobs[]{a,b};sampling_executor executor{};
    CHECK(executor.initialize(2,{.memory=&controller,.workers=4,.aggregate_owned_bytes=uint64_t{256}<<20,
      .cancellation=stop.get_token()},err));const auto roots=controller.current();sampling_spr_batch_metrics batch{};
    CHECK(!executor.run_anchored_retained(jobs,2,batch,err)&&batch.started&&controller.current()==roots);
    if(cancel)CHECK(batch.cancelled==2&&!slots[0].working.usable()&&!slots[1].working.usable());
    else CHECK(batch.failed==1&&batch.succeeded==1&&jobs[1].output->finalized&&!jobs[0].working->trial_pending()&&
      err.code==jobs[0].problem.code);
    CHECK(saved.unchanged(source));
  }
}
}
int main() {
  bool first=true;
  constexpr anchored_working_initialization initializations[]{anchored_working_initialization::borrowed,anchored_working_initialization::owned};
  constexpr working_fitch_leaf_access accesses[]{working_fitch_leaf_access::point,working_fitch_leaf_access::stream};
  constexpr uint32_t workers_list[]{1,4};
  for(auto pool:fitch_test::pools)for(auto genomes:fitch_test::modes)
    for(auto init:initializations)
      for(auto access:accesses)for(uint32_t workers:workers_list) {
        identity(pool,genomes,init,access,workers,first);first=false;
      }
  CHECK(total_improvements>0);preflight_and_failure();return failures?1:0;
}
