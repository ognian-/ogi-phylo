#pragma once
// Test-only source literals, canonical selected-tree math and full scientific
// union oracle. No production merger/selection/search creates expectations.
#include "radius_spr_descent_fixture.hpp"
namespace feedback_test {
using namespace ogi_phylo;
namespace rt=radius_test;
namespace rd=radius_descent_test;
constexpr uint64_t none=rt::none,mib=rt::mib;
struct arc { uint64_t parent{},child{},clade{};float weight{}; };
constexpr uint64_t leaves[5]{2,5,7,8,9};
constexpr int32_t union_states[17][3]{
  {0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{1,1,0},{0,0,0},
  {0,0,0},{0,1,0},{1,1,0},{2,2,0},{0,1,0},{0,1,0},{0,1,0},
  {0,0,0},{0,1,0},{1,1,0}
};
constexpr uint32_t role_parts[17][2]{
  {31,0},{1,30},{0,0},{2,28},{4,24},{0,0},{8,16},{0,0},{0,0},
  {0,0},{8,16},{2,28},{4,24},{8,16},{26,4},{18,8},{2,16}
};
constexpr arc union_arcs[26]{
  {0,1,0,-0.0f},{1,2,0,2},{1,3,1,3},{3,4,1,4},{3,5,0,5},
  {4,6,1,6},{4,7,0,7},{6,8,0,8},{6,9,1,9},{4,10,1,10},{10,8,0,11},{10,9,1,12},
  {1,11,1,3},{11,12,1,4},{11,5,0,5},{12,13,1,6},{12,7,0,7},{13,8,0,8},{13,9,1,9},
  {1,14,1,1},{14,7,1,7},{14,15,0,1},{15,8,1,8},{15,16,0,1},{16,9,1,1},{16,5,0,1}
};
// variant0 original;1 one valid UA no-op;2 duplicate AA de alternative;
// variant3 all-A and the two identical de alternatives canonicalize together.
inline bool emit(graph& g,const load_options& options,error& err,unsigned variant=0) {
  const uint64_t nodes=variant==2 ? 12 : 11,edges=variant==2 ? 15 : 12;
  uint64_t parents[15]{},children[15]{},clades[15]{};int32_t states[12][3]{};
  for (unsigned n=0;n<11;++n) for (unsigned p=0;p<3;++p) states[n][p]=variant==3 ? 0 : rd::states[n][p];
  for (unsigned e=0;e<12;++e) {parents[e]=rd::parents[e];children[e]=rd::children[e];clades[e]=rd::clades[e];}
  if (variant==2) {parents[12]=4;children[12]=11;parents[13]=parents[14]=11;children[13]=8;children[14]=9;clades[14]=1;}
  uint64_t changes=variant==1;for (uint64_t e=0;e<edges;++e)for(unsigned p=0;p<3;++p)changes+=states[parents[e]][p]!=states[children[e]][p];
  if(!g.initialize({.nodes=nodes,.edges=edges,.mutations=changes,.alleles=changes,.strings=64,.samples=5},options,err))return false;
  for(uint64_t b=0;b<64;++b)g.strings[b]='.';memcpy(&g.strings[0],"AAAref",6);memcpy(&g.strings[32],"abcde",5);g.reference_sequence={0,3};g.reference_id={3,3};
  for(unsigned s=0;s<5;++s)g.samples[s]={32+s,1};
  for(uint64_t n=0;n<nodes;++n){g.nodes[n].source_id=int64_t(19000+11*n);for(unsigned s=0;s<5;++s)if(n==leaves[s]){auto& out=g.nodes[n];out.samples_begin=s;out.sample_count=1;out.compat_sample_present=true;out.compat_sample=g.samples[s];}}
  uint64_t at{};for(uint64_t e=0;e<edges;++e){auto& out=g.edges[e];out={.source_id=int64_t(29000+13*e),.parent=parents[e],.child=children[e],.clade=clades[e],.mutation_begin=at,.weight=e ? float(e+1) : -0.0f};
    if(variant==1&&!e){out.mutation_count=1;g.mutations[at]={.position=3,.parent=0,.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=0;}
    for(unsigned p=0;p<3;++p)if(states[parents[e]][p]!=states[children[e]][p]){++out.mutation_count;g.mutations[at]={.position=int32_t(p+1),.parent=states[parents[e]][p],.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=states[children[e]][p];}
  }return at==changes&&finalize_graph(g,options,err);
}
// Independent BFS AFTER lexical canonical clade ordering, not raw input IDs.
// Round0 b=4,c=6,de=7: lex winners4->7 then4->9, not old72's5->6/5->9.
inline bool selected_tree(graph& g,const load_options& options,error& err,bool feedback=false) {
  uint64_t parents[9]{0,1,1,3,3,5,5,7,7};int32_t states[10][3]{};uint64_t names[5]{2,4,6,8,9};
  float weights[9]{-0.0f,2,3,5,4,7,6,8,9};
  states[4][0]=states[4][1]=states[9][0]=states[9][1]=1;states[8][1]=1;
  if(feedback){const uint64_t p[9]{0,1,1,3,3,4,4,6,6},ns[5]{2,8,5,7,9};const float ws[9]{-0.0f,2,1,1,7,1,8,1,1};
    for(unsigned e=0;e<9;++e){parents[e]=p[e];weights[e]=ws[e];}for(unsigned s=0;s<5;++s)names[s]=ns[s];for(auto& n:states)for(auto& b:n)b=0;
    states[4][1]=states[6][0]=states[6][1]=states[7][1]=states[8][0]=states[8][1]=states[9][0]=states[9][1]=1;
  }
  const auto mutations=feedback?2u:5u;if(!g.initialize({.nodes=10,.edges=9,.mutations=mutations,.alleles=mutations,.strings=64,.samples=5},options,err))return false;
  for(uint64_t b=0;b<64;++b)g.strings[b]='.';memcpy(&g.strings[0],"AAAref",6);memcpy(&g.strings[32],"abcde",5);g.reference_sequence={0,3};g.reference_id={3,3};
  for(unsigned s=0;s<5;++s){g.samples[s]={32+s,1};auto& n=g.nodes[names[s]];n.samples_begin=s;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=g.samples[s];}
  uint64_t at{};for(unsigned e=0;e<9;++e){auto& out=g.edges[e];out={.source_id=int64_t(e),.parent=parents[e],.child=e+1,.clade=e ? (e-1)%2 : 0,.mutation_begin=at,.weight=weights[e]};for(unsigned p=0;p<3;++p)if(states[parents[e]][p]!=states[e+1][p]){++out.mutation_count;g.mutations[at]={.position=int32_t(p+1),.parent=states[parents[e]][p],.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=states[e+1][p];}}
  return at==mutations&&finalize_graph(g,options,err);
}
inline bool less_set(uint32_t a,uint32_t b){while(a&&b){const auto x=uint32_t(__builtin_ctz(a)),y=uint32_t(__builtin_ctz(b));if(x!=y)return x<y;a&=a-1;b&=b-1;}return !a&&b;}
inline bool science(const graph& g,bool enriched=true){
  const uint64_t count=enriched?17:11,edge_count=enriched?26:12,mutations=enriched?17:11;
  if(!g.finalized||g.nodes.size()!=count||g.edges.size()!=edge_count||g.mutations.size()!=mutations||g.alleles.size()!=mutations||g.samples.size()!=5||g.topological.size()!=count||g.reference_sequence.size!=3)return false;
  for(unsigned p=0;p<3;++p)if(g.strings[g.reference_sequence.offset+p]!='A')return false;
  uint32_t masks[17]{},parts[17][2]{};uint64_t roles[17]{},inverse[17]{};for(auto& r:roles)r=none;for(auto& r:inverse)r=none;
  for(uint64_t order=count;order-- >0;){const auto id=g.topological[order];if(id>=count)return false;const auto& n=g.nodes[id];
    if(n.kind==node_kind::leaf){if(n.sample_count!=1)return false;const auto name=g.samples[n.samples_begin];if(name.size!=1)return false;const auto c=g.strings[name.offset];if(c<'a'||c>'e')return false;masks[id]=uint32_t{1}<<(c-'a');}
    else{uint64_t degree{},prior=none;uint32_t current{};for(uint64_t e=0;e<n.outgoing_count;++e){const auto& edge=g.edges[g.outgoing[n.outgoing_begin+e]];if(edge.child>=count)return false;if(edge.clade!=prior){if(degree==2||(masks[id]&masks[edge.child]))return false;parts[id][degree++]=current=masks[edge.child];masks[id]|=current;prior=edge.clade;}else if(current!=masks[edge.child])return false;}if(degree!=(n.kind==node_kind::ua?1u:2u))return false;if(degree==2&&less_set(parts[id][1],parts[id][0]))return false;}
    for(uint64_t role=0;role<count;++role){const bool leaf=role==2||role==5||role==7||role==8||role==9;if((n.kind==node_kind::ua)!=(role==0)||(n.kind==node_kind::leaf)!=leaf)continue;
      bool equal=true;for(unsigned p=0;p<3;++p)equal&=fitch_test::base(g,id,int32_t(p+1))==union_states[role][p];if(!equal)continue;
      if(leaf){unsigned sample{};while(sample<5&&leaves[sample]!=role)++sample;if(sample==5||masks[id]!=(uint32_t{1}<<sample))continue;}
      else if(parts[id][0]!=role_parts[role][0]||parts[id][1]!=role_parts[role][1])continue;
      if(roles[role]!=none)return false;roles[role]=id;inverse[id]=role;break;
    }if(inverse[id]==none)return false;
  }
  bool seen[26]{};for(uint64_t i=0;i<g.edges.size();++i){const auto& edge=g.edges[i];if(edge.parent>=count||edge.child>=count)return false;const auto p=inverse[edge.parent],c=inverse[edge.child];uint64_t match=none;for(uint64_t k=0;k<edge_count;++k)if(union_arcs[k].parent==p&&union_arcs[k].child==c)match=k;if(match==none||seen[match]||edge.clade!=union_arcs[match].clade)return false;seen[match]=true;
    uint32_t actual{},expected{};memcpy(&actual,&edge.weight,4);memcpy(&expected,&union_arcs[match].weight,4);if(actual!=expected)return false;uint64_t at{};
    // Canonical merge snapshots omit optional reference metadata; temporary
    // Fitch assignments carry it, but are not the final snapshot checked here.
    for(unsigned s=0;s<3;++s)if(union_states[p][s]!=union_states[c][s]){if(at>=edge.mutation_count)return false;const auto& m=g.mutations[edge.mutation_begin+at++];if(m.position!=int32_t(s+1)||m.parent!=union_states[p][s]||m.has_reference||m.reference||m.allele_count!=1||m.chromosome.size||g.alleles[m.alleles_begin]!=union_states[c][s])return false;}if(at!=edge.mutation_count)return false;
  }for(uint64_t k=0;k<edge_count;++k)if(!seen[k])return false;return true;
}
} // namespace feedback_test
