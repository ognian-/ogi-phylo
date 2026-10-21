#include "minimum_sampling_fixture.hpp"
#include <ogi_phylo/sampling_view.hpp>
#include <stdio.h>
using namespace ogi_phylo;
namespace mt=minimum_test;
namespace {
int failures{};
void check(bool value,int line) { if (!value) { fprintf(stderr,"minimum sampling assertion at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
load_options options(memory_budget& memory,storage_backend pool,genome_mode mode,const graph* source=nullptr) {
  load_options out{.memory=&memory,.storage=pool,.genomes=mode,.workers=1,.max_nodes=1024,.max_edges=4096};
  if (source) out.root_boundary={&source->genome_storage,source->nodes[source->root].genome}; return out;
}
uint64_t clades(const graph& source) {
  uint64_t count{}; for (uint64_t n=0;n<source.nodes.size();++n) { uint64_t prior=mt::none;
    const auto& node=source.nodes[n]; for (uint64_t k=0;k<node.outgoing_count;++k) { const auto c=source.edges[source.outgoing[node.outgoing_begin+k]].clade; if (c!=prior) { ++count; prior=c; } }
  } return count;
}
uint64_t alleles(const graph& source,const mt::tree& expected) {
  uint64_t count{}; for (uint64_t e=0;e<expected.edge_count;++e) { const auto& edge=source.edges[expected.edges[e]];
    for (uint64_t m=0;m<edge.mutation_count;++m) count+=source.mutations[edge.mutation_begin+m].allele_count;
  } return count;
}
void preparation(const minimum_mutation_report& r,const graph& source,const memory_budget& memory,uint64_t minimum) {
  CHECK(r.attempted && r.prepared && !r.cancelled && r.problem==errc::none && r.source_nodes==source.nodes.size() && r.source_edges==source.edges.size());
  CHECK(r.minimum_mutations==minimum && r.dp_nodes==source.nodes.size() && r.dp_edges==source.edges.size() && r.dp_clades==clades(source));
  CHECK(r.payload_bytes>=8*source.nodes.size() && r.budget_current_bytes==memory.current() && r.budget_peak_bytes==memory.peak() && r.budget_current_bytes>=r.payload_bytes);
  CHECK(r.validation_ns<=r.total_ns && r.dp_ns<=r.total_ns-r.validation_ns);
}
void science(storage_backend pool,genome_mode mode,unsigned variant) {
  memory_budget survivor_memory{32*mt::mib},scratch{32*mt::mib}; graph survivor{}; error err{};
  { memory_budget source_memory{32*mt::mib},plan_memory{8*mt::mib}; graph source{};
    const bool tie=variant==3,records=variant==1,boundary=variant==2,reorder=variant==1 || variant==2;
    const auto model=tie ? mt::tied() : mt::trap(boundary); REQUIRE(mt::emit(model,source,options(source_memory,pool,mode),err,records,reorder));
    mt::worlds all{}; REQUIRE(all.enumerate(source)); CHECK(all.count==3 && all.minimum()==(tie ? 0u : records ? 4u : boundary ? 3u : 2u));
    if (!tie) { unsigned optimal{}; for (uint64_t i=0;i<all.count;++i) { CHECK(all.values[i].cost==all.minimum() || all.values[i].cost==all.minimum()+1); optimal+=all.values[i].cost==all.minimum(); } CHECK(optimal==2); }
    fitch_test::frozen frozen{source}; minimum_mutation_plan prepared{}; minimum_mutation_report report{};
    REQUIRE(prepared.initialize(source,options(plan_memory,pool,mode,&source),report,err)); preparation(report,source,plan_memory,all.minimum()); CHECK(frozen.unchanged(source));
    tree_sampler sampler{}; REQUIRE(sampler.initialize(prepared,err)); CHECK(sampler.minimum_policy() && sampler.source()==&source && sampler.preparation_memory()==&plan_memory);
    tree_sampler copied=sampler; CHECK(copied.minimum_policy() && copied.source()==&source);
    tree_sampler uniform{}; REQUIRE(uniform.initialize(source,options(plan_memory,pool,mode,&source),err)); CHECK(!uniform.minimum_policy() && !uniform.preparation_memory());
    CHECK(!sampler.initialize(source,options(plan_memory,pool,mode,&source),err) && sampler.minimum_policy() && sampler.source()==&source);
    CHECK(!uniform.initialize(prepared,err) && !uniform.minimum_policy() && uniform.source()==&source);
    bool saw_worse{},saw_y{},saw_z{},forms[3]{};
    for (uint64_t id=0;id<32;++id) { memory_budget output_memory{32*mt::mib},old_memory{32*mt::mib}; graph output{},old{}; sampling_metrics m{},old_metrics{}; mt::tree expected{},old_expected{};
      REQUIRE(mt::oracle(source,all,1979,id,expected) && mt::oracle(source,all,1979,id,old_expected,false));
      REQUIRE(copied.sample(1979,id,output,options(output_memory,pool,mode,&source),m,err));
      CHECK(mt::exact(source,output,expected) && mt::observations(m,expected) && m.selected_alleles==alleles(source,expected)); REQUIRE(sampler.verify(output,options(scratch,pool,mode,&source),err));
      REQUIRE(uniform.sample(1979,id,old,options(old_memory,pool,mode,&source),old_metrics,err)); CHECK(mt::exact(source,old,old_expected) && mt::observations(old_metrics,old_expected));
      REQUIRE(uniform.verify(old,options(scratch,pool,mode,&source),err));
      if (old_expected.cost>all.minimum()) { saw_worse=true; CHECK(!sampler.verify(old,options(scratch,pool,mode,&source),err)); }
      if (!tie) { saw_y|=expected.edges[1]==mt::edge_id(model,2,reorder); saw_z|=expected.edges[1]==mt::edge_id(model,3,reorder); CHECK(expected.draws==1 && expected.node_count==6 && expected.edge_count==5); }
      else { for (uint64_t i=0;i<all.count;++i) { bool same=expected.edge_count==all.values[i].edge_count; for (uint64_t e=0;same && e<expected.edge_count;++e) same=expected.edges[e]==all.values[i].edges[e]; forms[i]|=same; } CHECK(expected.draws==(expected.node_count==5 ? 1u : 2u)); }
      CHECK(frozen.unchanged(source));
    }
    CHECK(tie ? forms[0] && forms[1] && forms[2] : saw_worse && saw_y && saw_z);
    // All uniform tied choices are still supported by the old source view path.
    memory_budget view_memory{16*mt::mib}; sampled_tree_view view{},minimum_view{}; sampling_metrics vm{};
    REQUIRE(uniform.sample_view(1979,12,view,options(view_memory,pool,mode,&source),vm,err)); REQUIRE(uniform.verify_view(view,options(scratch,pool,mode,&source),err));
    const auto view_current=view_memory.current(); REQUIRE(sampler.sample_view(1979,12,minimum_view,options(view_memory,pool,mode,&source),vm,err)); CHECK(minimum_view.minimum_policy() && !view.minimum_policy() && view_memory.current()>view_current);
    mt::tree minimum_expected{}; REQUIRE(mt::oracle(source,all,1979,12,minimum_expected)); CHECK(mt::observations(vm,minimum_expected)); REQUIRE(sampler.verify_view(minimum_view,options(scratch,pool,mode,&source),err));
    sampling_validation_metrics validation{}; CHECK(!sampler.verify_view(view,options(scratch,pool,mode,&source),err,&validation) && !validation.nodes); CHECK(!uniform.verify_view(minimum_view,options(scratch,pool,mode,&source),err));
    graph blocked{}; CHECK(!sampler.materialize_view(view,blocked,options(survivor_memory,pool,mode,&source),vm,err) && !blocked.memory && !vm.selected_nodes);
    { memory_budget materialized_memory{32*mt::mib}; graph materialized{}; REQUIRE(sampler.materialize_view(minimum_view,materialized,options(materialized_memory,pool,mode,&source),vm,err) && sampler.verify(materialized,options(scratch,pool,mode,&source),err)); CHECK(mt::exact(source,materialized,minimum_expected)); }
    mt::tree expected{}; sampling_metrics kept{}; REQUIRE(mt::oracle(source,all,1979,mt::none,expected) && sampler.sample(1979,mt::none,survivor,options(survivor_memory,pool,mode,&source),kept,err));
    CHECK(mt::exact(source,survivor,expected) && frozen.unchanged(source));
  }
  // Neither source nor plan survives. The fresh output owns genomes and text.
  CHECK(survivor.finalized && validate_semantics(survivor,options(scratch,pool,mode,&survivor),err)); sampling_consumer_metrics consumed{}; CHECK(consume_sample(survivor,consumed,err) && consumed.leaves==3);
}
void preparation_failures(storage_backend pool,genome_mode mode) {
  memory_budget source_memory{32*mt::mib},tiny{1},plan_memory{8*mt::mib}; graph source{}; error err{}; REQUIRE(mt::emit(mt::trap(),source,options(source_memory,pool,mode),err)); fitch_test::frozen frozen{source};
  minimum_mutation_plan plan{},missing{}; minimum_mutation_report r{}; tree_sampler unbound{};
  CHECK(!unbound.initialize(missing,err) && !unbound.usable() && !unbound.minimum_policy());
  CHECK(!plan.initialize(source,options(tiny,pool,mode),r,err) && r.attempted && !r.prepared && !plan.usable() && !plan.source() && !plan.memory() && !tiny.current() && r.budget_current_bytes==0 && frozen.unchanged(source));
  ogi::stop_source stop{}; REQUIRE(stop.request_stop()); CHECK(!plan.initialize(source,options(plan_memory,pool,mode),r,err,stop.get_token()) && r.attempted && r.cancelled && !r.prepared && !r.dp_nodes && !plan.usable() && !plan_memory.current() && frozen.unchanged(source));
  source.finalized=false; CHECK(!plan.initialize(source,options(plan_memory,pool,mode),r,err) && !r.prepared && !plan.usable() && !plan_memory.current()); source.finalized=true;
  const auto old=source.nodes[3].genome; source.nodes[3].genome={}; CHECK(!plan.initialize(source,options(plan_memory,pool,mode),r,err) && r.attempted && !r.prepared && !r.dp_nodes && !plan_memory.current()); source.nodes[3].genome=old;
  REQUIRE(plan.initialize(source,options(plan_memory,pool,mode),r,err)); preparation(r,source,plan_memory,2); const auto live=plan_memory.current(); CHECK(frozen.unchanged(source));
  CHECK(!plan.initialize(source,options(plan_memory,pool,mode),r,err) && !r.attempted && !r.prepared && plan.usable() && plan.minimum_mutations()==2 && plan_memory.current()==live);
  tree_sampler sampler{}; REQUIRE(sampler.initialize(plan,err)); memory_budget output_memory{1}; { graph failed{}; sampling_metrics m{}; CHECK(!sampler.sample(1979,12,failed,options(output_memory,pool,mode),m,err) && plan.usable() && plan_memory.current()==live && frozen.unchanged(source)); }
  CHECK(!output_memory.current()); memory_budget retry_memory{16*mt::mib}; graph retry{}; sampling_metrics observed{}; REQUIRE(sampler.sample(1979,12,retry,options(retry_memory,pool,mode),observed,err));
  uint64_t boundary{}; CHECK(checked_add(mt::none,0,boundary) && boundary==mt::none); CHECK(!checked_add(mt::none,1,boundary)); CHECK(checked_add(mt::none-1,1,boundary) && boundary==mt::none);
}
void batch(storage_backend pool,genome_mode mode,uint32_t workers,bool source_plan) {
  memory_budget source_memory{32*mt::mib},controller{16*mt::mib}; graph source{}; error err{}; REQUIRE(mt::emit(mt::trap(),source,options(source_memory,pool,mode),err,true));
  minimum_mutation_plan plan{}; minimum_mutation_report prepared{}; REQUIRE(plan.initialize(source,options(source_plan ? source_memory : controller,pool,mode),prepared,err));
  fitch_test::frozen frozen{source}; tree_sampler sampler{}; REQUIRE(sampler.initialize(plan,err)); mt::worlds all{}; REQUIRE(all.enumerate(source));
  memory_budget memories[4]{memory_budget{16*mt::mib},memory_budget{16*mt::mib},memory_budget{16*mt::mib},memory_budget{16*mt::mib}}; graph outputs[4]{}; sampling_job jobs[4]{}; constexpr uint64_t ids[]{15,12,14,13};
  for (unsigned i=0;i<4;++i) { jobs[i].id=ids[i]; jobs[i].output=&outputs[i]; jobs[i].options=options(memories[i],pool,mode); }
  sampling_batch_options b{.memory=&controller,.workers=workers,.aggregate_owned_bytes=uint64_t{1}<<30}; sampling_executor_plan geometry{};
  REQUIRE(sampling_executor::requirements(4,b,geometry,err)); const uint64_t expected=source_memory.current()+controller.current()+64*mt::mib+geometry.owned_bytes; b.aggregate_owned_bytes=expected;
  sampling_batch_metrics observed{}; REQUIRE(sample_batch(sampler,1979,jobs,4,b,observed,err));
  CHECK(observed.aggregate_reserved_bytes==expected && observed.succeeded==4 && !observed.failed && !observed.cancelled && observed.workers_used==workers && frozen.unchanged(source));
  for (unsigned i=0;i<4;++i) { mt::tree selected{}; REQUIRE(mt::oracle(source,all,1979,ids[i],selected)); CHECK(jobs[i].status==sampling_job_status::succeeded && mt::exact(source,outputs[i],selected) && mt::observations(jobs[i].sampling,selected)); }
  CHECK((source_plan ? controller.current()==0 : controller.current()==prepared.budget_current_bytes) && plan.usable());
}
void rejected_batches(storage_backend pool,genome_mode mode,unsigned variant) {
  memory_budget source_memory{32*mt::mib},controller{16*mt::mib},third{8*mt::mib},output_memory{16*mt::mib}; graph source{},output{}; error err{};
  REQUIRE(mt::emit(mt::trap(),source,options(source_memory,pool,mode),err)); minimum_mutation_plan plan{}; minimum_mutation_report prepared{};
  REQUIRE(plan.initialize(source,options(variant==0 ? third : controller,pool,mode),prepared,err)); tree_sampler sampler{}; REQUIRE(sampler.initialize(plan,err)); fitch_test::frozen frozen{source};
  sampled_tree_view view{}; sampling_job job{}; job.id=12; job.output=&output; job.options=options(output_memory,pool,mode); job.sampling.selected_nodes=71; job.problem.offset=93;
  if (variant==1) job.options.memory=&controller;
  if (variant==2 || variant==3) { job.mode=variant==2 ? sampling_output_mode::source_view : sampling_output_mode::view_materialized; job.view=&view; if (variant==2) job.output=nullptr; }
  sampling_batch_options b{.memory=&controller,.workers=1,.aggregate_owned_bytes=uint64_t{1}<<30}; sampling_executor_plan geometry{}; REQUIRE(sampling_executor::requirements(1,b,geometry,err));
  if (variant==4) b.aggregate_owned_bytes=source_memory.current()+controller.current()+output_memory.limit()+geometry.owned_bytes-1;
  if (variant==2 || variant==3) { sampling_batch_metrics supported{}; REQUIRE(sample_batch(sampler,1979,&job,1,b,supported,err)); mt::worlds all{}; mt::tree expected{}; REQUIRE(all.enumerate(source) && mt::oracle(source,all,1979,12,expected)); CHECK(job.status==sampling_job_status::succeeded && view.minimum_policy() && mt::observations(job.sampling,expected) && frozen.unchanged(source)); if (variant==3) CHECK(mt::exact(source,output,expected)); return; }
  uint8_t before[sizeof(job)]{}; memcpy(before,&job,sizeof(job)); const auto controller_before=controller.current(); sampling_batch_metrics report{};
  CHECK(!sample_batch(sampler,1979,&job,1,b,report,err) && !memcmp(before,&job,sizeof(job)) && !output.memory && !view.usable() && controller.current()==controller_before && frozen.unchanged(source));
}
void partial_batch(storage_backend pool,genome_mode mode,uint32_t workers) {
  memory_budget source_memory{32*mt::mib},controller{16*mt::mib},failed_memory{1},good_memory{16*mt::mib}; graph source{},failed{},good{}; error err{};
  REQUIRE(mt::emit(mt::trap(),source,options(source_memory,pool,mode),err)); minimum_mutation_plan plan{}; minimum_mutation_report r{}; REQUIRE(plan.initialize(source,options(controller,pool,mode),r,err));
  tree_sampler sampler{}; REQUIRE(sampler.initialize(plan,err)); fitch_test::frozen frozen{source}; sampling_job jobs[2]{}; jobs[0].id=14; jobs[0].output=&failed; jobs[0].options=options(failed_memory,pool,mode); jobs[1].id=12; jobs[1].output=&good; jobs[1].options=options(good_memory,pool,mode);
  sampling_batch_options b{.memory=&controller,.workers=workers,.aggregate_owned_bytes=uint64_t{1}<<30}; sampling_batch_metrics report{};
  CHECK(!sample_batch(sampler,1979,jobs,2,b,report,err) && report.failed==1 && report.succeeded==1 && jobs[0].status==sampling_job_status::failed && jobs[1].status==sampling_job_status::succeeded && plan.usable() && frozen.unchanged(source));
  mt::worlds all{}; mt::tree expected{}; REQUIRE(all.enumerate(source) && mt::oracle(source,all,1979,12,expected)); CHECK(mt::exact(source,good,expected));
}
void uniform_golden(storage_backend pool,genome_mode mode) {
  memory_budget source_memory{32*mt::mib},setup{8*mt::mib}; graph source{}; error err{}; REQUIRE(sampling_test::fixture(source,options(source_memory,pool,mode),err)); tree_sampler uniform{};
  REQUIRE(uniform.initialize(source,options(setup,pool,mode),err)); fitch_test::frozen frozen{source};
  for (uint64_t id=0;id<16;++id) { memory_budget output_memory{32*mt::mib}; graph output{}; sampling_metrics m{}; REQUIRE(uniform.sample(1979,id,output,options(output_memory,pool,mode),m,err)); CHECK(sampling_test::oracle_matches(source,output,1979,id,m) && sampling_test::exact_payloads(source,output) && frozen.unchanged(source)); }
}
} // namespace
int main() {
  constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra}; constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared}; constexpr uint32_t workers[]{1,4};
  for (auto pool:pools) for (auto mode:modes) { for (unsigned variant=0;variant<4;++variant) science(pool,mode,variant); preparation_failures(pool,mode); uniform_golden(pool,mode);
    for (auto count:workers) { batch(pool,mode,count,false); batch(pool,mode,count,true); partial_batch(pool,mode,count); }
    for (unsigned variant=0;variant<5;++variant) rejected_batches(pool,mode,variant);
  }
  if (!failures) puts("minimum sampling exhaustive record-cost/RNG/budget/lifetime tests passed"); return failures ? 1 : 0;
}
