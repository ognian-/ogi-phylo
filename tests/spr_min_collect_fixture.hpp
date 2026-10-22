#pragma once
// Independent literals and scientific projection for fixed-baseline ranked
// alternatives. Reuse only the earlier pure source builder/topology math.
#include "spr_min_feedback_fixture.hpp"
namespace collect_test {
using namespace ogi_phylo;
namespace ft=feedback_test;
namespace rt=radius_test;
constexpr uint64_t none=ft::none,mib=ft::mib;
struct witness { uint64_t score{},src{},dst{},index{},lca{}; };
constexpr witness ranked[6]{{2,4,9,10,3},{3,4,7,8,3},{3,4,8,9,3},{3,6,2,18,1},{3,7,4,20,3},{3,9,4,27,3}};
constexpr uint64_t src[28]{2,2,2,2,2,3,4,4,4,4,4,4,5,5,6,6,6,6,6,7,7,7,8,8,8,9,9,9};
constexpr uint64_t dst[28]{3,4,5,6,7,2,5,6,7,8,9,2,4,2,7,8,9,4,2,6,4,2,9,6,4,8,6,4};
constexpr uint64_t scores[28]{none,4,4,4,4,none,none,4,3,3,2,4,none,4,none,4,4,4,3,none,3,4,none,4,4,none,4,3};
constexpr uint64_t uas[28]{0,0,0,1}; // The remaining24 are zero, NOT unknown.
inline bool literal_scan(const rt::model& baseline) {
  rt::pair pairs[rt::pair_capacity]{};size_t count{};
  if(!baseline.enumerate(3,pairs,count)||count!=28)return false;
  for(unsigned i=0;i<28;++i)if(pairs[i].src!=src[i]||pairs[i].dst!=dst[i]||pairs[i].valid!=(scores[i]!=none)||
      (pairs[i].valid&&(pairs[i].score!=scores[i]||pairs[i].ua!=uas[i])))return false;
  return true;
}
inline bool emit(graph& g,const load_options& o,error& e,unsigned variant=0){return ft::emit(g,o,e,variant);}
inline bool selected_tree(graph& g,const load_options& o,error& e){return ft::selected_tree(g,o,e);}
struct projection {
  bool present[23]{};ft::arc edges[41]{};uint64_t nodes{},count{},mutations{};
};
constexpr int32_t extra_states[6][3]{{1,1,0},{1,1,0},{1,1,0},{1,1,0},{0,0,0},{0,0,0}};
constexpr uint32_t extra_parts[6][2]{{8,16},{2,24},{10,16},{2,8},{5,26},{1,4}};
inline int32_t state(uint64_t n,unsigned p){return n<17?ft::union_states[n][p]:extra_states[n-17][p];}
inline uint32_t part(uint64_t n,unsigned p){return n<17?ft::role_parts[n][p]:extra_parts[n-17][p];}
inline projection expected(unsigned radius,unsigned requested) {
  projection out{};for(unsigned n=0;n<14;++n)out.present[n]=true;
  for(unsigned e=0;e<19;++e)out.edges[out.count++]=ft::union_arcs[e];
  if(radius==3&&requested){
    for(unsigned n=14;n<17;++n)out.present[n]=true;
    for(unsigned e=19;e<26;++e)out.edges[out.count++]=ft::union_arcs[e];
    // A single direct4→9 trial preserves this old edge's6, unlike two-step
    // Campaign73 descent, which replaced it with1. Do not reuse that oracle.
    out.edges[21].weight=6;
    constexpr ft::arc additions[15]{{14,18,0,1},{18,17,1,1},{18,5,0,1},{17,8,0,8},{17,9,1,9},
      {14,19,0,6},{19,9,1,9},{19,20,0,1},{20,8,1,1},{20,5,0,1},
      {0,21,0,-0.0f},{21,18,1,3},{21,22,0,1},{22,2,0,1},{22,7,1,1}};
    for(unsigned rank=1;rank<requested&&rank<4;++rank){out.present[15+2*rank]=out.present[16+2*rank]=true;for(unsigned e=0;e<5;++e)out.edges[out.count++]=additions[(rank-1)*5+e];}
  }else if(radius==2&&requested){
    out.present[14]=out.present[17]=out.present[18]=true;
    const ft::arc additions[7]{{1,14,1,1},{14,7,1,requested>1?1.0f:7.0f},{14,18,0,1},{18,17,1,1},{18,5,0,1},{17,8,0,8},{17,9,1,9}};
    for(auto e:additions)out.edges[out.count++]=e;
  }
  for(bool p:out.present)out.nodes+=p;
  for(uint64_t e=0;e<out.count;++e)for(unsigned p=0;p<3;++p)out.mutations+=state(out.edges[e].parent,p)!=state(out.edges[e].child,p);
  return out;
}
inline bool science(const graph& g,unsigned radius=3,unsigned requested=2){
  const auto want=expected(radius,requested);
  if(!g.finalized||g.nodes.size()!=want.nodes||g.edges.size()!=want.count||g.mutations.size()!=want.mutations||g.alleles.size()!=want.mutations||g.samples.size()!=5||g.topological.size()!=want.nodes||g.reference_sequence.size!=3)return false;
  for(unsigned p=0;p<3;++p)if(g.strings[g.reference_sequence.offset+p]!='A')return false;
  uint32_t masks[23]{},parts[23][2]{};uint64_t roles[23]{},inverse[23]{};for(auto& n:roles)n=none;for(auto& n:inverse)n=none;
  for(uint64_t at=want.nodes;at-- >0;){const auto id=g.topological[at];if(id>=want.nodes)return false;const auto& n=g.nodes[id];
    if(n.kind==node_kind::leaf){if(n.sample_count!=1)return false;const auto s=g.samples[n.samples_begin];if(s.size!=1)return false;const auto c=g.strings[s.offset];if(c<'a'||c>'e')return false;masks[id]=uint32_t{1}<<(c-'a');}
    else{uint64_t degree{},prior=none;uint32_t current{};for(uint64_t e=0;e<n.outgoing_count;++e){const auto& edge=g.edges[g.outgoing[n.outgoing_begin+e]];if(edge.child>=want.nodes)return false;if(edge.clade!=prior){if(degree==2||(masks[id]&masks[edge.child]))return false;parts[id][degree++]=current=masks[edge.child];masks[id]|=current;prior=edge.clade;}else if(current!=masks[edge.child])return false;}if(degree!=(n.kind==node_kind::ua?1u:2u)||(degree==2&&ft::less_set(parts[id][1],parts[id][0])))return false;}
    for(uint64_t role=0;role<23;++role)if(want.present[role]){const bool leaf=role==2||role==5||role==7||role==8||role==9;if((n.kind==node_kind::ua)!=(role==0)||(n.kind==node_kind::leaf)!=leaf)continue;bool equal=true;for(unsigned p=0;p<3;++p)equal&=fitch_test::base(g,id,int32_t(p+1))==state(role,p);if(!equal)continue;
      if(leaf){unsigned sample{};while(sample<5&&ft::leaves[sample]!=role)++sample;if(sample==5||masks[id]!=(uint32_t{1}<<sample))continue;}else if(parts[id][0]!=part(role,0)||parts[id][1]!=part(role,1))continue;
      if(roles[role]!=none)return false;roles[role]=id;inverse[id]=role;break;
    }if(inverse[id]==none)return false;
  }
  bool seen[41]{};for(uint64_t e=0;e<g.edges.size();++e){const auto& a=g.edges[e];if(a.parent>=want.nodes||a.child>=want.nodes)return false;const auto p=inverse[a.parent],c=inverse[a.child];uint64_t match=none;for(uint64_t k=0;k<want.count;++k)if(want.edges[k].parent==p&&want.edges[k].child==c)match=k;if(match==none||seen[match]||a.clade!=want.edges[match].clade)return false;seen[match]=true;uint32_t x{},y{};memcpy(&x,&a.weight,4);memcpy(&y,&want.edges[match].weight,4);if(x!=y)return false;uint64_t m{};
    // Merge snapshots normalize optional reference metadata, unlike temporary Fitch assignments.
    for(unsigned site=0;site<3;++site)if(state(p,site)!=state(c,site)){if(m>=a.mutation_count)return false;const auto& q=g.mutations[a.mutation_begin+m++];if(q.position!=int32_t(site+1)||q.parent!=state(p,site)||q.has_reference||q.reference||q.allele_count!=1||q.chromosome.size||g.alleles[q.alleles_begin]!=state(c,site))return false;}if(m!=a.mutation_count)return false;
  }for(uint64_t k=0;k<want.count;++k)if(!seen[k])return false;return true;
}
} // namespace collect_test
