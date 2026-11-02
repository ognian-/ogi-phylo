#pragma once
#include "rs_chart_optimize_fixture.hpp"

// Complete ordinary literal whole trees, never an admission/DP numerical helper.
namespace rs_part_bank_chart_test {
using namespace ogi_phylo;namespace f=rs_chart_test;namespace b=rs_scaffold_test;namespace o=rs_chart_optimize_test;
inline constexpr unsigned carrier_bits=15,old_bits=14,incoming_bits=1;
inline f::tree crossing(){auto t=b::display(incoming_bits);for(unsigned i=t.leaves;i<t.count;++i){auto& n=t.nodes[i];if(n.left==1)n.left=3;else if(n.left==3)n.left=1;if(n.right==1)n.right=3;else if(n.right==3)n.right=1;}return t;}
inline unsigned radix(bool enriched,unsigned port){constexpr unsigned old[]{2,2,1,1,1,1},now[]{4,2,2,4,2,2};return enriched?now[port]:old[port];}
inline f::tree whole(bool enriched,uint64_t rank){unsigned digits[6]{};for(unsigned i=6;i>0;--i){digits[i-1]=unsigned(rank%radix(enriched,i-1));rank/=radix(enriched,i-1);}if(rank)abort();
 unsigned bits=15;constexpr unsigned children[]{1,2,4,5};for(unsigned child=0;child<4;++child)bits^=digits[children[child]]<<child;return b::display(bits);}
struct language {uint64_t raw{},physical{},best{__UINT64_MAX__},best_ua{},lower{};bool present[16]{};};
inline language enumerate(bool enriched){language r{};r.raw=enriched?256:4;uint64_t mins[3]{__UINT64_MAX__,__UINT64_MAX__,__UINT64_MAX__};const auto data=b::observations();
 for(uint64_t rank=0;rank<r.raw;++rank){const auto tree=rs_part_bank_chart_test::whole(enriched,rank);const auto score=f::oracle(tree,data);unsigned bits{};
  // The finite literal rank's selected child coordinates determine its physical word.
  unsigned digits[6]{};auto value=rank;for(unsigned i=6;i>0;--i){digits[i-1]=unsigned(value%radix(enriched,i-1));value/=radix(enriched,i-1);}constexpr unsigned children[]{1,2,4,5};bits=15;for(unsigned i=0;i<4;++i)bits^=digits[children[i]]<<i;
  if(!r.present[bits]){r.present[bits]=true;++r.physical;}if(score.total<r.best){r.best=score.total;r.best_ua=score.ua;}
  for(unsigned site=0;site<3;++site){uint64_t closed=__UINT64_MAX__;for(unsigned state=0;state<4;++state){const auto x=score.root[site][state]+uint64_t(state!=data.reference[site]);if(x<closed)closed=x;}if(closed<mins[site])mins[site]=closed;}}
 for(auto value:mins)r.lower+=value;return r;
}
inline uint64_t fresh_scores{};
inline void verified(const rs_fold& point,const f::tree& tree,const f::data& data){f::exact(point,tree,data);const auto expected=f::oracle(tree,data);memory_budget scratch{8*f::mib};rs_score_metrics r{};error e{};++fresh_scores;
 if(!point.score({},r,e,&scratch)||!r.completed||r.score!=expected.total||r.ua_score!=expected.ua||scratch.current()||scratch.scratch_current())abort();}
}
