#pragma once
#include "rs_chart_prefix_fixture.hpp"

// All finite expectations come from complete ordinary literal whole trees.
// Parent LEFT/RIGHT options affect unselected child clades; selected children
// override those holes exactly once. No chart/search reduction supplies values.
namespace rs_chart_optimize_test {
namespace p=rs_chart_prefix_test;namespace f=rs_chart_test;namespace b=rs_scaffold_test;
using namespace ogi_phylo;
using finite=p::finite;
[[noreturn]]inline void fail(const char* x,int line){fprintf(stderr,"optimize fixture:%d %s\n",line,x);abort();}
#define OPT_REQUIRE(x) do{if(!(x))::rs_chart_optimize_test::fail(#x,__LINE__);}while(false)
inline finite disjoint(bool swapped=false){auto d=p::six();d.count=4;d.swapped=swapped;for(unsigned i=0;i<4;++i){d.logical[i]=i+2;d.radix[i]=2;}return d;}
inline finite coarse(bool swapped=false){auto d=p::six();d.count=2;d.swapped=swapped;return d;}
inline f::tree whole(const finite& d,const unsigned* digits){
 unsigned value[6]{};bool present[6]{};for(unsigned i=0;i<d.count;++i){present[d.logical[i]]=true;value[d.logical[i]]=digits[i];}
 if(!d.six){const bool parent=bool(value[0])^d.swapped;const bool child=present[1]?value[1]==unsigned(d.swapped):!parent;return f::tiny(parent,child);}
 unsigned bits=d.swapped?15:0;
 for(unsigned parent=0;parent<2;++parent)if(present[parent]){const unsigned mask=3u<<(2*parent);const unsigned pair=((value[parent]/2)^unsigned(d.swapped))|(((value[parent]%2)^unsigned(d.swapped))<<1);bits=(bits&~mask)|(pair<<(2*parent));}
 for(unsigned child=0;child<4;++child)if(present[child+2]){const unsigned bit=1u<<child;bits=(bits&~bit)|((value[child+2]^unsigned(d.swapped))<<child);}
 return b::display(bits);
}
struct expected {uint64_t lower{},site_min[3]{},completions{},best_total{__UINT64_MAX__},best_ua{},best_rank{};};
inline expected prefix(const finite& d,unsigned k,const unsigned* assigned,const f::data& data){
 expected e{};for(auto& v:e.site_min)v=__UINT64_MAX__;const auto count=p::product(d,0,d.count);
 for(uint64_t rank=0;rank<count;++rank){unsigned digits[6]{};p::decode(d,d.count,rank,digits);bool matches=true;for(unsigned i=0;i<k;++i)matches=matches&&digits[i]==assigned[i];if(!matches)continue;++e.completions;
  const auto score=f::oracle(rs_chart_optimize_test::whole(d,digits),data);if(score.total<e.best_total){e.best_total=score.total;e.best_ua=score.ua;e.best_rank=rank;}
  for(unsigned site=0;site<3;++site){uint64_t closed=__UINT64_MAX__;for(unsigned state=0;state<4;++state){const auto v=score.root[site][state]+uint64_t(state!=data.reference[site]);if(v<closed)closed=v;}if(closed<e.site_min[site])e.site_min[site]=closed;}}
 OPT_REQUIRE(e.completions==p::product(d,k,d.count));for(auto v:e.site_min)e.lower+=v;return e;
}
inline uint64_t fresh_scores{};
inline void verified(const rs_fold& value,const f::tree& want,const f::data& data){
 f::exact(value,want,data);const auto expected=f::oracle(want,data);memory_budget scratch{8*f::mib};rs_score_metrics score{};error e{};++fresh_scores;
 OPT_REQUIRE(value.score({},score,e,&scratch)&&score.completed&&score.score==expected.total&&score.ua_score==expected.ua);
 OPT_REQUIRE(!scratch.current()&&!scratch.scratch_current());
}
inline unsigned digit(const finite& d,unsigned index,uint64_t partition,uint64_t left,uint64_t right){
 OPT_REQUIRE(index<d.count);if(d.six&&d.logical[index]<2){OPT_REQUIRE(!partition&&left<2&&right<2);return unsigned(2*left+right);}OPT_REQUIRE(partition<2&&!left&&!right);return unsigned(partition);
}
#undef OPT_REQUIRE
}
