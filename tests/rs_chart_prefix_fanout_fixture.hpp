#pragma once
#include "rs_chart_prefix_fixture.hpp"
namespace rs_chart_fanout_test {
namespace p=rs_chart_prefix_test;namespace f=rs_chart_test;namespace b=rs_scaffold_test;
using namespace ogi_phylo;
struct child {uint64_t partition{},left{},right{},lower{},site_min[3]{};};
struct expected {
 uint64_t initial_lower{},parent_lower{},parent_rank{},children{},split{};
 child rows[4]{};bool parent_rank_available{true},child_ranks_available{true},parent_zero{true};
};
inline expected finite(const p::finite& d,unsigned k,uint64_t rank,const f::data& data){
 expected e{};e.parent_rank=rank;e.parent_zero=!rank;unsigned digits[6]{},zero[6]{};p::decode(d,k,rank,digits);
 e.initial_lower=p::prefix(d,0,zero,data).lower;e.parent_lower=p::prefix(d,k,digits,data).lower;
 if(k==d.count)return e;e.children=d.radix[k];e.split=__UINT64_MAX__;
 for(unsigned i=0;i<e.children;++i){digits[k]=i;const auto proof=p::prefix(d,k+1,digits,data);auto& r=e.rows[i];r.lower=proof.lower;
  for(unsigned site=0;site<3;++site)r.site_min[site]=proof.site_min[site];
  const auto logical=d.logical[k];if(d.six&&logical<2){r.left=i/2;r.right=i%2;}else r.partition=i;
  if(r.lower<e.split)e.split=r.lower;
 }return e;
}
inline p::finite disjoint(bool swapped=false){auto d=p::six();d.swapped=swapped;d.count=4;
 for(unsigned i=0;i<4;++i){d.logical[i]=i+2;d.radix[i]=2;}return d;}
inline expected all_a(unsigned children,bool zero=true){expected e{};e.children=children;e.parent_zero=zero;
 for(unsigned i=0;i<children;++i)e.rows[i].left=i;return e;}
inline void verified(const rs_fold& value,const f::tree& tree,const f::data& data){
 f::exact(value,tree,data);const auto expected=f::oracle(tree,data);memory_budget scratch{8*f::mib};rs_score_metrics score{};error e{};++p::fresh_scores;
 fprintf(stderr,"fanout_external_score_start=%llu\n",(unsigned long long)p::fresh_scores);fflush(stderr);
 if(!(value.score({},score,e,&scratch)&&score.completed&&score.score==expected.total&&score.ua_score==expected.ua&&!scratch.current()&&!scratch.scratch_current()))p::fail("fresh owned fanout whole score with independent scratch",__LINE__);
}
}
