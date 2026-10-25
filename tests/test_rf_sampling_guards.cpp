#include "rf_sampling_fixture.hpp"
#include "counted_sampling_guard_fixture.hpp"
#include <ogi_phylo/sampling_export.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <stdio.h>
#include <string.h>

using namespace ogi_phylo;
namespace rf=rf_sampling_test;
namespace cg=counted_guard_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using objective=rf_sampling_objective;
using policy=minimum_sampling_policy;
constexpr objective objectives[]{objective::minimum_sum,objective::maximum_sum};
constexpr policy policies[]{policy::local_edges,policy::full_minimum_trees};
int failures{};
void check(bool value,int line) {
  if (!value) { fprintf(stderr,"RF sampling guard at %d\n",line); ++failures; }
}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
template<class T> struct saved {
  uint8_t bytes[sizeof(T)]{};
  explicit saved(const T& value) { memcpy(bytes,&value,sizeof(value)); }
  bool matches(const T& value) const { return !memcmp(bytes,&value,sizeof(value)); }
};
struct ledger { uint64_t current,peak,allocations,copies,scratch,scratch_peak; };
ledger observe(const memory_budget& memory) {
  return {memory.current(),memory.peak(),memory.allocation_count(),memory.tracked_copy_bytes(),
          memory.scratch_current(),memory.scratch_peak()};
}
bool same(ledger left,ledger right) { return !memcmp(&left,&right,sizeof(left)); }
load_options options(memory_budget& memory) {
  return rf::options(memory,storage_backend::cdra,genome_mode::shared);
}
int64_t optimum(objective selected) { return selected==objective::minimum_sum ? 4 : 8; }
tree_sampling_domain domain(objective selected) {
  return selected==objective::minimum_sum ? tree_sampling_domain::minimum_rf_sum : tree_sampling_domain::maximum_rf_sum;
}

void fresh_preparation(objective selected,policy counting) {
  memory_budget source_memory{32*mib},preparation{16*mib},scratch{16*mib},output_memory{16*mib};
  graph survivor{}; error e{};
  {
    graph source{};
    REQUIRE(rf::emit(rf::enriched(),source,options(source_memory),e));
    fitch_test::frozen frozen{source};
    rf_sampling_plan plan{},unready{}; rf_sampling_report report{}; tree_sampler sampler{};
    CHECK(!sampler.initialize(unready,e) && !sampler.usable() && !sampler.minimum_policy());
    report.represented_trees=77; report.optimal_sum=-123;
    const saved entry{report}; const auto before=observe(preparation);
    CHECK(!plan.initialize(source,options(preparation),objective(255),counting,report,e) &&
          e.code==errc::invalid_graph && entry.matches(report) && same(before,observe(preparation)) && !plan.usable());
    CHECK(!plan.initialize(source,options(preparation),selected,policy(255),report,e) &&
          e.code==errc::invalid_graph && entry.matches(report) && same(before,observe(preparation)) && !plan.usable());
    memory_budget tiny{1};
    CHECK(!plan.initialize(source,options(tiny),selected,counting,report,e) && e.code==errc::resource_limit &&
          report.attempted && !report.prepared && !plan.usable() && !plan.source() && !plan.memory() &&
          !tiny.current() && !report.budget_current_bytes && frozen.unchanged(source));
    ogi::stop_source stop{}; REQUIRE(stop.request_stop());
    CHECK(!plan.initialize(source,options(preparation),selected,counting,report,e,stop.get_token()) &&
          report.attempted && report.cancelled && !report.prepared && !plan.usable() && !plan.source() &&
          !plan.memory() && !preparation.current() && !report.budget_current_bytes && frozen.unchanged(source));
    REQUIRE(plan.initialize(source,options(preparation),selected,counting,report,e));
    const auto held=preparation.current();
    CHECK(report.attempted && report.prepared && !report.cancelled && plan.usable() && plan.source()==&source &&
          plan.memory()==&preparation && plan.objective()==selected && plan.sampling_policy()==counting &&
          plan.represented_trees()==3 && report.represented_trees==3 && plan.optimal_sum()==optimum(selected) &&
          report.optimal_sum==optimum(selected) && plan.optimal_unshifted_sum()+plan.shift_sum()==plan.optimal_sum() &&
          report.optimal_unshifted_sum==plan.optimal_unshifted_sum() && report.shift_sum==plan.shift_sum() &&
          report.payload_bytes>=16*source.nodes.size() && report.budget_current_bytes==held &&
          held==report.payload_bytes+report.count_payload_bytes+(counting==policy::local_edges ? 32u : 48u) &&
          report.temporary_payload_bytes && report.leaf_set_nodes && !preparation.scratch_current() && frozen.unchanged(source));
    if (counting==policy::local_edges)
      CHECK(!plan.optimal_trees() && !report.optimal_trees && !report.count_payload_bytes);
    else
      CHECK(plan.optimal_trees()==(selected==objective::minimum_sum ? 2u : 1u) &&
            report.optimal_trees==plan.optimal_trees() && report.count_payload_bytes>=8*source.nodes.size());
    rf_sampling_report twice{};
    CHECK(!plan.initialize(source,options(preparation),selected,counting,twice,e) && !twice.attempted &&
          plan.usable() && plan.optimal_sum()==optimum(selected) && preparation.current()==held);
    REQUIRE(sampler.initialize(plan,e));
    CHECK(sampler.minimum_policy() && !sampler.edge_weight_policy() && sampler.sampling_domain()==domain(selected) &&
          sampler.sampling_policy()==counting && sampler.preparation_memory()==&preparation);
    tree_sampler copied=sampler;
    CHECK(!copied.initialize(source,options(scratch),e) && copied.source()==&source && copied.sampling_domain()==domain(selected));
    {
      graph failed{}; sampling_metrics sample{};
      CHECK(!copied.sample(1979,12,failed,options(tiny),sample,e) && plan.usable() &&
            preparation.current()==held && frozen.unchanged(source));
    }
    CHECK(!tiny.current());
    sampling_metrics sampled{};
    REQUIRE(copied.sample(1979,12,survivor,options(output_memory),sampled,e));
    sampling_validation_metrics verified{};
    CHECK(sampled.selected_rf_sum==optimum(selected) && !sampled.selected_edge_weight &&
          copied.verify(survivor,options(scratch),e,&verified) && verified.selected_rf_sum==sampled.selected_rf_sum &&
          preparation.current()==held && frozen.unchanged(source));
  }
  CHECK(!preparation.current());
  sampling_consumer_metrics consumed{};
  CHECK(validate_semantics(survivor,options(scratch),e) && validate_semantics_dense(survivor,options(scratch),e) &&
        consume_sample(survivor,consumed,e) && consumed.leaves==4);
}

void exact_preparation_quota() {
  memory_budget source_memory{32*mib},probe{16*mib}; graph source{}; error e{};
  REQUIRE(rf::emit(rf::enriched(),source,options(source_memory),e));
  fitch_test::frozen frozen{source}; uint64_t peak{};
  {
    rf_sampling_plan plan{}; rf_sampling_report report{};
    REQUIRE(plan.initialize(source,options(probe),objective::minimum_sum,policy::full_minimum_trees,report,e));
    peak=probe.peak(); CHECK(peak>probe.current() && peak==report.budget_peak_bytes && !probe.scratch_current());
  }
  REQUIRE(peak && !probe.current());
  memory_budget short_memory{peak-1},exact_memory{peak}; rf_sampling_plan retry{}; rf_sampling_report report{};
  CHECK(!retry.initialize(source,options(short_memory),objective::minimum_sum,policy::full_minimum_trees,report,e) &&
        e.code==errc::resource_limit && report.attempted && !report.prepared && !retry.usable() &&
        !retry.source() && !retry.memory() && !short_memory.current() && !short_memory.scratch_current() &&
        !report.budget_current_bytes && frozen.unchanged(source));
  REQUIRE(retry.initialize(source,options(exact_memory),objective::minimum_sum,policy::full_minimum_trees,report,e));
  CHECK(report.prepared && report.optimal_sum==4 && report.optimal_trees==2 && exact_memory.peak()==peak &&
        report.budget_peak_bytes==peak && !exact_memory.scratch_current() && frozen.unchanged(source));
}

void name_profile() {
  // Compatibility names take precedence; without one, the first ordinary
  // sample supplies the scalar identity. Source labels never invent a name.
  for (unsigned variant=0;variant<5;++variant) {
    memory_budget source_memory{32*mib},preparation{16*mib}; graph source{}; error e{};
    REQUIRE(rf::emit(rf::two(),source,options(source_memory),e));
    auto& leaf=source.nodes[7];
    if (variant==0) { leaf.compat_sample_present=false; leaf.sample_count=0; }
    if (variant==1) leaf.compat_sample={};
    if (variant==2) leaf.compat_sample=source.nodes[8].compat_sample;
    if (variant==3) leaf.compat_sample_present=false;
    if (variant==4) source.samples[leaf.samples_begin]=source.nodes[8].compat_sample;
    fitch_test::frozen frozen{source}; rf_sampling_plan plan{}; rf_sampling_report report{};
    const bool accepted=variant>=3;
    CHECK(plan.initialize(source,options(preparation),objective::minimum_sum,report,e)==accepted);
    if (accepted)
      CHECK(report.prepared && plan.usable() && plan.represented_trees()==2 && plan.optimal_sum()==4);
    else {
      CHECK(e.code==errc::unsupported && report.attempted && !report.prepared && !plan.usable() &&
            !plan.source() && !plan.memory() && !preparation.current() && !report.budget_current_bytes && frozen.unchanged(source));
      leaf.compat_sample_present=true; leaf.compat_sample=source.samples[leaf.samples_begin]; leaf.sample_count=1;
      REQUIRE(plan.initialize(source,options(preparation),objective::minimum_sum,report,e));
      CHECK(report.prepared && plan.optimal_sum()==4);
      continue; // The explicit repair deliberately changes this source snapshot.
    }
    CHECK(frozen.unchanged(source));
  }
}

void checked_count_and_score(unsigned choices) {
  // Each of n named singleton clades has two distinct unary paths. There are
  // 2^n physical trees; singleton occurrence counts are 2T, the real-root
  // count is T. Thus shift=(2n+1)T, unshifted=-(6n+1)T, natural=-4nT.
  // n54 fits int64 exactly; n55 overflows the signed DP sum while T still
  // fits uint64. n63 exceeds the represented-tree signed range, and n64
  // overflows the ALL physical count before RF publication.
  memory_budget source_memory{64*mib},preparation{16*mib},output_memory{16*mib},scratch{16*mib},repair_memory{16*mib};
  graph source{},output{},repaired{}; error e{};
  REQUIRE(cg::emit(choices,false,source,options(source_memory),e));
  fitch_test::frozen frozen{source}; rf_sampling_plan plan{}; rf_sampling_report report{};
  const bool accepted=choices==54;
  CHECK(plan.initialize(source,options(preparation),objective::minimum_sum,policy::full_minimum_trees,report,e)==accepted);
  if (!accepted) {
    CHECK(e.code==errc::overflow && report.attempted && !report.prepared && !plan.usable() && !plan.source() &&
          !plan.memory() && !preparation.current() && !preparation.scratch_current() && !report.budget_current_bytes &&
          frozen.unchanged(source));
    if (choices==55)
      CHECK(report.represented_trees==(uint64_t{1}<<55) && report.shift_sum==int64_t(111*(uint64_t{1}<<55)) &&
            report.dp_nodes && !report.count_payload_bytes && !strcmp(e.message,"RF clade DP signed range overflow"));
    if (choices==63)
      CHECK(report.represented_trees==(uint64_t{1}<<63) && !report.dp_nodes &&
            !strcmp(e.message,"RF represented-tree signed range overflow"));
    if (choices==64)
      CHECK(!report.represented_trees && !report.dp_nodes && !strcmp(e.message,"RF all-tree product count overflow"));
    // A failed signed/count candidate remains a fresh owner for another source.
    REQUIRE(rf::emit(rf::two(),repaired,options(repair_memory),e));
    REQUIRE(plan.initialize(repaired,options(preparation),objective::maximum_sum,report,e));
    CHECK(plan.represented_trees()==2 && plan.optimal_sum()==4 && frozen.unchanged(source));
    return;
  }
  const uint64_t trees=uint64_t{1}<<54;
  CHECK(plan.represented_trees()==trees && report.represented_trees==trees && plan.optimal_trees()==trees &&
        report.optimal_trees==trees && plan.shift_sum()==int64_t(109*trees) &&
        plan.optimal_unshifted_sum()==-int64_t(325*trees) && plan.optimal_sum()==-int64_t(216*trees));
  tree_sampler sampler{}; REQUIRE(sampler.initialize(plan,e)); sampling_metrics sample{};
  REQUIRE(sampler.sample(1979,12,output,options(output_memory),sample,e));
  CHECK(sample.rng_draws==54 && sample.selected_rf_sum==-int64_t(216*trees) &&
        sampler.verify(output,options(scratch),e) && cg::all_a(output,choices,scratch,e) && frozen.unchanged(source));
}

void admission(unsigned owner,objective selected,policy counting) {
  memory_budget source_memory{32*mib},controller{16*mib},third{16*mib}; graph source{}; error e{};
  REQUIRE(rf::emit(rf::two(),source,options(source_memory),e));
  auto& preparation=owner==0 ? source_memory : owner==1 ? controller : third;
  rf_sampling_plan plan{}; rf_sampling_report prepared{};
  REQUIRE(plan.initialize(source,options(preparation),selected,counting,prepared,e));
  tree_sampler sampler{}; REQUIRE(sampler.initialize(plan,e)); fitch_test::frozen frozen{source};
  memory_budget memories[2]{memory_budget{16*mib},memory_budget{16*mib}}; graph outputs[2]{}; sampling_job jobs[2]{};
  for (unsigned i=0;i<2;++i) { jobs[i].id=12+i; jobs[i].output=&outputs[i]; jobs[i].options=options(memories[i]); }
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
    CHECK(jobs[i].sampling.selected_rf_sum==4 && jobs[i].validation.selected_rf_sum==4 && sampler.verify(outputs[i],options(third),e));
}

void partial_and_cancel(objective selected,policy counting) {
  memory_budget source_memory{32*mib},controller{16*mib},tiny{1},scratch{16*mib}; graph source{}; error e{};
  REQUIRE(rf::emit(rf::enriched(),source,options(source_memory),e));
  rf_sampling_plan plan{}; rf_sampling_report prepared{};
  REQUIRE(plan.initialize(source,options(controller),selected,counting,prepared,e));
  tree_sampler sampler{}; REQUIRE(sampler.initialize(plan,e)); fitch_test::frozen frozen{source};
  ogi::stop_source stop{};
  sampling_batch_options batch{.memory=&controller,.workers=4,.aggregate_owned_bytes=128*mib,.cancellation=stop.get_token()};
  const auto held=controller.current();
  {
    sampling_executor executor{}; REQUIRE(executor.initialize(2,batch,e));
    const auto runtime=controller.current(); sampling_batch_metrics report{};
    {
      memory_budget good_memory{16*mib}; graph failed{},good{}; sampling_job jobs[2]{};
      jobs[0].id=14; jobs[0].output=&failed; jobs[0].options=options(tiny);
      jobs[1].id=12; jobs[1].output=&good; jobs[1].options=options(good_memory);
      CHECK(!executor.run(sampler,1979,jobs,2,report,e) && report.failed==1 && report.succeeded==1 && !report.cancelled &&
            jobs[0].status==sampling_job_status::failed && jobs[1].status==sampling_job_status::succeeded &&
            jobs[0].problem.code==errc::resource_limit && jobs[1].sampling.selected_rf_sum==optimum(selected) &&
            sampler.verify(good,options(scratch),e) && plan.usable() && controller.current()==runtime && frozen.unchanged(source));
    }
    CHECK(!tiny.current());
    for (unsigned cancelled=0;cancelled<2;++cancelled) {
      memory_budget memories[2]{memory_budget{16*mib},memory_budget{16*mib}}; graph outputs[2]{}; sampling_job jobs[2]{};
      for (unsigned i=0;i<2;++i) { jobs[i].id=12+i; jobs[i].output=&outputs[i]; jobs[i].options=options(memories[i]); }
      if (cancelled) REQUIRE(stop.request_stop());
      const bool result=executor.run(sampler,1979,jobs,2,report,e);
      if (cancelled)
        CHECK(!result && report.cancelled==2 && !report.failed && !report.succeeded && !outputs[0].memory && !outputs[1].memory);
      else
        CHECK(result && report.succeeded==2 && !report.failed && jobs[0].sampling.selected_rf_sum==optimum(selected) &&
              jobs[1].sampling.selected_rf_sum==optimum(selected));
      CHECK(controller.current()==runtime && plan.usable() && frozen.unchanged(source));
    }
  }
  CHECK(controller.current()==held && !tiny.current());
}

void mixed_batch(objective selected,policy counting) {
  memory_budget source_memory{32*mib},controller{16*mib},scratch{16*mib}; graph source{}; error e{};
  REQUIRE(rf::emit(rf::enriched(),source,options(source_memory),e));
  rf_sampling_plan plan{}; rf_sampling_report prepared{};
  REQUIRE(plan.initialize(source,options(controller),selected,counting,prepared,e));
  tree_sampler sampler{}; REQUIRE(sampler.initialize(plan,e)); fitch_test::frozen frozen{source};
  memory_budget memories[3]{memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib}};
  graph outputs[2]{}; sampled_tree_view views[2]{}; sampling_job jobs[3]{};
  for (unsigned i=0;i<3;++i) { jobs[i].id=12+i; jobs[i].options=options(memories[i]); }
  jobs[0].output=&outputs[0];
  jobs[1].mode=sampling_output_mode::source_view; jobs[1].view=&views[0];
  jobs[2].mode=sampling_output_mode::view_materialized; jobs[2].view=&views[1]; jobs[2].output=&outputs[1];
  sampling_batch_options batch{.memory=&controller,.workers=4,.aggregate_owned_bytes=128*mib};
  sampling_batch_metrics report{}; const auto held=controller.current();
  jobs[2].view=jobs[1].view;
  const saved aliases{jobs};
  CHECK(!sample_batch(sampler,1979,jobs,3,batch,report,e) && aliases.matches(jobs) && !outputs[0].memory &&
        !outputs[1].memory && !views[0].usable() && !views[1].usable() && controller.current()==held && frozen.unchanged(source));
  jobs[2].view=&views[1];
  REQUIRE(sample_batch(sampler,1979,jobs,3,batch,report,e));
  CHECK(report.succeeded==3 && !report.failed && report.workers_used==4 && controller.current()==held && frozen.unchanged(source));
  for (unsigned i=0;i<3;++i)
    CHECK(jobs[i].status==sampling_job_status::succeeded && jobs[i].sampling.selected_rf_sum==optimum(selected) &&
          jobs[i].validation.selected_rf_sum==optimum(selected));
  CHECK(jobs[2].materialization.selected_rf_sum==optimum(selected) &&
        sampler.verify_view(views[0],options(scratch),e) && sampler.verify_view(views[1],options(scratch),e) &&
        sampler.verify(outputs[0],options(scratch),e) && sampler.verify(outputs[1],options(scratch),e));
}

void view_fences(policy counting) {
  memory_budget source_memory{32*mib},controller{16*mib},other_preparation{16*mib},view_memory{16*mib},output_memory{16*mib},scratch{16*mib};
  graph source{}; error e{}; REQUIRE(rf::emit(rf::enriched(),source,options(source_memory),e));
  rf_sampling_plan minimum{},maximum{},other_count{}; rf_sampling_report prepared{};
  REQUIRE(minimum.initialize(source,options(controller),objective::minimum_sum,counting,prepared,e));
  REQUIRE(maximum.initialize(source,options(other_preparation),objective::maximum_sum,counting,prepared,e));
  REQUIRE(other_count.initialize(source,options(other_preparation),objective::minimum_sum,
          counting==policy::local_edges ? policy::full_minimum_trees : policy::local_edges,prepared,e));
  tree_sampler sampler{},opposite{},different_policy{};
  REQUIRE(sampler.initialize(minimum,e) && opposite.initialize(maximum,e) && different_policy.initialize(other_count,e));
  fitch_test::frozen frozen{source}; sampled_tree_view view{}; sampling_job sample{};
  sample.id=12; sample.mode=sampling_output_mode::source_view; sample.view=&view; sample.options=options(view_memory);
  sampling_batch_options batch{.memory=&controller,.workers=1,.aggregate_owned_bytes=128*mib};
  sampling_executor executor{}; REQUIRE(executor.initialize(1,batch,e)); sampling_batch_metrics report{};
  REQUIRE(executor.run(sampler,1979,&sample,1,report,e));
  CHECK(view.minimum_policy() && view.sampling_domain()==tree_sampling_domain::minimum_rf_sum &&
        view.sampling_policy()==counting && sample.sampling.selected_rf_sum==4 && sample.validation.selected_rf_sum==4 &&
        sampler.verify_view(view,options(scratch),e));
  sampling_consumer_metrics before{},after{}; REQUIRE(consume_sample(view,before,e));
  const auto owned=view_memory.current();
  for (unsigned variant=0;variant<2;++variant) {
    auto& mismatch=variant ? different_policy : opposite;
    sampling_validation_metrics verified{};
    CHECK(!mismatch.verify_view(view,options(scratch),e,&verified) && !verified.nodes);
    graph blocked{}; sampling_metrics sampled{};
    CHECK(!mismatch.materialize_view(view,blocked,options(output_memory),sampled,e) && !blocked.memory && !sampled.selected_nodes);
  }
  sampling_metrics sampled{};
  CHECK(!sampler.sample_view(1979,12,view,options(view_memory),sampled,e) && view.usable() && view_memory.current()==owned);
  REQUIRE(consume_sample(view,after,e));
  CHECK(before.nodes==after.nodes && before.edges==after.edges && before.signature==after.signature);
  graph materialized{};
  REQUIRE(sampler.materialize_view(view,materialized,options(output_memory),sampled,e));
  CHECK(sampled.selected_rf_sum==4 && sampler.verify(materialized,options(scratch),e));
  CHECK(!opposite.verify(materialized,options(scratch),e));
  sampling_export_job exported{}; exported.sample=&sample; const saved export_entry{exported}; sampling_export_batch_metrics exported_report{};
  CHECK(!executor.run_exports(sampler,1979,"/nonexistent/ogi-rf-guard",&exported,1,exported_report,e) &&
        e.code==errc::unsupported && !exported_report.started && export_entry.matches(exported));
  graph snapshot{}; spr_result moves[1]{}; sampling_spr_job spr{};
  spr.sample=&sample; spr.snapshot=&snapshot; spr.moves=moves; spr.move_capacity=1;
  const saved spr_entry{spr}; sampling_spr_batch_metrics moved{};
  CHECK(!executor.run_spr(sampler,{1,2718,32},&spr,1,moved,e) && e.code==errc::unsupported && !moved.started &&
        spr_entry.matches(spr) && !snapshot.memory && frozen.unchanged(source));
}
} // namespace

int main() {
  for (auto selected:objectives) for (auto counting:policies) {
    fresh_preparation(selected,counting);
    for (unsigned owner=0;owner<3;++owner) admission(owner,selected,counting);
    partial_and_cancel(selected,counting);
    mixed_batch(selected,counting);
  }
  exact_preparation_quota(); name_profile();
  checked_count_and_score(54); checked_count_and_score(55); checked_count_and_score(63); checked_count_and_score(64);
  for (auto counting:policies) view_fences(counting);
  if (!failures) puts("RF sampling guards pass: staged exact signed/count preparation, invalid enums and scalar-name profile, quota/cancel/retry, frozen source and owned retirement, SOURCE/CTRL admission and aliases, partial join/reuse, objective/policy view fences");
  return failures ? 1 : 0;
}
