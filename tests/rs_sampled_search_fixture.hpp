#pragma once

#include "rs_part_bank_continuation_fixture.hpp"

// Only literal named topology, four-state endpoint DP and independently
// authored RNG/legal moves participate in these expectations. Each selected
// locus starts a NEW exact local family; no old bank enters the next round.
namespace rs_sampled_search_test {
namespace q=rs_part_bank_continuation_test;
namespace t=rs_sampled_round_test;
namespace l=ogi_phylo::larch3;
using namespace ogi_phylo;
constexpr uint64_t none=t::none,mib=t::mib;
#define SEARCH_CHECK(x) CONTINUE_CHECK(x)

inline t::data observations() {
  t::data out{};out.sites=8;out.identity="sampled-search-independent-original-reference";
  for(auto& row:out.masks)for(auto& mask:row)mask=1;
  for(unsigned triple=0;triple<6;++triple) {
    out.masks[3*triple][triple]=out.masks[3*triple+2][triple]=2;
  }
  for(unsigned leaf=0;leaf<t::max_leaves;++leaf) {
    out.masks[leaf][6]=out.masks[leaf][0];out.masks[leaf][7]=15;
  }
  out.reference[7]=2;return out;
}
inline t::data neutral_observations() {
  auto out=observations();for(auto& row:out.masks)for(auto& mask:row)mask=15;return out;
}
inline bool same(const t::literal& a,const t::literal& b) {return t::equal(a,a.root,b,b.root);}
inline bool same_score(const t::objective& a,const t::objective& b,uint64_t sites) {
  if(a.total!=b.total||a.ua!=b.ua)return false;
  for(uint64_t i=0;i<sites;++i)if(a.site_total[i]!=b.site_total[i]||a.site_ua[i]!=b.site_ua[i])return false;
  return true;
}
inline uint64_t classes(const t::data& observations) {
  uint64_t result{};
  for(uint64_t site=0;site<observations.sites;++site) {
    bool repeated{};
    for(uint64_t old=0;old<site;++old) {
      bool equal=observations.reference[old]==observations.reference[site];
      for(unsigned leaf=0;leaf<18;++leaf)if(observations.masks[leaf][old]!=observations.masks[leaf][site])equal=false;
      if(equal)repeated=true;
    }
    if(!repeated)++result;
  }
  return result;
}

struct step {
  t::literal current{};t::loci eligible{};
  uint64_t initial_rng_state{},selection_final_rng_state{},selection_rng_draws{},selected_ordinal{},selected_cut{},anchor{};
  q::round family{};
};
inline step advance(const t::literal& current,const t::data& obs,uint64_t seed,uint64_t min,uint64_t max) {
  step out{};out.current=q::canonical(current);out.eligible=t::eligible(out.current,min,max);
  SEARCH_CHECK(out.eligible.count);out.initial_rng_state=out.selection_final_rng_state=seed;
  out.selected_ordinal=t::sample(out.selection_final_rng_state,out.eligible.count,out.selection_rng_draws);
  out.selected_cut=out.eligible.ids[out.selected_ordinal];out.anchor=t::members(out.current,out.selected_cut);
  q::bank local{};local.carrier=out.current;local.anchor=out.anchor;
  out.family=q::advance(local,obs,out.selection_final_rng_state);
  SEARCH_CHECK(out.family.before.donor_count==0&&!out.family.before.cursor_available&&out.family.derivations==4);
  SEARCH_CHECK(t::outside(out.current,out.current.root,out.family.winner,out.family.winner.root,out.anchor));
  for(unsigned i=0;i<out.family.proposal_count;++i) {
    const auto& proposal=out.family.proposals[i];
    SEARCH_CHECK(t::outside(out.current,out.current.root,proposal.tree,proposal.tree.root,out.anchor));
    SEARCH_CHECK(t::members(proposal.tree,t::find(proposal.tree,out.anchor))==out.anchor);
    SEARCH_CHECK(same_score(t::score(proposal.tree,obs),proposal.value,obs.sites));
  }
  return out;
}
struct trajectory {uint64_t seed{};step rows[2]{};};
inline trajectory predict(const t::literal& original,const t::data& obs,uint64_t seed) {
  trajectory out{};out.seed=seed;out.rows[0]=advance(original,obs,seed,6,6);
  out.rows[1]=advance(out.rows[0].family.winner,obs,out.rows[0].family.final_rng_state,6,6);
  SEARCH_CHECK(same_score(out.rows[0].family.best,out.rows[1].family.baseline,obs.sites));return out;
}
inline trajectory strict_different_fixture() {
  const auto original=q::from_tree(t::three_loci());const auto obs=observations();
  const auto baseline=t::score(original,obs);SEARCH_CHECK(baseline.total==14&&!baseline.ua);
  for(uint64_t seed=0;seed<512;++seed) {
    auto out=predict(original,obs,seed);const auto& first=out.rows[0];const auto& second=out.rows[1];
    if(first.family.adopted&&first.anchor!=second.anchor&&
        !t::outside(original,original.root,second.current,second.current.root,second.anchor)) {
      SEARCH_CHECK(first.eligible.count==3&&second.eligible.count==3&&
        !same(original,second.current)&&same(first.family.winner,second.current));
      return out;
    }
  }
  SEARCH_CHECK(false);return trajectory{};
}
inline trajectory repeated_fixture() {
  const auto original=q::from_tree(t::three_loci());const auto obs=neutral_observations();
  for(uint64_t seed=0;seed<512;++seed) {
    auto out=predict(original,obs,seed);
    if(out.rows[0].anchor==out.rows[1].anchor) {
      SEARCH_CHECK(!out.rows[0].family.adopted&&!out.rows[1].family.adopted&&
        !out.rows[0].family.best.total&&!out.rows[0].family.best.ua);
      return out;
    }
  }
  SEARCH_CHECK(false);return trajectory{};
}
} // namespace rs_sampled_search_test
