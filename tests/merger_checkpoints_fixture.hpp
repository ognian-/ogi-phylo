#pragma once
// Independent bounded checkpoint math. The ordered-tree/Sankoff model never
// calls a production sampler, SPR kernel, scorer, or merge implementation.
#include "radius_spr_walk_fixture.hpp"
#include "budgeted_command_fixture.hpp"
#include <ogi_phylo/radius_spr_walk.hpp>

namespace checkpoint_test {
using namespace ogi_phylo;
namespace wt=radius_walk_test;
namespace fc=final_context_test;
constexpr uint64_t mib=uint64_t{1}<<20;

inline bool tiny_source(graph& g,const load_options& o,error& e,bool positive=false) {
  fc::model m{};m.nodes=6;
  for(unsigned n=1;n<6;++n)m.state[n][0]=positive?1:0;
  m.name[3]='c';m.name[4]='a';m.name[5]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);
  fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);
  return fc::emit(m,g,o,e);
}
struct step {
  wt::step scan{};
  uint64_t spent_before{},spent_after{},delta{},score{},ua{};
  bool blocked{};
};
inline bool advance(wt::model& m,uint64_t& rng,uint64_t& spent,
                    const radius_spr_walk_options& o,step& out,bool keep_history=true) {
  out={};auto& x=out.scan;x.initial_rng=rng;x.initial_nodes=m.slots;x.initial_edges=m.edge_slots;
  int32_t assigned[wt::capacity][3]{};
  if(!m.score(x.baseline,x.ua,assigned))return false;
  x.best_score=x.baseline;x.best_ua=x.ua;size_t count{};
  if(!m.enumerate(o.radius,x.pairs,count))return false;
  x.complete=count<=o.pair_cap;x.count=count<o.pair_cap?count:o.pair_cap;
  uint64_t eligible[wt::pair_capacity]{};
  for(uint64_t i=0;i<x.count;++i){const auto& p=x.pairs[i];
    if(!p.valid){++x.invalid;continue;}
    const auto before=m;if(keep_history)m.apply(p.src,p.dst);const auto n=m.slots,e=m.edge_slots;
    m=before;m.slots=n;m.edge_slots=e;++x.scored;
    if(p.score<x.baseline)++x.improving;else if(p.score==x.baseline)++x.ties;else ++x.worse;
    if(p.score<=x.baseline||p.score-x.baseline<=o.accept_threshold)eligible[x.eligible++]=i;
    if(p.score<x.best_score||(x.best!=wt::none&&p.score==x.best_score&&
       (p.src<x.pairs[x.best].src||(p.src==x.pairs[x.best].src&&p.dst<x.pairs[x.best].dst)))){
      x.best=i;x.best_score=p.score;x.best_ua=p.ua;}
  }
  x.scan_nodes=m.slots;x.scan_edges=m.edge_slots;out.spent_before=out.spent_after=spent;
  if(x.complete&&x.eligible){x.ordinal=wt::choose(rng,x.eligible,x.draws);x.chosen=eligible[x.ordinal];
    const auto& p=x.pairs[x.chosen];out.delta=p.score>x.baseline?p.score-x.baseline:0;
    if(out.delta>o.worsening_budget-spent)out.blocked=true;
    else{x.move=m.apply(p.src,p.dst);x.committed=true;spent+=out.delta;out.spent_after=spent;}}
  out.score=x.committed?x.pairs[x.chosen].score:x.baseline;
  out.ua=x.committed?x.pairs[x.chosen].ua:x.ua;
  x.final_rng=rng;x.final_nodes=m.slots;x.final_edges=m.edge_slots;
  return true;
}
inline bool less_mask(uint64_t a,uint64_t b) {
  while(a&&b){const auto x=__builtin_ctzll(a),y=__builtin_ctzll(b);
    if(x!=y)return x<y;a&=a-1;b&=b-1;}
  return !a&&b;
}
struct role {
  node_kind kind{};uint8_t name{};int32_t bases[3]{};
  uint64_t leaves{},parts[16]{},degree{};
};
struct arc {uint64_t parent{},child{};float weight{};};
struct union_model {
  role roles[64]{};arc arcs[128]{};
  uint64_t nodes{},edges{},inputs{},source_nodes{},source_edges{};
  static void sort(role& n) {
    for(uint64_t i=1;i<n.degree;++i)for(uint64_t j=i;j&&less_mask(n.parts[j],n.parts[j-1]);--j){
      const auto x=n.parts[j];n.parts[j]=n.parts[j-1];n.parts[j-1]=x;}
  }
  static bool equal(const role& a,const role& b) {
    if(a.kind!=b.kind||a.name!=b.name||a.leaves!=b.leaves||a.degree!=b.degree)return false;
    for(unsigned s=0;s<3;++s)if(a.bases[s]!=b.bases[s])return false;
    for(uint64_t c=0;c<a.degree;++c)if(a.parts[c]!=b.parts[c])return false;
    return true;
  }
  bool add(const wt::model& m,bool six) {
    int32_t assigned[wt::capacity][3]{};uint64_t score{},ua{};
    if(!m.score(score,ua,assigned))return false;
    uint64_t order[wt::capacity]{m.root},count=1,masks[wt::capacity]{},mapping[wt::capacity]{};
    for(uint64_t i=0;i<count;++i)for(uint64_t c=0;c<m.nodes[order[i]].degree;++c){
      if(count==wt::capacity)return false;order[count++]=m.nodes[order[i]].children[c];}
    if(count!=m.count)return false;
    for(uint64_t i=count;i--;){const auto id=order[i];const auto& n=m.nodes[id];role want{};want.kind=n.kind;
      if(n.kind==node_kind::leaf){
        constexpr uint8_t names[]{'a','b','e','c','d','f'};
        if(six){if(id<4||id>9)return false;want.name=names[id-4];}
        else{if(id<3||id>5)return false;want.name=id==3?'c':id==4?'a':'b';}
        masks[id]=uint64_t{1}<<(want.name-'a');}
      for(uint64_t c=0;c<n.degree;++c){const auto mask=masks[n.children[c]];
        want.parts[want.degree++]=mask;masks[id]|=mask;}
      want.leaves=masks[id];sort(want);
      for(unsigned s=0;s<3;++s)want.bases[s]=assigned[id][s];
      uint64_t found{};while(found<nodes&&!equal(roles[found],want))++found;
      if(found==nodes){if(nodes==64)return false;roles[nodes++]=want;}mapping[id]=found;
    }
    for(uint64_t e=0;e<m.edge_slots;++e)if(m.edges[e].active){const auto& a=m.edges[e];
      const auto p=mapping[a.parent],c=mapping[a.child];uint64_t found{};
      while(found<edges&&(arcs[found].parent!=p||arcs[found].child!=c))++found;
      if(found==edges){if(edges==128)return false;arcs[edges++]={p,c,a.weight};}
      else if(a.weight<arcs[found].weight)arcs[found].weight=a.weight;
    }
    ++inputs;source_nodes+=m.count;source_edges+=m.count-1;return true;
  }
  uint64_t mutations()const {
    uint64_t count{};for(uint64_t e=0;e<edges;++e)for(unsigned s=0;s<3;++s)
      count+=roles[arcs[e].parent].bases[s]!=roles[arcs[e].child].bases[s];return count;
  }
  uint64_t rooted_tiny_topologies()const {
    uint64_t count{};for(uint64_t n=0;n<nodes;++n)
      count+=roles[n].kind==node_kind::inner&&roles[n].leaves==7&&roles[n].degree==2;
    return count;
  }
  bool matches(const graph& g,uint8_t max_leaf='f')const {
    if(!g.finalized||g.nodes.size()!=nodes||g.edges.size()!=edges||g.mutations.size()!=mutations()||
       g.alleles.size()!=mutations()||g.reference_sequence.size!=3||g.newick.size)return false;
    uint64_t leaf_count{};for(uint64_t n=0;n<nodes;++n)leaf_count+=roles[n].kind==node_kind::leaf;
    if(g.samples.size()!=leaf_count)return false;
    for(unsigned s=0;s<3;++s)if(g.strings[g.reference_sequence.offset+s]!='A')return false;
    uint64_t masks[64]{},mapping[64]{};bool used[64]{},seen[128]{};
    for(uint64_t n=0;n<nodes;++n)if(g.nodes[n].kind==node_kind::leaf){const auto name=fc::name(g,n);
      if(name<'a'||name>max_leaf)return false;masks[n]=uint64_t{1}<<(name-'a');}
    for(uint64_t pass=0;pass<nodes;++pass)for(uint64_t e=0;e<edges;++e)
      masks[g.edges[e].parent]|=masks[g.edges[e].child];
    for(uint64_t n=0;n<nodes;++n){role want{};want.kind=g.nodes[n].kind;want.leaves=masks[n];
      if(want.kind==node_kind::leaf)want.name=fc::name(g,n);
      if(g.nodes[n].sample_count!=uint64_t(want.kind==node_kind::leaf)||
         g.nodes[n].compat_sample_present!=(want.kind==node_kind::leaf))return false;
      uint64_t entries{};for(unsigned s=0;s<3;++s){want.bases[s]=fitch_test::base(g,n,int32_t(s+1));entries+=want.bases[s]!=0;}
      if(g.nodes[n].genome.count!=entries)return false;
      for(uint64_t e=0;e<edges;++e)if(g.edges[e].parent==n){const auto mask=masks[g.edges[e].child];uint64_t c{};
        while(c<want.degree&&want.parts[c]!=mask)++c;
        if(c==want.degree){if(c==16)return false;want.parts[want.degree++]=mask;}}
      sort(want);uint64_t found{};while(found<nodes&&(used[found]||!equal(roles[found],want)))++found;
      if(found==nodes)return false;used[found]=true;mapping[n]=found;
    }
    for(uint64_t e=0;e<edges;++e){const auto& a=g.edges[e];uint64_t found{};
      while(found<edges&&(seen[found]||arcs[found].parent!=mapping[a.parent]||arcs[found].child!=mapping[a.child]))++found;
      if(found==edges||fc::bits(a.weight)!=fc::bits(arcs[found].weight))return false;seen[found]=true;
      const auto& p=roles[mapping[a.parent]];const auto& c=roles[mapping[a.child]];uint64_t clade{};
      while(clade<p.degree&&p.parts[clade]!=c.leaves)++clade;
      if(clade==p.degree||a.clade!=clade)return false;
      uint64_t at{};for(unsigned s=0;s<3;++s)if(p.bases[s]!=c.bases[s]){
        if(at==a.mutation_count)return false;const auto& m=g.mutations[a.mutation_begin+at++];
        if(m.position!=int32_t(s+1)||m.parent!=p.bases[s]||m.has_reference||m.reference||m.chromosome.size||
           m.allele_count!=1||g.alleles[m.alleles_begin]!=c.bases[s])return false;
      }
      if(at!=a.mutation_count)return false;
    }
    return true;
  }
};
} // namespace checkpoint_test
