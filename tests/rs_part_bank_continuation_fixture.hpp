#pragma once

#include "rs_sampled_round_fixture.hpp"

// Independent current-tree normalization and a small exact retained language.
// Only the held literal fixture/DP is reused; no production reduction or
// native-reported pair supplies a model input.
namespace rs_part_bank_continuation_test {
namespace t=rs_sampled_round_test;
namespace l=ogi_phylo::larch3;
using namespace ogi_phylo;
constexpr uint64_t none=t::none,mib=t::mib;
constexpr unsigned max_donors=8,max_options=9,max_displays=max_options*max_options;
#define CONTINUE_CHECK(x) SAMPLED_CHECK(x)
inline t::literal empty_literal(unsigned leaves) {
  t::literal out{};out.leaves=out.count=leaves;
  for(unsigned leaf=0;leaf<leaves;++leaf)out.leaf[leaf]=leaf;return out;
}
inline uint64_t append(t::literal& out,uint64_t left,uint64_t right) {
  CONTINUE_CHECK(out.count<t::capacity&&left<out.count&&right<out.count);
  const auto id=out.count++;out.left[id]=left;out.right[id]=right;
  CONTINUE_CHECK(out.parent[left]==none&&out.parent[right]==none);out.parent[left]=out.parent[right]=id;return id;
}
inline uint64_t copy(t::literal& out,const t::literal& source,uint64_t id) {
  if(source.leaf[id]!=none)return source.leaf[id];
  const auto left=copy(out,source,source.left[id]),right=copy(out,source,source.right[id]);return append(out,left,right);
}
inline t::literal canonical(const t::literal& source) {
  auto out=empty_literal(source.leaves);out.root=copy(out,source,source.root);
  CONTINUE_CHECK(out.count==source.count&&out.root==out.count-1);return out;
}
inline t::literal from_tree(const t::tree& source) {
  t::literal out{};out.leaves=source.leaves;out.count=source.count;out.root=uint64_t(source.root);
  for(unsigned id=0;id<source.count;++id) {
    const auto& input=source.nodes[id];out.parent[id]=input.parent<0?none:uint64_t(input.parent);
    out.leaf[id]=input.leaf<0?none:uint64_t(input.leaf);out.left[id]=input.left<0?none:uint64_t(input.left);
    out.right[id]=input.right<0?none:uint64_t(input.right);
  }return canonical(out);
}
inline t::tree raw_tree(const t::literal& source) {
  t::tree out{};out.leaves=source.leaves;out.count=source.count;out.root=int(source.root);
  for(unsigned id=0;id<source.count;++id) {
    out.nodes[id].parent=source.parent[id]==none?-1:int(source.parent[id]);
    out.nodes[id].leaf=source.leaf[id]==none?-1:int(source.leaf[id]);
    out.nodes[id].left=source.left[id]==none?-1:int(source.left[id]);out.nodes[id].right=source.right[id]==none?-1:int(source.right[id]);
  }return out;
}
inline void same_ids(const t::literal& actual,const t::literal& expected) {
  CONTINUE_CHECK(actual.count==expected.count&&actual.leaves==expected.leaves&&actual.root==expected.root);
  for(unsigned id=0;id<actual.count;++id)CONTINUE_CHECK(actual.leaf[id]==expected.leaf[id]&&
    actual.left[id]==expected.left[id]&&actual.right[id]==expected.right[id]&&actual.parent[id]==expected.parent[id]);
}
struct bank {
  t::literal carrier{},donors[max_donors]{};unsigned donor_count{};uint64_t anchor{};
  bool cursor_available{};uint64_t next_rng_state{},lineage_rounds{};
};
struct options {
  //0 is the current carrier,1..N are the retained ordered external donors.
  unsigned source[2][max_options]{},count[2]{};
};
inline const t::literal& source(const bank& state,unsigned index) {
  CONTINUE_CHECK(index<=state.donor_count);return index?state.donors[index-1]:state.carrier;
}
inline uint64_t root(const bank& state,unsigned index,unsigned side) {
  const auto& selected=source(state,index);const auto anchor=t::find(selected,state.anchor);
  return side?selected.right[anchor]:selected.left[anchor];
}
inline options language(const bank& state) {
  options out{};
  for(unsigned side=0;side<2;++side)for(unsigned candidate=0;candidate<=state.donor_count;++candidate) {
    bool seen{};for(unsigned i=0;i<out.count[side];++i) {
      const auto old=out.source[side][i];if(t::equal(source(state,candidate),root(state,candidate,side),source(state,old),root(state,old,side)))seen=true;
    }
    if(!seen){CONTINUE_CHECK(out.count[side]<max_options);out.source[side][out.count[side]++]=candidate;}
  }return out;
}
inline uint64_t displays(const bank& state) {const auto choices=language(state);return choices.count[0]*choices.count[1];}
inline uint64_t copy_product(t::literal& out,const t::literal& outside,uint64_t id,const bank& state,
    unsigned left,unsigned right) {
  if(t::members(outside,id)==state.anchor) {
    const auto a=copy(out,source(state,left),root(state,left,0)),b=copy(out,source(state,right),root(state,right,1));return append(out,a,b);
  }
  if(outside.leaf[id]!=none)return outside.leaf[id];
  const auto a=copy_product(out,outside,outside.left[id],state,left,right),b=copy_product(out,outside,outside.right[id],state,left,right);
  return append(out,a,b);
}
inline t::literal display(const bank& state,const options& choices,unsigned left,unsigned right) {
  auto out=empty_literal(state.carrier.leaves);out.root=copy_product(out,state.carrier,state.carrier.root,state,
    choices.source[0][left],choices.source[1][right]);CONTINUE_CHECK(out.count==state.carrier.count);return out;
}
inline bool add(bank& state,const t::literal& donor) {
  const auto before=displays(state);CONTINUE_CHECK(state.donor_count<max_donors);
  state.donors[state.donor_count++]=canonical(donor);
  if(displays(state)>before)return true;--state.donor_count;return false;
}
struct proposal {
  uint64_t slot{},ordinal{},initial_rng_state{},final_rng_state{},rng_draws{};t::pair chosen{};
  t::literal tree{};t::objective value{};bool retained{};
};
struct round {
  bank before{},after{};proposal proposals[2]{};unsigned proposal_count{};
  uint64_t initial_rng_state{},final_rng_state{},rng_draws{},eligible[2]{},retained{},duplicates{},selected{},derivations{};
  t::objective baseline{},best{},values[max_displays]{};t::literal family[max_displays]{},winner{};
  bool continued{},adopted{},no_eligible{};
};
inline round advance(const bank& original,const t::data& data,uint64_t seed,bool continued=false) {
  CONTINUE_CHECK(!continued||(original.cursor_available&&original.lineage_rounds<none));
  round out{};out.before=out.after=original;out.continued=continued;out.initial_rng_state=out.final_rng_state=seed;
  out.baseline=t::score(original.carrier,data);const auto anchor=t::find(original.carrier,original.anchor);
  const auto left=t::legal(original.carrier,original.carrier.left[anchor]),right=t::legal(original.carrier,original.carrier.right[anchor]);
  const t::pairs* domains[]{&left,&right};out.eligible[0]=left.count;out.eligible[1]=right.count;
  for(unsigned draw=0;draw<2;++draw) {
    auto side=draw;if(!domains[side]->count)side=1-side;if(!domains[side]->count){out.no_eligible=true;break;}
    auto& row=out.proposals[out.proposal_count++];row.slot=side;row.initial_rng_state=out.final_rng_state;
    row.ordinal=t::sample(out.final_rng_state,domains[side]->count,row.rng_draws);row.final_rng_state=out.final_rng_state;
    out.rng_draws+=row.rng_draws;row.chosen=domains[side]->values[row.ordinal];
    row.tree=canonical(t::move(original.carrier,row.chosen));row.value=t::score(row.tree,data);
    row.retained=add(out.after,row.tree);if(row.retained)++out.retained;else ++out.duplicates;
  }
  const auto choices=language(out.after);out.derivations=choices.count[0]*choices.count[1];CONTINUE_CHECK(out.derivations<=max_displays);
  out.best.total=none;uint64_t ordinal{};
  for(unsigned a=0;a<choices.count[0];++a)for(unsigned b=0;b<choices.count[1];++b,++ordinal) {
    out.family[ordinal]=display(out.after,choices,a,b);out.values[ordinal]=t::score(out.family[ordinal],data);
    // First TOTAL only. UA remains an observed result, never a tiebreaker.
    if(out.values[ordinal].total<out.best.total){out.best=out.values[ordinal];out.selected=ordinal;}
  }
  out.winner=out.family[out.selected];out.adopted=out.best.total<out.baseline.total;
  if(out.adopted) {
    CONTINUE_CHECK(out.after.donor_count<max_donors);out.after.donors[out.after.donor_count++]=out.after.carrier;
    out.after.carrier=out.winner;CONTINUE_CHECK(displays(out.after)==out.derivations);
    const auto rebased=language(out.after);
    for(unsigned a=0;a<rebased.count[0];++a)for(unsigned b=0;b<rebased.count[1];++b) {
      const auto current=display(out.after,rebased,a,b);bool found{};
      for(uint64_t old=0;old<out.derivations;++old)if(t::equal(current,current.root,out.family[old],out.family[old].root))found=true;
      CONTINUE_CHECK(found);
    }
  }
  out.after.cursor_available=true;out.after.next_rng_state=out.final_rng_state;
  out.after.lineage_rounds=continued?original.lineage_rounds+1:1;return out;
}
inline void cursor_equal(const l::rs_part_bank_stats& actual,const bank& expected) {
  CONTINUE_CHECK(actual.cursor_available==expected.cursor_available&&actual.next_rng_state==expected.next_rng_state&&
    actual.lineage_rounds==expected.lineage_rounds&&actual.version==expected.donor_count+1&&
    actual.donor_count==expected.donor_count&&actual.family.derivations==displays(expected)&&
    actual.anchor_cut==t::find(expected.carrier,expected.anchor));
}
inline void trace(const l::resident_rs_part_bank_round_report& actual,const round& expected) {
  CONTINUE_CHECK(actual.continued==expected.continued&&actual.seed==expected.initial_rng_state&&
    actual.initial_rng_state==expected.initial_rng_state&&actual.final_rng_state==expected.final_rng_state&&
    actual.rng_draws==expected.rng_draws&&actual.proposals_completed==expected.proposal_count&&
    actual.proposals_retained==expected.retained&&actual.duplicates==expected.duplicates&&
    actual.no_eligible==expected.no_eligible&&actual.adopted==expected.adopted&&actual.context_rebuilt==expected.adopted&&
    actual.seed_verification.completed&&actual.seed_verification.score==expected.baseline.total&&
    actual.seed_verification.ua_score==expected.baseline.ua&&actual.optimization.completed&&actual.optimization.optimal&&
    actual.optimization.verified&&actual.optimization.derivations==expected.derivations&&
    actual.optimization.selected_derivation==expected.selected&&actual.optimization.score==expected.best.total&&
    actual.optimization.ua_score==expected.best.ua&&actual.final_verification.completed&&
    actual.final_verification.score==expected.best.total&&actual.final_verification.ua_score==expected.best.ua);
  cursor_equal(actual.before,expected.before);cursor_equal(actual.after,expected.after);
  for(unsigned i=0;i<expected.proposal_count;++i) {
    const auto& row=actual.proposals[i];const auto& predicted=expected.proposals[i];
    CONTINUE_CHECK(row.slot==predicted.slot&&row.ordinal==predicted.ordinal&&row.cut==predicted.chosen.cut&&row.target==predicted.chosen.target&&
      row.initial_rng_state==predicted.initial_rng_state&&row.final_rng_state==predicted.final_rng_state&&row.rng_draws==predicted.rng_draws&&
      row.score==predicted.value.total&&row.ua_score==predicted.value.ua&&row.retained==predicted.retained);
  }
}
} // namespace rs_part_bank_continuation_test
