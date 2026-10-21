#include "minimum_spr_fixture.hpp"
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <stdio.h>
using namespace ogi_phylo;
namespace mt=minimum_test;
namespace ms=minimum_spr_test;
namespace {
int failures{};
void check(bool value,int line) { if (!value) { fprintf(stderr,"minimum view assertion at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
load_options options(memory_budget& memory,storage_backend pool,genome_mode mode,const graph* source=nullptr) {
  load_options out{.memory=&memory,.storage=pool,.genomes=mode,.workers=1,.max_nodes=1024,.max_edges=4096};
  if (source) out.root_boundary={&source->genome_storage,source->nodes[source->root].genome}; return out;
}
bool projection(const sampled_tree_view& view,const mt::tree& expected) {
  if (!view.usable() || !view.minimum_policy() || view.node_count()!=expected.node_count || view.edge_count()!=expected.edge_count) return false;
  for (uint64_t n=0;n<expected.node_count;++n) if (view.source_node_id(n)!=expected.nodes[n]) return false;
  for (uint64_t e=0;e<expected.edge_count;++e) if (view.source_edge_id(e)!=expected.edges[e]) return false; return true;
}
void science(storage_backend pool,genome_mode mode,unsigned variant) {
  memory_budget final_memory{32*mt::mib},scratch{32*mt::mib}; graph survivor{}; error err{};
  { memory_budget source_memory{32*mt::mib},plan_memory{8*mt::mib},view_memory{16*mt::mib}; graph source{};
    const bool tied=variant==1,records=variant==2,boundary=variant==3;
    REQUIRE(mt::emit(tied ? mt::tied() : mt::trap(boundary),source,options(source_memory,pool,mode),err,records,records));
    mt::worlds all{}; REQUIRE(all.enumerate(source)); minimum_mutation_plan plan{}; minimum_mutation_report preparation{};
    REQUIRE(plan.initialize(source,options(plan_memory,pool,mode,&source),preparation,err)); tree_sampler sampler{},uniform{};
    REQUIRE(sampler.initialize(plan,err) && uniform.initialize(source,options(plan_memory,pool,mode,&source),err)); fitch_test::frozen frozen{source};
    for (uint64_t id=0;id<16;++id) { memory_budget vm{16*mt::mib},owned_memory{32*mt::mib},materialized_memory{32*mt::mib}; sampled_tree_view view{},plain{}; graph owned{},materialized{}; sampling_metrics selected{},direct{},emitted{}; mt::tree expected{};
      REQUIRE(mt::oracle(source,all,1979,id,expected) && sampler.sample_view(1979,id,view,options(vm,pool,mode,&source),selected,err));
      CHECK(projection(view,expected) && mt::observations(selected,expected) && selected.workspace_bytes==32*source.nodes.size() && !selected.payload_copied_bytes && !selected.genome_ns && !selected.finalize_ns);
      sampling_validation_metrics validation{}; REQUIRE(sampler.verify_view(view,options(scratch,pool,mode,&source),err,&validation)); CHECK(validation.nodes==expected.node_count && !validation.semantics_ns);
      REQUIRE(sampler.sample(1979,id,owned,options(owned_memory,pool,mode,&source),direct,err)); CHECK(mt::exact(source,owned,expected));
      const auto retained=vm.current(); const auto allocations=vm.allocation_count(); const auto copies=vm.tracked_copy_bytes();
      REQUIRE(sampler.materialize_view(view,materialized,options(materialized_memory,pool,mode,&source),emitted,err) && sampler.verify(materialized,options(scratch,pool,mode,&source),err));
      CHECK(mt::exact(source,materialized,expected) && mt::observations(emitted,expected) && projection(view,expected) && vm.current()==retained && vm.allocation_count()==allocations && vm.tracked_copy_bytes()==copies);
      REQUIRE(uniform.sample_view(1979,id,plain,options(vm,pool,mode,&source),direct,err));
      CHECK(!uniform.verify_view(view,options(scratch,pool,mode,&source),err) && !sampler.verify_view(plain,options(scratch,pool,mode,&source),err));
      graph rejected{}; CHECK(!uniform.materialize_view(view,rejected,options(materialized_memory,pool,mode,&source),emitted,err) && !rejected.memory);
      CHECK(frozen.unchanged(source));
    }
    // Marker-only binding: a view remains valid with another concrete plan for
    // the SAME frozen source after its original plan/sampler have retired.
    sampled_tree_view persistent{}; mt::tree expected{}; REQUIRE(mt::oracle(source,all,1979,12,expected));
    { memory_budget temporary{8*mt::mib}; minimum_mutation_plan short_plan{}; minimum_mutation_report r{}; tree_sampler short_sampler{}; sampling_metrics m{};
      REQUIRE(short_plan.initialize(source,options(temporary,pool,mode,&source),r,err) && short_sampler.initialize(short_plan,err) && short_sampler.sample_view(1979,12,persistent,options(view_memory,pool,mode,&source),m,err)); }
    REQUIRE(sampler.verify_view(persistent,options(scratch,pool,mode,&source),err)); sampling_metrics emitted{};
    REQUIRE(sampler.materialize_view(persistent,survivor,options(final_memory,pool,mode,&source),emitted,err) && sampler.verify(survivor,options(scratch,pool,mode,&source),err)); CHECK(mt::exact(source,survivor,expected) && frozen.unchanged(source));
    memory_budget tiny{1}; { sampled_tree_view failed{}; sampling_metrics m{}; CHECK(!sampler.sample_view(1979,12,failed,options(tiny,pool,mode,&source),m,err) && !failed.usable()); } CHECK(!tiny.current());
    { graph failed{}; sampling_metrics m{}; const auto current=view_memory.current(); CHECK(!sampler.materialize_view(persistent,failed,options(tiny,pool,mode,&source),m,err) && projection(persistent,expected) && view_memory.current()==current && frozen.unchanged(source)); } CHECK(!tiny.current());
  }
  CHECK(validate_semantics(survivor,options(scratch,pool,mode,&survivor),err)); sampling_consumer_metrics consumed{}; CHECK(consume_sample(survivor,consumed,err));
}
void early_working(storage_backend pool,genome_mode mode) {
  memory_budget final_memory{32*mt::mib},scratch{32*mt::mib}; graph assigned{}; error err{};
  { memory_budget source_memory{32*mt::mib},working_memory{32*mt::mib},sample_memory{32*mt::mib}; graph source{},sample{}; REQUIRE(ms::fixture(source,options(source_memory,pool,mode),err)); fitch_test::frozen frozen{source}; working_tree working{};
    { memory_budget plan_memory{8*mt::mib},view_memory{16*mt::mib}; minimum_mutation_plan plan{}; minimum_mutation_report report{}; tree_sampler sampler{}; sampled_tree_view view{}; sampling_metrics m{}; mt::worlds all{}; mt::tree expected{};
      REQUIRE(all.enumerate(source) && all.count==2 && all.minimum()==8 && plan.initialize(source,options(plan_memory,pool,mode),report,err) && sampler.initialize(plan,err));
      REQUIRE(mt::oracle(source,all,1979,14,expected) && sampler.sample_view(1979,14,view,options(view_memory,pool,mode),m,err)); CHECK(projection(view,expected) && view.node_count()==10 && view.edge_count()==9);
      REQUIRE(working.initialize(view,options(working_memory,pool,mode),err,{4}) && sampler.materialize_view(view,sample,options(sample_memory,pool,mode),m,err));
    }
    // Working retained only the raw DAG and copied topology/maps, not views or
    // the minimum plan. Final compact/Fitch still assigns fresh inner genomes.
    REQUIRE(working.usable() && working.source()==&source && working.validate(err)); graph compact{};
    working_fitch_job job{.id=14,.input=&working,.memory=&final_memory,.options=options(final_memory,pool,mode),.algorithm={2,8,1000000},.mode=working_fitch_mode::compact_snapshot,.projection=&compact,.output=&assigned};
    REQUIRE(run_working_fitch(job)); CHECK(job.score==3 && job.ua_score==1 && job.compact.mutations==8 && assigned.mutations.size()==3 && frozen.unchanged(source));
    // Normalize only the explicitly different provenance domains for the
    // independent fixed-UA Sankoff/payload oracle; never alter the result.
    for (uint64_t n=0;n<sample.nodes.size();++n) sample.nodes[n].source_id=int64_t(n);
    for (uint64_t e=0;e<sample.edges.size();++e) sample.edges[e].source_id=int64_t(e);
    uint64_t score{},ua{}; CHECK(fitch_test::exact(sample,assigned,score,ua,err) && score==3 && ua==1);
  }
  CHECK(validate_semantics(assigned,options(scratch,pool,mode),err) && assigned.mutations.size()==3);
}
void batch(storage_backend pool,genome_mode mode,uint32_t workers,bool source_plan) {
  memory_budget source_memory{32*mt::mib},controller{16*mt::mib}; graph source{}; error err{}; REQUIRE(mt::emit(mt::trap(),source,options(source_memory,pool,mode),err,true)); minimum_mutation_plan plan{}; minimum_mutation_report r{};
  REQUIRE(plan.initialize(source,options(source_plan ? source_memory : controller,pool,mode),r,err)); tree_sampler sampler{}; REQUIRE(sampler.initialize(plan,err)); fitch_test::frozen frozen{source};
  memory_budget memories[4]{memory_budget{32*mt::mib},memory_budget{32*mt::mib},memory_budget{32*mt::mib},memory_budget{32*mt::mib}}; graph outputs[4]{}; sampled_tree_view views[4]{}; sampling_job jobs[4]{}; constexpr uint64_t ids[]{15,12,14,13};
  for (unsigned i=0;i<4;++i) { jobs[i].id=ids[i]; jobs[i].options=options(memories[i],pool,mode); jobs[i].mode=i%2 ? sampling_output_mode::view_materialized : sampling_output_mode::source_view; jobs[i].view=&views[i]; if (i%2) jobs[i].output=&outputs[i]; }
  sampling_batch_options b{.memory=&controller,.workers=workers,.aggregate_owned_bytes=uint64_t{1}<<30}; sampling_executor_plan geometry{}; REQUIRE(sampling_executor::requirements(4,b,geometry,err));
  const auto expected=source_memory.current()+controller.current()+128*mt::mib+geometry.owned_bytes; b.aggregate_owned_bytes=expected; sampling_batch_metrics report{};
  REQUIRE(sample_batch(sampler,1979,jobs,4,b,report,err)); CHECK(report.succeeded==4 && report.workers_used==workers && report.aggregate_reserved_bytes==expected && frozen.unchanged(source)); mt::worlds all{}; REQUIRE(all.enumerate(source));
  for (unsigned i=0;i<4;++i) { mt::tree selected{}; REQUIRE(mt::oracle(source,all,1979,ids[i],selected)); CHECK(projection(views[i],selected) && mt::observations(jobs[i].sampling,selected)); if (i%2) CHECK(mt::exact(source,outputs[i],selected)); }
}
} // namespace
int main() {
  constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra}; constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared}; constexpr uint32_t workers[]{1,4};
  for (auto pool:pools) for (auto mode:modes) { for (unsigned variant=0;variant<4;++variant) science(pool,mode,variant); early_working(pool,mode); for (auto count:workers) { batch(pool,mode,count,false); batch(pool,mode,count,true); } }
  if (!failures) puts("minimum views exact replay/materialization/early-retirement/budget tests passed"); return failures ? 1 : 0;
}
