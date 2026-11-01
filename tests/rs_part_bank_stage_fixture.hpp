#pragma once

#include "rs_part_bank_objective_fixture.hpp"

namespace rs_part_bank_stage_test {
namespace o=rs_part_bank_objective_test;
namespace q=rs_part_bank_continuation_test;
namespace t=rs_sampled_round_test;
namespace l=ogi_phylo::larch3;
using namespace ogi_phylo;
constexpr uint64_t none=t::none,mib=t::mib;
#define STAGE_CHECK(x) OBJECTIVE_CHECK(x)
enum class pattern {grow_hit,hit_right_growth,all_hit};
inline t::data weighted_data() {
  auto out=t::strict_data();out.sites=3;
  for(unsigned leaf=0;leaf<t::max_leaves;++leaf)out.masks[leaf][2]=out.masks[leaf][0];return out;
}
inline uint64_t seed(const o::bank& base,const t::data& data,pattern wanted) {
  for(uint64_t value=0;value<4096;++value) {
    const auto first=o::forecast(base,data,value),next=o::forecast(first.after,data,first.science.final_rng_state,true);
    if(first.science.adopted||first.science.retained!=2)continue;
    const bool grow_hit=!next.reused[0]&&next.science.proposals[0].retained&&next.reused[1];
    const bool hit_grow=next.reused[0]&&!next.reused[1]&&next.science.proposals[1].retained;
    const bool all=next.reused[0]&&next.reused[1]&&!next.science.retained;
    if((wanted==pattern::grow_hit&&grow_hit)||(wanted==pattern::hit_right_growth&&hit_grow)||(wanted==pattern::all_hit&&all))return value;
  }STAGE_CHECK(false);return 0;
}
inline void trace(const l::resident_rs_part_bank_round_report& actual,const o::round& expected) {
  o::trace(actual,expected);uint64_t stage_work{},skipped{};
  for(unsigned i=0;i<expected.science.proposal_count;++i) {
    const auto& row=actual.proposals[i];STAGE_CHECK(row.family_stage_skipped==expected.reused[i]);
    if(expected.reused[i]){STAGE_CHECK(!row.family_stage_work&&!row.retained);++skipped;}
    else STAGE_CHECK(row.family_stage_work);
    stage_work+=row.family_stage_work;
    // Legacy row.work remains ONLY materialization/objective work. The stage
    // is a separate actual subset of the enclosing enrichment phase.
    STAGE_CHECK(row.work>=row.objective_match_work+row.fresh_score_work);
  }
  STAGE_CHECK(actual.family_stages_skipped==skipped&&stage_work==actual.enrichment_work);
  if(skipped==expected.science.proposal_count)STAGE_CHECK(!actual.enrichment_work&&!actual.enriched&&
    actual.before.version==actual.after.version&&actual.before.donor_count==actual.after.donor_count&&
    actual.before.family.derivations==actual.after.family.derivations);
}
inline void check_order(const q::bank& before,const o::round& after,pattern kind,const t::data& data) {
  const auto old=q::language(before),now=q::language(after.after.language);
  STAGE_CHECK(old.count[0]==2&&old.count[1]==2);
  if(kind==pattern::hit_right_growth) {
    STAGE_CHECK(now.count[0]==2&&now.count[1]==3&&after.science.derivations==6);
    const uint64_t mapping[]{0,1,3,4};unsigned ordinal{};
    for(unsigned a=0;a<2;++a)for(unsigned b=0;b<2;++b,++ordinal) {
      const auto previous=q::display(before,old,a,b),current=after.science.family[mapping[ordinal]];
      STAGE_CHECK(o::whole_equal(previous,current));
    }
    const auto inserted=q::display(after.after.language,now,0,2);
    STAGE_CHECK(o::whole_equal(inserted,after.science.family[2])&&
      !o::whole_equal(inserted,q::display(before,old,1,0)));
    const uint64_t totals[]{3,4,4,5,6,6};
    for(unsigned i=0;i<6;++i){const auto value=t::score(after.science.family[i],data);
      STAGE_CHECK(value.total==totals[i]&&!value.ua&&value.total==after.science.values[i].total);}
  }else if(kind==pattern::grow_hit)STAGE_CHECK(now.count[0]==3&&now.count[1]==2);
  else STAGE_CHECK(now.count[0]==2&&now.count[1]==2&&after.science.derivations==4);
  uint64_t first{},best=none;for(uint64_t i=0;i<after.science.derivations;++i)
    if(after.science.values[i].total<best){best=after.science.values[i].total;first=i;}
  STAGE_CHECK(first==after.science.selected&&best==after.science.best.total);
}
inline uint64_t replace_copy(t::literal& out,const t::literal& whole,uint64_t node,uint64_t anchor,
    const t::literal& fragment,uint64_t fragment_root) {
  if(t::members(whole,node)==anchor)return q::copy(out,fragment,fragment_root);
  if(whole.leaf[node]!=none)return whole.leaf[node];
  const auto left=replace_copy(out,whole,whole.left[node],anchor,fragment,fragment_root);
  const auto right=replace_copy(out,whole,whole.right[node],anchor,fragment,fragment_root);return q::append(out,left,right);
}
inline t::literal other_partition(const o::bank& base) {
  auto fragment=q::empty_literal(18);const auto left=q::append(fragment,6,8),pair=q::append(fragment,10,11);
  const auto right_triple=q::append(fragment,pair,9),right=q::append(fragment,7,right_triple);
  fragment.root=q::append(fragment,left,right);auto out=q::empty_literal(18);
  out.root=replace_copy(out,base.language.carrier,base.language.carrier.root,base.language.anchor,fragment,fragment.root);
  STAGE_CHECK(out.count==35&&t::population(t::members(out,t::find(out,base.language.anchor)))==6);return out;
}
} // namespace rs_part_bank_stage_test
