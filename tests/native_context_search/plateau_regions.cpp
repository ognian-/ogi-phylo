#include "oracle.hpp"
#include "../../src/larch3_plateau_regions.hpp"
#include <larch3/input.hpp>
#include <larch3/native_witness.hpp>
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

void guided_geometry(const char* prefix){
  // The larger cut is constant. The smaller one has the strict root-edge
  // move from root_edge(), confined to original site two.
  fixture f{"guided-geometry","AA",18};
  add(f,0,1,0);add(f,1,2,0);add(f,1,3,1);
  add(f,2,4,0);add(f,2,5,1);add(f,4,6,0);add(f,4,7,1);
  add(f,5,8,0);add(f,5,9,1);add(f,9,10,0);add(f,9,11,1);
  add(f,3,12,0);add(f,3,13,1);add(f,13,14,0);add(f,13,15,1);add(f,15,16,0);add(f,15,17,1);
  f.names[6]="z";f.names[7]="a";f.names[8]="d";f.names[10]="f";f.names[11]="g";
  f.names[12]="b";f.names[14]="e";f.names[16]="u";f.names[17]="c";
  f.states[12]=f.states[14]=f.states[17]="AC";
  memory_budget raw_memory{32*mib},canonical_memory{32*mib},witness_memory{32*mib},scratch{32*mib};
  graph raw,canonical,witness;
  error problem{};
  build_fixture(f,raw_memory,raw,problem);
  tree_fitch assignment;
  fitch_metrics baseline{};
  check(assignment.initialize(raw,options(scratch),problem),problem);
  check(assignment.reassign(canonical,options(canonical_memory),{},baseline,problem),problem);
  NC_CHECK(baseline.score==2&&!baseline.ua_score);
  add_terminal_observation(canonical,witness,witness_memory,problem);
  const auto before=fingerprint(witness);
  plateau_region_options scope{.prefix=prefix,.memory_bytes=256*mib,.min_leaves=4,.max_leaves=5,
    .target_count=4,.scan_ns=0,.small_starts=1,.full_sweeps=8,.offers=1,.neutrals=0,
    .geometry_plan=true};
  plateau_region_result result{};
  const auto run=[&](uint64_t winner){
    check(plateau_search_regions(raw,witness,2,0,scope,result,problem),problem);
    NC_CHECK(result.registered_plan_complete&&result.selected==2&&result.attempted_targets==2&&
      result.completed_targets==2&&result.offer_count==1);
    const auto& offer=result.offers[0];
    NC_CHECK(offer.target==winner&&offer.total==1&&!offer.actual_ua&&!unlink(offer.path));
    NC_CHECK(fingerprint(witness)==before);
  };
  stage="regional-geometry-default-order";
  run(1);
  NC_CHECK(!result.guided_targets&&!result.moved_targets&&!result.top_priority);
  const auto default_work=result.work;
  stage="regional-guide-scores-transitions-only";
  const uint32_t observation[]{17};
  scope.guide={observation,1};
  run(1);
  NC_CHECK(!result.guided_targets&&!result.moved_targets&&!result.top_priority&&result.work>default_work);
  stage="regional-guide-promotes-strict-offer-without-losing-coverage";
  const uint32_t priority[]{0,__UINT32_MAX__};
  scope.guide={priority,2};
  run(0);
  NC_CHECK(result.guided_targets==1&&result.moved_targets==2&&result.top_priority==2ULL*priority[1]);
  stage="regional-guide-preserves-coverage-before-exploration";
  scope.target_count=2; // The first target now occupies the only coverage slot.
  run(1);
  NC_CHECK(result.guided_targets==1&&!result.moved_targets&&result.top_priority==2ULL*priority[1]);
}

void guided_tension(const char* prefix){
  // Independent conflicting quartets under two five-tip carriers. Each
  // carrier contributes one unit of tension and three verified transitions.
  fixture f{"guided-tension","AAAA",20};
  add(f,0,1,0);add(f,1,2,0);add(f,1,3,1);
  const char* names[]{"a","b","c","d","e","f","g","h","i","j"};
  const char* states[]{"AAAA","AAAA","CAAA","ACAA","CCAA","AAAA","AAAA","AACA","AAAC","AACC"};
  for(size_t i=0;i<2;++i){
    const auto at=4+8*i;
    add(f,2+i,at,0);add(f,2+i,at+1,1);add(f,at+1,at+2,0);add(f,at+1,at+3,1);
    add(f,at+2,at+4,0);add(f,at+2,at+5,1);add(f,at+3,at+6,0);add(f,at+3,at+7,1);
    for(size_t j=0;j<5;++j){
      const auto leaf=at+(j?3+j:0);
      f.names[leaf]=names[5*i+j];f.states[leaf]=states[5*i+j];
    }
  }
  memory_budget source_memory{32*mib},raw_memory{32*mib},witness_memory{32*mib},scratch{32*mib};
  graph source,raw,witness;
  error problem{};
  build_fixture(f,raw_memory,raw,problem);
  tree_fitch assignment;
  fitch_metrics baseline{};
  check(assignment.initialize(raw,options(scratch),problem),problem);
  check(assignment.reassign(witness,options(witness_memory),{},baseline,problem),problem);
  NC_CHECK(baseline.score==6&&!baseline.ua_score);
  for(size_t i=0;i<2;++i){
    const auto at=4+8*i,alt=f.node_count;
    f.node_count+=3;
    add(f,2+i,alt,1);add(f,alt,alt+1,0);add(f,alt,alt+2,1);
    add(f,alt+1,at+4,0);add(f,alt+1,at+6,1);add(f,alt+2,at+5,0);add(f,alt+2,at+7,1);
  }
  build_fixture(f,source_memory,source,problem);
  const uint32_t priority[]{0,0,17,17};
  const plateau_region_options scope{.prefix=prefix,.memory_bytes=256*mib,.min_leaves=5,.max_leaves=5,
    .target_count=4,.scan_ns=0,.small_starts=1,.full_sweeps=8,.offers=1,.neutrals=0,.guide={priority,4}};
  plateau_region_result result{};
  stage="regional-guide-uses-coherent-tension-row-identities";
  check(plateau_search_regions(source,witness,6,0,scope,result,problem),problem);
  NC_CHECK(result.registered_plan_complete&&result.selected==2&&result.attempted_targets==2&&
    result.completed_targets==2&&!result.offer_count);
  NC_CHECK(result.guided_targets==1&&result.moved_targets==2&&result.top_priority==51);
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
  guided_geometry(prefix);
  guided_tension(prefix);
  NC_CHECK(!rmdir(directory));
}
}

int main(){
  regional_plateau_integration();
  puts("plateau regional integration controls passed");
}
