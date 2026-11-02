#pragma once
#include "rs_chart_fixture.hpp"

// Finite ordinary-whole completions, independent of chart compilation or
// prefix reduction. These fixture radices describe at most six selected ports.
namespace rs_chart_prefix_test {
namespace f=rs_chart_test;namespace b=rs_scaffold_test;
using namespace ogi_phylo;
[[noreturn]]inline void fail(const char* message,int line){fprintf(stderr,"prefix fixture:%d %s\n",line,message);abort();}
#define PREFIX_REQUIRE(x) do{if(!(x))::rs_chart_prefix_test::fail(#x,__LINE__);}while(false)
struct finite {
  bool six{},swapped{};unsigned count{};unsigned logical[6]{},radix[6]{};
};
inline finite tiny(bool swapped=false,bool child_first=false){
  finite d{};d.swapped=swapped;d.count=2;d.logical[0]=child_first?1:0;d.logical[1]=child_first?0:1;d.radix[0]=d.radix[1]=2;return d;
}
inline finite six(bool preorder=false){
  finite d{};d.six=true;d.count=6;const unsigned order[]{0,2,3,1,4,5};
  for(unsigned i=0;i<6;++i){d.logical[i]=preorder?order[i]:i;d.radix[i]=d.logical[i]<2?4:2;}return d;
}
inline uint64_t product(const finite& d,unsigned begin,unsigned end){uint64_t value=1;for(unsigned i=begin;i<end;++i)value*=d.radix[i];return value;}
inline void decode(const finite& d,unsigned k,uint64_t rank,unsigned (&digits)[6]){
  for(unsigned i=0;i<6;++i)digits[i]=0;
  for(unsigned i=k;i>0;--i){digits[i-1]=unsigned(rank%d.radix[i-1]);rank/=d.radix[i-1];}PREFIX_REQUIRE(!rank);
}
inline f::tree whole(const finite& d,const unsigned* digits){
  unsigned selected[6]{};for(unsigned i=0;i<d.count;++i)selected[d.logical[i]]=digits[i];
  if(!d.six)return f::tiny(bool(selected[0])^d.swapped,selected[1]==unsigned(d.swapped));
  unsigned bits{};for(unsigned i=0;i<4;++i)bits|=(selected[i+2]^unsigned(d.swapped))<<i;return b::display(bits);
}
inline void descriptors(const rs_fold& carrier,const finite& d,unsigned k,const unsigned* digits,rs_scaffold_part* parts){
  for(unsigned i=0;i<d.count;++i){const auto logical=d.logical[i];
    const auto cut=d.six?f::cut(carrier,logical<2?6*logical:3*(logical-2),logical<2?6:3):f::cut(carrier,0,logical?3:5);
    parts[i]={cut,0,0,0};if(i>=k)continue;
    if(d.six&&logical<2){parts[i].left=digits[i]/2;parts[i].right=digits[i]%2;}else parts[i].partition=digits[i];
  }
}
struct expected {uint64_t lower{},site_min[3]{},completions{};};
inline expected prefix(const finite& d,unsigned k,const unsigned* assigned,const f::data& data){
  expected e{};for(auto& value:e.site_min)value=__UINT64_MAX__;
  const auto count=product(d,0,d.count);
  for(uint64_t rank=0;rank<count;++rank){unsigned digits[6]{};decode(d,d.count,rank,digits);bool matches=true;
    for(unsigned i=0;i<k;++i)matches=matches&&digits[i]==assigned[i];if(!matches)continue;++e.completions;
    const auto score=f::oracle(whole(d,digits),data);
    for(unsigned site=0;site<3;++site){uint64_t closed=__UINT64_MAX__;
      for(unsigned state=0;state<4;++state){const auto value=score.root[site][state]+uint64_t(state!=data.reference[site]);if(value<closed)closed=value;}
      if(closed<e.site_min[site])e.site_min[site]=closed;
    }
  }PREFIX_REQUIRE(e.completions==product(d,k,d.count));for(const auto value:e.site_min)e.lower+=value;return e;
}
inline uint64_t fresh_scores{};
inline void verified(const rs_fold& value,const f::tree& want,const f::data& data){
  f::exact(value,want,data);const auto expected=f::oracle(want,data);memory_budget scratch{8*f::mib};rs_score_metrics score{};error e{};++fresh_scores;
  PREFIX_REQUIRE(value.score({},score,e,&scratch)&&score.completed&&score.score==expected.total&&score.ua_score==expected.ua);
  PREFIX_REQUIRE(!scratch.current()&&!scratch.scratch_current());
}
#undef PREFIX_REQUIRE
}
