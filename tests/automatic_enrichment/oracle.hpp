#pragma once
// Only frozen independently authored literal-tree/four-state helpers are used.
#include "../native_context_search/oracle.hpp"
#include <ogi_phylo/native_context_search.hpp>

namespace automatic_original {
using namespace context_original;
inline void require(bool ok,const error& err){if(!ok){fprintf(stderr,"automatic enrichment error=%u at=%llu: %s\n",unsigned(err.code),static_cast<unsigned long long>(err.offset),err.message);NC_CHECK(false);}}
struct tree_harness {
  fixture input;error err{};
  memory_budget raw_memory{32*mib},witness_memory{32*mib},owner{64*mib},scratch{64*mib},output_memory{32*mib},verification{32*mib};
  graph raw,witness,output;region_model initial;uint64_t target{none};
  explicit tree_harness(const fixture& f,uint64_t source_target=3):input{f}{
    build_fixture(f,raw_memory,raw,err);tree_fitch assign;
    require(assign.initialize(raw,options(scratch),err),err);fitch_metrics metrics{};
    require(assign.reassign(witness,options(witness_memory),{},metrics,err),err);
    require(assign.verify(witness,options(verification),{},err),err);
    initial=model_of(input,witness);const auto original=fixture_model(input,whole_edges(input));
    const auto leaves=original.leaves_under(source_target);uint64_t depth{};
    for(auto n=source_target;n!=original.ua;n=original.parent[n]){NC_CHECK(n<original.slots);++depth;}
    for(uint64_t n=0;n<initial.slots;++n)if(initial.active[n]&&initial.leaf[n]<0&&n!=initial.ua&&n!=initial.whole_root()&&initial.leaves_under(n)==leaves){
      uint64_t d{};for(auto p=n;p!=initial.ua;p=initial.parent[p]){NC_CHECK(p<initial.slots);++d;}
      if(d==depth){NC_CHECK(target==none);target=n;}
    }
    NC_CHECK(target!=none);initial.select_region(target);NC_CHECK(exact_score(input,initial).total==metrics.score);
  }
  native_context_limits limits() const {
    return {.engine=native_context_engine::full,.starts=8,.rounds=8,.seed=1,.sampled_targets=40,
      .max_target_leaves=64,.max_nodes=1024,.max_classes=128,.max_work=200000000,
      .max_trials=100000,.max_accepts=512,.max_nni_steps=512,.max_publication_work=200000000};
  }
  region_model verify(const graph& whole,uint64_t score,uint64_t ua){
    require(validate_semantics(whole,options(verification),err),err);exact_leaf_observations(input,whole,err);
    const auto m=model_of(input,whole);const auto truth=exact_score(input,m),records=endpoint_score(input,whole,err);
    NC_CHECK(truth==records&&truth.total==score&&truth.ua==ua);
    bool found=false;
    for(uint64_t n=0;n<m.slots;++n)if(m.active[n]&&m.leaf[n]<0&&m.leaves_under(n)==initial.original_region_leaves){
      auto local=m;local.carrier=n;local.attachment=m.parent[n];
      if(same_tree(initial,initial.ua,local,local.ua,initial.carrier,n)){region_invariant(initial,local);found=true;break;}
    }
    NC_CHECK(found&&!verification.current());return m;
  }
};
// Hot nine-leaf X contains six-leaf Y and three-leaf C. Y contains A/B
// (three leaves each); A contains a two-leaf pair. [2,4]'s maximal frontier
// is A/B/C, rather than the smaller pair.
inline fixture targeting_tree(){
  fixture f{"maximal-affordable-zero-tau-descendants","A",18};
  add(f,0,1,0);add(f,1,2,0);add(f,1,3,1);add(f,3,4,0);add(f,3,5,1);
  add(f,4,6,0);add(f,4,7,1);add(f,6,8,0);add(f,6,9,1);
  add(f,8,10,0);add(f,8,11,1);add(f,7,12,0);add(f,7,13,1);add(f,7,14,2);
  add(f,5,15,0);add(f,5,16,1);add(f,5,17,2);
  const uint64_t leaves[]{2,9,10,11,12,13,14,15,16,17};
  const char* names[]{"outside","a","b","c","d","e","f","g","h","i"};
  for(size_t i=0;i<10;++i){f.states[leaves[i]]="A";f.names[leaves[i]]=names[i];}return f;
}
inline uint64_t runtime_clade(const fixture& f,const region_model& current,uint64_t source_node){
  const auto original=fixture_model(f,whole_edges(f));const auto wanted=original.leaves_under(source_node);uint64_t found=none;
  for(uint64_t n=0;n<current.slots;++n)if(current.active[n]&&current.leaves_under(n)==wanted){NC_CHECK(found==none);found=n;}
  NC_CHECK(found!=none);return found;
}
} // namespace automatic_original
