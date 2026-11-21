#include "chart_expectations.hpp"
namespace {
using namespace propagated_response_original;
void literal_controls(){
  stage="literal-AACC-responses";
  const unsigned variants[]{primary_a,expensive_ac,cheap_ac};
  for(unsigned variant:variants){
    const auto f=literal_family(variant);const auto expected=literal_slot(f,1,0);PR_CHECK(expected.count==1);
    PR_CHECK(one_site_cost(expected,variant==primary_a?1:3)==(variant==expensive_ac?2:1));
    charted actual{f};actual.exact();same_dictionary(expected,chart_slot(f,actual.source,actual.chart,1,0,actual.err));
  }
  const auto unary=literal_unary();charted actual{unary};actual.exact();
  const auto expected=literal_dictionary(unary,1);PR_CHECK(expected.count==1&&one_site_cost(expected,2)==0);
  same_dictionary(expected,chart_dictionary(unary,actual.chart,1,actual.err));
}
void attenuation_and_propagation(){
  const char siblings[]{'A','C'};
  for(char sibling:siblings){
    stage=sibling=='A'?"cheaper-child-parent-attenuation":"cheaper-child-parent-propagation";
    const auto before=literal_family(primary_a|expensive_ac,sibling),after=literal_family(primary_a|expensive_ac|cheap_ac,sibling);
    const auto old_slot=literal_slot(before,1,0),new_slot=literal_slot(after,1,0);
    PR_CHECK(old_slot.count==2&&new_slot.count==2&&one_site_cost(old_slot,1)==1&&one_site_cost(new_slot,1)==1);
    PR_CHECK(one_site_cost(old_slot,3)==2&&one_site_cost(new_slot,3)==1);
    const auto old_parent=literal_dictionary(before,1),new_parent=literal_dictionary(after,1);
    if(sibling=='A'){PR_CHECK(old_parent.count==1&&one_site_cost(old_parent,1)==1);same_dictionary(old_parent,new_parent);}
    else{PR_CHECK(old_parent.count==2&&new_parent.count==2&&one_site_cost(old_parent,2)==2&&one_site_cost(new_parent,2)==1);}
    charted a{before},b{after};a.exact();b.exact();
    same_dictionary(old_slot,chart_slot(before,a.source,a.chart,1,0,a.err));same_dictionary(new_slot,chart_slot(after,b.source,b.chart,1,0,b.err));
    same_dictionary(old_parent,chart_dictionary(before,a.chart,1,a.err));same_dictionary(new_parent,chart_dictionary(after,b.chart,1,b.err));
  }
}
void new_and_dominated(){
  stage="new-mask-and-cost-only-dominated";
  const auto base=literal_family(cheap_ac),dominated=literal_family(cheap_ac|expensive_ac),newmask=literal_family(cheap_ac|primary_a);
  const auto a=literal_slot(base,1,0),b=literal_slot(dominated,1,0),c=literal_slot(newmask,1,0);
  PR_CHECK(a.count==1&&one_site_cost(a,3)==1);same_dictionary(a,b);
  PR_CHECK(c.count==2&&one_site_cost(c,1)==1&&one_site_cost(c,3)==1);
  const fixture* fixtures[]{&base,&dominated,&newmask};
  for(const fixture* f:fixtures){charted actual{*f};actual.exact();same_dictionary(literal_slot(*f,1,0),chart_slot(*f,actual.source,actual.chart,1,0,actual.err));}
}
void original_patterns(){
  stage="weighted-invariant-full-observation-frame";
  const auto f=weighted_family(primary_a|expensive_ac|cheap_ac);const auto expected=literal_slot(f,1,0);PR_CHECK(expected.count==2);
  for(size_t r=0;r<expected.count;++r){const auto& x=expected.rows[r];PR_CHECK(x.columns==6&&x.baseline==4&&x.masks[3]==1&&x.masks[4]==2);}
  charted actual{f};actual.exact();same_dictionary(expected,chart_slot(f,actual.source,actual.chart,1,0,actual.err));
  stage="65-original-classes-exact-full-vectors";
  wide_family wide;charted many{wide.f};many.exact();PR_CHECK(many.metrics.patterns==65);
  same_dictionary(literal_slot(wide.f,1,0),chart_slot(wide.f,many.source,many.chart,1,0,many.err));
}
void runtime_permutation(){
  stage="explicit-runtime-and-group-permutation";
  const auto before=literal_family(primary_a|expensive_ac|cheap_ac);uint64_t map[32]{};
  const auto after=permuted_fixture(before,map);charted actual{after};actual.exact();
  same_dictionary(literal_slot(before,1,0),literal_slot(after,map[1],1));
  same_dictionary(literal_slot(before,1,0),chart_slot(after,actual.source,actual.chart,map[1],1,actual.err));
  same_dictionary(literal_dictionary(before,1),chart_dictionary(after,actual.chart,map[1],actual.err));
}
}
int main(){literal_controls();attenuation_and_propagation();new_and_dominated();original_patterns();runtime_permutation();puts("independent literal propagated-response math passed");}
