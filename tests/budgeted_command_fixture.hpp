#pragma once
// Fixed, independently enumerated six-taxon worlds for the command bridge.
// This is not a production walk/merge transcript or a CPP-main inclusion.
#include "final_context_fixture.hpp"

namespace budgeted_command_test {
using namespace ogi_phylo;
namespace fc=final_context_test;
constexpr uint64_t mib=uint64_t{1}<<20;
enum class world { blocked, paid, returned, batch };
inline bool source(graph& g,const load_options& o,error& e,bool biased_root=false) {
  fc::model m{};m.nodes=10;
  for(unsigned n=1;n<10;++n)m.state[n][1]=1;
  constexpr unsigned c[]{3,7,8,9};for(auto n:c)m.state[n][0]=1;
  if(biased_root)m.state[1][0]=1;
  constexpr uint8_t names[]{'a','b','e','c','d','f'};
  for(unsigned i=0;i<6;++i)m.name[4+i]=names[i];
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,3);fc::add(m,1,3,1,4);
  for(unsigned i=0;i<3;++i)fc::add(m,2,4+i,i,float(5+i));
  for(unsigned i=0;i<3;++i)fc::add(m,3,7+i,i,float(8+i));
  return fc::emit(m,g,o,e);
}
// Every real role has C at site2; site3 and the reference UA are A.
// Leaf sets use a..f bits. Internal identity includes the complete partition,
// not only descendant membership, so different optimal topologies stay distinct.
struct role { uint8_t name{},site1{};uint64_t parts[3]{}; };
constexpr role roles[]{
  {'a',0,{}},{'b',0,{}},{'e',0,{}},{0,0,{1,2,16}},
  {'c',1,{}},{'d',1,{}},{'f',1,{}},{0,1,{4,8,32}},
  {0,0,{19,44}},{0,0,{63}},{0,0,{1,16}},{0,1,{2,4}},
  {0,1,{6,8,32}},{0,0,{17,46}},{0,1,{4,8}},{0,1,{12,32}},
  {0,0,{1,2}},{0,0,{3,16}},{0,0,{1,12}},{0,0,{13,16}},
  {0,0,{2,32}},{0,0,{29,34}},{0,0,{2,17}},{0,1,{8,32}},
  {0,1,{19,40}},{0,1,{4,59}},{0,0,{2,16}},{0,0,{1,18}},
  {0,1,{19,32}},{0,1,{4,8,51}}
};
struct arc { uint64_t parent{},child{};float weight{}; };
constexpr arc base_edges[]{
  {9,8,-0.0f},{8,3,3},{8,7,4},{3,0,5},{3,1,6},{3,2,7},{7,4,8},{7,5,9},{7,6,10}
};
constexpr arc paid_edges[]{
  {9,13,-0.0f},{13,10,3},{13,12,4},{10,0,5},{10,2,7},
  {12,5,9},{12,6,10},{12,11,1},{11,4,1},{11,1,1}
};
constexpr arc returned_edges[]{
  {16,0,5},{16,1,6},{14,4,8},{14,5,9},{8,15,1},
  {15,14,1},{15,6,1},{8,17,1},{17,16,1},{17,2,1}
};
constexpr arc batch_edges[]{
  {9,21,-0.0f},{21,19,3},{19,2,7},{20,1,1},{20,6,1},{21,20,1},
  {19,18,1},{18,0,1},{18,14,1},{9,25,-0.0f},{22,1,6},{22,10,1},
  {10,0,1},{10,2,1},{25,24,1},{24,22,1},{25,4,1},{24,23,1},
  {23,5,1},{23,6,1},{27,0,5},{29,4,8},{29,5,9},{9,29,1},
  {29,28,1},{28,6,1},{28,27,1},{27,26,1},{26,1,1},{26,2,1}
};
inline uint64_t membership(uint64_t n) {
  if(roles[n].name)return uint64_t{1}<<(roles[n].name-'a');
  return roles[n].parts[0]|roles[n].parts[1]|roles[n].parts[2];
}
inline int32_t state(uint64_t n,unsigned p) {
  return n==9?0:p==0?roles[n].site1:p==1?1:0;
}
inline bool less_set(uint64_t a,uint64_t b) {
  while(a&&b){const auto x=__builtin_ctzll(a),y=__builtin_ctzll(b);
    if(x!=y)return x<y;a&=a-1;b&=b-1;}
  return !a&&b;
}
struct projection { arc edges[49]{};bool present[30]{};uint64_t nodes{},count{},mutations{}; };
inline projection expected(world w) {
  projection out{};
  auto add=[&](const arc* a,size_t count){for(size_t i=0;i<count;++i)out.edges[out.count++]=a[i];};
  add(base_edges,9);
  if(w==world::paid)add(paid_edges,10);
  if(w==world::returned||w==world::batch)add(returned_edges,10);
  if(w==world::batch)add(batch_edges,30);
  for(uint64_t e=0;e<out.count;++e){const auto& a=out.edges[e];out.present[a.parent]=out.present[a.child]=true;
    for(unsigned p=0;p<3;++p)out.mutations+=state(a.parent,p)!=state(a.child,p);}
  for(bool p:out.present)out.nodes+=p;
  return out;
}
inline bool science(const graph& g,world w) {
  const auto want=expected(w);
  if(!g.finalized||g.nodes.size()!=want.nodes||g.edges.size()!=want.count||g.mutations.size()!=want.mutations||
      g.alleles.size()!=want.mutations||g.reference_sequence.size!=3||g.samples.size()!=6)return false;
  for(unsigned p=0;p<3;++p)if(g.strings[g.reference_sequence.offset+p]!='A')return false;
  uint64_t masks[30]{},mapping[30]{};bool used[30]{},seen[49]{};
  for(uint64_t n=0;n<want.nodes;++n)if(g.nodes[n].kind==node_kind::leaf){const auto name=fc::name(g,n);
    if(name<'a'||name>'f')return false;masks[n]=uint64_t{1}<<(name-'a');}
  for(uint64_t pass=0;pass<want.nodes;++pass)for(uint64_t e=0;e<want.count;++e)masks[g.edges[e].parent]|=masks[g.edges[e].child];
  for(uint64_t n=0;n<want.nodes;++n){uint64_t part[3]{},degree{};
    for(uint64_t c=0;c<g.nodes[n].outgoing_count;++c){const auto& edge=g.edges[g.outgoing[g.nodes[n].outgoing_begin+c]];
      const auto bits=masks[edge.child];uint64_t i{};while(i<degree&&part[i]!=bits)++i;
      if(i==degree){if(degree==3)return false;part[degree++]=bits;}}
    mapping[n]=__UINT64_MAX__;
    for(uint64_t role=0;role<30;++role)if(want.present[role]&&!used[role]){
      const auto kind=role==9?node_kind::ua:roles[role].name?node_kind::leaf:node_kind::inner;
      if(g.nodes[n].kind!=kind||masks[n]!=membership(role)||(roles[role].name&&fc::name(g,n)!=roles[role].name))continue;
      bool equal=true;for(unsigned p=0;p<3;++p)equal&=fitch_test::base(g,n,int32_t(p+1))==state(role,p);
      uint64_t wanted_degree{};for(auto p:roles[role].parts)wanted_degree+=bool(p);
      if(degree!=wanted_degree)equal=false;
      for(uint64_t p=0;p<degree;++p){bool found{};for(auto x:roles[role].parts)found|=x==part[p];equal&=found;}
      if(equal){mapping[n]=role;used[role]=true;break;}
    }
    if(mapping[n]==__UINT64_MAX__)return false;
  }
  for(uint64_t e=0;e<want.count;++e){const auto& a=g.edges[e];const auto p=mapping[a.parent],c=mapping[a.child];uint64_t match{};
    while(match<want.count&&(seen[match]||want.edges[match].parent!=p||want.edges[match].child!=c))++match;
    if(match==want.count||fc::bits(a.weight)!=fc::bits(want.edges[match].weight))return false;seen[match]=true;
    uint64_t clade{};for(auto bits:roles[p].parts)if(bits&&less_set(bits,membership(c)))++clade;
    if(a.clade!=clade)return false;
    uint64_t at{};for(unsigned site=0;site<3;++site)if(state(p,site)!=state(c,site)){
      if(at==a.mutation_count)return false;const auto& m=g.mutations[a.mutation_begin+at++];
      if(m.position!=int32_t(site+1)||m.parent!=state(p,site)||m.has_reference||m.reference||m.allele_count!=1||
          m.chromosome.size||g.alleles[m.alleles_begin]!=state(c,site))return false;
    }
    if(at!=a.mutation_count)return false;
  }
  return true;
}
} // namespace budgeted_command_test
