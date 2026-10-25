#include "minimum_sampling_fixture.hpp"
#include "counted_sampling_guard_fixture.hpp"
#include <ogi_phylo/sampling_spr.hpp>
#include <ogi_phylo/sampling_export.hpp>
#include <stdio.h>
#include <string.h>
using namespace ogi_phylo;
namespace mt=minimum_test;namespace cg=counted_guard_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;using policy=minimum_sampling_policy;
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"minimum edge weight guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{uint8_t bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return !memcmp(&a,&b,sizeof a);}
load_options options(memory_budget& m){return {.memory=&m,.storage=storage_backend::cdra,.genomes=genome_mode::shared,.workers=1,.max_nodes=1024,.max_edges=4096};}
void fresh_failures(){memory_budget source_memory{32*mib},preparation{16*mib},scratch{16*mib},survivor_memory{16*mib};graph survivor{};error e{};
  {graph source{};REQUIRE(mt::emit(mt::trap(),source,options(source_memory),e));fitch_test::frozen frozen{source};minimum_edge_weight_plan plan{},unready{};minimum_edge_weight_report r{};tree_sampler sampler{};
    CHECK(!sampler.initialize(unready,e)&&!sampler.usable()&&!sampler.edge_weight_policy());r.minimum_trees=77;r.minimum_weight=123;const saved report{r};const auto before=observe(preparation);
    CHECK(!plan.initialize(source,options(preparation),policy(255),r,e)&&e.code==errc::invalid_graph&&report.matches(r)&&same(before,observe(preparation))&&!plan.usable());
    memory_budget tiny{1};CHECK(!plan.initialize(source,options(tiny),r,e)&&r.attempted&&!r.prepared&&!plan.usable()&&!plan.source()&&!plan.memory()&&!tiny.current()&&!r.budget_current_bytes&&frozen.unchanged(source));
    ogi::stop_source stop{};REQUIRE(stop.request_stop());CHECK(!plan.initialize(source,options(preparation),policy::full_minimum_trees,r,e,stop.get_token())&&r.attempted&&r.cancelled&&!r.prepared&&!r.dp_nodes&&!plan.usable()&&!preparation.current());
    REQUIRE(plan.initialize(source,options(preparation),r,e));CHECK(plan.usable()&&plan.source()==&source&&plan.memory()==&preparation&&plan.minimum_weight()==93&&r.minimum_weight==93&&r.prepared&&!r.minimum_trees&&!r.count_payload_bytes);
    const auto held=preparation.current();CHECK(held>=8*source.nodes.size()&&r.payload_bytes>=8*source.nodes.size()&&r.budget_current_bytes==held);minimum_edge_weight_report twice{};
    CHECK(!plan.initialize(source,options(preparation),twice,e)&&!twice.attempted&&plan.usable()&&plan.minimum_weight()==93&&preparation.current()==held);
    REQUIRE(sampler.initialize(plan,e));CHECK(sampler.minimum_policy()&&sampler.edge_weight_policy()&&sampler.sampling_domain()==tree_sampling_domain::minimum_edge_weight&&sampler.preparation_memory()==&preparation);
    tree_sampler copied=sampler;CHECK(!copied.initialize(source,options(preparation),e)&&copied.edge_weight_policy()&&copied.source()==&source);
    {graph failed{};sampling_metrics m{};CHECK(!copied.sample(1979,12,failed,options(tiny),m,e)&&plan.usable()&&preparation.current()==held&&frozen.unchanged(source));}CHECK(!tiny.current());
    sampling_metrics m{};REQUIRE(copied.sample(1979,12,survivor,options(survivor_memory),m,e));CHECK(m.selected_edge_weight==93&&m.selected_mutations==3&&copied.verify(survivor,options(scratch),e)&&frozen.unchanged(source));
  }CHECK(!preparation.current());CHECK(validate_semantics(survivor,options(scratch),e)&&validate_semantics_dense(survivor,options(scratch),e));sampling_consumer_metrics consumed{};CHECK(consume_sample(survivor,consumed,e)&&consumed.leaves==3);
}
void nonfinite(){const float bad[]{__builtin_nanf(""),__builtin_inff(),-__builtin_inff()};const uint64_t edges[]{0,2};for(auto value:bad)for(auto edge_id:edges){
  memory_budget source_memory{32*mib},preparation{8*mib};graph source{};error e{};REQUIRE(mt::emit(mt::trap(),source,options(source_memory),e));const auto weight=source.edges[edge_id].weight;
  source.edges[edge_id].weight=value;{fitch_test::frozen frozen{source};minimum_edge_weight_plan plan{};minimum_edge_weight_report r{};
    CHECK(!plan.initialize(source,options(preparation),policy::full_minimum_trees,r,e)&&e.code!=errc::none&&r.attempted&&!r.prepared&&!r.dp_nodes&&!plan.usable()&&!plan.source()&&!plan.memory()&&!preparation.current()&&!r.budget_current_bytes&&frozen.unchanged(source));
    source.edges[edge_id].weight=weight;REQUIRE(plan.initialize(source,options(preparation),policy::full_minimum_trees,r,e));CHECK(r.prepared&&r.minimum_weight==93&&r.minimum_trees==1&&plan.minimum_trees()==1);}
  CHECK(!preparation.current());}}
void count_family(unsigned choices,bool irrelevant){memory_budget source_memory{64*mib},preparation{16*mib},output_memory{16*mib},scratch{16*mib};graph output{};error e{};
  {graph source{};REQUIRE(cg::emit(choices,irrelevant,source,options(source_memory),e));for(uint64_t id=0;id<source.edges.size();++id)source.edges[id].weight=0;if(irrelevant)source.edges[1].weight=1;
    fitch_test::frozen frozen{source};minimum_edge_weight_plan plan{};minimum_edge_weight_report r{};const bool overflow=choices==64&&!irrelevant;
    CHECK(plan.initialize(source,options(preparation),policy::full_minimum_trees,r,e)==!overflow);
    if(overflow){CHECK(e.code==errc::overflow&&r.attempted&&!r.prepared&&!r.minimum_trees&&r.count_payload_bytes>=8*source.nodes.size()&&!plan.usable()&&!plan.source()&&!plan.memory()&&!preparation.current()&&!r.budget_current_bytes);
      REQUIRE(plan.initialize(source,options(preparation),r,e));CHECK(r.prepared&&plan.sampling_policy()==policy::local_edges&&!r.count_payload_bytes&&!plan.minimum_trees());}
    else{CHECK(r.prepared&&r.minimum_weight==0&&plan.minimum_weight()==0&&r.minimum_trees==(irrelevant?1:(uint64_t{1}<<63))&&plan.minimum_trees()==r.minimum_trees);
      if(irrelevant)CHECK(r.count_mark_nodes==66&&r.count_nodes==66);}
    tree_sampler sampler{};REQUIRE(sampler.initialize(plan,e));sampling_metrics m{};REQUIRE(sampler.sample(1979,12,output,options(output_memory),m,e));CHECK(m.selected_edge_weight==0&&m.rng_draws==(irrelevant?0:choices)&&sampler.verify(output,options(scratch),e)&&frozen.unchanged(source));
  }CHECK(!preparation.current());CHECK(cg::all_a(output,choices,scratch,e));}
void admission(unsigned owner){memory_budget source_memory{32*mib},controller{16*mib},third{16*mib};graph source{};error e{};REQUIRE(mt::emit(mt::trap(),source,options(source_memory),e));
  auto& preparation=owner==0?source_memory:owner==1?controller:third;minimum_edge_weight_plan plan{};minimum_edge_weight_report prepared{};
  REQUIRE(plan.initialize(source,options(preparation),policy::full_minimum_trees,prepared,e));tree_sampler sampler{};REQUIRE(sampler.initialize(plan,e));fitch_test::frozen frozen{source};
  memory_budget memories[2]{memory_budget{16*mib},memory_budget{16*mib}};graph outputs[2]{};sampling_job jobs[2]{};
  for(unsigned i=0;i<2;++i){jobs[i].id=12+i;jobs[i].output=&outputs[i];jobs[i].options=options(memories[i]);}const sampling_job valid[]{jobs[0],jobs[1]};
  sampling_batch_options b{.memory=&controller,.workers=owner?1u:4u,.aggregate_owned_bytes=128*mib};sampling_executor_plan geometry{};REQUIRE(sampling_executor::requirements(2,b,geometry,e));
  const auto expected=source_memory.current()+controller.current()+32*mib+geometry.owned_bytes;sampling_batch_metrics r{};const auto control=controller.current(),held=preparation.current();
  if(owner==2){const saved records{jobs};CHECK(!sample_batch(sampler,1979,jobs,2,b,r,e)&&records.matches(jobs)&&!outputs[0].memory&&!outputs[1].memory&&controller.current()==control&&preparation.current()==held&&frozen.unchanged(source));return;}
  for(unsigned variant=0;variant<3;++variant){jobs[0]=valid[0];jobs[1]=valid[1];if(variant==0)jobs[1].options.memory=jobs[0].options.memory;
    if(variant==1)jobs[0].options.memory=&source_memory;if(variant==2)jobs[1].output=jobs[0].output;const saved records{jobs};
    CHECK(!sample_batch(sampler,1979,jobs,2,b,r,e)&&records.matches(jobs)&&!outputs[0].memory&&!outputs[1].memory&&controller.current()==control&&preparation.current()==held&&frozen.unchanged(source));}
  jobs[0]=valid[0];jobs[1]=valid[1];b.aggregate_owned_bytes=expected-1;const saved records{jobs};
  CHECK(!sample_batch(sampler,1979,jobs,2,b,r,e)&&e.code==errc::resource_limit&&records.matches(jobs)&&!outputs[0].memory&&!outputs[1].memory&&controller.current()==control&&frozen.unchanged(source));
  b.aggregate_owned_bytes=expected;REQUIRE(sample_batch(sampler,1979,jobs,2,b,r,e));CHECK(r.succeeded==2&&!r.failed&&r.aggregate_reserved_bytes==expected&&controller.current()==control&&preparation.current()==held&&frozen.unchanged(source));
  for(unsigned i=0;i<2;++i)CHECK(jobs[i].sampling.selected_edge_weight==93&&jobs[i].validation.selected_edge_weight==93&&sampler.verify(outputs[i],options(third),e));
}
void partial_and_cancel(){memory_budget source_memory{32*mib},controller{16*mib},tiny{1},scratch{16*mib};graph source{};error e{};REQUIRE(mt::emit(mt::trap(),source,options(source_memory),e));
  minimum_edge_weight_plan plan{};minimum_edge_weight_report p{};REQUIRE(plan.initialize(source,options(controller),p,e));tree_sampler sampler{};REQUIRE(sampler.initialize(plan,e));fitch_test::frozen frozen{source};
  ogi::stop_source stop{};sampling_batch_options b{.memory=&controller,.workers=4,.aggregate_owned_bytes=128*mib,.cancellation=stop.get_token()};const auto prepared=controller.current();
  {sampling_executor executor{};REQUIRE(executor.initialize(2,b,e));const auto runtime=controller.current();sampling_batch_metrics r{};
    {memory_budget good_memory{16*mib};graph failed{},good{};sampling_job jobs[2]{};jobs[0].id=14;jobs[0].output=&failed;jobs[0].options=options(tiny);jobs[1].id=12;jobs[1].output=&good;jobs[1].options=options(good_memory);
      CHECK(!executor.run(sampler,1979,jobs,2,r,e)&&r.failed==1&&r.succeeded==1&&!r.cancelled&&jobs[0].status==sampling_job_status::failed&&jobs[1].status==sampling_job_status::succeeded&&
        jobs[0].problem.code==errc::resource_limit&&jobs[1].sampling.selected_edge_weight==93&&sampler.verify(good,options(scratch),e)&&plan.usable()&&controller.current()==runtime&&frozen.unchanged(source));}
    CHECK(!tiny.current());
    {memory_budget memory[2]{memory_budget{16*mib},memory_budget{16*mib}};graph output[2]{};sampling_job jobs[2]{};for(unsigned i=0;i<2;++i){jobs[i].id=12+i;jobs[i].output=&output[i];jobs[i].options=options(memory[i]);}
      REQUIRE(executor.run(sampler,1979,jobs,2,r,e));CHECK(r.succeeded==2&&!r.failed&&jobs[0].sampling.selected_edge_weight==93&&jobs[1].sampling.selected_edge_weight==93&&controller.current()==runtime&&frozen.unchanged(source));}
    {memory_budget memory[2]{memory_budget{16*mib},memory_budget{16*mib}};graph output[2]{};sampling_job jobs[2]{};for(unsigned i=0;i<2;++i){jobs[i].id=12+i;jobs[i].output=&output[i];jobs[i].options=options(memory[i]);}REQUIRE(stop.request_stop());
      CHECK(!executor.run(sampler,1979,jobs,2,r,e)&&r.cancelled==2&&!r.failed&&!r.succeeded&&!output[0].memory&&!output[1].memory&&controller.current()==runtime&&plan.usable()&&frozen.unchanged(source));}
  }CHECK(controller.current()==prepared&&!tiny.current());}
void view_fences(){memory_budget source_memory{32*mib},controller{16*mib},old_preparation{8*mib},view_memory{16*mib},output_memory{16*mib},scratch{16*mib};graph source{};error e{};
  REQUIRE(mt::emit(mt::trap(),source,options(source_memory),e));minimum_edge_weight_plan weight{};minimum_edge_weight_report w{};minimum_mutation_plan records{};minimum_mutation_report r{};
  REQUIRE(weight.initialize(source,options(controller),w,e)&&records.initialize(source,options(old_preparation),r,e));tree_sampler sampler{},other{};REQUIRE(sampler.initialize(weight,e)&&other.initialize(records,e));fitch_test::frozen frozen{source};
  sampled_tree_view view{};sampling_job sample{};sample.id=12;sample.mode=sampling_output_mode::source_view;sample.view=&view;sample.options=options(view_memory);
  sampling_batch_options b{.memory=&controller,.workers=1,.aggregate_owned_bytes=128*mib};sampling_executor executor{};REQUIRE(executor.initialize(1,b,e));sampling_batch_metrics run{};REQUIRE(executor.run(sampler,1979,&sample,1,run,e));
  CHECK(view.minimum_policy()&&view.sampling_domain()==tree_sampling_domain::minimum_edge_weight&&sample.sampling.selected_edge_weight==93&&sampler.verify_view(view,options(scratch),e));sampling_validation_metrics v{};
  CHECK(!other.verify_view(view,options(scratch),e,&v)&&!v.nodes);graph blocked{};sampling_metrics m{};CHECK(!other.materialize_view(view,blocked,options(output_memory),m,e)&&!blocked.memory&&!m.selected_nodes);
  graph owned{};REQUIRE(sampler.materialize_view(view,owned,options(output_memory),m,e)&&sampler.verify(owned,options(scratch),e));CHECK(m.selected_edge_weight==93);
  sampling_export_job export_job{};export_job.sample=&sample;const saved before_export{export_job};sampling_export_batch_metrics exported{};
  CHECK(!executor.run_exports(sampler,1979,"/nonexistent/ogi-weight-guard",&export_job,1,exported,e)&&e.code==errc::unsupported&&!exported.started&&before_export.matches(export_job));
  graph snapshot{};spr_result moves[1]{};sampling_spr_job spr{};spr.sample=&sample;spr.snapshot=&snapshot;spr.moves=moves;spr.move_capacity=1;const saved before_spr{spr};sampling_spr_batch_metrics moved{};
  CHECK(!executor.run_spr(sampler,{1,2718,32},&spr,1,moved,e)&&e.code==errc::unsupported&&!moved.started&&before_spr.matches(spr)&&!snapshot.memory&&frozen.unchanged(source));
}
} // namespace
int main(){fresh_failures();nonfinite();count_family(63,false);count_family(64,false);count_family(64,true);for(unsigned owner=0;owner<3;++owner)admission(owner);partial_and_cancel();view_fences();
  if(!failures)puts("minimum edge weight guards pass: finite preparation/invalid policy/prestop/quota/retry, physical completion overflow and excluded families, exact source/controller ownership, aliases/partial join/cancel/reuse, objective view fences and legacy nonowned consumer restrictions");return failures?1:0;}
