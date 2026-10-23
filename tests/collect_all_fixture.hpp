#pragma once
// Independent ALL-profit truth: literal fresh genomes/partitions/edge weights,
// not a widened K4 oracle or a production merge/search transcript.
#include "spr_min_collect_fixture.hpp"
#include "radius_spr_walk_fixture.hpp"
namespace all_collect_test {
using namespace ogi_phylo;
namespace ct=collect_test;
namespace fc=final_context_test;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
struct witness{uint64_t index,src,dst,lca,score,ua;};
constexpr witness order[6]{{8,4,7,3,3,0},{9,4,8,3,3,0},{10,4,9,3,2,0},
  {18,6,2,1,3,0},{20,7,4,3,3,0},{27,9,4,3,3,0}};
// Role numbers are ONLY manual oracle IDs. Every state is a three-site
// genotype against AAA; parts are a..e leaf masks, not native node IDs.
struct role{uint8_t name;int32_t states[3];uint64_t parts[2];};
constexpr role roles[25]{
  {0,{0,0,0},{31,0}},{0,{0,0,0},{1,30}},{'a',{0,0,0},{}},
  {0,{0,0,0},{2,28}},{0,{0,0,0},{4,24}},{'b',{1,1,0},{}},
  {0,{0,0,0},{8,16}},{'c',{0,0,0},{}},{'d',{0,1,0},{}},{'e',{1,1,0},{}},
  {0,{2,2,0},{8,16}},{0,{0,1,0},{2,28}},{0,{0,1,0},{4,24}},{0,{0,1,0},{8,16}},
  {0,{0,0,0},{26,4}},{0,{0,1,0},{18,8}},{0,{1,1,0},{2,16}},
  {0,{1,1,0},{8,16}},{0,{1,1,0},{2,24}},{0,{1,1,0},{10,16}},{0,{1,1,0},{2,8}},
  {0,{0,0,0},{5,26}},{0,{0,0,0},{1,4}},
  {0,{0,1,0},{4,8}},{0,{0,1,0},{18,12}}
};
struct arc{uint64_t parent,child;float weight;};
constexpr arc base[12]{{0,1,-0.0f},{1,2,2},{1,3,3},{3,4,4},{3,5,5},{4,6,6},
  {4,7,7},{6,8,8},{6,9,9},{4,10,10},{10,8,11},{10,9,12}};
constexpr arc baseline[9]{{0,1,-0.0f},{1,2,2},{1,11,3},{11,5,5},{11,12,4},
  {12,7,7},{12,13,6},{13,8,8},{13,9,9}};
constexpr arc alternatives[6][9]{
  {{0,1,-0.0f},{1,2,2},{1,14,1},{14,7,7},{14,18,1},{18,17,1},{18,5,1},{17,8,8},{17,9,9}},
  {{0,1,-0.0f},{1,2,2},{1,14,1},{14,7,7},{14,19,6},{19,9,9},{19,20,1},{20,8,1},{20,5,1}},
  {{0,1,-0.0f},{1,2,2},{1,14,1},{14,7,7},{14,15,6},{15,8,8},{15,16,1},{16,9,1},{16,5,1}},
  {{0,21,-0.0f},{21,18,3},{21,22,1},{18,5,5},{18,17,1},{22,2,1},{22,7,1},{17,8,8},{17,9,9}},
  {{0,1,-0.0f},{1,2,2},{1,14,3},{14,7,1},{14,18,1},{18,5,1},{18,17,1},{17,8,8},{17,9,9}},
  {{0,1,-0.0f},{1,2,2},{1,24,3},{24,23,4},{24,16,1},{23,7,7},{23,8,1},{16,5,1},{16,9,1}}
};
constexpr uint64_t prefix_nodes[7]{14,17,19,21,23,23,25},
  prefix_edges[7]{19,26,31,36,41,41,46},prefix_mutations[7]{15,18,21,23,25,25,28};
struct projection{
  arc edges[46]{};bool present[25]{};uint64_t nodes{},count{},mutations{};
  void add(arc a){uint64_t at{};while(at<count&&(edges[at].parent!=a.parent||edges[at].child!=a.child))++at;
    if(at==count)edges[count++]=a;else if(a.weight<edges[at].weight)edges[at].weight=a.weight;
    present[a.parent]=present[a.child]=true;}
  void finish(){nodes=mutations=0;for(bool p:present)nodes+=p;for(uint64_t e=0;e<count;++e)for(unsigned s=0;s<3;++s)
    mutations+=roles[edges[e].parent].states[s]!=roles[edges[e].child].states[s];}
};
inline projection prefix(unsigned alternatives_added){projection p{};for(auto a:base)p.add(a);for(auto a:baseline)p.add(a);
  for(unsigned k=0;k<alternatives_added&&k<6;++k)for(auto a:alternatives[k])p.add(a);p.finish();return p;}
inline projection endpoint(unsigned ordinal){projection p{};for(auto a:alternatives[ordinal])p.add(a);p.finish();return p;}
// Explicit physical inputs: BASE11/12 once; per row ONE baseline10/9 and SIX
// distinct directed10/9 imports (even duplicate topology). UA is forced/reused
// once PER INPUT and excluded from duplicate_nodes, not source_nodes.
constexpr uint64_t graphs(uint64_t rows){return 1+7*rows;}
constexpr uint64_t source_nodes(uint64_t rows){return 11+70*rows;}
constexpr uint64_t source_edges(uint64_t rows){return 12+63*rows;}
constexpr uint64_t duplicate_nodes(uint64_t rows){return source_nodes(rows)-graphs(rows)-(25-1);}
constexpr uint64_t duplicate_edges(uint64_t rows){return source_edges(rows)-46;}
// Native primary projection excludes BASE's two nonfirst incoming edges and
// their four records:10E7M + each baseline4M/six fresh scores(3+3+2+3+3+3).
constexpr uint64_t projection_edges(uint64_t rows){return 10+63*rows;}
constexpr uint64_t projection_mutations(uint64_t rows){return 7+21*rows;}
inline uint64_t mask(uint64_t role){const auto& r=roles[role];return r.name?uint64_t{1}<<(r.name-'a'):r.parts[0]|r.parts[1];}
// Enumerate stored-record costs directly from the literal acyclic role graph:
// choose one child per clade and take the product of the child worlds. This
// does not run a minimum sampler, production scorer or production merger.
inline bool world_scores(const projection& p,uint64_t n,uint64_t (&out)[16],uint64_t& count){
  out[0]=0;count=1;
  for(auto part:roles[n].parts){if(!part)continue;uint64_t choices[16]{},choice_count{};
    for(uint64_t e=0;e<p.count;++e){const auto& a=p.edges[e];if(a.parent!=n||mask(a.child)!=part)continue;
      uint64_t child[16]{},child_count{};if(!world_scores(p,a.child,child,child_count))return false;
      uint64_t cost{};for(unsigned s=0;s<3;++s)cost+=roles[n].states[s]!=roles[a.child].states[s];
      for(uint64_t i=0;i<child_count;++i){if(choice_count==16)return false;choices[choice_count++]=cost+child[i];}}
    if(!choice_count||count>16/choice_count)return false;uint64_t combined[16]{},at{};
    for(uint64_t i=0;i<count;++i)for(uint64_t j=0;j<choice_count;++j)combined[at++]=out[i]+choices[j];
    count=at;for(uint64_t i=0;i<count;++i)out[i]=combined[i];}
  return true;
}
inline bool less(uint64_t a,uint64_t b){while(a&&b){const auto x=__builtin_ctzll(a),y=__builtin_ctzll(b);
  if(x!=y)return x<y;a&=a-1;b&=b-1;}return !a&&b;}
// canonical=false is a fresh Fitch TREE, whose real ordered clades/source IDs
// are additionally checked by radius_walk_test::exact_output in the raw test.
// This reader walks genomes: take ownership/copy-ledger observations FIRST.
inline bool science(const graph& g,const projection& p,bool canonical=true){
  if(!g.finalized||g.nodes.size()!=p.nodes||g.edges.size()!=p.count||g.mutations.size()!=p.mutations||g.alleles.size()!=p.mutations||
      g.samples.size()!=5||g.reference_sequence.size!=3||g.newick.size)return false;
  for(unsigned s=0;s<3;++s)if(g.strings[g.reference_sequence.offset+s]!='A')return false;
  for(uint64_t e=0;e<p.count;++e)if(g.edges[e].parent>=p.nodes||g.edges[e].child>=p.nodes)return false;
  uint64_t masks[25]{},mapping[25]{};bool used[25]{},seen[46]{};
  for(uint64_t n=0;n<p.nodes;++n)if(g.nodes[n].kind==node_kind::leaf){const auto name=fc::name(g,n);if(name<'a'||name>'e')return false;masks[n]=uint64_t{1}<<(name-'a');}
  for(uint64_t pass=0;pass<p.nodes;++pass)for(uint64_t e=0;e<p.count;++e)masks[g.edges[e].parent]|=masks[g.edges[e].child];
  for(uint64_t n=0;n<p.nodes;++n){uint64_t parts[2]{},degree{};for(uint64_t e=0;e<p.count;++e)if(g.edges[e].parent==n){
      const auto m=masks[g.edges[e].child];uint64_t at{};while(at<degree&&parts[at]!=m)++at;if(at==degree){if(degree==2)return false;parts[degree++]=m;}}
    uint64_t role{};for(;role<25;++role){if(!p.present[role]||used[role])continue;const auto& r=roles[role];
      const auto kind=role==0?node_kind::ua:r.name?node_kind::leaf:node_kind::inner;
      if(g.nodes[n].kind!=kind||masks[n]!=mask(role)||(r.name&&fc::name(g,n)!=r.name))continue;
      const uint64_t expected_degree=uint64_t(bool(r.parts[0]))+bool(r.parts[1]);if(degree!=expected_degree)continue;
      bool equal=true;for(uint64_t at=0;at<degree;++at)equal&=parts[at]==r.parts[0]||parts[at]==r.parts[1];
      uint64_t entries{};for(unsigned s=0;s<3;++s){equal&=fitch_test::base(g,n,int32_t(s+1))==r.states[s];entries+=r.states[s]!=0;}
      if(!equal||g.nodes[n].genome.count!=entries)continue;break;}
    if(role==25)return false;used[role]=true;mapping[n]=role;
    const bool leaf=roles[role].name; if(g.nodes[n].sample_count!=uint64_t(leaf)||g.nodes[n].compat_sample_present!=leaf)return false;}
  for(uint64_t e=0;e<p.count;++e){const auto& a=g.edges[e];const auto parent=mapping[a.parent],child=mapping[a.child];uint64_t at{};
    while(at<p.count&&(seen[at]||p.edges[at].parent!=parent||p.edges[at].child!=child))++at;
    if(at==p.count||fc::bits(a.weight)!=fc::bits(p.edges[at].weight))return false;seen[at]=true;
    uint64_t clade{};for(auto part:roles[parent].parts)if(part&&less(part,mask(child)))++clade;
    if(canonical&&a.clade!=clade)return false;
    uint64_t mutation{};for(unsigned s=0;s<3;++s)if(roles[parent].states[s]!=roles[child].states[s]){
      if(mutation==a.mutation_count)return false;const auto& m=g.mutations[a.mutation_begin+mutation++];
      if(m.position!=int32_t(s+1)||m.parent!=roles[parent].states[s]||m.has_reference==canonical||m.reference||m.chromosome.size||
          m.allele_count!=1||g.alleles[m.alleles_begin]!=roles[child].states[s])return false;}
    if(mutation!=a.mutation_count)return false;}
  return true;
}
} // namespace all_collect_test
