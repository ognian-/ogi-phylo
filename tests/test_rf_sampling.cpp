#include "rf_sampling_fixture.hpp"
#include <ogi_phylo/sampling_view.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace rf=rf_sampling_test;
namespace mt=minimum_test;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool value,int line) {
  if (!value) { fprintf(stderr,"RF sampling science assertion at %d\n",line); ++failures; }
}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
enum class example { tied,multiplicity,polytomy,cdf,unary };
fc::model fixture(example kind) {
  if (kind==example::tied) return rf::two();
  if (kind==example::multiplicity) return rf::enriched();
  if (kind==example::polytomy) return rf::star();
  if (kind==example::cdf) return rf::same_topology();
  return rf::unary();
}
void literals(const graph& source,const rf::oracle& all,example kind,rf_sampling_objective objective) {
  const bool maximum=objective==rf_sampling_objective::maximum_sum;
  CHECK(all.full.count==(kind==example::tied ? 2u : kind==example::unary ? 1u : 3u));
  CHECK(all.shift==(kind==example::tied ? 14 : kind==example::polytomy ? 19 : kind==example::unary ? 3 : 21));
  for (uint64_t i=0;i<all.full.count;++i) {
    const auto& tree=all.full.values[i]; int64_t wanted{};
    if (kind==example::tied) wanted=4;
    if (kind==example::multiplicity) wanted=tree.edges[0]==0 ? 8 : 4;
    if (kind==example::polytomy) wanted=tree.node_count==6 ? 4 : 6;
    if (kind==example::unary) wanted=-12;
    CHECK(all.sums[i]==wanted);
  }
  const int64_t optimal=kind==example::tied ? 4 : kind==example::multiplicity ? (maximum ? 8 : 4) :
    kind==example::polytomy ? (maximum ? 6 : 4) : kind==example::unary ? -12 : 0;
  CHECK(all.optimal==optimal);
  CHECK(all.count==(kind==example::tied ? 2u : kind==example::multiplicity ? (maximum ? 1u : 2u) :
    kind==example::polytomy ? (maximum ? 2u : 1u) : kind==example::cdf ? 3u : 1u));
  if (kind==example::multiplicity) {
    // Whole/root and singleton frequencies3, AB/CD1, AC/BD2. The two
    // genome-distinct AC nodes count together, with sibling multiplicity.
    CHECK(all.occurrences[15]==3 && all.occurrences[1]==3 && all.occurrences[2]==3 &&
      all.occurrences[4]==3 && all.occurrences[8]==3 && all.occurrences[3]==1 &&
      all.occurrences[12]==1 && all.occurrences[5]==2 && all.occurrences[10]==2);
  }
  if (kind==example::cdf) {
    CHECK(all.completions[1]==1 && all.completions[2]==2);
    CHECK(all.full.values[0].cost==0 && all.full.values[1].cost==4 && all.full.values[2].cost==5);
  }
  if (kind==example::unary) CHECK(all.occurrences[1]==3 && all.occurrences[1]>all.full.count);
  CHECK(source.root==0);
}
// Exact content check after the source and RF owner have retired. This uses
// the literal genotype/arc model and selected IDs, never a source pointer.
bool literal_owned(const graph& output,const fc::model& model,const mt::tree& expected) {
  if (!output.finalized || output.nodes.size()!=expected.node_count || output.edges.size()!=expected.edge_count ||
      output.mutations.size()!=expected.cost || output.alleles.size()!=expected.cost || output.reference_sequence.size!=3) return false;
  for (unsigned p=0;p<3;++p) if (output.strings[output.reference_sequence.offset+p]!='A') return false;
  for (uint64_t i=0;i<expected.node_count;++i) {
    const auto id=expected.nodes[i]; const auto& node=output.nodes[i];
    if (node.source_id!=int64_t(id) || node.kind!=(id==0 ? node_kind::ua : model.name[id] ? node_kind::leaf : node_kind::inner) ||
        fc::name(output,i)!=model.name[id] || node.label.size || node.annotation_count || node.sample_count!=uint64_t(bool(model.name[id]))) return false;
    for (int32_t p=1;p<=3;++p) if (fitch_test::base(output,i,p)!=model.state[id][p-1]) return false;
  }
  for (uint64_t i=0;i<expected.edge_count;++i) {
    const auto id=expected.edges[i]; const auto& edge=output.edges[i]; const auto& arc=model.arcs[id];
    if (edge.source_id!=int64_t(id) || output.nodes[edge.parent].source_id!=int64_t(arc.parent) ||
        output.nodes[edge.child].source_id!=int64_t(arc.child) || edge.clade!=arc.clade || fc::bits(edge.weight)!=fc::bits(arc.weight)) return false;
    uint64_t at{};
    for (int32_t p=1;p<=3;++p) {
      const auto from=model.state[arc.parent][p-1],to=model.state[arc.child][p-1]; if (from==to) continue;
      if (at>=edge.mutation_count) return false; const auto& mutation=output.mutations[edge.mutation_begin+at++];
      if (mutation.position!=p || mutation.parent!=from || !mutation.has_reference || mutation.reference ||
          mutation.allele_count!=1 || output.alleles[mutation.alleles_begin]!=to || mutation.chromosome.size) return false;
    }
    if (at!=edge.mutation_count) return false;
  }
  return true;
}
void science(example kind,rf_sampling_objective objective,bool counted) {
  constexpr auto storage=storage_backend::chain; constexpr auto mode=genome_mode::shared;
  const auto model=fixture(kind); const auto policy=counted ? minimum_sampling_policy::full_minimum_trees : minimum_sampling_policy::local_edges;
  const auto domain=objective==rf_sampling_objective::minimum_sum ? tree_sampling_domain::minimum_rf_sum : tree_sampling_domain::maximum_rf_sum;
  memory_budget survivor_memory{16*mib},scratch{16*mib}; graph survivor{}; mt::tree surviving{}; error err{};
  {
    memory_budget source_memory{32*mib},preparation_memory{8*mib},opposite_memory{8*mib}; graph source{};
    REQUIRE(rf::emit(model,source,rf::options(source_memory,storage,mode),err));
    rf::oracle all{}; REQUIRE(all.initialize(source,objective)); literals(source,all,kind,objective);
    fitch_test::frozen frozen{source}; rf_sampling_plan plan{}; rf_sampling_report prepared{};
    REQUIRE(plan.initialize(source,rf::options(preparation_memory,storage,mode,&source),objective,policy,prepared,err));
    CHECK(plan.usable() && plan.source()==&source && plan.memory()==&preparation_memory && plan.objective()==objective && plan.sampling_policy()==policy);
    CHECK(plan.represented_trees()==all.full.count && plan.shift_sum()==all.shift && plan.optimal_sum()==all.optimal &&
      plan.optimal_unshifted_sum()==all.optimal-all.shift && plan.optimal_trees()==(counted ? all.count : 0));
    CHECK(prepared.attempted && prepared.prepared && !prepared.cancelled && prepared.problem==errc::none &&
      prepared.objective==objective && prepared.policy==policy && prepared.source_nodes==model.nodes && prepared.source_edges==model.edges);
    CHECK(prepared.represented_trees==all.full.count && prepared.shift_sum==all.shift && prepared.optimal_sum==all.optimal &&
      prepared.optimal_unshifted_sum==all.optimal-all.shift && prepared.optimal_trees==(counted ? all.count : 0));
    CHECK(prepared.payload_bytes>=2*model.nodes*sizeof(int64_t) && prepared.budget_current_bytes==preparation_memory.current() &&
      prepared.budget_peak_bytes==preparation_memory.peak() && !preparation_memory.scratch_current());
    CHECK(counted ? prepared.count_payload_bytes>=model.nodes*sizeof(uint64_t) : !prepared.count_payload_bytes);
    tree_sampler sampler{}; REQUIRE(sampler.initialize(plan,err)); tree_sampler copied=sampler;
    CHECK(copied.minimum_policy() && !copied.edge_weight_policy() && copied.source()==&source &&
      copied.sampling_domain()==domain && copied.sampling_policy()==policy && copied.preparation_memory()==&preparation_memory);
    rf_sampling_plan opposite{}; rf_sampling_report opposite_report{};
    const auto other=objective==rf_sampling_objective::minimum_sum ? rf_sampling_objective::maximum_sum : rf_sampling_objective::minimum_sum;
    REQUIRE(opposite.initialize(source,rf::options(opposite_memory,storage,mode,&source),other,policy,opposite_report,err));
    tree_sampler wrong{}; REQUIRE(wrong.initialize(opposite,err));
    const auto held=preparation_memory.current(),allocations=preparation_memory.allocation_count();
    constexpr uint64_t ids[]{0,1,11,14};
    for (unsigned i=0;i<4;++i) {
      mt::tree expected{}; int64_t natural{}; REQUIRE(rf::choose(source,all,ids[i],counted,expected) && all.score(source,expected,natural));
      CHECK(natural==all.optimal);
      if (kind==example::cdf) {
        constexpr uint64_t local_records[]{4,0,0,0},full_records[]{4,0,5,4};
        CHECK(expected.cost==(counted ? full_records[i] : local_records[i]));
      }
      memory_budget output_memory{16*mib},view_memory{16*mib},materialized_memory{16*mib};
      graph output{},materialized{}; sampled_tree_view view{}; sampling_metrics sampled{},viewed{},copied_metrics{};
      sampling_validation_metrics verified{},view_verified{};
      REQUIRE(copied.sample(1979,ids[i],output,rf::options(output_memory,storage,mode,&source),sampled,err));
      CHECK(mt::exact(source,output,expected) && mt::observations(sampled,expected) && sampled.selected_rf_sum==natural && !sampled.selected_edge_weight);
      REQUIRE(sampler.verify(output,rf::options(scratch,storage,mode,&source),err,&verified)); CHECK(verified.selected_rf_sum==natural);
      if (kind==example::multiplicity || kind==example::polytomy)
        CHECK(!wrong.verify(output,rf::options(scratch,storage,mode,&source),err));
      REQUIRE(sampler.sample_view(1979,ids[i],view,rf::options(view_memory,storage,mode,&source),viewed,err));
      CHECK(view.minimum_policy() && view.sampling_domain()==domain && view.sampling_policy()==policy &&
        mt::observations(viewed,expected) && viewed.selected_rf_sum==natural && !viewed.selected_edge_weight);
      for (uint64_t n=0;n<expected.node_count;++n) CHECK(view.source_node_id(n)==expected.nodes[n]);
      for (uint64_t e=0;e<expected.edge_count;++e) CHECK(view.source_edge_id(e)==expected.edges[e]);
      REQUIRE(sampler.verify_view(view,rf::options(scratch,storage,mode,&source),err,&view_verified)); CHECK(view_verified.selected_rf_sum==natural);
      REQUIRE(sampler.materialize_view(view,materialized,rf::options(materialized_memory,storage,mode,&source),copied_metrics,err));
      CHECK(mt::exact(source,materialized,expected) && copied_metrics.selected_rf_sum==natural);
      REQUIRE(sampler.verify(materialized,rf::options(scratch,storage,mode,&source),err));
      if (!i) {
        // The two objectives remain different view policies even if every
        // physical completion ties (including the repeated unary fixture).
        sampling_validation_metrics rejected{};
        CHECK(!wrong.verify_view(view,rf::options(scratch,storage,mode,&source),err,&rejected) && !rejected.nodes);
        graph blocked{}; sampling_metrics blocked_metrics{};
        CHECK(!wrong.materialize_view(view,blocked,rf::options(survivor_memory,storage,mode,&source),blocked_metrics,err) &&
          !blocked.memory && !blocked_metrics.selected_nodes && !survivor_memory.current());
      }
      if (i==3) {
        REQUIRE(sampler.materialize_view(view,survivor,rf::options(survivor_memory,storage,mode,&source),copied_metrics,err));
        CHECK(mt::exact(source,survivor,expected)); surviving=expected;
      }
      CHECK(frozen.unchanged(source) && preparation_memory.current()==held && preparation_memory.allocation_count()==allocations);
    }
    if (kind==example::cdf) {
      // The root's first local ticket has two choices; the full-tree ticket
      // has three. Logical14 selects different physical genome completions.
      mt::tree local{},full{}; REQUIRE(rf::choose(source,all,14,false,local) && rf::choose(source,all,14,true,full));
      CHECK(local.edges[0]!=full.edges[0] && local.cost==0 && full.cost==4);
    }
  }
  CHECK(literal_owned(survivor,model,surviving));
  REQUIRE(validate_semantics(survivor,rf::options(scratch,storage,mode),err));
  REQUIRE(validate_semantics_dense(survivor,rf::options(scratch,storage,mode),err));
  sampling_consumer_metrics consumed{}; CHECK(consume_sample(survivor,consumed,err) && consumed.leaves==(kind==example::unary ? 1u : 4u));
}
void batch(uint32_t workers) {
  const auto storage=workers==1 ? storage_backend::chain : storage_backend::cdra;
  const auto mode=workers==1 ? genome_mode::shared : genome_mode::copied;
  const auto model=rf::enriched(); error err{};
  memory_budget memories[4]{memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib}};
  graph outputs[4]{}; mt::tree expected[4]{};
  {
    memory_budget source_memory{32*mib},controller{16*mib}; graph source{};
    REQUIRE(rf::emit(model,source,rf::options(source_memory,storage,mode),err));
    rf::oracle all{}; REQUIRE(all.initialize(source,rf_sampling_objective::minimum_sum));
    rf_sampling_plan plan{}; rf_sampling_report prepared{};
    REQUIRE(plan.initialize(source,rf::options(controller,storage,mode,&source),rf_sampling_objective::minimum_sum,
      minimum_sampling_policy::full_minimum_trees,prepared,err));
    tree_sampler sampler{}; REQUIRE(sampler.initialize(plan,err));
    const auto held=controller.current(); fitch_test::frozen frozen{source};
    sampled_tree_view views[4]{}; sampling_job jobs[4]{}; constexpr uint64_t ids[]{0,1,11,14};
    for (unsigned i=0;i<4;++i) {
      REQUIRE(rf::choose(source,all,ids[i],true,expected[i]));
      jobs[i].id=ids[i]; jobs[i].output=&outputs[i]; jobs[i].consume=true;
      jobs[i].options=rf::options(memories[i],storage,mode,&source);
    }
    jobs[2].mode=sampling_output_mode::source_view; jobs[2].view=&views[2]; jobs[2].output=nullptr;
    jobs[3].mode=sampling_output_mode::view_materialized; jobs[3].view=&views[3];
    sampling_batch_options options{.memory=&controller,.workers=workers,.aggregate_owned_bytes=uint64_t{1}<<30};
    sampling_executor_plan geometry{}; REQUIRE(sampling_executor::requirements(4,options,geometry,err));
    const auto reservation=source_memory.current()+controller.current()+64*mib+geometry.owned_bytes;
    options.aggregate_owned_bytes=reservation; sampling_batch_metrics observed{};
    REQUIRE(sample_batch(sampler,1979,jobs,4,options,observed,err));
    CHECK(observed.submitted==4 && observed.succeeded==4 && !observed.failed &&
      !observed.cancelled && observed.workers_used==workers && observed.aggregate_reserved_bytes==reservation);
    CHECK(controller.current()==held && prepared.represented_trees==3 && prepared.optimal_trees==2 && prepared.optimal_sum==4 &&
      sampler.preparation_memory()==&controller && frozen.unchanged(source));
    for (unsigned i=0;i<4;++i) {
      CHECK(jobs[i].status==sampling_job_status::succeeded && jobs[i].consumer.leaves==4 &&
        mt::observations(jobs[i].sampling,expected[i]) && jobs[i].sampling.selected_rf_sum==4 &&
        jobs[i].validation.selected_rf_sum==4);
      if (i!=2) CHECK(mt::exact(source,outputs[i],expected[i]));
      if (i>=2) {
        CHECK(views[i].sampling_domain()==tree_sampling_domain::minimum_rf_sum && jobs[i].projection_validation.selected_rf_sum==4);
        for (uint64_t e=0;e<expected[i].edge_count;++e) CHECK(views[i].source_edge_id(e)==expected[i].edges[e]);
      }
    }
  }
  memory_budget scratch{16*mib};
  for (unsigned i=0;i<4;++i) if (i!=2) {
    CHECK(literal_owned(outputs[i],model,expected[i]));
    REQUIRE(validate_semantics(outputs[i],rf::options(scratch,storage,mode),err));
    sampling_consumer_metrics consumed{}; CHECK(consume_sample(outputs[i],consumed,err) && consumed.leaves==4);
  }
}
} // namespace
int main() {
  constexpr example examples[]{example::tied,example::multiplicity,example::polytomy,example::cdf,example::unary};
  for (auto kind:examples) for (unsigned maximum=0;maximum<2;++maximum) for (unsigned counted=0;counted<2;++counted)
    science(kind,maximum ? rf_sampling_objective::maximum_sum : rf_sampling_objective::minimum_sum,counted);
  batch(1); batch(4); return failures ? 1 : 0;
}
