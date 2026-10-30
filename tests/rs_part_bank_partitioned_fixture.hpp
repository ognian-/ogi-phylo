#pragma once
#include "rs_part_four_partitions_fixture.hpp"

namespace rs_part_bank_partitioned_test {
using namespace ogi_phylo;
namespace small=rs_part_four_partitions_test;
// A distinct ten-leaf fixture supplies 65 ordered partitions of proper a..h.
// Every leaf is C and the reference is A: the unique unconstrained optimum
// has all internal states C, I=0 and one reference closure, TOTAL1/UA1.
// Thus topology enumeration is unnecessary for this boundary-only oracle.
struct node {int left{-1},right{-1},parent{-1},leaf{-1};};
struct tree {node nodes[20]{};unsigned count{10};int anchor{-1},root{-1};};
inline unsigned population(unsigned mask){unsigned out{};for(unsigned i=0;i<8;++i)out+=bool(mask&(1u<<i));return out;}
inline int join(tree& t,int a,int b){if(t.count>=20||a<0||b<0)rs_part_partitions_test::failed("cap literal join",__LINE__);const auto n=int(t.count++);t.nodes[unsigned(n)].left=a;t.nodes[unsigned(n)].right=b;t.nodes[unsigned(a)].parent=n;t.nodes[unsigned(b)].parent=n;return n;}
inline tree display(unsigned group,bool donor=false){
  if(group>65)rs_part_partitions_test::failed("cap literal partition",__LINE__);
  tree out{};for(unsigned i=0;i<10;++i)out.nodes[i].leaf=int(i);const auto mask=group+1;
  int left=-1,right=-1;for(unsigned i=0;i<8;++i){auto& part=(mask&(1u<<i))?left:right;part=part<0?int(i):join(out,part,int(i));}
  out.anchor=join(out,left,right);out.root=donor?join(out,out.anchor,join(out,8,9)):join(out,join(out,out.anchor,8),9);return out;
}
inline uint64_t members(const tree& t,int id){const auto& n=t.nodes[unsigned(id)];return n.leaf>=0?uint64_t{1}<<unsigned(n.leaf):members(t,n.left)|members(t,n.right);}
inline bool fixture(graph& out,const load_options& options,error& err,const tree& t){
  constexpr const char identity[]="partition-bank-cap-reference";char names[10][64]{};uint64_t lengths[10]{},strings=1+sizeof(identity)-1;
  for(unsigned i=0;i<10;++i){const auto n=snprintf(names[i],sizeof names[i],"partition-bank-cap-leaf-%c",'a'+int(i));if(n<=0||n>=int(sizeof names[i]))return false;lengths[i]=uint64_t(n);strings+=lengths[i];}
  if(!out.initialize({.nodes=20,.edges=19,.mutations=10,.alleles=10,.strings=strings,.samples=10},options,err))return false;
  out.strings[0]='A';out.reference_sequence={0,1};uint64_t text=1;out.reference_id={text,sizeof(identity)-1};for(unsigned k=0;k<sizeof(identity)-1;++k)out.strings[text+k]=uint8_t(identity[k]);text+=sizeof(identity)-1;
  for(unsigned i=0;i<10;++i){out.samples[i]={text,lengths[i]};for(uint64_t k=0;k<lengths[i];++k)out.strings[text+k]=uint8_t(names[i][k]);text+=lengths[i];auto& n=out.nodes[i+1];n.samples_begin=i;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=out.samples[i];}
  uint64_t edge{},mutation{};const auto add=[&](uint64_t parent,int child,unsigned side){auto& e=out.edges[edge];e={.source_id=int64_t(90000+edge*17),.parent=parent,.child=uint64_t(child)+1,.clade=side,.mutation_begin=mutation,.weight=11};++edge;if(t.nodes[unsigned(child)].leaf>=0){out.mutations[mutation]={.position=1,.parent=0,.reference=0,.has_reference=true,.alleles_begin=mutation,.allele_count=1};out.alleles[mutation]=1;++mutation;e.mutation_count=1;}};
  add(0,t.root,0);for(unsigned n=10;n<t.count;++n){add(n+1,t.nodes[n].left,0);add(n+1,t.nodes[n].right,1);}return edge==19&&mutation==10&&text==strings&&finalize_graph(out,options,err);
}
} // namespace rs_part_bank_partitioned_test
