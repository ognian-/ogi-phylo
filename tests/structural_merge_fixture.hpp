#pragma once
// Independent source/union literals. Production preparation and merging never
// construct these expectations; masks are deliberately tiny test-only values.
#include "fitch_fixture.hpp"
#include <ogi_phylo/merge.hpp>

namespace structural_merge_test {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__,node_capacity=16,edge_capacity=24;
enum class labels { letters, binary, anonymous };
enum class shape { balanced, caterpillar, dag };
struct arc {uint64_t parent{},child{},clade{};float weight{};};
struct model {uint64_t nodes{},edges{};int32_t state[node_capacity]{};uint8_t taxon[node_capacity]{};arc arcs[edge_capacity]{};};
inline void add(model& m,uint64_t p,uint64_t c,uint64_t clade,float weight){m.arcs[m.edges++]={p,c,clade,weight};}
inline model balanced(float first=-0.0f){
  model m{};m.nodes=8;m.state[1]=1;m.state[2]=m.state[3]=2;
  for(unsigned i=0;i<4;++i)m.taxon[4+i]=uint8_t(i+1);
  add(m,0,1,0,first);add(m,1,2,0,2);add(m,1,3,1,3);
  add(m,2,4,0,4);add(m,2,5,1,5);add(m,3,6,0,6);add(m,3,7,1,7);return m;
}
inline model caterpillar(){
  model m{};m.nodes=8;m.state[1]=1;m.state[2]=m.state[3]=2;
  for(unsigned i=0;i<4;++i)m.taxon[4+i]=uint8_t(i+1);
  add(m,0,1,0,11);add(m,1,2,0,12);add(m,1,7,1,13);
  add(m,2,3,0,14);add(m,2,6,1,15);add(m,3,4,0,16);add(m,3,5,1,17);return m;
}
// Semantic roles: UA, CAA roots AB|CD and ABC|D, GAA AB/CD/ABC,
// then four AAA leaves. Equal genome+universe does NOT identify a root.
inline model dag(float first=-0.0f){
  model m{};m.nodes=10;m.state[1]=m.state[2]=1;m.state[3]=m.state[4]=m.state[5]=2;
  for(unsigned i=0;i<4;++i)m.taxon[6+i]=uint8_t(i+1);
  add(m,0,1,0,first);add(m,0,2,0,11);add(m,1,3,0,2);add(m,1,4,1,3);
  add(m,2,5,0,12);add(m,2,9,1,13);add(m,5,3,0,14);add(m,5,8,1,15);
  add(m,3,6,0,4);add(m,3,7,1,5);add(m,4,8,0,6);add(m,4,9,1,7);return m;
}
inline model make(shape s){return s==shape::balanced?balanced():s==shape::caterpillar?caterpillar():dag();}
// Two physical CAA parents with the SAME partition collapse to one canonical
// node; replacing the second with GAA keeps both. No source record is removed.
inline model duplicate(bool distinct=false,bool reverse=false){
  model m{};m.nodes=5;m.state[1]=1;m.state[2]=distinct?2:1;m.taxon[3]=1;m.taxon[4]=2;
  add(m,0,1,0,0.0f);add(m,0,2,0,-0.0f);add(m,1,3,0,0.0f);add(m,1,4,1,9);
  add(m,2,3,0,-0.0f);add(m,2,4,1,2);
  if(reverse)for(unsigned i=0;i<3;++i){const auto a=m.arcs[i];m.arcs[i]=m.arcs[5-i];m.arcs[5-i]=a;}return m;
}
inline model collapsed(bool reverse=false){
  model m{};m.nodes=4;m.state[1]=1;m.taxon[2]=1;m.taxon[3]=2;
  add(m,0,1,0,reverse?-0.0f:0.0f);add(m,1,2,0,reverse?-0.0f:0.0f);add(m,1,3,1,2);return m;
}
inline model permuted(const model& source){
  auto m=source;for(uint64_t n=0;n<m.nodes;++n){m.state[m.nodes-1-n]=source.state[n];m.taxon[m.nodes-1-n]=source.taxon[n];}
  for(uint64_t e=0;e<m.edges;++e){const auto& a=source.arcs[m.edges-1-e];m.arcs[e]={m.nodes-1-a.parent,m.nodes-1-a.child,a.clade,a.weight};}return m;
}
struct bytes {const uint8_t* data{};uint64_t count{};};
inline bytes name(unsigned taxon,labels mode){
  static constexpr uint8_t letters[]{"abcdefghijklmnopqrstuvwxyz"};
  static constexpr uint8_t binary[]{'a','a',0,'a','a','b'};
  static constexpr uint8_t generated[]{'<','>','<','>','#','1','<','>','#','2','<','>','#','3'};
  if(mode==labels::letters)return taxon&&taxon<=26?bytes{letters+taxon-1,1}:bytes{};
  if(!taxon||taxon>4)return {};
  if(mode==labels::binary){constexpr uint64_t at[]{0,1,3,5},size[]{1,2,2,1};return {binary+at[taxon-1],size[taxon-1]};}
  return {generated+(taxon==1?0:2+4*(taxon-2)),taxon==1?2u:4u};
}
inline uint64_t root(const model& m){bool incoming[node_capacity]{};for(uint64_t e=0;e<m.edges;++e)incoming[m.arcs[e].child]=true;
  uint64_t out=none;for(uint64_t n=0;n<m.nodes;++n)if(!incoming[n]){if(out!=none)return none;out=n;}return out;}
inline uint64_t mutations(const model& m){uint64_t out{};for(uint64_t e=0;e<m.edges;++e)out+=m.state[m.arcs[e].parent]!=m.state[m.arcs[e].child];return out;}
inline bool emit(const model& m,graph& g,const load_options& o,error& err,labels mode=labels::letters,bool fallback=false){
  if(m.nodes>node_capacity||m.edges>edge_capacity||root(m)==none||m.state[root(m)])return false;
  uint64_t samples{},strings=3;for(uint64_t n=0;n<m.nodes;++n)if(m.taxon[n]&&mode!=labels::anonymous){const auto text=name(m.taxon[n],mode);if(!text.count)return false;++samples;strings+=text.count;}
  const auto changes=mutations(m);if(!g.initialize({.nodes=m.nodes,.edges=m.edges,.mutations=changes,.alleles=changes,.strings=strings,.samples=samples},o,err))return false;
  g.format=source_format::native;for(unsigned p=0;p<3;++p)g.strings[p]='A';g.reference_sequence={0,3};uint64_t sample{},text_at=3,mutation{};
  for(uint64_t n=0;n<m.nodes;++n){auto& out=g.nodes[n];out.source_id=-int64_t(500+17*n);
    if(!m.taxon[n]||mode==labels::anonymous)continue;const auto text=name(m.taxon[n],mode);
    for(uint64_t i=0;i<text.count;++i)g.strings[text_at+i]=text.data[i];g.samples[sample]={text_at,text.count};
    out.samples_begin=sample++;out.sample_count=1;out.compat_sample_present=!(fallback&&m.taxon[n]==2);out.compat_sample={text_at,text.count};text_at+=text.count;}
  for(uint64_t e=0;e<m.edges;++e){const auto& a=m.arcs[e];auto& out=g.edges[e];out={.source_id=-int64_t(900+19*e),.parent=a.parent,.child=a.child,.clade=a.clade,.mutation_begin=mutation,.weight=a.weight};
    const auto from=m.state[a.parent],to=m.state[a.child];if(from!=to){g.mutations[mutation]={.position=1,.parent=from,.reference=0,.has_reference=true,.alleles_begin=mutation,.allele_count=1};g.alleles[mutation++]=to;++out.mutation_count;}}
  return mutation==changes&&finalize_graph(g,o,err);
}
inline uint32_t bits(float value){uint32_t out{};memcpy(&out,&value,sizeof out);return out;}
inline uint64_t taxon(const graph& g,uint64_t n,labels mode){const auto& a=g.nodes[n];const auto text=a.compat_sample_present?a.compat_sample:a.sample_count?g.samples[a.samples_begin]:text_ref{};
  for(unsigned t=1;t<=4;++t){const auto wanted=name(t,mode);if(text.size!=wanted.count)continue;bool same=true;
    for(uint64_t i=0;i<text.size;++i)same&=g.strings[text.offset+i]==wanted.data[i];if(same)return t;}return 0;}
inline void masks(const model& m,uint64_t* out){for(uint64_t n=0;n<m.nodes;++n)out[n]=m.taxon[n]?uint64_t{1}<<(m.taxon[n]-1):0;
  for(uint64_t pass=0;pass<m.nodes;++pass)for(uint64_t e=0;e<m.edges;++e)out[m.arcs[e].parent]|=out[m.arcs[e].child];}
inline bool science(const graph& g,const model& expected,labels mode,memory_budget& scratch,error& err){
  if(!g.finalized||g.nodes.size()!=expected.nodes||g.edges.size()!=expected.edges||g.nodes.size()>node_capacity||g.edges.size()>edge_capacity||
     g.mutations.size()!=mutations(expected)||g.alleles.size()!=mutations(expected)||g.reference_sequence.size!=3||g.newick.size||g.annotations.size())return false;
  for(unsigned p=0;p<3;++p)if(g.strings[g.reference_sequence.offset+p]!='A')return false;
  uint64_t wanted[node_capacity]{},actual[node_capacity]{},mapping[node_capacity]{};bool used[node_capacity]{},seen[edge_capacity]{};masks(expected,wanted);uint64_t leaves{};
  for(uint64_t n=0;n<g.nodes.size();++n)if(g.nodes[n].kind==node_kind::leaf){const auto t=taxon(g,n,mode);if(!t)return false;actual[n]=uint64_t{1}<<(t-1);++leaves;}
  if(g.samples.size()!=leaves)return false;
  for(uint64_t pass=0;pass<g.nodes.size();++pass)for(uint64_t e=0;e<g.edges.size();++e)actual[g.edges[e].parent]|=actual[g.edges[e].child];
  const auto ua=root(expected);
  for(uint64_t n=0;n<g.nodes.size();++n){uint64_t k{};for(;k<expected.nodes;++k){
      if(used[k]||g.nodes[n].kind!=(k==ua?node_kind::ua:expected.taxon[k]?node_kind::leaf:node_kind::inner)||actual[n]!=wanted[k]||
         (expected.taxon[k]&&taxon(g,n,mode)!=expected.taxon[k])||fitch_test::base(g,n,1)!=expected.state[k]||
         fitch_test::base(g,n,2)||fitch_test::base(g,n,3)||g.nodes[n].genome.count!=uint64_t(bool(expected.state[k])))continue;
      uint64_t a[4]{},b[4]{};bool bounded=true;
      for(uint64_t e=0;e<g.edges.size();++e)if(g.edges[e].parent==n){if(g.edges[e].clade>=4){bounded=false;break;}a[g.edges[e].clade]|=actual[g.edges[e].child];}
      for(uint64_t e=0;e<expected.edges;++e)if(expected.arcs[e].parent==k)b[expected.arcs[e].clade]|=wanted[expected.arcs[e].child];
      if(!bounded||memcmp(a,b,sizeof a))continue;break;}
    if(k==expected.nodes)return false;mapping[n]=k;used[k]=true;
    if(g.nodes[n].sample_count!=uint64_t(bool(expected.taxon[k]))||g.nodes[n].compat_sample_present!=bool(expected.taxon[k]))return false;}
  for(uint64_t e=0;e<g.edges.size();++e){const auto& a=g.edges[e];uint64_t k{};
    while(k<expected.edges&&(seen[k]||expected.arcs[k].parent!=mapping[a.parent]||expected.arcs[k].child!=mapping[a.child]||expected.arcs[k].clade!=a.clade))++k;
    if(k==expected.edges||bits(a.weight)!=bits(expected.arcs[k].weight))return false;seen[k]=true;const auto from=expected.state[expected.arcs[k].parent],to=expected.state[expected.arcs[k].child];
    if(a.mutation_count!=uint64_t(from!=to))return false;if(from!=to){const auto& m=g.mutations[a.mutation_begin];
      if(m.position!=1||m.parent!=from||m.has_reference||m.reference||m.chromosome.size||m.allele_count!=1||g.alleles[m.alleles_begin]!=to)return false;}}
  return validate_semantics(g,{.memory=&scratch},err)&&validate_semantics_dense(g,{.memory=&scratch},err);
}
// D,B,C,B: node records in dag() semantic-role order, edges in its literal order.
constexpr uint64_t node_occurrences[10]{4,3,2,4,3,2,4,4,4,4};
constexpr uint64_t edge_occurrences[12]{3,2,3,3,2,2,2,2,4,4,3,3};
} // namespace structural_merge_test
