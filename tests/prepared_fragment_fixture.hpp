#pragma once
// Independent proper-subset literals: local a/e/f ranks0/1/2 become0/4/5
// in the complete a/b/c/d/e/f universe, so Patricia shape must be rebuilt.
#include "final_context_fixture.hpp"
namespace prepared_fragment_test {
using namespace ogi_phylo;
using model=final_context_test::model;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
inline uint32_t bits(float f){return final_context_test::bits(f);}
inline void append_fixture_arc(model& m,uint64_t p,uint64_t c,uint64_t clade,float w){final_context_test::add(m,p,c,clade,w);}
inline model whole(unsigned boundary=1,unsigned variant=0){
  model m{};m.nodes=12;m.state[1][0]=uint8_t(boundary);
  m.name[4]='a';m.name[8]='e';m.name[9]='f';m.name[6]='b';m.name[10]='c';m.name[11]='d';
  m.state[4][0]=m.state[8][0]=m.state[9][0]=1;
  if(variant==1){m.name[4]='b';m.name[6]='a';m.state[4][0]=0;m.state[6][0]=1;}
  if(variant==2)m.state[8][0]=2;
  append_fixture_arc(m,0,1,0,boundary==1?11:12);append_fixture_arc(m,1,2,0,boundary==1?0.0f:-0.0f);append_fixture_arc(m,1,3,1,boundary==1?14:16);
  append_fixture_arc(m,2,4,0,2);append_fixture_arc(m,2,5,1,3);append_fixture_arc(m,3,6,0,4);append_fixture_arc(m,3,7,1,5);
  append_fixture_arc(m,5,8,0,6);append_fixture_arc(m,5,9,1,7);append_fixture_arc(m,7,10,0,8);append_fixture_arc(m,7,11,1,9);return m;
}
inline model fragment(bool empty=false,bool minus=false,bool lower=false){
  model m{};m.nodes=6;m.state[0][0]=empty?0:1;m.state[1][0]=m.state[2][0]=m.state[4][0]=m.state[5][0]=1;m.state[3][0]=2;
  m.name[2]='a';m.name[4]='e';m.name[5]='f';append_fixture_arc(m,0,1,0,minus?-0.0f:0.0f);
  append_fixture_arc(m,1,2,0,lower?19:21);append_fixture_arc(m,1,3,1,22);append_fixture_arc(m,3,4,0,23);append_fixture_arc(m,3,5,1,24);return m;
}
inline model full_fragment(bool empty=false){auto m=whole();m.state[0][0]=empty?0:1;return m;}
// Roles: UA, exterior CAA/GAA, old aef, outside bcd, a, old ef, b, cd,
// e/f/c/d, then new CAA aef and GAA ef. Outside roles never gain occurrences.
inline model expected(uint64_t calls=1,bool minus_first=false,bool lower=true){
  model m{};m.nodes=calls?15:13;m.state[1][0]=1;m.state[2][0]=2;
  m.name[5]='a';m.name[7]='b';m.name[11]='c';m.name[12]='d';m.name[9]='e';m.name[10]='f';
  m.state[5][0]=m.state[9][0]=m.state[10][0]=1;
  append_fixture_arc(m,0,1,0,11);append_fixture_arc(m,0,2,0,12);append_fixture_arc(m,1,3,0,0.0f);append_fixture_arc(m,1,4,1,14);append_fixture_arc(m,2,3,0,-0.0f);append_fixture_arc(m,2,4,1,16);
  append_fixture_arc(m,3,5,0,2);append_fixture_arc(m,3,6,1,3);append_fixture_arc(m,4,7,0,4);append_fixture_arc(m,4,8,1,5);
  append_fixture_arc(m,6,9,0,6);append_fixture_arc(m,6,10,1,7);append_fixture_arc(m,8,11,0,8);append_fixture_arc(m,8,12,1,9);
  if(calls){m.state[13][0]=1;m.state[14][0]=2;append_fixture_arc(m,13,5,0,lower?19:21);append_fixture_arc(m,13,14,1,22);append_fixture_arc(m,14,9,0,23);append_fixture_arc(m,14,10,1,24);
    append_fixture_arc(m,1,13,0,minus_first?-0.0f:0.0f);append_fixture_arc(m,2,13,0,minus_first?-0.0f:0.0f);}return m;
}
inline bool emit(const model& m,graph& out,const load_options& o,error& e){return final_context_test::emit(m,out,o,e);}
inline uint64_t mutations(const model& m){uint64_t count{};for(uint64_t e=0;e<m.edges;++e)for(unsigned p=0;p<3;++p)count+=m.state[m.arcs[e].parent][p]!=m.state[m.arcs[e].child][p];return count;}
inline void masks(const model& m,uint64_t* out){for(uint64_t n=0;n<m.nodes;++n)out[n]=m.name[n]?uint64_t{1}<<(m.name[n]-'a'):0;
  for(uint64_t pass=0;pass<m.nodes;++pass)for(uint64_t e=0;e<m.edges;++e)out[m.arcs[e].parent]|=out[m.arcs[e].child];}
inline uint64_t node_occurrence(uint64_t r,uint64_t calls){return r==0?2:r==1||r==2?1:r>=13?calls:2+(r==5||r==9||r==10?calls:0);}
inline uint64_t edge_occurrence(uint64_t e,uint64_t calls){return e<6?1:e<14?2:calls;}
inline bool science(const graph& g,const model& m,memory_budget& scratch,error& err){
  if(!g.finalized||g.nodes.size()!=m.nodes||g.edges.size()!=m.edges||g.mutations.size()!=mutations(m)||g.alleles.size()!=mutations(m)||
     g.samples.size()!=6||g.reference_sequence.size!=3||g.newick.size||g.annotations.size())return false;
  for(unsigned p=0;p<3;++p)if(g.strings[g.reference_sequence.offset+p]!='A')return false;
  uint64_t wanted[32]{},actual[32]{},map[32]{};bool used[32]{},seen[64]{};masks(m,wanted);
  for(uint64_t n=0;n<g.nodes.size();++n)if(g.nodes[n].kind==node_kind::leaf){const auto name=final_context_test::name(g,n);if(name<'a'||name>'f')return false;actual[n]=uint64_t{1}<<(name-'a');}
  for(uint64_t pass=0;pass<g.nodes.size();++pass)for(uint64_t e=0;e<g.edges.size();++e)actual[g.edges[e].parent]|=actual[g.edges[e].child];
  for(uint64_t n=0;n<g.nodes.size();++n){uint64_t r{};for(;r<m.nodes;++r){if(used[r]||g.nodes[n].kind!=(r==0?node_kind::ua:m.name[r]?node_kind::leaf:node_kind::inner)||actual[n]!=wanted[r]||
        (m.name[r]&&final_context_test::name(g,n)!=m.name[r]))continue;
      bool same=true;uint64_t entries{};for(unsigned p=0;p<3;++p){same&=fitch_test::base(g,n,int32_t(p+1))==m.state[r][p];entries+=m.state[r][p]!=0;}
      uint64_t a[2]{},b[2]{};for(uint64_t e=0;e<g.edges.size();++e)if(g.edges[e].parent==n){if(g.edges[e].clade>=2)return false;a[g.edges[e].clade]|=actual[g.edges[e].child];}
      for(uint64_t e=0;e<m.edges;++e)if(m.arcs[e].parent==r)b[m.arcs[e].clade]|=wanted[m.arcs[e].child];
      if(!same||g.nodes[n].genome.count!=entries||memcmp(a,b,sizeof a))continue;break;}
    if(r==m.nodes||g.nodes[n].sample_count!=uint64_t(bool(m.name[r]))||g.nodes[n].compat_sample_present!=bool(m.name[r]))return false;map[n]=r;used[r]=true;}
  for(uint64_t e=0;e<g.edges.size();++e){const auto& a=g.edges[e];uint64_t r{};while(r<m.edges&&(seen[r]||m.arcs[r].parent!=map[a.parent]||m.arcs[r].child!=map[a.child]||m.arcs[r].clade!=a.clade))++r;
    if(r==m.edges||bits(a.weight)!=bits(m.arcs[r].weight))return false;seen[r]=true;uint64_t at{};
    for(unsigned p=0;p<3;++p){const auto from=m.state[m.arcs[r].parent][p],to=m.state[m.arcs[r].child][p];if(from==to)continue;if(at==a.mutation_count)return false;
      const auto& v=g.mutations[a.mutation_begin+at++];if(v.position!=int32_t(p+1)||v.parent!=from||v.reference||v.has_reference||v.chromosome.size||v.allele_count!=1||g.alleles[v.alleles_begin]!=to)return false;}
    if(at!=a.mutation_count)return false;}
  return validate_semantics(g,{.memory=&scratch},err)&&validate_semantics_dense(g,{.memory=&scratch},err);
}
} // namespace prepared_fragment_test
