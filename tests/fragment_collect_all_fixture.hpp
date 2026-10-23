#pragma once
// Independent fixed-boundary literals. These small models are test-only;
// production extraction/search/Fitch/merge never constructs expectations.
#include "final_context_fixture.hpp"
namespace fragment_all_test {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__,node_capacity=48,edge_capacity=128;
struct arc{uint64_t parent{},child{},clade{};float weight{};};
struct model{uint64_t nodes{},edges{};int32_t state[node_capacity][3]{};uint8_t name[node_capacity]{};arc arcs[edge_capacity]{};};
inline void add(model& m,uint64_t p,uint64_t c,uint64_t clade,float weight){m.arcs[m.edges++]={p,c,clade,weight};}
// Whole TREE: UA0→parent1, with proper ABCDE root2 and outside f3. Sampling
// this already lexical BFS TREE preserves root2; extract2 supplies boundary
// CAA(1), GAA(2), or explicitly empty AAA(0). ABCDE is not the full universe.
// Variant1 swaps a/f (bothAAA) for a genuine no-context sink; variant2 changes
// e's absolute genotype for a genuine native fixed-leaf mismatch.
inline model whole(unsigned boundary=1,unsigned variant=0){
  model m{};m.nodes=12;m.state[1][0]=int32_t(boundary);
  constexpr uint64_t leaves[6]{4,6,8,10,11,3};for(unsigned i=0;i<6;++i)m.name[leaves[i]]=uint8_t('a'+i);
  m.state[6][0]=m.state[6][1]=m.state[11][0]=m.state[11][1]=1;m.state[10][1]=1;
  if(variant==1){m.name[3]='a';m.name[4]='f';}if(variant==2)m.state[11][0]=2;
  add(m,0,1,0,boundary==1?11.0f:12.0f);add(m,1,2,0,boundary==1?0.0f:-0.0f);add(m,1,3,1,boundary==1?14.0f:16.0f);
  constexpr uint64_t parents[8]{2,2,5,5,7,7,9,9},children[8]{4,5,6,7,8,9,10,11};
  constexpr float weights[8]{2,3,5,4,7,6,8,9};for(unsigned i=0;i<8;++i)add(m,parents[i],children[i],i%2,weights[i]);return m;
}
inline bool emit(const model& m,graph& g,const load_options& requested,error& e){
  if(m.nodes>node_capacity||m.edges>edge_capacity)return false;
  memory_budget seed_memory{8*mib};storage_pool pool{};genome_store store{};genome_handle seed{};
  if(!pool.initialize(seed_memory,storage_backend::chain,e)||!store.initialize(seed_memory,pool,genome_mode::shared,e))return false;
  genome_entry entries[3]{};size_t count{};for(unsigned p=0;p<3;++p)if(m.state[0][p])entries[count++]={int32_t(p+1),m.state[0][p]};
  if(!store.from_entries(entries,count,seed,e))return false;auto o=requested;if(count)o.root_boundary={&store,seed};
  uint64_t mutations{},samples{};for(uint64_t n=0;n<m.nodes;++n)samples+=bool(m.name[n]);
  for(uint64_t i=0;i<m.edges;++i)for(unsigned p=0;p<3;++p)mutations+=m.state[m.arcs[i].parent][p]!=m.state[m.arcs[i].child][p];
  if(!g.initialize({.nodes=m.nodes,.edges=m.edges,.mutations=mutations,.alleles=mutations,.strings=16,.samples=samples},o,e))return false;
  memcpy(&g.strings[0],"AAAref",6);memcpy(&g.strings[8],"abcdef",6);g.reference_sequence={0,3};g.reference_id={3,3};
  uint64_t at{};for(uint64_t n=0;n<m.nodes;++n){g.nodes[n].source_id=int64_t(7000+17*n);if(!m.name[n])continue;
    auto& out=g.nodes[n];g.samples[at]={uint64_t(8+m.name[n]-'a'),1};out.samples_begin=at;out.sample_count=1;
    out.compat_sample_present=true;out.compat_sample=g.samples[at++];}
  at=0;for(uint64_t i=0;i<m.edges;++i){const auto& a=m.arcs[i];auto& out=g.edges[i];
    out={.source_id=int64_t(9000+19*i),.parent=a.parent,.child=a.child,.clade=a.clade,.mutation_begin=at,.weight=a.weight};
    for(unsigned p=0;p<3;++p){const auto from=m.state[a.parent][p],to=m.state[a.child][p];if(from==to)continue;
      g.mutations[at]={.position=int32_t(p+1),.parent=from,.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=to;++out.mutation_count;}}
  return at==mutations&&finalize_graph(g,o,e);
}
// Manual semantic roles (not native IDs): outside UA/P_CAA/Q_GAA/f plus
// local genomes and child-leaf partitions. Leaf bits are a..f; all reference
// positions are AAA. Canonical identity includes the partition, not just leaves.
struct role{int32_t state[3];uint64_t parts[2];uint8_t name;};
constexpr role roles[37]{
  {{0,0,0}, {63,0}, 0},
  {{1,0,0}, {31,32}, 0},
  {{2,0,0}, {31,32}, 0},
  {{0,0,0}, {0,0}, 'f'},
  {{0,0,0}, {1,30}, 0},
  {{0,0,0}, {0,0}, 'a'},
  {{0,0,0}, {2,28}, 0},
  {{1,1,0}, {0,0}, 'b'},
  {{0,0,0}, {4,24}, 0},
  {{0,0,0}, {0,0}, 'c'},
  {{0,0,0}, {8,16}, 0},
  {{0,1,0}, {0,0}, 'd'},
  {{1,1,0}, {0,0}, 'e'},
  {{0,1,0}, {2,28}, 0},
  {{0,1,0}, {4,24}, 0},
  {{0,1,0}, {8,16}, 0},
  {{1,0,0}, {29,2}, 0},
  {{0,0,0}, {1,28}, 0},
  {{1,1,0}, {29,2}, 0},
  {{0,1,0}, {5,24}, 0},
  {{0,0,0}, {1,4}, 0},
  {{0,0,0}, {25,4}, 0},
  {{0,0,0}, {1,24}, 0},
  {{0,0,0}, {26,4}, 0},
  {{1,1,0}, {2,24}, 0},
  {{1,1,0}, {8,16}, 0},
  {{1,1,0}, {10,16}, 0},
  {{1,1,0}, {2,8}, 0},
  {{0,1,0}, {18,8}, 0},
  {{1,1,0}, {2,16}, 0},
  {{1,0,0}, {1,30}, 0},
  {{1,1,0}, {2,28}, 0},
  {{1,1,0}, {12,16}, 0},
  {{0,1,0}, {4,8}, 0},
  {{1,0,0}, {5,26}, 0},
  {{0,1,0}, {18,12}, 0},
  {{0,0,0}, {5,26}, 0},
};
struct local_edge{uint64_t parent,child;float weight;};
struct local_input{uint64_t root;float attachment;local_edge edges[8];};
constexpr local_input c_inputs[13]{
  {4,0.0f, {{4,5,2.0f},{4,13,3.0f},{13,7,5.0f},{13,14,4.0f},{14,9,7.0f},{14,15,6.0f},{15,11,8.0f},{15,12,9.0f}}},
  {16,1.0f, {{16,7,5.0f},{16,17,1.0f},{17,8,1.0f},{17,5,1.0f},{8,9,7.0f},{8,15,6.0f},{15,11,8.0f},{15,12,9.0f}}},
  {18,1.0f, {{18,7,5.0f},{18,19,4.0f},{19,15,6.0f},{19,20,1.0f},{15,11,8.0f},{15,12,9.0f},{20,9,1.0f},{20,5,1.0f}}},
  {16,1.0f, {{16,7,5.0f},{16,21,4.0f},{21,9,7.0f},{21,22,1.0f},{22,15,1.0f},{22,5,1.0f},{15,11,8.0f},{15,12,9.0f}}},
  {4,0.0f, {{4,5,2.0f},{4,23,1.0f},{23,9,7.0f},{23,24,1.0f},{24,25,1.0f},{24,7,1.0f},{25,11,8.0f},{25,12,9.0f}}},
  {4,0.0f, {{4,5,2.0f},{4,23,1.0f},{23,9,7.0f},{23,26,6.0f},{26,12,9.0f},{26,27,1.0f},{27,11,1.0f},{27,7,1.0f}}},
  {4,0.0f, {{4,5,2.0f},{4,23,1.0f},{23,9,7.0f},{23,28,6.0f},{28,11,8.0f},{28,29,1.0f},{29,12,1.0f},{29,7,1.0f}}},
  {16,0.0f, {{16,7,1.0f},{16,17,1.0f},{17,5,1.0f},{17,8,1.0f},{8,9,7.0f},{8,15,6.0f},{15,11,8.0f},{15,12,9.0f}}},
  {30,0.0f, {{30,5,2.0f},{30,31,3.0f},{31,7,5.0f},{31,32,1.0f},{32,12,9.0f},{32,33,1.0f},{33,11,1.0f},{33,9,1.0f}}},
  {34,0.0f, {{34,24,3.0f},{34,20,1.0f},{24,7,5.0f},{24,25,1.0f},{20,5,1.0f},{20,9,1.0f},{25,11,8.0f},{25,12,9.0f}}},
  {4,0.0f, {{4,5,2.0f},{4,23,3.0f},{23,9,1.0f},{23,24,1.0f},{24,7,1.0f},{24,25,1.0f},{25,11,8.0f},{25,12,9.0f}}},
  {30,0.0f, {{30,5,2.0f},{30,31,3.0f},{31,7,5.0f},{31,32,4.0f},{32,12,1.0f},{32,33,1.0f},{33,9,1.0f},{33,11,1.0f}}},
  {4,0.0f, {{4,5,2.0f},{4,35,3.0f},{35,33,4.0f},{35,29,1.0f},{33,9,7.0f},{33,11,1.0f},{29,7,1.0f},{29,12,1.0f}}},
};
constexpr local_input a_inputs[7]{
  {4,-0.0f, {{4,5,2.0f},{4,13,3.0f},{13,7,5.0f},{13,14,4.0f},{14,9,7.0f},{14,15,6.0f},{15,11,8.0f},{15,12,9.0f}}},
  {4,-0.0f, {{4,5,2.0f},{4,23,1.0f},{23,9,7.0f},{23,24,1.0f},{24,25,1.0f},{24,7,1.0f},{25,11,8.0f},{25,12,9.0f}}},
  {4,-0.0f, {{4,5,2.0f},{4,23,1.0f},{23,9,7.0f},{23,26,6.0f},{26,12,9.0f},{26,27,1.0f},{27,11,1.0f},{27,7,1.0f}}},
  {4,-0.0f, {{4,5,2.0f},{4,23,1.0f},{23,9,7.0f},{23,28,6.0f},{28,11,8.0f},{28,29,1.0f},{29,12,1.0f},{29,7,1.0f}}},
  {36,-0.0f, {{36,24,3.0f},{36,20,1.0f},{24,7,5.0f},{24,25,1.0f},{20,5,1.0f},{20,9,1.0f},{25,11,8.0f},{25,12,9.0f}}},
  {4,-0.0f, {{4,5,2.0f},{4,23,3.0f},{23,9,1.0f},{23,24,1.0f},{24,7,1.0f},{24,25,1.0f},{25,11,8.0f},{25,12,9.0f}}},
  {4,-0.0f, {{4,5,2.0f},{4,35,3.0f},{35,33,4.0f},{35,29,1.0f},{33,9,7.0f},{33,11,1.0f},{29,7,1.0f},{29,12,1.0f}}},
};
struct witness{uint64_t index,src,dst,lca;};
constexpr witness c_moves[12]{{2,2,5,1},{3,2,6,1},{4,2,7,1},{8,4,7,3},{9,4,8,3},{10,4,9,3},
  {13,5,2,1},{15,6,8,5},{18,6,2,1},{20,7,4,3},{23,8,6,5},{27,9,4,3}};
constexpr witness a_moves[6]{{8,4,7,3},{9,4,8,3},{10,4,9,3},{18,6,2,1},{20,7,4,3},{27,9,4,3}};
constexpr uint64_t c_scores[13]{5,4,4,4,4,4,3,4,4,3,4,4,4},c_ua[13]{1,0,1,0,1,1,1,0,0,0,1,0,1},
  a_scores[7]{4,3,3,2,3,3,3};
inline uint64_t ranks(unsigned b){return b==1?12:6;}
inline const witness& move(unsigned b,uint64_t ordinal){return b==1?c_moves[ordinal]:a_moves[ordinal];}
inline const local_input& input(unsigned b,uint64_t ordinal=none){const auto at=ordinal==none?0:ordinal+1;return b==1?c_inputs[at]:a_inputs[at];}
inline uint64_t score(unsigned b,uint64_t ordinal=none){const auto at=ordinal==none?0:ordinal+1;return b==1?c_scores[at]:a_scores[at]+uint64_t(b==2);}
inline uint64_t ua(unsigned b,uint64_t ordinal=none){return b==1?c_ua[ordinal==none?0:ordinal+1]:uint64_t(b==2);}

inline uint64_t mask(uint64_t n){return roles[n].name?uint64_t{1}<<(roles[n].name-'a'):roles[n].parts[0]|roles[n].parts[1];}
inline bool less(uint64_t a,uint64_t b){while(a&&b){const auto x=__builtin_ctzll(a),y=__builtin_ctzll(b);if(x!=y)return x<y;a&=a-1;b&=b-1;}return !a&&b;}
struct projection{
  local_edge edges[edge_capacity]{};uint64_t occurrences[edge_capacity]{},node_occurrences[37]{};
  uint64_t nodes{},count{},mutations{},calls{},projection_mutations{},context_scans{};
  void edge(uint64_t p,uint64_t c,float w){uint64_t at{};while(at<count&&(edges[at].parent!=p||edges[at].child!=c))++at;
    if(at==count){edges[count++]={p,c,w};}else if(w<edges[at].weight)edges[at].weight=w;++occurrences[at];}
  void finish(){nodes=mutations=0;for(auto n:node_occurrences)nodes+=bool(n);
    for(uint64_t e=0;e<count;++e)for(unsigned p=0;p<3;++p)mutations+=roles[edges[e].parent].state[p]!=roles[edges[e].child].state[p];}
  void append(unsigned boundary,uint64_t ordinal=none){context_scans+=nodes-1;const auto& a=input(boundary,ordinal);bool seen[37]{};seen[a.root]=true;
    for(auto e:a.edges){seen[e.parent]=seen[e.child]=true;edge(e.parent,e.child,e.weight);}
    for(unsigned n=0;n<37;++n)node_occurrences[n]+=seen[n];
    edge(1,a.root,a.attachment);edge(2,a.root,a.attachment);++calls;projection_mutations+=score(boundary,ordinal);finish();}
};
inline projection base(){projection p{};
  for(unsigned n=0;n<13;++n)p.node_occurrences[n]=(n==1||n==2)?1:2;
  constexpr local_edge arcs[14]{{0,1,11},{0,2,12},{1,4,0.0f},{1,3,14},{2,4,-0.0f},{2,3,16},
    {4,5,2},{4,6,3},{6,7,5},{6,8,4},{8,9,7},{8,10,6},{10,11,8},{10,12,9}};
  for(unsigned i=0;i<14;++i){p.edge(arcs[i].parent,arcs[i].child,arcs[i].weight);if(i>=6)p.occurrences[i]=2;}p.finish();return p;}
inline void append_batch(projection& p,const unsigned* boundaries,size_t count,uint64_t ordinals=none){
  uint64_t maximum{};for(size_t i=0;i<count;++i){p.append(boundaries[i]);if(ranks(boundaries[i])>maximum)maximum=ranks(boundaries[i]);}
  if(ordinals<maximum)maximum=ordinals;for(uint64_t k=0;k<maximum;++k)for(size_t i=0;i<count;++i)if(k<ranks(boundaries[i]))p.append(boundaries[i],k);}
inline projection expected(const unsigned* boundaries,size_t count,uint64_t ordinals=none){auto p=base();append_batch(p,boundaries,count,ordinals);return p;}
inline model local(unsigned boundary,uint64_t ordinal=none){
  const auto& a=input(boundary,ordinal);bool present[37]{};present[a.root]=true;for(auto e:a.edges)present[e.parent]=present[e.child]=true;
  uint64_t map[37]{};model m{};m.nodes=1;m.state[0][0]=int32_t(boundary);
  for(unsigned n=0;n<37;++n)if(present[n]){map[n]=m.nodes;m.name[m.nodes]=roles[n].name;
    for(unsigned p=0;p<3;++p)m.state[m.nodes][p]=roles[n].state[p];++m.nodes;}
  add(m,0,map[a.root],0,a.attachment);for(auto e:a.edges){uint64_t clade{};for(auto part:roles[e.parent].parts)if(part&&less(part,mask(e.child)))++clade;
    add(m,map[e.parent],map[e.child],clade,e.weight);}return m;
}
// Literal native traversal records, not a sorted topK extension. The CAA UA
// changes both baselineTOTAL/UA and the set of profitable directed witnesses.
constexpr uint64_t c_candidate_scores[28]{none,5,4,4,4,none,none,5,4,4,3,5,none,4,none,4,5,5,3,none,4,5,none,4,5,none,5,4};
constexpr uint64_t c_candidate_ua[28]{0,1,0,1,0,0,0,1,1,1,1,1,0,0,0,0,1,1,0,0,1,1,0,0,1,0,1,1};
constexpr uint64_t c_prefix_nodes[13]{16,18,21,23,26,28,30,30,34,35,35,35,36},
  c_prefix_edges[13]{21,28,36,41,48,53,58,58,68,72,72,72,75},
  c_prefix_mutations[13]{15,19,24,26,29,32,34,34,39,42,42,42,44};

// Full canonical equality by absolute genotypes, leaf partitions and exact
// first-equal weight bits. Optional native owner checks LOCAL occurrence counts;
// snapshot source_id is the actual canonical owner index, never an oracle ID.
inline bool science(const graph& g,const projection& p,const merge_dag* owner=nullptr){
  if(!g.finalized||g.nodes.size()!=p.nodes||g.edges.size()!=p.count||g.mutations.size()!=p.mutations||g.alleles.size()!=p.mutations||
     g.samples.size()!=6||g.reference_sequence.size!=3||g.newick.size)return false;
  for(unsigned s=0;s<3;++s)if(g.strings[g.reference_sequence.offset+s]!='A')return false;
  uint64_t masks[node_capacity]{},map[node_capacity]{};bool used[37]{},seen[edge_capacity]{};
  for(uint64_t n=0;n<p.nodes;++n)if(g.nodes[n].kind==node_kind::leaf){const auto name=final_context_test::name(g,n);if(name<'a'||name>'f')return false;masks[n]=uint64_t{1}<<(name-'a');}
  for(uint64_t e=0;e<p.count;++e)if(g.edges[e].parent>=p.nodes||g.edges[e].child>=p.nodes)return false;
  for(uint64_t pass=0;pass<p.nodes;++pass)for(uint64_t e=0;e<p.count;++e)masks[g.edges[e].parent]|=masks[g.edges[e].child];
  for(uint64_t n=0;n<p.nodes;++n){uint64_t parts[2]{},degree{};for(uint64_t e=0;e<p.count;++e)if(g.edges[e].parent==n){const auto bits=masks[g.edges[e].child];
      uint64_t at{};while(at<degree&&parts[at]!=bits)++at;if(at==degree){if(degree==2)return false;parts[degree++]=bits;}}
    uint64_t r{};for(;r<37;++r){if(!p.node_occurrences[r]||used[r]||g.nodes[n].kind!=(r==0?node_kind::ua:roles[r].name?node_kind::leaf:node_kind::inner)||masks[n]!=mask(r))continue;
      if(roles[r].name&&final_context_test::name(g,n)!=roles[r].name)continue;
      if(degree!=uint64_t(bool(roles[r].parts[0]))+bool(roles[r].parts[1]))continue;
      bool same=true;for(uint64_t at=0;at<degree;++at)same&=parts[at]==roles[r].parts[0]||parts[at]==roles[r].parts[1];
      uint64_t entries{};for(unsigned s=0;s<3;++s){same&=fitch_test::base(g,n,int32_t(s+1))==roles[r].state[s];entries+=roles[r].state[s]!=0;}
      if(!same||g.nodes[n].genome.count!=entries)continue;break;}
    if(r==37)return false;used[r]=true;map[n]=r;
    if(g.nodes[n].sample_count!=uint64_t(bool(roles[r].name))||g.nodes[n].compat_sample_present!=bool(roles[r].name))return false;
    if(owner&&(g.nodes[n].source_id<0||uint64_t(g.nodes[n].source_id)>=owner->node_count()||owner->node_at(uint64_t(g.nodes[n].source_id)).source_count!=p.node_occurrences[r]))return false;}
  for(uint64_t e=0;e<p.count;++e){const auto& a=g.edges[e];const auto parent=map[a.parent],child=map[a.child];uint64_t at{};
    while(at<p.count&&(seen[at]||p.edges[at].parent!=parent||p.edges[at].child!=child))++at;
    if(at==p.count||final_context_test::bits(a.weight)!=final_context_test::bits(p.edges[at].weight))return false;seen[at]=true;
    uint64_t clade{};for(auto part:roles[parent].parts)if(part&&less(part,mask(child)))++clade;if(a.clade!=clade)return false;
    uint64_t mutation{};for(unsigned s=0;s<3;++s)if(roles[parent].state[s]!=roles[child].state[s]){if(mutation==a.mutation_count)return false;
      const auto& m=g.mutations[a.mutation_begin+mutation++];if(m.position!=int32_t(s+1)||m.parent!=roles[parent].state[s]||m.reference||m.has_reference||m.chromosome.size||m.allele_count!=1||g.alleles[m.alleles_begin]!=roles[child].state[s])return false;}
    if(mutation!=a.mutation_count)return false;
    if(owner&&(a.source_id<0||uint64_t(a.source_id)>=owner->edge_count()||owner->edge_at(uint64_t(a.source_id)).source_count!=p.occurrences[at]))return false;}
  return true;
}

} // namespace fragment_all_test
