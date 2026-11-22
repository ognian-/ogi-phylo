#include "fixture.hpp"
namespace {
using namespace parent_context_original;
uint64_t whole(const coupling_input& in){
 const auto d=literal_dictionary(in.f,in.grandparent);uint64_t best=none;
 for(size_t r=0;r<d.count;++r){uint64_t cost=d.rows[r].baseline;
  for(size_t s=0;s<in.f.sites();++s)cost+=!(d.rows[r].masks[s]&(1u<<base(in.f.reference[s])));
  if(cost<best)best=cost;}
 PR_CHECK(best!=none);return best;
}
void exact_literal_envelopes(){
 stage="child-improvement-attenuated-at-fixed-parent";
 const auto before=coupling(7),child=coupling(15),parent=coupling(15,true);
 const auto x0=literal_slot(before.f,2,0),x1=literal_slot(child.f,2,0);
 PR_CHECK(x0.count==3&&x1.count==3&&one_site_cost(x0,1)==1&&one_site_cost(x0,2)==1&&one_site_cost(x0,3)==2);
 PR_CHECK(one_site_cost(x1,1)==1&&one_site_cost(x1,2)==1&&one_site_cost(x1,3)==1);
 const auto p0=literal_dictionary(before.f,2),p1=literal_dictionary(child.f,2);
 PR_CHECK(p0.count==2&&one_site_cost(p0,1)==1&&one_site_cost(p0,3)==2);same_dictionary(p0,p1);
 same_dictionary(literal_dictionary(before.f,1),literal_dictionary(child.f,1));PR_CHECK(whole(before)==2&&whole(child)==2);
 stage="joint-parent-root-partition-useful-response";
 const auto envelope=literal_slot(parent.f,1,0);PR_CHECK(envelope.count==2&&one_site_cost(envelope,1)==1&&one_site_cost(envelope,3)==1);
 // Compare the actual P-alternative envelope; the old fixed-partition P
 // vertex need not change when a new root alternative opens its partition.
 same_dictionary(p1,literal_dictionary(parent.f,2));
 const auto g0=literal_dictionary(child.f,1),g1=literal_dictionary(parent.f,1);
 PR_CHECK(g0.count==2&&g1.count==2&&one_site_cost(g0,3)==2&&one_site_cost(g1,3)==2&&one_site_cost(g0,2)==2&&one_site_cost(g1,2)==1);PR_CHECK(whole(parent)==1);
 const coupling_input inputs[]{before,child,parent};
 for(size_t i=0;i<3;++i){const auto& in=inputs[i];charted actual{in.f};actual.exact();
  same_dictionary(literal_slot(in.f,2,0),chart_slot(in.f,actual.source,actual.chart,2,0,actual.err));
  same_dictionary(literal_slot(in.f,1,0),chart_slot(in.f,actual.source,actual.chart,1,0,actual.err));
  same_dictionary(literal_dictionary(in.f,2),chart_dictionary(in.f,actual.chart,2,actual.err));
  same_dictionary(literal_dictionary(in.f,1),chart_dictionary(in.f,actual.chart,1,actual.err));PR_CHECK(actual.metrics.best_score==(i==2?1:2));}
}
void weighted_original_classes(){
 stage="coupling-weighted-invariant-original-sites";
 const auto before=weighted_coupling(7),child=weighted_coupling(15),parent=weighted_coupling(15,true);
 same_dictionary(literal_dictionary(before.f,2),literal_dictionary(child.f,2));PR_CHECK(whole(before)==4&&whole(child)==4&&whole(parent)==2);
 const coupling_input inputs[]{before,child,parent};
 for(const auto& in:inputs){charted actual{in.f};actual.exact();PR_CHECK(actual.metrics.patterns==2);
  same_dictionary(literal_slot(in.f,1,0),chart_slot(in.f,actual.source,actual.chart,1,0,actual.err));
  const auto d=literal_slot(in.f,1,0);for(size_t r=0;r<d.count;++r)PR_CHECK(d.rows[r].masks[1]==1);}
}
void child_only_lower_bound(){
 stage="mixed-child-under-fixed-exterior-cannot-beat-Q2";
 const auto in=coupling(15);const uint64_t roots[]{in.xa,in.xs,in.xc,in.xb};
 for(uint64_t root:roots){const auto d=literal_dictionary(in.f,root);PR_CHECK(d.count==1&&d.rows[0].baseline>=1);
  const auto q=d.rows[0].baseline+1+!(d.rows[0].masks[0]&3);PR_CHECK(q>=2);}
 // All mixed A/C trees have inside>=1 and X's exact exterior costs>=1.
 // ParentP has exterior maskC/constant0 and attains its lower bound1.
 // This tiny literal proof does not certify unrestricted real-data optima.
}
}
int main(){exact_literal_envelopes();weighted_original_classes();child_only_lower_bound();puts("independent parent-context mathematics passed");}
