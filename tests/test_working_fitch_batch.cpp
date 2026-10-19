#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value,int line){if(!value){printf("working Fitch batch assertion failed at %d\n",line);++failures;}}
#define CHECK(value) check(bool(value),__LINE__)
bool fixture(graph& g,memory_budget& memory,error& err) {
  load_options options{.memory=&memory};
  if(!g.initialize({.nodes=5,.edges=4,.mutations=4,.alleles=4,.strings=7,.samples=3},options,err))return false;
  for(uint64_t i=0;i<7;++i)g.strings[i]=uint8_t("ACGTabc"[i]);g.reference_sequence={0,4};
  for(uint64_t i=0;i<5;++i){g.nodes[i].source_id=int64_t(900+13*i);
    if(i>=2){g.samples[i-2]={i+2,1};g.nodes[i].samples_begin=i-2;g.nodes[i].sample_count=1;
      g.nodes[i].compat_sample_present=true;g.nodes[i].compat_sample={i+2,1};}}
  for(uint64_t e=0;e<4;++e){
    g.edges[e]={.source_id=int64_t(700+e),.parent=e?uint64_t{1}:uint64_t{0},.child=e+1,.clade=e?e-1:0,
      .mutation_begin=e,.mutation_count=1,.weight=float(e+1)};
    g.mutations[e]={.position=int32_t(e+1),.parent=int32_t(e),.alleles_begin=e,.allele_count=1};g.alleles[e]=int32_t((e+1)%4);}
  return finalize_graph(g,options,err);
}
struct private_slot {
  memory_budget working_memory{uint64_t{16}<<20},score_memory{uint64_t{16}<<20};
  sampled_tree_view view{};working_tree working{};graph projection{},output{};spr_result moves[4]{};
};
void reset_controls(private_slot& s) {
  s.output.~graph();::new(static_cast<void*>(&s.output))graph{};
  s.projection.~graph();::new(static_cast<void*>(&s.projection))graph{};CHECK(!s.score_memory.current());
}
uint64_t expected_score[4]{},expected_ua[4]{},expected_rng[4]{};
void identity(storage_backend pool,genome_mode genomes,working_fitch_mode mode,uint32_t workers,bool reference=false,
              working_fitch_leaf_access leaf_access=working_fitch_leaf_access::point) {
  memory_budget source_memory{uint64_t{16}<<20},controller{uint64_t{16}<<20};
  {
    graph source{};error err{};CHECK(fixture(source,source_memory,err));tree_sampler sampler{};
    CHECK(sampler.initialize(source,{.memory=&source_memory},err));
    const auto source_live=source_memory.current(),source_alloc=source_memory.allocation_count(),source_copy=source_memory.tracked_copy_bytes();
    private_slot slots[4]{};sampling_job samples[4]{};spr_merge_job variants[4]{};working_fitch_job scores[4]{};
    for(const auto& s:slots)CHECK(!s.working.live_node_count()&&!s.working.live_edge_count());
    sampling_batch_options options{.memory=&controller,.workers=workers,.aggregate_owned_bytes=uint64_t{256}<<20};
    sampling_executor executor{};CHECK(executor.initialize(4,options,err));
    const auto roots=controller.current(),root_alloc=controller.allocation_count();const auto geometry=executor.metrics();
    for(size_t i=0;i<4;++i){auto& s=slots[i];samples[i]={.id=12+i,
      .options={.memory=&s.working_memory,.storage=pool,.genomes=genomes},.view=&s.view,.mode=sampling_output_mode::source_view,.consume=true};
      variants[i]={.sample=samples+i,.working=&s.working,.moves=s.moves,.move_capacity=4};}
    sampling_batch_metrics sampling{};sampling_spr_batch_metrics prepared{},batch{};spr_merge_options operation{};
    CHECK(executor.run(sampler,1979,samples,4,sampling,err));CHECK(executor.run_spr_merge(sampler,operation,variants,4,prepared,err));
    uint64_t working_live[4]{},working_alloc[4]{},working_copy[4]{};
    for(size_t i=0;i<4;++i){working_live[i]=slots[i].working_memory.current();working_alloc[i]=slots[i].working_memory.allocation_count();working_copy[i]=slots[i].working_memory.tracked_copy_bytes();}
    for(unsigned repetition=0;repetition<2;++repetition) {
      for(size_t i=0;i<4;++i){auto& s=slots[i];scores[i]={.id=12+i,.input=&s.working,.memory=&s.score_memory,
        .options={.memory=&s.score_memory,.storage=pool,.genomes=genomes},.algorithm={.tile_sites=3},.mode=mode,.leaf_access=leaf_access,
        .projection=mode==working_fitch_mode::snapshot?&s.projection:nullptr,.output=mode==working_fitch_mode::snapshot?&s.output:nullptr};}
      // Public diagnostics are caller-resettable observations, not topology
      // admission authority. Even bogus-high counts cannot reject valid caps.
      for(auto& s:slots){s.working.metrics.live_nodes=__UINT64_MAX__;s.working.metrics.live_edges=__UINT64_MAX__;}
      CHECK(executor.run_working_fitch(scores,4,batch,err));CHECK(batch.started&&batch.succeeded==4&&!batch.failed&&!batch.cancelled&&batch.workers_used==workers);
      for(auto& s:slots){s.working.metrics.live_nodes=s.working.live_node_count();s.working.metrics.live_edges=s.working.live_edge_count();}
      for(size_t i=0;i<4;++i) {
        const auto& j=scores[i];auto& s=slots[i];CHECK(j.status==sampling_job_status::succeeded&&j.total_ns&&j.leaf_access==leaf_access);
        CHECK(j.snapshot_ns+j.verification_ns+j.initialize_ns+j.score_ns<=j.total_ns);
        CHECK(s.working.usable()&&s.working.source()==&source&&variants[i].completed_moves==4);
        if(reference&&!repetition){expected_score[i]=j.score;expected_ua[i]=j.ua_score;expected_rng[i]=variants[i].final_rng_state;}
        else CHECK(j.score==expected_score[i]&&j.ua_score==expected_ua[i]&&variants[i].final_rng_state==expected_rng[i]);
        if(mode==working_fitch_mode::direct) {
          CHECK(j.direct.nodes==s.working.metrics.live_nodes&&j.direct.edges==s.working.metrics.live_edges&&j.direct.leaves==3&&j.direct.dp_passes==1);
          CHECK(j.direct.leaf_lookups==j.direct.leaves*j.direct.active_sites);
          CHECK(j.direct.leaf_projection_ns+j.direct.internal_dp_ns<=j.direct.score_ns);
          if(leaf_access==working_fitch_leaf_access::stream) {
            uint64_t entries{};for(uint64_t n=0;n<s.working.node_slots();++n) {
              const auto& node=s.working.node_at(n);if(node.active&&node.kind==node_kind::leaf)entries+=node.genome.count;
            }
            CHECK(!j.direct.leaf_point_lookups&&j.direct.leaf_cursor_initializations==j.direct.leaves);
            CHECK(j.direct.leaf_cursor_entries==entries&&j.direct.leaf_cursor_advances==entries+j.direct.leaves);
            CHECK(j.direct.leaf_cursor_capacity>=j.direct.leaves&&j.direct.leaf_cursor_record_bytes);
            CHECK(j.direct.leaf_cursor_workspace_bytes==j.direct.leaf_cursor_capacity*j.direct.leaf_cursor_record_bytes);
            CHECK(j.direct.workspace_bytes>=j.direct.leaf_cursor_workspace_bytes);
          } else {
            CHECK(j.direct.leaf_point_lookups==j.direct.leaf_lookups&&!j.direct.leaf_cursor_initializations&&
              !j.direct.leaf_cursor_advances&&!j.direct.leaf_cursor_entries&&!j.direct.leaf_cursor_record_bytes&&
              !j.direct.leaf_cursor_capacity&&!j.direct.leaf_cursor_workspace_bytes);
          }
          CHECK(!s.projection.memory&&!s.output.memory&&!j.snapshot_ns&&!j.verification_ns&&!j.initialize_ns);
          CHECK(!j.copy_delta&&!s.score_memory.current());
          CHECK(s.working_memory.current()==working_live[i]&&s.working_memory.allocation_count()==working_alloc[i]&&s.working_memory.tracked_copy_bytes()==working_copy[i]);
        } else {
          CHECK(s.projection.finalized&&s.output.finalized&&s.projection.memory==&s.working_memory&&s.output.memory==&s.score_memory);
          CHECK(j.reassignment.dp_passes==2&&j.validation.score==j.score&&j.validation.ua_score==j.ua_score);
          CHECK(s.working.verify_snapshot(s.projection,err));
        }
        reset_controls(s);CHECK(s.working_memory.current()==working_live[i]);
      }
      CHECK(controller.current()==roots&&controller.allocation_count()==root_alloc);
      CHECK(executor.metrics().control_bytes==geometry.control_bytes&&executor.metrics().frame_bytes==geometry.frame_bytes);
      CHECK(source_memory.current()==source_live&&source_memory.allocation_count()==source_alloc&&source_memory.tracked_copy_bytes()==source_copy);
    }
    executor.stop();CHECK(!executor.run_working_fitch(scores,4,batch,err)&&!batch.started);
  }
  CHECK(!source_memory.current()&&!controller.current());
}
void failure_checks(bool cancel,working_fitch_mode mode,bool multiple=false,
                    working_fitch_leaf_access leaf_access=working_fitch_leaf_access::point) {
  memory_budget source_memory{uint64_t{16}<<20},controller{uint64_t{16}<<20};graph source{};error err{};
  CHECK(fixture(source,source_memory,err));tree_sampler sampler{};CHECK(sampler.initialize(source,{.memory=&source_memory},err));
  private_slot slots[4]{};sampling_job samples[4]{};spr_merge_job variants[4]{};working_fitch_job jobs[4]{};
  ogi::stop_source stop{};sampling_executor executor{};sampling_batch_options opts{.memory=&controller,.workers=4,
    .aggregate_owned_bytes=uint64_t{256}<<20,.cancellation=stop.get_token()};CHECK(executor.initialize(4,opts,err));
  for(size_t i=0;i<4;++i){auto& s=slots[i];samples[i]={.id=12+i,.options={.memory=&s.working_memory},.view=&s.view,.mode=sampling_output_mode::source_view};
    variants[i]={.sample=samples+i,.working=&s.working,.moves=s.moves,.move_capacity=4};
    jobs[i]={.id=12+i,.input=&s.working,.memory=&s.score_memory,.options={.memory=&s.score_memory},.mode=mode,.leaf_access=leaf_access,
      .projection=mode==working_fitch_mode::snapshot?&s.projection:nullptr,.output=mode==working_fitch_mode::snapshot?&s.output:nullptr};}
  sampling_batch_metrics sampling{};sampling_spr_batch_metrics prepared{},batch{};spr_merge_options operation{};
  CHECK(executor.run(sampler,1979,samples,4,sampling,err));CHECK(executor.run_spr_merge(sampler,operation,variants,4,prepared,err));
  jobs[0].copy_delta=777;const auto unchanged=jobs[0];
  auto rejected=[&]{unsigned char before[sizeof(jobs)]{};memcpy(before,jobs,sizeof(jobs));
    CHECK(!executor.run_working_fitch(jobs,4,batch,err)&&!batch.started);CHECK(!memcmp(before,jobs,sizeof(jobs)));
    CHECK(jobs[0].copy_delta==777&&jobs[0].status==sampling_job_status::pending);};
  jobs[1].id=12;rejected();jobs[1].id=13;
  jobs[1].input=jobs[0].input;rejected();jobs[1].input=&slots[1].working;
  jobs[1].memory=&slots[0].score_memory;jobs[1].options.memory=jobs[1].memory;rejected();jobs[1].memory=&slots[1].score_memory;jobs[1].options.memory=jobs[1].memory;
  jobs[0].memory=&source_memory;jobs[0].options.memory=jobs[0].memory;rejected();jobs[0]=unchanged;
  jobs[0].memory=&slots[1].working_memory;jobs[0].options.memory=jobs[0].memory;rejected();jobs[0]=unchanged;
  jobs[0].input=reinterpret_cast<const working_tree*>(jobs);rejected();jobs[0]=unchanged;
  jobs[0].algorithm.tile_sites=0;rejected();jobs[0]=unchanged;
  jobs[0].leaf_access=static_cast<working_fitch_leaf_access>(99);rejected();
  auto invalid_access=jobs[0];CHECK(!ogi_phylo::run_working_fitch(invalid_access)&&invalid_access.problem.code==errc::invalid_graph);
  jobs[0]=unchanged;
  jobs[0].mode=working_fitch_mode::snapshot;jobs[0].leaf_access=working_fitch_leaf_access::stream;
  jobs[0].projection=&slots[0].projection;jobs[0].output=&slots[0].output;rejected();
  invalid_access=jobs[0];CHECK(!ogi_phylo::run_working_fitch(invalid_access)&&invalid_access.problem.code==errc::invalid_graph);
  CHECK(!slots[0].projection.memory&&!slots[0].output.memory);jobs[0]=unchanged;
  const auto actual_nodes=slots[0].working.live_node_count(),actual_edges=slots[0].working.live_edge_count();
  slots[0].working.metrics.live_nodes=0;slots[0].working.metrics.live_edges=0;
  jobs[0].options.max_nodes=actual_nodes-1;rejected();jobs[0]=unchanged;
  jobs[0].options.max_edges=actual_edges-1;rejected();jobs[0]=unchanged;
  auto capped_kernel=jobs[0];capped_kernel.options.max_nodes=actual_nodes-1;
  CHECK(!ogi_phylo::run_working_fitch(capped_kernel)&&capped_kernel.problem.code==errc::resource_limit);
  capped_kernel=jobs[0];capped_kernel.options.max_edges=actual_edges-1;
  CHECK(!ogi_phylo::run_working_fitch(capped_kernel)&&capped_kernel.problem.code==errc::resource_limit);
  slots[0].working.metrics.live_nodes=actual_nodes;slots[0].working.metrics.live_edges=actual_edges;
  jobs[0].status=sampling_job_status::succeeded;CHECK(!executor.run_working_fitch(jobs,4,batch,err)&&!batch.started);jobs[0]=unchanged;
  if(mode==working_fitch_mode::snapshot) {
    jobs[0].projection=reinterpret_cast<graph*>(&slots[0].working);rejected();jobs[0]=unchanged;
    jobs[1].output=jobs[0].output;rejected();jobs[1].output=&slots[1].output;
  } else {jobs[0].projection=&slots[0].projection;rejected();jobs[0]=unchanged;}
  auto direct_alias=jobs[0];direct_alias.input=reinterpret_cast<const working_tree*>(&direct_alias);
  CHECK(!ogi_phylo::run_working_fitch(direct_alias)&&direct_alias.status==sampling_job_status::failed);
  CHECK(!memcmp(&jobs[0],&unchanged,sizeof(unchanged)));
  void* held{};
  if(multiple){jobs[0].id=99;jobs[1].id=3;jobs[1].algorithm.max_active_sites=0;}
  if(cancel)CHECK(stop.request_stop());else {auto& m=slots[0].score_memory;held=m.allocate(size_t(m.limit()-m.current()-32),err);CHECK(held);}
  CHECK(!executor.run_working_fitch(jobs,4,batch,err)&&batch.started);
  if(cancel) {
    CHECK(batch.cancelled==4&&!batch.failed&&!batch.succeeded);
    for(const auto& j:jobs)CHECK(j.status==sampling_job_status::cancelled&&!j.total_ns&&!j.copy_delta);
  } else {
    CHECK(batch.failed==(multiple?2:1)&&batch.succeeded==(multiple?2:3)&&!batch.cancelled&&jobs[0].status==sampling_job_status::failed&&err.code==errc::resource_limit);
    if(multiple)CHECK(jobs[1].status==sampling_job_status::failed&&err.message==jobs[1].problem.message&&err.offset==jobs[1].problem.offset);
    for(size_t i=multiple?2:1;i<4;++i)CHECK(jobs[i].status==sampling_job_status::succeeded&&jobs[i].score==expected_score[i]);
    slots[0].score_memory.deallocate(held);
  }
}
}
int main() {
  identity(storage_backend::chain,genome_mode::shared,working_fitch_mode::snapshot,1,true);
  constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra};
  constexpr genome_mode genomes[]{genome_mode::shared,genome_mode::copied};
  constexpr working_fitch_mode modes[]{working_fitch_mode::direct,working_fitch_mode::snapshot};
  constexpr uint32_t workers[]{1,4};
  for(auto pool:pools)for(auto genome:genomes)for(auto mode:modes)for(auto worker:workers)identity(pool,genome,mode,worker);
  for(auto pool:pools)for(auto genome:genomes)for(auto worker:workers)
    identity(pool,genome,working_fitch_mode::direct,worker,false,working_fitch_leaf_access::stream);
  for(auto mode:modes){failure_checks(false,mode);failure_checks(true,mode);failure_checks(false,mode,true);}
  failure_checks(false,working_fitch_mode::direct,false,working_fitch_leaf_access::stream);
  failure_checks(true,working_fitch_mode::direct,false,working_fitch_leaf_access::stream);
  failure_checks(false,working_fitch_mode::direct,true,working_fitch_leaf_access::stream);return failures?1:0;
}
