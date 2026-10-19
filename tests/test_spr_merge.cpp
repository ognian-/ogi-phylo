#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/spr_merge.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value,int line) {if(!value){printf("SPR merge workload assertion failed at %d\n",line);++failures;}}
#define CHECK(value) check(bool(value),__LINE__)
bool fixture(graph& g,memory_budget& memory,error& err) {
  load_options options{.memory=&memory};
  if(!g.initialize({.nodes=5,.edges=4,.mutations=4,.alleles=4,.strings=7,.samples=3},options,err))return false;
  for(uint64_t i=0;i<7;++i)g.strings[i]=uint8_t("ACGTabc"[i]);
  g.reference_sequence={0,4};
  for(uint64_t i=0;i<5;++i){
    g.nodes[i].source_id=int64_t(900+13*i);
    if(i>=2){g.samples[i-2]={i+2,1};g.nodes[i].samples_begin=i-2;g.nodes[i].sample_count=1;
      g.nodes[i].compat_sample_present=true;g.nodes[i].compat_sample={i+2,1};}
  }
  for(uint64_t e=0;e<4;++e){
    g.edges[e]={.source_id=int64_t(700+e),.parent=e?uint64_t{1}:uint64_t{0},.child=e+1,.clade=e?e-1:0,
      .mutation_begin=e,.mutation_count=1,.weight=float(e+1)};
    g.mutations[e]={.position=int32_t(e+1),.parent=int32_t(e),.alleles_begin=e,.allele_count=1};
    g.alleles[e]=int32_t((e+1)%4);
  }
  return finalize_graph(g,options,err);
}
bool text_same(const graph& a,text_ref x,const graph& b,text_ref y) {
  if(x.size!=y.size)return false;
  for(uint64_t i=0;i<x.size;++i)if(a.strings[x.offset+i]!=b.strings[y.offset+i])return false;
  return true;
}
bool exact(const graph& a,const graph& b,error& err) {
  if(a.nodes.size()!=b.nodes.size()||a.edges.size()!=b.edges.size()||a.root!=b.root||
     !text_same(a,a.reference_id,b,b.reference_id)||!text_same(a,a.reference_sequence,b,b.reference_sequence))return false;
  memory_budget scratch{uint64_t{4}<<20};buffer<genome_entry> left{scratch},right{scratch};
  for(uint64_t i=0;i<a.nodes.size();++i){
    const auto& x=a.nodes[i];const auto& y=b.nodes[i];
    if(x.source_id!=y.source_id||x.kind!=y.kind||x.sample_count!=y.sample_count||
       x.annotation_count!=y.annotation_count||x.compat_sample_present!=y.compat_sample_present||
       !text_same(a,x.label,b,y.label)||!text_same(a,x.compat_sample,b,y.compat_sample))return false;
    for(uint64_t k=0;k<x.sample_count;++k)if(!text_same(a,a.samples[x.samples_begin+k],b,b.samples[y.samples_begin+k]))return false;
    for(uint64_t k=0;k<x.annotation_count;++k)if(!text_same(a,a.annotations[x.annotations_begin+k],b,b.annotations[y.annotations_begin+k]))return false;
    left.clear();right.clear();
    if(!materialize_genome(a,i,left,err)||!materialize_genome(b,i,right,err)||left.size()!=right.size())return false;
    for(size_t k=0;k<left.size();++k)if(left[k].position!=right[k].position||left[k].base!=right[k].base)return false;
  }
  for(uint64_t i=0;i<a.edges.size();++i){
    const auto& x=a.edges[i];const auto& y=b.edges[i];
    if(x.source_id!=y.source_id||x.parent!=y.parent||x.child!=y.child||x.clade!=y.clade||
      memcmp(&x.weight,&y.weight,sizeof(float))||x.mutation_count!=y.mutation_count)return false;
    for(uint64_t k=0;k<x.mutation_count;++k){
      const auto& m=a.mutations[x.mutation_begin+k];const auto& n=b.mutations[y.mutation_begin+k];
      if(m.position!=n.position||m.parent!=n.parent||m.reference!=n.reference||m.has_reference!=n.has_reference||
        m.allele_count!=n.allele_count||!text_same(a,m.chromosome,b,n.chromosome))return false;
      for(uint64_t q=0;q<m.allele_count;++q)if(a.alleles[m.alleles_begin+q]!=b.alleles[n.alleles_begin+q])return false;
    }
  }
  return true;
}
bool same_move(const spr_result& a,const spr_result& b) {
  if(a.src!=b.src||a.dst!=b.dst||a.old_parent!=b.old_parent||a.old_destination_parent!=b.old_destination_parent||
    a.new_parent!=b.new_parent||a.bridge_child!=b.bridge_child||a.suppressed!=b.suppressed||
    a.removed_count!=b.removed_count||a.new_count!=b.new_count)return false;
  for(unsigned k=0;k<a.removed_count;++k)if(a.removed_edges[k]!=b.removed_edges[k])return false;
  for(unsigned k=0;k<a.new_count;++k)if(a.new_edges[k]!=b.new_edges[k])return false;
  return true;
}
struct private_slot {
  memory_budget memory{uint64_t{16}<<20};sampled_tree_view view{};working_tree working{};graph projection{};
  spr_result moves[4]{};
};
void reset(private_slot* slots) {
  for(size_t i=0;i<4;++i){
    auto& s=slots[i];s.projection.~graph();::new(static_cast<void*>(&s.projection))graph{};
    s.working.~working_tree();::new(static_cast<void*>(&s.working))working_tree{};
    s.view.~sampled_tree_view();::new(static_cast<void*>(&s.view))sampled_tree_view{};
    CHECK(!s.memory.current());
  }
}
spr_result expected_moves[4][4]{};uint64_t expected_rng[4]{};
void identity(storage_backend pool,genome_mode genomes,spr_merge_mode mode,uint32_t workers,
              graph& expected,memory_budget& expected_memory,bool reference=false) {
  memory_budget source_memory{uint64_t{16}<<20},controller{uint64_t{16}<<20},merge_memory{uint64_t{32}<<20};
  {
    graph source{};error err{};CHECK(fixture(source,source_memory,err));
    tree_sampler sampler{};CHECK(sampler.initialize(source,{.memory=&source_memory},err));
    const auto source_live=source_memory.current(),source_alloc=source_memory.allocation_count(),source_copies=source_memory.tracked_copy_bytes();
    graph fresh{};sampling_consumer_metrics rejected_consumer{};
    CHECK(!consume_graph(fresh,rejected_consumer,err)&&err.code==errc::invalid_graph);
    private_slot slots[4]{};sampling_job samples[4]{};spr_merge_job jobs[4]{};
    sampling_executor executor{};sampling_batch_options opts{.memory=&controller,.workers=workers,.aggregate_owned_bytes=uint64_t{128}<<20};
    CHECK(executor.initialize(4,opts,err));const auto runtime=executor.metrics();
    const auto roots_live=controller.current(),roots_alloc=controller.allocation_count();
    for(unsigned wave=0;wave<2;++wave){
      for(size_t i=0;i<4;++i){
        samples[i]={.id=12+i,.options={.memory=&slots[i].memory,.storage=pool,.genomes=genomes},
          .view=&slots[i].view,.mode=sampling_output_mode::source_view,.consume=true};
        jobs[i]={.sample=samples+i,.working=&slots[i].working,
          .projection=mode==spr_merge_mode::snapshot?&slots[i].projection:nullptr,.moves=slots[i].moves,.move_capacity=4};
      }
      sampling_batch_metrics sampling{};CHECK(executor.run(sampler,1979,samples,4,sampling,err));
      sampling_spr_batch_metrics batch{};spr_merge_options operation{.mode=mode};
      operation.capacity.additional_node_slots=wave?8:0;
      CHECK(executor.run_spr_merge(sampler,operation,jobs,4,batch,err));
      CHECK(batch.started&&batch.submitted==4&&batch.succeeded==4&&!batch.failed&&!batch.cancelled&&batch.workers_used==workers);
      {
        merge_dag merger{};load_options merge_options{.memory=&merge_memory,.storage=pool,.genomes=genomes};
        CHECK(merger.initialize(merge_options,err));
        for(size_t i=0;i<4;++i){
          const auto& j=jobs[i];CHECK(j.status==sampling_job_status::succeeded&&j.completed_moves==4&&j.working->usable());
          CHECK(j.spr.accepted==4&&j.total_ns&&j.initial_rng_state&&j.final_rng_state);
          CHECK(j.spr.planned_additional_node_slots==(wave?8:4));
          CHECK(j.initialize_ns+j.moves_ns+j.validation_ns+j.snapshot_ns+j.verification_ns<=j.total_ns);
          CHECK(j.working->source()==&source&&j.working->memory()==&slots[i].memory);
          CHECK(mode==spr_merge_mode::snapshot?slots[i].projection.finalized:!slots[i].projection.memory);
          if(reference&&!wave){expected_rng[i]=j.final_rng_state;for(unsigned k=0;k<4;++k)expected_moves[i][k]=j.moves[k];}
          else{CHECK(expected_rng[i]==j.final_rng_state);for(unsigned k=0;k<4;++k)CHECK(same_move(expected_moves[i][k],j.moves[k]));}
          CHECK(mode==spr_merge_mode::direct?merger.add(*j.working,err):merger.add(*j.projection,err));
        }
        graph output{};memory_budget output_memory{uint64_t{32}<<20};
        // Output memory precedes graph destruction: explicitly destroy/reset
        // before the local budget leaves this nested scope.
        load_options output_options{.memory=&output_memory,.storage=pool,.genomes=genomes};
        CHECK(merger.snapshot(output,output_options,err));CHECK(validate_semantics(output,output_options,err));
        sampling_consumer_metrics consumer{};CHECK(consume_graph(output,consumer,err));CHECK(consumer.leaves==3);
        if(output.edges.size()>output.nodes.size()-1){
          sampling_consumer_metrics sample_consumer{};
          CHECK(!consume_sample(output,sample_consumer,err)&&err.code==errc::invalid_graph);
        }
        if(reference&&!wave)CHECK(merger.snapshot(expected,{.memory=&expected_memory},err));
        else CHECK(exact(expected,output,err));
        output.~graph();::new(static_cast<void*>(&output))graph{};CHECK(!output_memory.current());
      }
      CHECK(!merge_memory.current());reset(slots);
      CHECK(controller.current()==roots_live&&controller.allocation_count()==roots_alloc);
      const auto after=executor.metrics();CHECK(after.control_bytes==runtime.control_bytes&&after.frame_bytes==runtime.frame_bytes&&after.scope_bytes==runtime.scope_bytes);
      CHECK(source_memory.current()==source_live&&source_memory.allocation_count()==source_alloc&&source_memory.tracked_copy_bytes()==source_copies);
    }
  }
  CHECK(!source_memory.current()&&!controller.current()&&!merge_memory.current());
}
void failure_checks(bool cancel) {
  memory_budget source_memory{uint64_t{16}<<20},controller{uint64_t{16}<<20};graph source{};error err{};
  CHECK(fixture(source,source_memory,err));tree_sampler sampler{};CHECK(sampler.initialize(source,{.memory=&source_memory},err));
  ogi::stop_source stop{};private_slot slots[4]{};sampling_job samples[4]{};spr_merge_job jobs[4]{};
  sampling_executor executor{};sampling_batch_options opts{.memory=&controller,.workers=4,
    .aggregate_owned_bytes=uint64_t{128}<<20,.cancellation=stop.get_token()};
  CHECK(executor.initialize(4,opts,err));
  for(size_t i=0;i<4;++i){samples[i]={.id=12+i,.options={.memory=&slots[i].memory},.view=&slots[i].view,
    .mode=sampling_output_mode::source_view};jobs[i]={.sample=samples+i,.working=&slots[i].working,.moves=slots[i].moves,.move_capacity=4};}
  sampling_batch_metrics sampled{};CHECK(executor.run(sampler,1979,samples,4,sampled,err));
  spr_merge_options operation{};sampling_spr_batch_metrics batch{};
  // The standalone synchronous entry point has its own preflight. Reject
  // aligned pointers into borrowed records before querying owner freshness;
  // the failing kernel record may change, but no borrowed owner may change.
  const auto saved_sample=samples[0];const auto saved_live=slots[0].memory.current();
  const auto saved_source_live=source_memory.current(),saved_source_allocations=source_memory.allocation_count();
  spr_merge_job direct_alias=jobs[0];direct_alias.working=reinterpret_cast<working_tree*>(samples);
  CHECK(!run_prepare_spr_merge(operation,direct_alias));
  CHECK(direct_alias.status==sampling_job_status::failed&&direct_alias.problem.code==errc::invalid_graph);
  CHECK(!memcmp(&saved_sample,samples,sizeof(saved_sample))&&!slots[0].working.memory());
  auto control_operation=operation;control_operation.mode=spr_merge_mode::snapshot;
  spr_merge_job projection_alias=jobs[0];projection_alias.projection=reinterpret_cast<graph*>(samples);
  CHECK(!run_prepare_spr_merge(control_operation,projection_alias));
  CHECK(projection_alias.status==sampling_job_status::failed&&projection_alias.problem.code==errc::invalid_graph);
  CHECK(!memcmp(&saved_sample,samples,sizeof(saved_sample))&&!slots[0].working.memory());
  CHECK(slots[0].memory.current()==saved_live&&source_memory.current()==saved_source_live&&
    source_memory.allocation_count()==saved_source_allocations);
  jobs[0].allocation_delta=777;
  auto rejected=[&] {CHECK(!executor.run_spr_merge(sampler,operation,jobs,4,batch,err));CHECK(!batch.started&&jobs[0].allocation_delta==777);};
  jobs[1].working=jobs[0].working;rejected();jobs[1].working=&slots[1].working;
  jobs[1].moves=jobs[0].moves;rejected();jobs[1].moves=slots[1].moves;
  jobs[0].move_capacity=__SIZE_MAX__;rejected();CHECK(err.code==errc::overflow);jobs[0].move_capacity=4;
  jobs[0].moves=reinterpret_cast<spr_result*>(jobs);rejected();jobs[0].moves=slots[0].moves;
  jobs[0].working=reinterpret_cast<working_tree*>(samples);rejected();jobs[0].working=&slots[0].working;
  jobs[0].projection=&slots[0].projection;rejected();jobs[0].projection=nullptr;
  CHECK(!executor.run_spr_merge(sampler,operation,reinterpret_cast<spr_merge_job*>(samples),4,batch,err)&&!batch.started);
  void* held{};
  if(cancel)CHECK(stop.request_stop());
  else{auto& m=slots[0].memory;held=m.allocate(size_t(m.limit()-m.current()-32),err);CHECK(held);}
  CHECK(!executor.run_spr_merge(sampler,operation,jobs,4,batch,err));CHECK(batch.started);
  if(cancel){CHECK(batch.cancelled==4&&!batch.failed&&!batch.succeeded);for(const auto& j:jobs)CHECK(j.status==sampling_job_status::cancelled&&!j.copy_delta&&!j.total_ns);}
  else{CHECK(batch.failed==1&&batch.succeeded==3&&!batch.cancelled);CHECK(jobs[0].status==sampling_job_status::failed&&err.code==errc::resource_limit);
    for(size_t i=1;i<4;++i)CHECK(jobs[i].status==sampling_job_status::succeeded&&slots[i].working.usable());slots[0].memory.deallocate(held);}
}
}
int main(){
  memory_budget expected_memory{uint64_t{32}<<20};graph expected{};
  identity(storage_backend::chain,genome_mode::shared,spr_merge_mode::snapshot,1,expected,expected_memory,true);
  constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra};
  constexpr genome_mode genome_modes[]{genome_mode::shared,genome_mode::copied};
  constexpr spr_merge_mode modes[]{spr_merge_mode::direct,spr_merge_mode::snapshot};
  constexpr uint32_t workers_list[]{1,4};
  for(auto pool:pools)for(auto genomes:genome_modes)
    for(auto mode:modes)for(auto workers:workers_list)
      identity(pool,genomes,mode,workers,expected,expected_memory);
  failure_checks(false);failure_checks(true);return failures?1:0;
}
