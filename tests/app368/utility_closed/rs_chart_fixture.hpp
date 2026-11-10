#pragma once
#include "rs_scaffold_fixture.hpp"

// Ordinary literal whole trees and a whole-tree four-state oracle. No chart,
// family, profile, envelope or emitter implementation supplies expectations.
namespace rs_chart_test {
using namespace ogi_phylo;
namespace base=rs_scaffold_test;
using base::tree;using base::data;using base::mib;using base::none;
inline uint64_t fresh_scores{};
[[noreturn]] inline void failure(const char* text,int line){
  fprintf(stderr,"chart fixture:%d %s\n",line,text);abort();
}
#define CHART_REQUIRE(x) do{if(!(x))::rs_chart_test::failure(#x,__LINE__);}while(false)
inline tree empty_tree(unsigned leaves){
  tree t{};t.ports=0;t.leaves=leaves;t.count=leaves;
  for(unsigned i=0;i<leaves;++i)t.nodes[i].leaf=int(i);return t;
}
inline tree tiny(bool parent1=false,bool child1=true){
  auto t=empty_tree(7);
  const int c=child1?base::join(t,base::join(t,0,2),1):base::join(t,base::join(t,0,1),2);
  const int p=parent1?base::join(t,c,base::join(t,3,4)):base::join(t,base::join(t,c,3),4);
  t.root=base::join(t,base::join(t,p,5),6);return t;
}
inline data tiny_data(){
  data d{};d.identity="chart-seven-independent-v1";
  for(unsigned l=0;l<7;++l)for(unsigned s=0;s<3;++s)d.masks[l][s]=1;
  for(unsigned s=0;s<3;++s)d.masks[0][s]=d.masks[1][s]=2;
  d.masks[2][1]=d.masks[3][1]=2;return d;
}
inline tree forest(bool alternative=false){
  auto t=empty_tree(9);
  int c=alternative?base::join(t,0,base::join(t,1,2)):base::join(t,base::join(t,0,1),2);
  c=base::join(t,base::join(t,c,3),4);
  const int other=alternative?base::join(t,5,base::join(t,6,7)):base::join(t,base::join(t,5,6),7);
  t.root=base::join(t,base::join(t,c,other),8);return t;
}
inline tree chain(bool alternative=false,unsigned ancestors=64){
  auto t=empty_tree(ancestors+4);
  int c=alternative?base::join(t,0,base::join(t,1,2)):base::join(t,base::join(t,0,1),2);
  for(unsigned i=0;i<ancestors;++i)c=base::join(t,c,int(3+i));
  t.root=base::join(t,c,int(ancestors+3));return t;
}
inline data all_a(unsigned leaves){
  data d{};d.identity="chart-all-A-independent-v1";
  for(unsigned l=0;l<leaves;++l)for(unsigned s=0;s<3;++s)d.masks[l][s]=1;return d;
}
struct whole_score {uint64_t total{},ua{},root[3][4]{};uint8_t inside_mask[3]{};};
inline whole_score oracle(const tree& t,const data& d){
  constexpr uint64_t inf=uint64_t{1}<<50;whole_score out{};
  for(unsigned site=0;site<3;++site){uint64_t cost[base::max_nodes][4]{};
    for(unsigned id=0;id<t.count;++id){const auto& n=t.nodes[id];
      for(unsigned state=0;state<4;++state){
        if(n.leaf>=0){cost[id][state]=(d.masks[unsigned(n.leaf)][site]&(1u<<state))?0:inf;continue;}
        CHART_REQUIRE(n.left>=0&&n.right>=0&&unsigned(n.left)<id&&unsigned(n.right)<id);
        uint64_t a=inf,b=inf;
        for(unsigned child=0;child<4;++child){
          const auto x=cost[unsigned(n.left)][child]+uint64_t(child!=state);
          const auto y=cost[unsigned(n.right)][child]+uint64_t(child!=state);
          if(x<a)a=x;if(y<b)b=y;
        }cost[id][state]=a+b;
      }
    }
    uint64_t inside=inf,closed=inf;
    for(unsigned s=0;s<4;++s){const auto value=cost[unsigned(t.root)][s];out.root[site][s]=value;
      if(value<inside)inside=value;const auto v=value+uint64_t(s!=d.reference[site]);if(v<closed)closed=v;}
    for(unsigned s=0;s<4;++s)if(out.root[site][s]==inside)out.inside_mask[site]|=uint8_t(1u<<s);
    out.total+=closed;out.ua+=!(out.inside_mask[site]&(1u<<d.reference[site]));
  }return out;
}
inline void observations(const rs_fold& fold,const tree& t,const data& d){
  CHART_REQUIRE(fold.observations().leaf_count()==t.leaves&&fold.observations().site_count()==3);
  const auto reference=fold.observations().reference_identity();
  CHART_REQUIRE(reference.size==strlen(d.identity)&&!memcmp(reference.data,d.identity,reference.size));
  error e{};for(unsigned leaf=0;leaf<t.leaves;++leaf){char wanted[32]{};base::name(leaf,wanted);const auto name=fold.name(leaf);
    CHART_REQUIRE(name.size==strlen(wanted)&&!memcmp(name.data,wanted,name.size));
    for(unsigned s=0;s<3;++s){uint8_t value{};CHART_REQUIRE(fold.mask(leaf,s+1,value,e)&&value==d.masks[leaf][s]);}}
  unsigned classes{},representative[3]{},weight[3]{},mapping[3]{};
  for(unsigned s=0;s<3;++s){unsigned c{};
    for(;c<classes;++c){const auto old=representative[c];bool same=d.reference[s]==d.reference[old];
      for(unsigned l=0;l<t.leaves;++l)same=same&&d.masks[l][s]==d.masks[l][old];if(same)break;}
    if(c==classes)representative[classes++]=s;++weight[c];mapping[s]=c;}
  CHART_REQUIRE(fold.observations().class_count()==classes);
  for(unsigned c=0;c<classes;++c){const auto* row=fold.observations().class_info(c);CHART_REQUIRE(row&&
    row->representative_site==representative[c]+1&&row->weight==weight[c]&&row->reference==d.reference[representative[c]]);}
  for(unsigned s=0;s<3;++s)CHART_REQUIRE(fold.observations().site_class(s+1)==mapping[s]);
}
inline void exact(const rs_fold& fold,const tree& t,const data& d){
  CHART_REQUIRE(fold.usable()&&fold.node_count()==t.count);base::topology(fold,fold.root(),t,t.root);observations(fold,t,d);
}
inline void verified(const rs_fold& fold,const tree& t,const data& d){
  exact(fold,t,d);const auto expected=oracle(t,d);error e{};rs_score_metrics score{};++fresh_scores;
  CHART_REQUIRE(fold.score({},score,e)&&score.completed&&score.score==expected.total&&score.ua_score==expected.ua);
}
inline void initialize(rs_fold& fold,memory_budget& memory,const tree& t,const data& d,
    storage_backend backend=storage_backend::chain,bool permute=false,rs_normalization normalization=rs_normalization::input_order_left_comb){
  base::initialize(fold,memory,t,d,backend,permute,normalization);
}
inline uint64_t cut(const rs_fold& f,unsigned first,unsigned count){return base::cut(f,first,count);}
inline void tiny_parts(const rs_fold& source,rs_scaffold_part (&out)[2],bool child_first=false){
  out[child_first?1:0]={cut(source,0,5),0,0,0};out[child_first?0:1]={cut(source,0,3),0,0,0};
}
inline void six_parts(const rs_fold& source,rs_scaffold_part (&out)[6],unsigned raw_parents=0,unsigned child_bits=0){
  out[0]={cut(source,0,6),0,uint64_t(raw_parents&1),uint64_t((raw_parents>>1)&1)};
  out[1]={cut(source,6,6),0,uint64_t((raw_parents>>2)&1),uint64_t((raw_parents>>3)&1)};
  for(unsigned p=0;p<4;++p)out[p+2]={cut(source,3*p,3),uint64_t((child_bits>>p)&1),0,0};
}
#undef CHART_REQUIRE
} // namespace rs_chart_test
