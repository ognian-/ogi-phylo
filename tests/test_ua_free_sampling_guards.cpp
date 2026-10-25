#include "minimum_sampling_fixture.hpp"
#include "counted_sampling_guard_fixture.hpp"
#include <ogi_phylo/sampling_export.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <stdio.h>
#include <string.h>
using namespace ogi_phylo;
namespace mt=minimum_test;
namespace cg=counted_guard_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using root_policy=mutation_record_root_policy;
using policy=minimum_sampling_policy;
int failures{};
void check(bool value,int line) { if (!value) { fprintf(stderr,"UA-free sampling guard at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
template<class T> struct saved {
  uint8_t bytes[sizeof(T)]{};
  explicit saved(const T& value) { memcpy(bytes,&value,sizeof value); }
  bool matches(const T& value) const { return !memcmp(bytes,&value,sizeof value); }
};
struct ledger { uint64_t current,peak,allocations,copies,scratch,scratch_peak; };
ledger observe(const memory_budget& m) { return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()}; }
bool same(ledger a,ledger b) { return !memcmp(&a,&b,sizeof a); }
load_options options(memory_budget& memory,const graph* source=nullptr) {
  load_options o{.memory=&memory,.storage=storage_backend::cdra,.genomes=genome_mode::shared,.workers=1,.max_nodes=1024,.max_edges=4096};
  if (source) o.root_boundary={&source->genome_storage,source->nodes[source->root].genome}; return o;
}
bool emit(graph& source,memory_budget& memory,error& e) {
  // Mandatory UA has two stored no-ops plus one real C->A change. Minimum
  // interior cost2 has two physical ties; include cost5 has the SAME choices.
  return mt::emit(mt::trap(true),source,options(memory),e,true);
}
void invalid_and_fresh(policy counting) {
  memory_budget source_memory{32*mib},preparation{16*mib},output_memory{16*mib},scratch{16*mib}; graph survivor{}; error e{};
  {
    graph source{}; REQUIRE(emit(source,source_memory,e)); fitch_test::frozen frozen{source};
    minimum_mutation_plan plan{},unready{}; minimum_mutation_report report{}; tree_sampler sampler{};
    CHECK(!sampler.initialize(unready,e) && !sampler.usable());
    report.minimum_mutations=77; report.minimum_trees=99; const saved entry{report}; const auto before=observe(preparation);
    CHECK(!plan.initialize(source,options(preparation,&source),root_policy(255),counting,report,e) && e.code==errc::invalid_graph &&
      entry.matches(report) && same(before,observe(preparation)) && !plan.usable());
    CHECK(!plan.initialize(source,options(preparation,&source),root_policy::exclude_ua,policy::local_edges,tree_count_scope::all,report,e) &&
      e.code==errc::invalid_graph && entry.matches(report) && same(before,observe(preparation)) && !plan.usable());
    CHECK(!plan.initialize(source,options(preparation,&source),root_policy::exclude_ua,policy::full_minimum_trees,tree_count_scope::all,report,e) &&
      e.code==errc::invalid_graph && entry.matches(report) && same(before,observe(preparation)) && !plan.usable());
    memory_budget tiny{1};
    CHECK(!plan.initialize(source,options(tiny,&source),root_policy::exclude_ua,counting,report,e) && report.attempted && !report.prepared &&
      e.code==errc::resource_limit && !plan.usable() && !plan.source() && !plan.memory() && !tiny.current() && !report.budget_current_bytes && frozen.unchanged(source));
    ogi::stop_source stop{}; REQUIRE(stop.request_stop());
    CHECK(!plan.initialize(source,options(preparation,&source),root_policy::exclude_ua,counting,report,e,stop.get_token()) && report.attempted &&
      report.cancelled && !report.prepared && !plan.usable() && !preparation.current() && !report.budget_current_bytes && frozen.unchanged(source));
    REQUIRE(plan.initialize(source,options(preparation,&source),root_policy::exclude_ua,counting,report,e)); const auto held=preparation.current();
    CHECK(plan.usable() && plan.source()==&source && plan.memory()==&preparation && plan.root_policy()==root_policy::exclude_ua &&
      plan.minimum_mutations()==2 && report.minimum_mutations==2 && report.root_policy==root_policy::exclude_ua &&
      held==report.payload_bytes+report.count_payload_bytes+(counting==policy::local_edges ? 16u : 32u) &&
      !preparation.scratch_current() && report.budget_current_bytes==held && frozen.unchanged(source));
    CHECK(plan.minimum_trees()==(counting==policy::local_edges ? 0u : 2u) && report.minimum_trees==plan.minimum_trees());
    const saved ready_report{report}; const auto ready_memory=observe(preparation);
    CHECK(!plan.initialize(source,options(preparation,&source),root_policy(255),counting,report,e) && ready_report.matches(report) &&
      same(ready_memory,observe(preparation)) && plan.root_policy()==root_policy::exclude_ua && plan.minimum_mutations()==2);
    const tree_sampling_domain all[]{tree_sampling_domain::all_local,tree_sampling_domain::all_uniform};
    for (auto domain:all) { const saved empty{sampler}; CHECK(!sampler.initialize(plan,domain,e) && e.code==errc::invalid_graph && empty.matches(sampler) && !sampler.usable()); }
    REQUIRE(sampler.initialize(plan,e)); CHECK(sampler.minimum_policy() && sampler.root_policy()==root_policy::exclude_ua &&
      sampler.sampling_domain()==tree_sampling_domain::minimum_records && sampler.preparation_memory()==&preparation);
    const saved bound{sampler}; CHECK(!sampler.initialize(plan,tree_sampling_domain::all_local,e) && bound.matches(sampler));
    { graph failed{}; sampling_metrics m{}; CHECK(!sampler.sample(1979,12,failed,options(tiny,&source),m,e) && plan.usable() && preparation.current()==held && frozen.unchanged(source)); }
    CHECK(!tiny.current()); sampling_metrics sampled{}; REQUIRE(sampler.sample(1979,12,survivor,options(output_memory,&source),sampled,e));
    CHECK(sampled.selected_mutations==5 && !sampled.selected_edge_weight && !sampled.selected_rf_sum && sampler.verify(survivor,options(scratch,&source),e) &&
      fitch_test::base(survivor,survivor.root,1)==1 && frozen.unchanged(source));
  }
  CHECK(!preparation.current()); sampling_consumer_metrics consumed{};
  CHECK(validate_semantics(survivor,options(scratch,&survivor),e) && validate_semantics_dense(survivor,options(scratch,&survivor),e) && consume_sample(survivor,consumed,e) &&
    consumed.leaves==3 && consumed.mutations==5 && fitch_test::base(survivor,survivor.root,1)==1);
}
void admission(unsigned owner,policy counting) {
  memory_budget source_memory{32*mib},controller{16*mib},third{16*mib}; graph source{}; error e{};
  REQUIRE(emit(source,source_memory,e));
  auto& preparation=owner==0 ? source_memory : owner==1 ? controller : third;
  minimum_mutation_plan plan{}; minimum_mutation_report prepared{};
  REQUIRE(plan.initialize(source,options(preparation,&source),root_policy::exclude_ua,counting,prepared,e));
  tree_sampler sampler{}; REQUIRE(sampler.initialize(plan,e)); fitch_test::frozen frozen{source};
  memory_budget memories[2]{memory_budget{16*mib},memory_budget{16*mib}}; graph outputs[2]{}; sampling_job jobs[2]{};
  for (unsigned i=0;i<2;++i) { jobs[i].id=12+i; jobs[i].output=&outputs[i]; jobs[i].options=options(memories[i],&source); }
  const sampling_job valid[]{jobs[0],jobs[1]};
  sampling_batch_options batch{.memory=&controller,.workers=owner ? 1u : 4u,.aggregate_owned_bytes=128*mib};
  sampling_executor_plan geometry{}; REQUIRE(sampling_executor::requirements(2,batch,geometry,e));
  const auto expected=source_memory.current()+controller.current()+32*mib+geometry.owned_bytes;
  const auto control=controller.current(),held=preparation.current(); sampling_batch_metrics report{};
  if (owner==2) {
    const saved records{jobs};
    CHECK(!sample_batch(sampler,1979,jobs,2,batch,report,e) && e.code==errc::invalid_graph && records.matches(jobs) &&
          !outputs[0].memory && !outputs[1].memory && controller.current()==control && preparation.current()==held && frozen.unchanged(source));
    return;
  }
  for (unsigned variant=0;variant<3;++variant) {
    jobs[0]=valid[0]; jobs[1]=valid[1];
    if (variant==0) jobs[1].options.memory=jobs[0].options.memory;
    if (variant==1) jobs[0].options.memory=&source_memory;
    if (variant==2) jobs[1].output=jobs[0].output;
    const saved records{jobs};
    CHECK(!sample_batch(sampler,1979,jobs,2,batch,report,e) && records.matches(jobs) && !outputs[0].memory &&
          !outputs[1].memory && controller.current()==control && preparation.current()==held && frozen.unchanged(source));
  }
  jobs[0]=valid[0]; jobs[1]=valid[1]; batch.aggregate_owned_bytes=expected-1; const saved records{jobs};
  CHECK(!sample_batch(sampler,1979,jobs,2,batch,report,e) && e.code==errc::resource_limit && records.matches(jobs) &&
        !outputs[0].memory && !outputs[1].memory && controller.current()==control && preparation.current()==held && frozen.unchanged(source));
  batch.aggregate_owned_bytes=expected;
  REQUIRE(sample_batch(sampler,1979,jobs,2,batch,report,e));
  CHECK(report.succeeded==2 && !report.failed && report.aggregate_reserved_bytes==expected &&
        controller.current()==control && preparation.current()==held && frozen.unchanged(source));
  for (unsigned i=0;i<2;++i)
    CHECK(jobs[i].sampling.selected_mutations==5 && sampler.verify(outputs[i],options(third,&source),e));
}

void partial_and_cancel(policy counting) {
  memory_budget source_memory{32*mib},controller{16*mib},tiny{1},scratch{16*mib}; graph source{}; error e{};
  REQUIRE(emit(source,source_memory,e));
  minimum_mutation_plan plan{}; minimum_mutation_report prepared{};
  REQUIRE(plan.initialize(source,options(controller,&source),root_policy::exclude_ua,counting,prepared,e));
  tree_sampler sampler{}; REQUIRE(sampler.initialize(plan,e)); fitch_test::frozen frozen{source};
  ogi::stop_source stop{};
  sampling_batch_options batch{.memory=&controller,.workers=4,.aggregate_owned_bytes=128*mib,.cancellation=stop.get_token()};
  const auto held=controller.current();
  {
    sampling_executor executor{}; REQUIRE(executor.initialize(2,batch,e));
    const auto runtime=controller.current(); sampling_batch_metrics report{};
    {
      memory_budget good_memory{16*mib}; graph failed{},good{}; sampling_job jobs[2]{};
      jobs[0].id=14; jobs[0].output=&failed; jobs[0].options=options(tiny,&source);
      jobs[1].id=12; jobs[1].output=&good; jobs[1].options=options(good_memory,&source);
      CHECK(!executor.run(sampler,1979,jobs,2,report,e) && report.failed==1 && report.succeeded==1 && !report.cancelled &&
            jobs[0].status==sampling_job_status::failed && jobs[1].status==sampling_job_status::succeeded &&
            jobs[0].problem.code==errc::resource_limit && jobs[1].sampling.selected_mutations==5 &&
            sampler.verify(good,options(scratch,&source),e) && plan.usable() && controller.current()==runtime && frozen.unchanged(source));
    }
    CHECK(!tiny.current());
    for (unsigned cancelled=0;cancelled<2;++cancelled) {
      memory_budget memories[2]{memory_budget{16*mib},memory_budget{16*mib}}; graph outputs[2]{}; sampling_job jobs[2]{};
      for (unsigned i=0;i<2;++i) { jobs[i].id=12+i; jobs[i].output=&outputs[i]; jobs[i].options=options(memories[i],&source); }
      if (cancelled) REQUIRE(stop.request_stop());
      const bool result=executor.run(sampler,1979,jobs,2,report,e);
      if (cancelled)
        CHECK(!result && report.cancelled==2 && !report.failed && !report.succeeded && !outputs[0].memory && !outputs[1].memory);
      else
        CHECK(result && report.succeeded==2 && !report.failed && jobs[0].sampling.selected_mutations==5 &&
              jobs[1].sampling.selected_mutations==5);
      CHECK(controller.current()==runtime && plan.usable() && frozen.unchanged(source));
    }
  }
  CHECK(controller.current()==held && !tiny.current());
}

void view_binding(policy counting) {
  memory_budget source_memory{32*mib},controller{16*mib},old_preparation{16*mib},old_view_memory{16*mib},view_memory{16*mib},output_memory{16*mib},scratch{16*mib};
  graph source{}; error e{}; REQUIRE(emit(source,source_memory,e)); minimum_mutation_plan included{},excluded{}; minimum_mutation_report report{};
  REQUIRE(included.initialize(source,options(old_preparation,&source),counting,report,e)); CHECK(included.root_policy()==root_policy::include_ua && report.root_policy==root_policy::include_ua && included.minimum_mutations()==5);
  REQUIRE(excluded.initialize(source,options(controller,&source),root_policy::exclude_ua,counting,report,e));
  tree_sampler old{},fresh{}; REQUIRE(old.initialize(included,e) && fresh.initialize(excluded,e)); fitch_test::frozen frozen{source};
  sampled_tree_view old_view{},view{}; sampling_metrics old_sample{}; REQUIRE(old.sample_view(1979,12,old_view,options(old_view_memory,&source),old_sample,e));
  sampling_job sample{}; sample.id=12; sample.mode=sampling_output_mode::source_view; sample.view=&view; sample.options=options(view_memory,&source);
  sampling_batch_options batch{.memory=&controller,.workers=1,.aggregate_owned_bytes=128*mib}; sampling_executor executor{};
  REQUIRE(executor.initialize(1,batch,e)); sampling_batch_metrics run{}; REQUIRE(executor.run(fresh,1979,&sample,1,run,e));
  CHECK(old_view.root_policy()==root_policy::include_ua && view.root_policy()==root_policy::exclude_ua &&
    old_view.sampling_domain()==view.sampling_domain() && view.sampling_domain()==tree_sampling_domain::minimum_records &&
    old_view.sampling_policy()==view.sampling_policy() && old_view.edge_count()==view.edge_count() &&
    old_sample.selected_mutations==5 && sample.sampling.selected_mutations==5 && old_sample.selection_signature==sample.sampling.selection_signature);
  for (uint64_t i=0;i<view.edge_count();++i) CHECK(old_view.source_edge_id(i)==view.source_edge_id(i));
  sampling_consumer_metrics consumed{}; CHECK(consume_sample(view,consumed,e) && consumed.mutations==5 && consumed.leaves==3);
  sampling_validation_metrics validation{};
  CHECK(!fresh.verify_view(old_view,options(scratch,&source),e,&validation) && !validation.nodes);
  CHECK(!old.verify_view(view,options(scratch,&source),e,&validation) && !validation.nodes);
  { graph blocked{}; sampling_metrics m{}; const auto before=observe(output_memory);
    CHECK(!fresh.materialize_view(old_view,blocked,options(output_memory,&source),m,e) && !blocked.memory && !m.selected_nodes && same(before,observe(output_memory)));
    CHECK(!old.materialize_view(view,blocked,options(output_memory,&source),m,e) && !blocked.memory && !m.selected_nodes && same(before,observe(output_memory))); }
  graph materialized{}; sampling_metrics m{}; REQUIRE(fresh.materialize_view(view,materialized,options(output_memory,&source),m,e));
  CHECK(m.selected_mutations==5 && fresh.verify(materialized,options(scratch,&source),e) && old.verify(materialized,options(scratch,&source),e));
  sampling_export_job exported{}; exported.sample=&sample; const saved export_entry{exported}; sampling_export_batch_metrics exports{};
  CHECK(!executor.run_exports(fresh,1979,"/nonexistent/ogi-ua-free-guard",&exported,1,exports,e) && e.code==errc::unsupported && !exports.started && export_entry.matches(exported));
  graph snapshot{}; spr_result moves[1]{}; sampling_spr_job spr{}; spr.sample=&sample; spr.snapshot=&snapshot; spr.moves=moves; spr.move_capacity=1;
  const saved spr_entry{spr}; sampling_spr_batch_metrics moved{};
  CHECK(!executor.run_spr(fresh,{1,2718,32},&spr,1,moved,e) && e.code==errc::unsupported && !moved.started && spr_entry.matches(spr) && !snapshot.memory && frozen.unchanged(source));
}
void activated_count_overflow() {
  // The sole UA record excludes the 2^64 unary family under the old cost.
  // Excluding UA admits it: exact minimum counts must fail, local ties remain usable.
  memory_budget source_memory{64*mib},old_memory{16*mib},preparation{16*mib},output_memory{16*mib},scratch{16*mib};
  graph source{},output{}; error e{}; REQUIRE(cg::emit(64,true,source,options(source_memory),e)); fitch_test::frozen frozen{source};
  minimum_mutation_plan old{},fresh{}; minimum_mutation_report r{};
  REQUIRE(old.initialize(source,options(old_memory,&source),policy::full_minimum_trees,r,e)); CHECK(r.minimum_mutations==0 && r.minimum_trees==1);
  CHECK(!fresh.initialize(source,options(preparation,&source),root_policy::exclude_ua,policy::full_minimum_trees,r,e) && e.code==errc::overflow &&
    r.attempted && !r.prepared && !fresh.usable() && !fresh.source() && !fresh.memory() && !preparation.current() && !r.budget_current_bytes && frozen.unchanged(source));
  REQUIRE(fresh.initialize(source,options(preparation,&source),root_policy::exclude_ua,r,e));
  CHECK(r.prepared && !r.count_payload_bytes && !r.minimum_trees && fresh.minimum_mutations()==0);
  tree_sampler sampler{}; REQUIRE(sampler.initialize(fresh,e)); sampling_metrics sample{};
  REQUIRE(sampler.sample(1979,12,output,options(output_memory,&source),sample,e));
  CHECK(sample.selected_mutations<=1 && sampler.verify(output,options(scratch,&source),e) && frozen.unchanged(source));
}
void trim_retirement() {
  memory_budget source_memory{32*mib},preparation{16*mib},output_memory{16*mib},scratch{16*mib},tiny{1}; graph survivor{}; error e{};
  {
    graph source{}; REQUIRE(emit(source,source_memory,e)); fitch_test::frozen frozen{source}; minimum_mutation_plan plan{}; minimum_mutation_report p{};
    REQUIRE(plan.initialize(source,options(preparation,&source),root_policy::exclude_ua,p,e)); const auto held=preparation.current();
    { graph failed{}; minimum_trim_report r{}; CHECK(!plan.trim(failed,options(tiny,&source),r,e) && r.attempted && !r.complete &&
      r.root_policy==root_policy::exclude_ua && plan.usable() && preparation.current()==held && frozen.unchanged(source)); }
    CHECK(!tiny.current()); minimum_trim_report r{}; REQUIRE(plan.trim(survivor,options(output_memory,&source),r,e));
    minimum_trim_validation_report verified{}; REQUIRE(plan.verify_trim(survivor,options(scratch,&source),verified,e));
    CHECK(r.complete && r.root_policy==root_policy::exclude_ua && r.minimum_mutations==2 && r.projection.selected_mutations==7 &&
      verified.complete && verified.root_policy==root_policy::exclude_ua && verified.minimum_mutations==2 &&
      preparation.current()==held && frozen.unchanged(source));
  }
  CHECK(!preparation.current()); sampling_consumer_metrics consumed{};
  CHECK(validate_semantics(survivor,options(scratch,&survivor),e) && validate_semantics_dense(survivor,options(scratch,&survivor),e) &&
    consume_graph(survivor,consumed,e) && consumed.mutations==7 && fitch_test::base(survivor,survivor.root,1)==1);
}
} // namespace
int main() {
  const policy policies[]{policy::local_edges,policy::full_minimum_trees};
  for (auto counting:policies) {
    invalid_and_fresh(counting); for (unsigned owner=0;owner<3;++owner) admission(owner,counting);
    partial_and_cancel(counting); view_binding(counting);
  }
  activated_count_overflow(); trim_retirement();
  if (!failures) puts("UA-free guards pass: invalid/ALL bindings unchanged, same-choice cross-policy views, one-table preparation/quota/cancel/retry, SOURCE/CTRL admission/aliases/join/reuse, newly admitted count overflow, raw payload/nonzero UA and owned trim/sample retirement");
  return failures ? 1 : 0;
}
