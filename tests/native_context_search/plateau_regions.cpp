#include "oracle.hpp"
#include "../../src/larch3_plateau_regions.hpp"
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/native_witness.hpp>
#include <unistd.h>

namespace {
using namespace context_original;

void check(bool okay,const error& problem){
  if(!okay)fprintf(stderr,"regional integration error=%u offset=%llu: %s\n",
    unsigned(problem.code),(unsigned long long)problem.offset,problem.message);
  NC_CHECK(okay);
}

void add_terminal_observation(const graph& canonical,graph& witness,memory_budget& owner,error& problem){
  auto plan=canonical.plan;
  ++plan.mutations;
  ++plan.alleles;
  check(witness.initialize(plan,options(owner),problem),problem);
  const auto copy=[](const auto& source,auto& destination){
    for(size_t i=0;i<source.size();++i)destination[i]=source[i];
  };
  copy(canonical.nodes,witness.nodes);
  copy(canonical.edges,witness.edges);
  copy(canonical.mutations,witness.mutations);
  copy(canonical.alleles,witness.alleles);
  copy(canonical.strings,witness.strings);
  copy(canonical.samples,witness.samples);
  copy(canonical.annotations,witness.annotations);
  witness.root=canonical.root;
  witness.reference_id=canonical.reference_id;
  witness.reference_sequence=canonical.reference_sequence;
  bool added{};
  for(auto& edge:witness.edges){
    const uint8_t sample[]={'z'};
    if(!witness.text_equal(witness.nodes[edge.child].compat_sample,{sample,1}))continue;
    NC_CHECK(!added&&!edge.mutation_count);
    NC_CHECK(!canonical.nodes[edge.parent].genome.count&&!canonical.nodes[edge.child].genome.count);
    edge.mutation_begin=plan.mutations-1;
    edge.mutation_count=1;
    witness.mutations[edge.mutation_begin]={.position=1,.has_reference=true,
      .alleles_begin=plan.alleles-1,.allele_count=1};
    witness.alleles[plan.alleles-1]=0;
    added=true;
  }
  NC_CHECK(added);
  check(finalize_graph(witness,options(owner),problem),problem);
  check(validate_semantics(witness,options(owner),problem),problem);
}

void regional_plateau_integration(){
  const auto fixture=root_edge();
  memory_budget raw_memory{32*mib},canonical_memory{32*mib},witness_memory{32*mib},scratch{32*mib};
  graph raw,canonical,witness;
  error problem{};
  build_fixture(fixture,raw_memory,raw,problem);
  fitch_metrics baseline{};
  {
    tree_fitch assignment;
    check(assignment.initialize(raw,options(scratch),problem),problem);
    check(assignment.reassign(canonical,options(canonical_memory),{},baseline,problem),problem);
    check(assignment.verify(canonical,options(scratch),{},problem),problem);
  }
  NC_CHECK(baseline.score==2&&baseline.ua_score==0);
  add_terminal_observation(canonical,witness,witness_memory,problem);
  uint64_t records{},ua_records{};
  check(native_tree_records(witness,records,ua_records,problem),problem);
  NC_CHECK(records==3&&!ua_records);
  exact_leaf_observations(fixture,witness,problem);
  const auto raw_before=fingerprint(raw),witness_before=fingerprint(witness);
  char directory[]="/tmp/larch3-plateau-regions.XXXXXX";
  NC_CHECK(mkdtemp(directory));
  char prefix[4096]{};
  const auto length=snprintf(prefix,sizeof(prefix),"%s/regional",directory);
  NC_CHECK(length>0&&size_t(length)<sizeof(prefix));
  plateau_region_options scope{.prefix=prefix,.memory_bytes=256*mib,.min_leaves=4,.max_leaves=4,
    .target_count=1,.scan_ns=0,.small_starts=1,.full_sweeps=8,.offers=1,.neutrals=0,
    .geometry_plan=true};
  plateau_region_result result{};

  stage="regional-geometry-root-edge-owned-offer";
  check(plateau_search_regions(raw,witness,baseline.score,baseline.ua_score,scope,result,problem),problem);
  NC_CHECK(result.registered_plan_complete&&result.status==plateau_region_status::complete);
  NC_CHECK(result.selected==1&&result.attempted_targets==1&&result.completed_targets==1&&result.trials>1);
  NC_CHECK(result.offer_count==1&&result.offers[0].target==0&&result.offers[0].outcome==0);
  const auto& offer=result.offers[0];
  NC_CHECK(offer.total==1&&offer.actual_ua==0);
  {
    memory_budget bytes{32*mib},endpoint_memory{32*mib};
    input_source file;
    graph endpoint;
    check(file.open(offer.path,{},bytes,problem),problem);
    check(load_native(file.view(),options(endpoint_memory),endpoint,problem),problem);
    check(finalize_graph(endpoint,options(endpoint_memory),problem),problem);
    exact_leaf_observations(fixture,endpoint,problem);
    const auto exact=exact_score(fixture,model_of(fixture,endpoint));
    NC_CHECK(exact==(region_score{offer.total,offer.actual_ua}));
  }
  NC_CHECK(!unlink(offer.path));

  stage="regional-bounded-target-completes-registered-plan";
  scope.max_trials=1;
  check(plateau_search_regions(raw,witness,baseline.score,baseline.ua_score,scope,result,problem),problem);
  NC_CHECK(result.registered_plan_complete&&result.status==plateau_region_status::bounded_targets);
  NC_CHECK(result.selected==1&&result.attempted_targets==1&&!result.completed_targets&&result.trials==1);
  for(size_t i=0;i<result.offer_count;++i)NC_CHECK(!unlink(result.offers[i].path));

  stage="regional-host-stop-leaves-registered-plan-incomplete";
  ogi::stop_source cancelled;
  NC_CHECK(cancelled.request_stop());
  NC_CHECK(!plateau_search_regions(raw,witness,baseline.score,baseline.ua_score,scope,result,problem,cancelled.get_token()));
  NC_CHECK(result.status==plateau_region_status::time_budget&&!result.registered_plan_complete&&
    !result.attempted_targets&&!result.offer_count);
  NC_CHECK(fingerprint(raw)==raw_before&&fingerprint(witness)==witness_before&&!scratch.current());
  NC_CHECK(!rmdir(directory));
}
}

int main(){
  regional_plateau_integration();
  puts("plateau regional integration controls passed");
}
