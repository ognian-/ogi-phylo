#include "uniform_minimum_fixture.hpp"
#include <ogi_phylo/sampling_view.hpp>
#include <float.h>
#include <stdio.h>

using namespace ogi_phylo;
namespace mt = minimum_test;
namespace um = uniform_minimum_test;
namespace {
int failures{};
void check(bool value, int line) {
  if (!value) { fprintf(stderr, "minimum edge weight assertion at %d\n", line); ++failures; }
}
#define CHECK(v) check(bool(v), __LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false, __LINE__); return; } } while (false)

load_options options(memory_budget& memory, storage_backend storage, genome_mode mode,
                     const graph* source = nullptr) {
  load_options out{.memory=&memory, .storage=storage, .genomes=mode, .workers=1,
                   .max_nodes=1024, .max_edges=4096};
  if (source) out.root_boundary={&source->genome_storage, source->nodes[source->root].genome};
  return out;
}

enum class example { four, tolerance, greedy };
mt::model fixture(example kind) {
  auto m = um::model(um::variant::four);
  m.state[0][0]=1; m.state[2][0]=2;
  m.state[3][0]=1; m.state[4][0]=2; m.state[5][0]=3;
  constexpr float weights[]{-.5f,-2.f,-.5f,.5f,-0.f,-5.f,.75f,.25f,
                            2.f,4.25f,.25f,.25f,2.f,-1.f,.25f};
  for (unsigned e=0; e<15; ++e) m.arcs[e].weight=weights[e];
  if (kind != example::four) {
    for (unsigned e=0; e<15; ++e) m.arcs[e].weight=0;
    m.arcs[4].weight=-0.f;
    if (kind == example::tolerance) {
      m.arcs[1].weight=m.arcs[6].weight=1e-10f;
      m.arcs[12].weight=3e-10f;
    } else {
      m.arcs[0].weight=-5; m.arcs[2].weight=8; m.arcs[1].weight=2;
    }
  }
  return m;
}

double sum(const graph& source, const mt::tree& tree) {
  double result{};
  for (uint64_t e=0; e<tree.edge_count; ++e) result+=double(source.edges[tree.edges[e]].weight);
  return result;
}
double tolerance(double best) {
  const double magnitude=best < 0 ? -best : best;
  return 1e-10 + 1e-10*(magnitude > 1 ? magnitude : 1);
}

// Exhaust complete physical trees rooted at EVERY node. These tiny listings,
// rather than a production DP/count table, establish each child optimum and
// the number of trees satisfying all local clade memberships.
struct exhaustive {
  double minimum[mt::node_cap]{};
  uint64_t completions[mt::node_cap]{};
  bool eligible[mt::edge_cap]{};
  bool enumerate(const graph& source, uint64_t root, mt::worlds& worlds) const {
    worlds={}; mt::tree first{}; first.nodes[first.node_count++]=root;
    return worlds.expand(source, first, 0, 0);
  }
  bool initialize(const graph& source) {
    for (uint64_t n=0; n<source.nodes.size(); ++n) {
      mt::worlds worlds{};
      if (!enumerate(source,n,worlds)) return false;
      minimum[n]=DBL_MAX;
      for (uint64_t i=0; i<worlds.count; ++i) {
        const auto value=sum(source,worlds.values[i]);
        if (value < minimum[n]) minimum[n]=value;
      }
    }
    for (uint64_t n=0; n<source.nodes.size(); ++n) {
      const auto& node=source.nodes[n];
      for (uint64_t begin=0; begin<node.outgoing_count;) {
        uint64_t end=begin+1;
        const auto clade=source.edges[source.outgoing[node.outgoing_begin+begin]].clade;
        while (end<node.outgoing_count && source.edges[source.outgoing[node.outgoing_begin+end]].clade==clade) ++end;
        double best=DBL_MAX;
        for (uint64_t k=begin; k<end; ++k) {
          const auto& edge=source.edges[source.outgoing[node.outgoing_begin+k]];
          const double value=double(edge.weight)+minimum[edge.child];
          if (value < best) best=value;
        }
        for (uint64_t k=begin; k<end; ++k) {
          const auto e=source.outgoing[node.outgoing_begin+k];
          eligible[e]=double(source.edges[e].weight)+minimum[source.edges[e].child]<=best+tolerance(best);
        }
        begin=end;
      }
    }
    for (uint64_t n=0; n<source.nodes.size(); ++n) {
      mt::worlds worlds{};
      if (!enumerate(source,n,worlds)) return false;
      for (uint64_t i=0; i<worlds.count; ++i) {
        bool admitted=true;
        for (uint64_t e=0; e<worlds.values[i].edge_count; ++e) admitted &= eligible[worlds.values[i].edges[e]];
        completions[n]+=admitted;
      }
    }
    return completions[source.root]!=0;
  }
};

bool choose(const graph& source, const exhaustive& all, uint64_t id, bool full, mt::tree& out) {
  constexpr uint64_t prime=0x100000001b3ULL, increment=0x9e3779b97f4a7c15ULL;
  out={}; out.nodes[out.node_count++]=source.root;
  out.signature=(0xcbf29ce484222325ULL^source.root)*prime;
  uint64_t state=1979^mt::mix(id+increment);
  for (uint64_t head=0; head<out.node_count; ++head) {
    const auto& node=source.nodes[out.nodes[head]];
    for (uint64_t begin=0; begin<node.outgoing_count;) {
      uint64_t end=begin+1, edges[mt::edge_cap]{}, count{}, total{};
      const auto clade=source.edges[source.outgoing[node.outgoing_begin+begin]].clade;
      while (end<node.outgoing_count && source.edges[source.outgoing[node.outgoing_begin+end]].clade==clade) ++end;
      for (uint64_t k=begin; k<end; ++k) {
        const auto e=source.outgoing[node.outgoing_begin+k];
        if (all.eligible[e]) { edges[count++]=e; total+=full ? all.completions[source.edges[e].child] : 1; }
      }
      if (!count) return false;
      ++out.clades; out.examined+=end-begin;
      uint64_t ticket{};
      if (count>1) { ++out.choice_groups; ticket=um::draw(state,total,out.draws); }
      uint64_t selected=edges[0];
      if (count>1) for (uint64_t i=0; i<count; ++i) {
        const auto weight=full ? all.completions[source.edges[edges[i]].child] : 1;
        if (ticket<weight) { selected=edges[i]; break; }
        ticket-=weight;
      }
      out.edges[out.edge_count++]=selected; out.nodes[out.node_count++]=source.edges[selected].child;
      out.cost+=source.edges[selected].mutation_count;
      out.signature=(out.signature^selected)*prime; begin=end;
    }
  }
  return true;
}

unsigned form(const mt::model& model, const mt::tree& tree, bool reorder) {
  for (uint64_t e=0; e<tree.edge_count; ++e) {
    if (tree.edges[e]==mt::edge_id(model,0,reorder)) return 0;
    if (tree.edges[e]==mt::edge_id(model,5,reorder)) return 1;
    if (tree.edges[e]==mt::edge_id(model,6,reorder)) return 2;
    if (tree.edges[e]==mt::edge_id(model,12,reorder)) return 3;
  }
  return 4;
}

void science(storage_backend storage, genome_mode mode, example kind, bool reorder=false) {
  memory_budget survivor_memory{32*mt::mib}, scratch{32*mt::mib};
  graph survivor{}; error err{};
  {
    memory_budget source_memory{32*mt::mib}, plan_memory{8*mt::mib};
    graph source{}; const auto model=fixture(kind);
    REQUIRE(mt::emit(model,source,options(source_memory,storage,mode),err,false,reorder));
    exhaustive all{}; REQUIRE(all.initialize(source));
    mt::worlds worlds{}; REQUIRE(worlds.enumerate(source));
    CHECK(worlds.count==4 && worlds.minimum()==1);
    const auto root=source.root;
    const double expected_minimum=kind==example::four ? -.5 : kind==example::greedy ? 2 : 0;
    CHECK(all.minimum[root]==expected_minimum);
    CHECK(all.completions[root]==(kind==example::four ? 4u : 3u));
    if (kind==example::four) {
      // Local: 1/2,1/6,1/6,1/6. Counted: 1/4 for each physical tree.
      CHECK(all.completions[mt::node_id(model,1,reorder)]==1);
      CHECK(all.completions[mt::node_id(model,2,reorder)]==3);
      for (uint64_t i=0; i<worlds.count; ++i) CHECK(sum(source,worlds.values[i])==-.5);
      uint32_t bits{}; const auto negative_zero=source.edges[mt::edge_id(model,4,reorder)].weight;
      memcpy(&bits,&negative_zero,sizeof(bits)); CHECK(bits==0x80000000u);
    }
    fitch_test::frozen frozen{source};
    for (unsigned counted=0; counted<2; ++counted) {
      minimum_edge_weight_plan plan{}; minimum_edge_weight_report preparation{};
      const auto policy=counted ? minimum_sampling_policy::full_minimum_trees : minimum_sampling_policy::local_edges;
      const bool ready=counted
        ? plan.initialize(source,options(plan_memory,storage,mode,&source),policy,preparation,err)
        : plan.initialize(source,options(plan_memory,storage,mode,&source),preparation,err);
      REQUIRE(ready);
      CHECK(plan.usable() && plan.source()==&source && plan.memory()==&plan_memory);
      CHECK(plan.minimum_weight()==expected_minimum && preparation.minimum_weight==expected_minimum);
      CHECK(preparation.attempted && preparation.prepared && !preparation.cancelled && preparation.problem==errc::none);
      CHECK(preparation.source_nodes==9 && preparation.source_edges==15);
      CHECK(preparation.dp_nodes==9 && preparation.dp_edges==15 && preparation.dp_clades==12);
      CHECK(preparation.payload_bytes>=9*sizeof(double) && preparation.budget_current_bytes==plan_memory.current());
      CHECK(preparation.policy==policy && plan.sampling_policy()==policy);
      CHECK(plan.minimum_trees()==(counted ? all.completions[root] : 0));
      CHECK(preparation.minimum_trees==plan.minimum_trees());
      CHECK(counted ? preparation.count_payload_bytes>=9*sizeof(uint64_t) : preparation.count_payload_bytes==0);
      tree_sampler sampler{}; REQUIRE(sampler.initialize(plan,err));
      CHECK(sampler.minimum_policy() && sampler.edge_weight_policy());
      CHECK(sampler.sampling_domain()==tree_sampling_domain::minimum_edge_weight && sampler.preparation_memory()==&plan_memory);
      constexpr uint64_t ordinary_ids[]{0,1,3,14}, near_ids[]{0,1,18,19};
      constexpr unsigned local_four[]{1,0,3,0}, full_four[]{1,0,3,2};
      constexpr unsigned local_near[]{1,0,2,0}, full_near[]{1,0,0,2};
      bool exceeded_root_tolerance{};
      for (unsigned i=0; i<4; ++i) {
        const auto id=kind==example::tolerance ? near_ids[i] : ordinary_ids[i];
        mt::tree expected{}; REQUIRE(choose(source,all,id,counted,expected));
        const auto selected_sum=sum(source,expected);
        constexpr uint64_t record_costs[]{1,5,4,5};
        CHECK(expected.cost==record_costs[form(model,expected,reorder)]);
        if (!reorder && kind==example::four) CHECK(form(model,expected,false)==(counted ? full_four[i] : local_four[i]));
        if (!reorder && kind==example::tolerance) CHECK(form(model,expected,false)==(counted ? full_near[i] : local_near[i]));
        if (kind==example::greedy) {
          CHECK(form(model,expected,reorder)!=0 && selected_sum==2 && expected.draws==1);
          CHECK(!all.eligible[mt::edge_id(model,0,reorder)] && all.eligible[mt::edge_id(model,1,reorder)]);
        }
        exceeded_root_tolerance |= selected_sum>expected_minimum+tolerance(expected_minimum);
        memory_budget output_memory{16*mt::mib}, view_memory{16*mt::mib}, materialized_memory{16*mt::mib};
        graph output{}, materialized{}; sampled_tree_view view{};
        sampling_metrics sampled{}, viewed{}, copied{}; sampling_validation_metrics verified{};
        REQUIRE(sampler.sample(1979,id,output,options(output_memory,storage,mode,&source),sampled,err));
        CHECK(mt::exact(source,output,expected) && mt::observations(sampled,expected));
        CHECK(sampled.selected_edge_weight==selected_sum);
        REQUIRE(sampler.verify(output,options(scratch,storage,mode,&source),err));
        REQUIRE(sampler.sample_view(1979,id,view,options(view_memory,storage,mode,&source),viewed,err));
        CHECK(view.minimum_policy() && view.sampling_domain()==tree_sampling_domain::minimum_edge_weight && view.sampling_policy()==policy);
        CHECK(mt::observations(viewed,expected) && viewed.selected_edge_weight==selected_sum);
        for (uint64_t n=0; n<expected.node_count; ++n) CHECK(view.source_node_id(n)==expected.nodes[n]);
        for (uint64_t e=0; e<expected.edge_count; ++e) CHECK(view.source_edge_id(e)==expected.edges[e]);
        REQUIRE(sampler.verify_view(view,options(scratch,storage,mode,&source),err,&verified));
        CHECK(verified.selected_edge_weight==selected_sum);
        REQUIRE(sampler.materialize_view(view,materialized,options(materialized_memory,storage,mode,&source),copied,err));
        CHECK(mt::exact(source,materialized,expected) && copied.selected_edge_weight==selected_sum);
        REQUIRE(sampler.verify(materialized,options(scratch,storage,mode,&source),err));
        CHECK(frozen.unchanged(source));
      }
      if (kind==example::tolerance && !reorder) CHECK(exceeded_root_tolerance);
      if (counted) {
        mt::tree expected{}; sampling_metrics kept{};
        REQUIRE(choose(source,all,19,true,expected));
        REQUIRE(sampler.sample(1979,19,survivor,options(survivor_memory,storage,mode,&source),kept,err));
        CHECK(mt::exact(source,survivor,expected) && kept.selected_edge_weight==sum(source,expected));
      }
    }
    CHECK(plan_memory.current()==0 && frozen.unchanged(source));
    if (kind==example::tolerance && !reorder) {
      // Unrestricted ID3 takes the excluded 3e-10 edge. Owned verification must
      // reject its local membership, despite its otherwise exact source payload.
      tree_sampler unrestricted{}, weighted{}; minimum_edge_weight_plan plan{};
      minimum_edge_weight_report preparation{};
      REQUIRE(unrestricted.initialize(source,options(scratch,storage,mode,&source),err));
      REQUIRE(plan.initialize(source,options(plan_memory,storage,mode,&source),preparation,err));
      REQUIRE(weighted.initialize(plan,err));
      memory_budget rejected_memory{16*mt::mib}; graph rejected{}; sampling_metrics sampled{};
      REQUIRE(unrestricted.sample(1979,3,rejected,options(rejected_memory,storage,mode,&source),sampled,err));
      CHECK(sampled.selected_edge_weight==0 && !weighted.verify(rejected,options(scratch,storage,mode,&source),err));
    }
  }
  // The owned survivor retains every genotype, label, allele and weight bit.
  REQUIRE(validate_semantics(survivor,options(scratch,storage,mode,&survivor),err));
  sampling_consumer_metrics consumed{};
  CHECK(consume_sample(survivor,consumed,err) && consumed.leaves==3);
}

void batch(uint32_t workers) {
  constexpr auto storage=storage_backend::chain;
  constexpr auto mode=genome_mode::shared;
  memory_budget source_memory{32*mt::mib}, controller{16*mt::mib};
  graph source{}; error err{};
  REQUIRE(mt::emit(fixture(example::four),source,options(source_memory,storage,mode),err));
  minimum_edge_weight_plan plan{}; minimum_edge_weight_report preparation{};
  REQUIRE(plan.initialize(source,options(controller,storage,mode,&source),
                          minimum_sampling_policy::full_minimum_trees,preparation,err));
  const auto preparation_current=controller.current();
  tree_sampler sampler{}; REQUIRE(sampler.initialize(plan,err));
  exhaustive all{}; REQUIRE(all.initialize(source));
  fitch_test::frozen frozen{source};
  memory_budget memories[4]{memory_budget{16*mt::mib},memory_budget{16*mt::mib},
                            memory_budget{16*mt::mib},memory_budget{16*mt::mib}};
  graph outputs[4]{}; sampled_tree_view views[4]{}; sampling_job jobs[4]{};
  constexpr uint64_t ids[]{0,1,3,14};
  for (unsigned i=0; i<4; ++i) {
    jobs[i].id=ids[i]; jobs[i].output=&outputs[i]; jobs[i].consume=true;
    jobs[i].options=options(memories[i],storage,mode,&source);
  }
  jobs[2].mode=sampling_output_mode::source_view;
  jobs[2].view=&views[2]; jobs[2].output=nullptr;
  jobs[3].mode=sampling_output_mode::view_materialized; jobs[3].view=&views[3];
  sampling_batch_options requested{.memory=&controller,.workers=workers,
                                    .aggregate_owned_bytes=uint64_t{1}<<30};
  sampling_executor_plan geometry{};
  REQUIRE(sampling_executor::requirements(4,requested,geometry,err));
  const auto reservation=source_memory.current()+controller.current()+64*mt::mib+geometry.owned_bytes;
  requested.aggregate_owned_bytes=reservation;
  sampling_batch_metrics observed{};
  REQUIRE(sample_batch(sampler,1979,jobs,4,requested,observed,err));
  CHECK(observed.aggregate_reserved_bytes==reservation && observed.succeeded==4);
  CHECK(observed.workers_used==workers && !observed.failed && !observed.cancelled);
  CHECK(controller.current()==preparation_current && frozen.unchanged(source));
  for (unsigned i=0; i<4; ++i) {
    mt::tree expected{}; REQUIRE(choose(source,all,ids[i],true,expected));
    CHECK(jobs[i].status==sampling_job_status::succeeded && jobs[i].consumer.leaves==3);
    CHECK(mt::observations(jobs[i].sampling,expected));
    CHECK(jobs[i].sampling.selected_edge_weight==-.5 && jobs[i].validation.selected_edge_weight==-.5);
    if (i!=2) CHECK(mt::exact(source,outputs[i],expected));
    if (i>=2) {
      CHECK(views[i].sampling_domain()==tree_sampling_domain::minimum_edge_weight);
      CHECK(jobs[i].projection_validation.selected_edge_weight==-.5);
      for (uint64_t e=0; e<expected.edge_count; ++e) CHECK(views[i].source_edge_id(e)==expected.edges[e]);
    }
  }
}
} // namespace

int main() {
  science(storage_backend::chain,genome_mode::shared,example::four);
  science(storage_backend::chain,genome_mode::copied,example::four);
  science(storage_backend::cdra,genome_mode::shared,example::four);
  science(storage_backend::cdra,genome_mode::copied,example::four,true);
  science(storage_backend::chain,genome_mode::shared,example::tolerance);
  science(storage_backend::chain,genome_mode::shared,example::greedy);
  batch(1); batch(4);
  return failures ? 1 : 0;
}
