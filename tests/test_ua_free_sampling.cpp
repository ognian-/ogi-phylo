#include "ua_free_sampling_fixture.hpp"
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/fitch.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace uf=ua_free_sampling_test;
namespace mt=minimum_test;
namespace um=uniform_minimum_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using root_policy=mutation_record_root_policy;
int failures{};
void check(bool v,int line) { if (!v) { fprintf(stderr,"UA-free sampling science assertion at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
struct frozen_owner {
  alignas(fitch_test::frozen) unsigned char bytes[sizeof(fitch_test::frozen)]{}; fitch_test::frozen* value{};
  ~frozen_owner() { if (value) value->~frozen(); }
  void capture(const graph& g) { value=::new(bytes) fitch_test::frozen{g}; }
};
bool literal_genomes(const graph& g,const mt::model& model,bool reorder) {
  if (!g.finalized || g.nodes[g.root].source_id!=int64_t(uf::node_id(model,0,reorder))) return false;
  for (uint64_t n=0;n<g.nodes.size();++n) {
    uint64_t logical{}; while (logical<model.nodes && g.nodes[n].source_id!=int64_t(uf::node_id(model,logical,reorder))) ++logical;
    if (logical==model.nodes) return false; uint64_t entries{};
    for (int32_t p=1;p<=3;++p) { if (fitch_test::base(g,n,p)!=model.state[logical][p-1]) return false; entries+=model.state[logical][p-1]!=0; }
    if (g.nodes[n].genome.count!=entries) return false;
  }
  return true;
}
bool exact_union(const graph& source,const graph& out,const uf::oracle& all) {
  uint64_t nodes{},edges{},records{},alleles{}; bool seen_nodes[mt::node_cap]{},seen_edges[mt::edge_cap]{};
  for (uint64_t n=0;n<source.nodes.size();++n) nodes+=all.nodes[n];
  for (uint64_t e=0;e<source.edges.size();++e) if (all.edges[e]) {
    ++edges; records+=source.edges[e].mutation_count;
    for (uint64_t m=0;m<source.edges[e].mutation_count;++m) alleles+=source.mutations[source.edges[e].mutation_begin+m].allele_count;
  }
  if (out.nodes.size()!=nodes || out.edges.size()!=edges || out.mutations.size()!=records || out.alleles.size()!=alleles ||
      !sampling_test::exact_payloads(source,out) || out.strings.size()!=source.strings.size()) return false;
  for (uint64_t i=0;i<source.strings.size();++i) if (source.strings[i]!=out.strings[i]) return false;
  for (uint64_t n=0;n<nodes;++n) {
    const auto id=out.nodes[n].source_id;
    if (id<0 || uint64_t(id)>=source.nodes.size() || !all.nodes[id] || seen_nodes[id]) return false; seen_nodes[id]=true;
    auto a=source.genome_storage.begin(source.nodes[id].genome),b=out.genome_storage.begin(out.nodes[n].genome);
    for (;;) { genome_entry x{},y{}; const auto ax=source.genome_storage.next(a,x),by=out.genome_storage.next(b,y);
      if (ax!=by) return false; if (!ax) break; if (x.position!=y.position || x.base!=y.base) return false; }
  }
  for (uint64_t e=0;e<edges;++e) { const auto id=out.edges[e].source_id;
    if (id<0 || uint64_t(id)>=source.edges.size() || !all.edges[id] || seen_edges[id]) return false; seen_edges[id]=true; }
  return true;
}
void literals(const graph& source,uf::kind kind,bool exclude,bool noops,const uf::oracle& all) {
  CHECK(all.worlds.count==(kind==uf::kind::cdf ? 4u : 2u));
  if (kind==uf::kind::cdf) {
    CHECK(all.minimum==uint64_t(!exclude) && all.optimal==4); return;
  }
  const bool tied=kind==uf::kind::tied,boundary=kind==uf::kind::boundary;
  const uint64_t expected=exclude ? (tied ? 6 : 5) : (boundary ? 8 : tied ? 6 : 7);
  CHECK(all.minimum==expected && all.optimal==(exclude ? (tied ? 2u : 1u) : (boundary ? 2u : 1u)));
  for (uint64_t i=0;i<all.worlds.count;++i) {
    const auto& tree=all.worlds.values[i]; const auto root=source.edges[tree.edges[0]].child;
    const bool ccc=fitch_test::base(source,root,2)==1;
    const auto full=ccc ? (tied ? 9u : 8u)+2*uint64_t(noops) : (boundary ? 8u : tied ? 6u : 7u);
    const auto selected=exclude ? (ccc ? (tied ? 6u : 5u) : (tied ? 6u : 7u)) : full;
    CHECK(tree.cost==selected);
  }
}
void fresh_fitch(const graph& sample,const mt::model& model,storage_backend storage,genome_mode genomes,error& e) {
  memory_budget setup{16*mib},output_memory{16*mib},scratch{16*mib}; graph assigned{}; tree_fitch fitch{};
  REQUIRE(fitch.initialize(sample,uf::options(setup,storage,genomes,&sample),e)); fitch_metrics r{};
  REQUIRE(fitch.reassign(assigned,uf::options(output_memory,storage,genomes,&sample),{2,8,1000000},r,e));
  const auto expected=uf::fitch_score(model); CHECK(r.score==expected && assigned.mutations.size()==expected);
  REQUIRE(fitch.verify(assigned,uf::options(scratch,storage,genomes,&sample),{2,8,1000000},e));
  for (int32_t p=1;p<=3;++p) CHECK(fitch_test::base(assigned,assigned.root,p)==model.state[0][p-1]);
}
void science(uf::kind kind,bool exclude,bool counted,bool reorder=false,bool noops=false) {
  const auto storage=reorder ? storage_backend::cdra : storage_backend::chain;
  const auto genomes=reorder ? genome_mode::copied : genome_mode::shared;
  const auto model=uf::model(kind); const auto root=exclude ? root_policy::exclude_ua : root_policy::include_ua;
  const auto choice=counted ? minimum_sampling_policy::full_minimum_trees : minimum_sampling_policy::local_edges;
  memory_budget sample_memory{16*mib},trim_memory{16*mib},scratch{16*mib}; graph survivor{},trimmed{};
  frozen_owner saved_sample{},saved_trim{}; error e{};
  {
    memory_budget source_memory{32*mib},controller{16*mib},opposite_memory{8*mib}; graph source{};
    REQUIRE(uf::emit(model,source,uf::options(source_memory,storage,genomes),e,reorder,noops));
    CHECK(source.root==uf::node_id(model,0,reorder)); uf::oracle all{}; REQUIRE(all.initialize(source,exclude)); literals(source,kind,exclude,noops,all);
    fitch_test::frozen frozen{source}; minimum_mutation_plan plan{}; minimum_mutation_report prepared{};
    const auto prepared_ok=exclude ? plan.initialize(source,uf::options(controller,storage,genomes,&source),root,choice,prepared,e)
      : plan.initialize(source,uf::options(controller,storage,genomes,&source),choice,prepared,e);
    REQUIRE(prepared_ok);
    CHECK(plan.root_policy()==root && prepared.root_policy==root && plan.minimum_mutations()==all.minimum && prepared.minimum_mutations==all.minimum &&
      prepared.dp_nodes==model.nodes && prepared.dp_edges==model.edges && prepared.prepared &&
      prepared.minimum_trees==(counted ? all.optimal : 0) && plan.minimum_trees()==prepared.minimum_trees && prepared.policy==choice);
    tree_sampler sampler{}; REQUIRE(sampler.initialize(plan,e)); CHECK(sampler.root_policy()==root && sampler.minimum_policy() && sampler.preparation_memory()==&controller);
    minimum_mutation_plan opposite{}; minimum_mutation_report other{};
    REQUIRE(opposite.initialize(source,uf::options(opposite_memory,storage,genomes,&source),exclude ? root_policy::include_ua : root_policy::exclude_ua,choice,other,e));
    tree_sampler wrong{}; REQUIRE(wrong.initialize(opposite,e));
    const auto held=controller.current(),allocations=controller.allocation_count(); constexpr uint64_t ids[]{0,1,3,14};
    for (unsigned i=0;i<4;++i) {
      mt::tree expected{}; REQUIRE(all.choose(source,kind,ids[i],counted,expected));
      memory_budget owned_memory{16*mib},view_memory{16*mib},materialized_memory{16*mib}; graph owned{},materialized{};
      sampled_tree_view view{}; sampling_metrics selected{},viewed{},copied{}; sampling_validation_metrics verified{};
      REQUIRE(sampler.sample(1979,ids[i],owned,uf::options(owned_memory,storage,genomes,&source),selected,e));
      CHECK(mt::exact(source,owned,expected) && mt::observations(selected,expected) && !selected.selected_edge_weight && !selected.selected_rf_sum);
      REQUIRE(sampler.verify(owned,uf::options(scratch,storage,genomes,&source),e));
      REQUIRE(sampler.sample_view(1979,ids[i],view,uf::options(view_memory,storage,genomes,&source),viewed,e));
      CHECK(view.root_policy()==root && view.minimum_policy() && view.sampling_domain()==tree_sampling_domain::minimum_records && mt::observations(viewed,expected));
      for (uint64_t n=0;n<expected.node_count;++n) CHECK(view.source_node_id(n)==expected.nodes[n]);
      for (uint64_t a=0;a<expected.edge_count;++a) CHECK(view.source_edge_id(a)==expected.edges[a]);
      REQUIRE(sampler.verify_view(view,uf::options(scratch,storage,genomes,&source),e,&verified));
      CHECK(!wrong.verify_view(view,uf::options(scratch,storage,genomes,&source),e));
      graph blocked{}; CHECK(!wrong.materialize_view(view,blocked,uf::options(materialized_memory,storage,genomes,&source),copied,e) && !blocked.memory);
      REQUIRE(sampler.materialize_view(view,materialized,uf::options(materialized_memory,storage,genomes,&source),copied,e));
      CHECK(mt::exact(source,materialized,expected) && mt::observations(copied,expected));
      REQUIRE(sampler.verify(materialized,uf::options(scratch,storage,genomes,&source),e));
      if (kind==uf::kind::reversal && exclude) CHECK(expected.cost==(noops ? 10u : 8u) && all.minimum==5);
      if (kind==uf::kind::cdf) {
        constexpr uint64_t local[]{1,0,3,0},full[]{1,0,3,2}; CHECK(um::form(expected)==(counted ? full[i] : local[i]));
      }
      if (!i) fresh_fitch(owned,model,storage,genomes,e);
      if (all.optimal>1) { minimum_trim_validation_report incomplete{};
        CHECK(!plan.verify_trim(owned,uf::options(scratch,storage,genomes,&source),incomplete,e)); }
      if (i==3) { REQUIRE(sampler.materialize_view(view,survivor,uf::options(sample_memory,storage,genomes,&source),copied,e)); saved_sample.capture(survivor); }
      CHECK(frozen.unchanged(source) && controller.current()==held && controller.allocation_count()==allocations);
    }
    minimum_trim_report trim{}; REQUIRE(plan.trim(trimmed,uf::options(trim_memory,storage,genomes),trim,e));
    CHECK(trim.root_policy==root && trim.complete && trim.minimum_mutations==all.minimum && exact_union(source,trimmed,all) &&
      trim.projection.selected_mutations==trimmed.mutations.size() && !trim.projection.rng_draws && !trim.projection.choice_groups);
    minimum_trim_validation_report validated{}; REQUIRE(plan.verify_trim(trimmed,uf::options(scratch,storage,genomes),validated,e));
    CHECK(validated.root_policy==root && validated.complete && validated.minimum_mutations==all.minimum && !scratch.current());
    memory_budget count_memory{8*mib}; minimum_mutation_plan retained{}; minimum_mutation_report count{};
    REQUIRE(retained.initialize(trimmed,uf::options(count_memory,storage,genomes,&trimmed),root,minimum_sampling_policy::full_minimum_trees,count,e));
    CHECK(count.minimum_mutations==all.minimum && count.minimum_trees==all.optimal && count.root_policy==root);
    CHECK(frozen.unchanged(source) && controller.current()==held && controller.allocation_count()==allocations); saved_trim.capture(trimmed);
  }
  // All source, plan, view and boundary-seed owners have retired. Validate the
  // actual independently owned UA, all genotypes, and retained payload bytes.
  CHECK(saved_sample.value && saved_sample.value->unchanged(survivor) && literal_genomes(survivor,model,reorder));
  CHECK(saved_trim.value && saved_trim.value->unchanged(trimmed) && literal_genomes(trimmed,model,reorder));
  REQUIRE(validate_semantics(survivor,uf::options(scratch,storage,genomes,&survivor),e));
  REQUIRE(validate_semantics_dense(trimmed,uf::options(scratch,storage,genomes,&trimmed),e));
  sampling_consumer_metrics consumed{}; CHECK(consume_graph(trimmed,consumed,e) && consumed.leaves==(kind==uf::kind::cdf ? 3u : 4u));
}
void batch(unsigned workers,bool counted) {
  const auto storage=workers==1 ? storage_backend::chain : storage_backend::cdra;
  const auto genomes=workers==1 ? genome_mode::shared : genome_mode::copied; const auto model=uf::model(uf::kind::cdf);
  memory_budget memories[4]{memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib}};
  graph outputs[4]{}; error e{};
  {
    memory_budget source_memory{32*mib},controller{16*mib}; graph source{}; REQUIRE(uf::emit(model,source,uf::options(source_memory,storage,genomes),e));
    uf::oracle all{}; REQUIRE(all.initialize(source,true)); minimum_mutation_plan plan{}; minimum_mutation_report prepared{};
    REQUIRE(plan.initialize(source,uf::options(controller,storage,genomes,&source),root_policy::exclude_ua,
      counted ? minimum_sampling_policy::full_minimum_trees : minimum_sampling_policy::local_edges,prepared,e));
    tree_sampler sampler{}; REQUIRE(sampler.initialize(plan,e)); const auto held=controller.current(); fitch_test::frozen frozen{source};
    sampled_tree_view views[4]{}; sampling_job jobs[4]{}; constexpr uint64_t ids[]{0,1,3,14};
    for (unsigned i=0;i<4;++i) { jobs[i].id=ids[i]; jobs[i].output=&outputs[i]; jobs[i].consume=true; jobs[i].options=uf::options(memories[i],storage,genomes,&source); }
    jobs[2].mode=sampling_output_mode::source_view; jobs[2].view=&views[2]; jobs[2].output=nullptr;
    jobs[3].mode=sampling_output_mode::view_materialized; jobs[3].view=&views[3];
    sampling_batch_options b{.memory=&controller,.workers=workers,.aggregate_owned_bytes=uint64_t{1}<<30};
    sampling_executor_plan geometry{}; REQUIRE(sampling_executor::requirements(4,b,geometry,e));
    const auto reservation=source_memory.current()+controller.current()+64*mib+geometry.owned_bytes; b.aggregate_owned_bytes=reservation;
    sampling_batch_metrics report{}; REQUIRE(sample_batch(sampler,1979,jobs,4,b,report,e));
    CHECK(report.succeeded==4 && !report.failed && !report.cancelled && report.workers_used==workers && report.aggregate_reserved_bytes==reservation &&
      controller.current()==held && prepared.dp_nodes==9 && prepared.dp_edges==15 && prepared.minimum_mutations==0 &&
      prepared.minimum_trees==(counted ? 4u : 0u) && frozen.unchanged(source));
    for (unsigned i=0;i<4;++i) { mt::tree expected{}; REQUIRE(all.choose(source,uf::kind::cdf,ids[i],counted,expected));
      CHECK(jobs[i].status==sampling_job_status::succeeded && mt::observations(jobs[i].sampling,expected) && jobs[i].sampling.selected_mutations==1 && jobs[i].consumer.leaves==3);
      if (i!=2) CHECK(mt::exact(source,outputs[i],expected));
      if (i>=2) CHECK(views[i].root_policy()==root_policy::exclude_ua);
    }
  }
  memory_budget scratch{16*mib};
  for (unsigned i=0;i<4;++i) if (i!=2) CHECK(literal_genomes(outputs[i],model,false) && validate_semantics(outputs[i],uf::options(scratch,storage,genomes,&outputs[i]),e));
}
} // namespace
int main() {
  constexpr uf::kind kinds[]{uf::kind::reversal,uf::kind::tied,uf::kind::cdf};
  for (auto kind:kinds) for (unsigned exclude=0;exclude<2;++exclude) for (unsigned counted=0;counted<2;++counted) science(kind,exclude,counted);
  science(uf::kind::boundary,false,true,true); science(uf::kind::boundary,true,true,true);
  science(uf::kind::reversal,false,false,false,true); science(uf::kind::reversal,true,true,false,true);
  batch(1,false); batch(4,true); return failures ? 1 : 0;
}
