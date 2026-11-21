#pragma once
#include "fixture.hpp"
#include "oracle.hpp"

namespace propagated_response_original {
inline bool same_column(const fixture& f,size_t a,size_t b){
  if(f.reference[a]!=f.reference[b])return false;
  for(size_t n=0;n<f.node_count;++n)if(f.leaf(n)&&f.sequence(n)[a]!=f.sequence(n)[b])return false;
  return true;
}
inline signature exported_row(const fixture& f,const dag_fitch_chart& chart,uint64_t node,uint64_t row,error& err){
  PR_CHECK(f.sites()<=320);
  dag_fitch_chart_frontier_row frontier{};require(chart.inspect_frontier(node,row,frontier,err),err);
  dag_fitch_chart_profile_cell cells[320]{};size_t count{};require(chart.copy_profile(node,row,0,cells,320,count,err),err);
  signature result{};result.columns=f.sites();result.baseline=frontier.baseline;
  bool seen[320]{};uint64_t weight_sum{};
  for(size_t p=0;p<count;++p){
    const auto& cell=cells[p];PR_CHECK(cell.pattern==p&&cell.representative_site&&cell.representative_site<=f.sites());
    const auto rep=size_t(cell.representative_site-1);size_t first=f.sites(),weight{};
    PR_CHECK(!seen[rep]&&cell.mask&&cell.mask<16&&cell.reference==base(f.reference[rep]));seen[rep]=true;
    for(size_t s=0;s<f.sites();++s)if(same_column(f,s,rep)){if(first==f.sites())first=s;++weight;}
    PR_CHECK(first==rep&&weight==cell.weight);weight_sum+=weight;
  }
  PR_CHECK(weight_sum==f.sites());
  for(size_t s=0;s<f.sites();++s){size_t found=count;
    for(size_t p=0;p<count;++p)if(same_column(f,s,size_t(cells[p].representative_site-1))){PR_CHECK(found==count);found=p;}
    PR_CHECK(found<count);result.masks[s]=cells[found].mask;
  }
  return result;
}
inline dictionary chart_dictionary(const fixture& f,const dag_fitch_chart& chart,uint64_t node,error& err){
  dag_fitch_chart_node_metrics m{};require(chart.inspect_node(node,m,err),err);PR_CHECK(!m.is_ua&&m.frontier_complete);
  dictionary result{};
  for(uint64_t r=0;r<m.frontier_rows;++r){const auto old=result.count;result.insert(exported_row(f,chart,node,r,err));PR_CHECK(result.count==old+1);}
  PR_CHECK(result.count);return result;
}
inline dictionary chart_slot(const fixture& f,const graph& source,const dag_fitch_chart& chart,uint64_t parent,uint64_t group,error& err){
  dictionary result{};size_t alternatives{};
  for(uint64_t e=0;e<source.edges.size();++e){const auto edge=source.edges[e];if(edge.parent!=parent||edge.clade!=group)continue;
    ++alternatives;const auto component=chart_dictionary(f,chart,edge.child,err);
    for(size_t r=0;r<component.count;++r)result.insert(component.rows[r]);
  }PR_CHECK(alternatives&&result.count);return result;
}
inline dictionary literal_slot(const fixture& f,size_t parent,size_t group){
  dictionary result{};size_t alternatives{};
  for(size_t e=0;e<f.edge_count;++e){const auto edge=f.edges[e];if(edge.parent!=parent||edge.clade!=group)continue;
    ++alternatives;const auto component=literal_dictionary(f,edge.child);
    for(size_t r=0;r<component.count;++r)result.insert(component.rows[r]);
  }PR_CHECK(alternatives&&result.count);return result;
}
inline void same_dictionary(const dictionary& a,const dictionary& b){
  PR_CHECK(a.count==b.count);
  for(size_t i=0;i<a.count;++i){size_t matches{};for(size_t j=0;j<b.count;++j){
    const auto& x=a.rows[i];const auto& y=b.rows[j];bool same=x.columns==y.columns;
    for(size_t s=0;s<x.columns&&same;++s)same=x.masks[s]==y.masks[s];
    if(same){PR_CHECK(x.baseline==y.baseline);++matches;}
  }PR_CHECK(matches==1);}
}
inline uint64_t one_site_cost(const dictionary& d,uint8_t mask){
  size_t found=d.count;for(size_t r=0;r<d.count;++r)if(d.rows[r].columns==1&&d.rows[r].masks[0]==mask){PR_CHECK(found==d.count);found=r;}
  PR_CHECK(found<d.count);return d.rows[found].baseline;
}
} // namespace propagated_response_original
