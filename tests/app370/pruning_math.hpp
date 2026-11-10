#pragma once
// Independent public client. Completed App369 supplies only fixture transport
// and its already independent raw-mask whole-tree/coloring oracle.
#include "../app369/query_fixture.hpp"

namespace app370 {
namespace q=app369;
using namespace ogi_phylo;
inline const char* phase="setup";
[[noreturn]] inline void fail(const char* text,int line){
  fprintf(stderr,"App370:%d %s phase=%s\n",line,text,phase);abort();
}
#define CHECK370(x) do{if(!(x))::app370::fail(#x,__LINE__);}while(false)
inline uint64_t plus(uint64_t a,uint64_t b){CHECK370(b<=q::none-a);return a+b;}
inline uint64_t times(uint64_t a,uint64_t b){CHECK370(!a||b<=q::none/a);return a*b;}
inline uint64_t closed(const q::row& r,unsigned reference){
  uint64_t result=q::inf;
  for(unsigned s=0;s<4;++s){const auto x=plus(r.state[s],s!=reference);if(x<result)result=x;}
  return result;
}
inline bool same(const rs_conditional_chart_choice& a,const rs_conditional_chart_choice& b){
  return a.port==b.port&&a.partition==b.partition&&a.left==b.left&&a.right==b.right;
}
inline bool extends(const q::word& value,const q::word& prefix,size_t length){
  if(value.rows.size()<length)return false;
  for(size_t i=0;i<length;++i)if(!same(value.rows[i],prefix.rows[i]))return false;
  return true;
}
struct word_value {q::word word{};uint64_t costs[6]{},total{},ua{};};
struct finite {
  q::old::value_sequence<word_value> values{};
  uint64_t classes{},weight[6]{},baseline[6]{},baseline_total{},best{q::none};
  unsigned pattern[6]{};
  explicit finite(q::fixture& f){
    const auto literal=q::expected_language();CHECK370(q::old::same_language(f.values(),literal));
    const auto all=q::old::words(literal);CHECK370(all.size()==25);
    error e{};const auto* carrier=f.domain.carrier_view(e);CHECK370(carrier);
    const auto& observed=carrier->observations();classes=observed.class_count();CHECK370(classes==6);
    uint64_t mapped[6]{},start{};
    for(unsigned p=0;p<6;++p){mapped[p]=observed.site_class(start+1);CHECK370(mapped[p]<classes);start=plus(start,f.input.weights[p]);}
    CHECK370(start==f.input.sites());
    for(unsigned j=0;j<classes;++j){
      bool found{};uint64_t expected_weight{};
      for(unsigned p=0;p<6;++p)if(mapped[p]==j){pattern[j]=p;found=true;expected_weight=plus(expected_weight,f.input.weights[p]);}
      const auto* info=observed.class_info(j);CHECK370(found&&info&&info->weight==expected_weight&&info->reference==f.input.reference(pattern[j]));
      weight[j]=expected_weight;baseline[j]=q::none;
    }
    for(const auto& word:all){
      word_value value{};value.word=word;const auto tree=q::old::emit(literal,f.literal,word);
      for(unsigned j=0;j<classes;++j){
        const auto response=q::states(tree,f.input,pattern[j],tree.root);
        value.costs[j]=times(closed(response,f.input.reference(pattern[j])),weight[j]);
        value.total=plus(value.total,value.costs[j]);
        value.ua=plus(value.ua,times(response.state[f.input.reference(pattern[j])]!=q::old::minimum(response),weight[j]));
        if(value.costs[j]<baseline[j])baseline[j]=value.costs[j];
      }
      const auto independent=q::score(tree,f.input);CHECK370(value.total==independent.total&&value.ua==independent.ua);
      if(value.total<best)best=value.total;values.push_back(value);
    }
    for(unsigned j=0;j<classes;++j)baseline_total=plus(baseline_total,baseline[j]);
    CHECK370(baseline_total==147&&best==189&&values[0].total==233&&values[0].ua==39);
    // Literal per-pattern weighted minima, independent of native class order.
    // A bypass eight-tip group groups both A pairs and both B pairs together
    // in pattern2: one change, rather than the base split's two. Both eight-
    // tip bypasses are admitted, so its whole optimum is(1+1+1)*7=21.
    const uint64_t by_pattern[]{65,25,21,33,3,0};
    for(unsigned p=0;p<6;++p)CHECK370(baseline[mapped[p]]==by_pattern[p]);
    CHECK370(plus(baseline_total,plus(117-65,plus(45-25,35-21)))==233);
  }
  uint64_t prefix(const q::word& word,size_t length,uint64_t (&out)[6])const{
    for(auto& x:out)x=q::none;bool found{};
    for(const auto& value:values)if(extends(value.word,word,length)){
      found=true;for(unsigned j=0;j<classes;++j)if(value.costs[j]<out[j])out[j]=value.costs[j];
    }
    CHECK370(found);uint64_t result{};for(unsigned j=0;j<classes;++j){CHECK370(out[j]>=baseline[j]);result=plus(result,out[j]);}return result;
  }
  void law()const{
    uint64_t partial_certificates{},four_class_certificates{},checked{},inactive{};
    for(const auto& value:values)for(size_t depth=1;depth<=value.word.rows.size();++depth){
      uint64_t costs[6]{};const auto exact=prefix(value.word,depth,costs);auto lower=baseline_total;
      for(unsigned j=0;j<classes;++j){
        lower=plus(lower,costs[j]-baseline[j]);CHECK370(lower<=exact);
        if(lower>=best&&j+1<classes)++partial_certificates;
        if(lower>=best&&j+1==4)++four_class_certificates;
        ++checked;
      }
      CHECK370(lower==exact);inactive+=value.word.rows.size()<7;
    }
    // All15 four-of-six class subsets admit an independent complete-prefix
    // certificate. Thus the opportunity is not an assumed native class order.
    uint64_t four_subsets{};
    for(unsigned mask=0;mask<64;++mask){
      if(q::old::population(mask)!=4)continue;bool certificate{};
      for(const auto& value:values){auto lower=baseline_total;
        for(unsigned j=0;j<classes;++j)if(mask&(1u<<j))lower=plus(lower,value.costs[j]-baseline[j]);
        certificate=certificate||lower>=best;
      }
      CHECK370(certificate);++four_subsets;
    }
    CHECK370(partial_certificates&&four_class_certificates&&four_subsets==15&&checked&&inactive);
    printf("App370 finite-law words=25 classes=6 baseline=147 incumbent=189 seed=233 prefix_class_checks=%llu early_certificates=%llu four_class_certificates=%llu certified_four_subsets=15 inactive_prefixes=%llu\n",
      (unsigned long long)checked,(unsigned long long)partial_certificates,(unsigned long long)four_class_certificates,(unsigned long long)inactive);
  }
  void public_exact(q::fixture& f)const{
    error e{};const auto* language=f.domain.language_view(e);CHECK370(language);
    memory_budget scratch{64*q::mib};auto limits=q::old::calls();limits.tile_classes=1;
    rs_conditional_chart_query_metrics root{};
    CHECK370(language->bound_prefix(nullptr,0,scratch,limits,root,e)&&root.completed&&root.prefix.bound_exact&&root.prefix.lower_bound==baseline_total&&!scratch.current());
    // Complete independent words plus proper prefixes, not a mirrored DP.
    const size_t indices[]{0,1,12,24};
    for(auto index:indices)for(size_t depth:{size_t{1},values[index].word.rows.size()}){
      uint64_t costs[6]{};const auto answer=prefix(values[index].word,depth,costs);
      rs_conditional_chart_query_metrics actual{};
      CHECK370(language->bound_prefix(values[index].word.rows.data(),depth,scratch,limits,actual,e)&&actual.completed&&actual.prefix.bound_exact&&actual.prefix.lower_bound==answer&&!scratch.current());
    }
  }
};
struct five_masks {
  uint8_t mask(unsigned leaf,unsigned)const{CHECK370(leaf<5);return leaf<3?1:2;}
};
inline void raw_colors_and_UA(){
  // Five terminals, exactly4^4 internal assignments per tree. The relaxed
  // response has UA1, but fixing the second tree has UA0 at the SAME TOTAL2.
  // Consequently a UA delta is not a legal nonnegative pruning increment.
  q::tree a{},b{};a.count=a.leaves=b.count=b.leaves=5;
  for(unsigned i=0;i<5;++i){a.nodes[i].leaf=int(i);b.nodes[i].leaf=int(i);}
  a.root=q::old::old::join(a,0,q::old::old::join(a,q::old::old::join(a,1,2),q::old::old::join(a,3,4)));
  b.root=q::old::old::join(b,4,q::old::old::join(b,q::old::old::join(b,0,1),q::old::old::join(b,2,3)));
  const five_masks masks{};const auto x=q::brute(a,masks,0),y=q::brute(b,masks,0);
  const auto ax=q::states(a,masks,0,a.root),by=q::states(b,masks,0,b.root);q::row relaxed{};
  for(unsigned s=0;s<4;++s){CHECK370(x.state[s]==ax.state[s]&&y.state[s]==by.state[s]);relaxed.state[s]=x.state[s]<y.state[s]?x.state[s]:y.state[s];}
  CHECK370(closed(relaxed,1)==2&&closed(y,1)==2&&relaxed.state[1]!=q::old::minimum(relaxed)&&y.state[1]==q::old::minimum(y));
  // Independent exhaustive-color controls also include real ambiguous masks.
  for(unsigned mode:{0u,1u,3u})for(unsigned variant:{0u,1u,2u}){
    const q::data data{mode};const auto tree=q::old::small_tree(variant);
    for(unsigned p=0;p<6;++p){const auto fast=q::states(tree,data,p,tree.root),all=q::brute(tree,data,p);for(unsigned s=0;s<4;++s)CHECK370(fast.state[s]==all.state[s]);}
  }
  // Checked mathematical boundary: equality at UINT64_MAX is valid; a later
  // positive increment would overflow, and c<b cannot be an unsigned delta.
  const auto maximum=q::none;CHECK370(plus(maximum-7,7)==maximum);
  CHECK370(8>maximum-(maximum-7)&&uint64_t{3}<uint64_t{4});
  printf("App370 UA-counterexample relaxed_TOTAL=2 relaxed_UA=1 fixed_TOTAL=2 fixed_UA=0 colors_per_tree=256\n");
}
} // namespace app370
