#pragma once
// Independent fixed-source radius math. CURRENT membership evolves only by
// literal tree partitions; the source topology and source Fitch objective do not.
#include "weighted_best_fixture.hpp"
#include "collect_all_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
namespace weighted_radii_test {
using namespace ogi_phylo;
namespace wb=weighted_best_test;
namespace wt=radius_walk_test;
namespace cp=checkpoint_test;
namespace fc=final_context_test;
inline wt::model fixed() {
  wt::model m{};m.root=0;m.slots=m.count=m.source_nodes=10;m.edge_slots=9;
  const uint64_t parent[]{0,1,1,3,3,5,5,7,7};const float weights[]{-0.0f,2,3,5,4,7,6,8,9};
  for(uint64_t n=0;n<10;++n){m.active[n]=n;m.nodes[n].active=true;
    m.nodes[n].kind=n==0?node_kind::ua:n==2||n==4||n==6||n==8||n==9?node_kind::leaf:node_kind::inner;}
  m.nodes[4].bases[0]=m.nodes[9].bases[0]=1;
  const unsigned c[]{3,4,5,7,8,9};for(auto n:c)m.nodes[n].bases[1]=1;
  for(uint64_t e=0;e<9;++e){const auto child=e+1;m.edges[e]={parent[e],child,weights[e],true};
    auto& p=m.nodes[parent[e]];p.children[p.degree++]=child;m.nodes[child].parent=parent[e];m.nodes[child].incoming=e;}
  return m;
}
inline all_collect_test::projection fixed_expected(unsigned stages) {
  namespace ac=all_collect_test;ac::projection p{};for(auto e:ac::base)p.add(e);for(auto e:ac::baseline)p.add(e);
  if(stages)for(auto e:ac::alternatives[0])p.add(e);if(stages>1)for(auto e:ac::alternatives[2])p.add(e);p.finish();return p;
}
inline fc::model tiny(bool star=false) {
  fc::model m{};m.nodes=star?5:6;
  if(star){m.name[2]='a';m.name[3]='b';m.name[4]='c';fc::add(m,0,1,0,-0.0f);
    fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,1,4,2,4);}
  else{m.name[3]='c';m.name[4]='a';m.name[5]='b';fc::add(m,0,1,0,-0.0f);
    fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);}return m;
}
inline fc::model tiny_mixed() {
  auto m=tiny();m.nodes=7;fc::add(m,0,6,0,-0.0f);
  fc::add(m,6,4,0,2);fc::add(m,6,5,1,3);fc::add(m,6,3,2,4);return m;
}
inline uint64_t partitions(const wt::model& m,wb::partition* out,bool proper=false) {
  uint64_t order[wt::capacity]{m.root},masks[wt::capacity]{},size=1,count{};
  constexpr uint8_t ct_names[10]{0,0,'a',0,'b',0,'c',0,'d','e'};
  for(uint64_t n=0;n<size;++n)for(uint64_t c=0;c<m.nodes[order[n]].degree;++c)order[size++]=m.nodes[order[n]].children[c];
  for(uint64_t n=size;n--;){const auto id=order[n];const auto& node=m.nodes[id];
    if(node.kind==node_kind::leaf){const auto name=proper?(id==3?'a':id==4?'b':'c'):ct_names[id];masks[id]=uint64_t{1}<<(name-'a');}
    else for(uint64_t c=0;c<node.degree;++c)masks[id]|=masks[node.children[c]];
    if(id==m.root||node.kind!=node_kind::inner)continue;auto& p=out[count++];p.degree=node.degree;
    for(uint64_t c=0;c<p.degree;++c)p.parts[c]=masks[node.children[c]];
    for(uint64_t a=1;a<p.degree;++a)for(uint64_t b=a;b&&p.parts[b]<p.parts[b-1];--b){const auto x=p.parts[b];p.parts[b]=p.parts[b-1];p.parts[b-1]=x;}}
  return count;
}
struct membership {
  wb::partition entries[64]{};uint64_t count{};
  bool contains(const wb::partition& p)const {for(uint64_t n=0;n<count;++n)if(wb::equal(entries[n],p))return true;return false;}
  bool add(const wt::model& m,bool proper=false) {wb::partition p[16]{};const auto size=weighted_radii_test::partitions(m,p,proper);
    for(uint64_t n=0;n<size;++n)if(!contains(p[n])){if(count==64)return false;entries[count++]=p[n];}return true;}
  uint64_t novelty(const wt::model& m,bool proper=false)const {wb::partition p[16]{};const auto size=weighted_radii_test::partitions(m,p,proper);uint64_t out{};
    for(uint64_t n=0;n<size;++n)out+=!contains(p[n]);return out;}
};
inline bool predict(const wt::model& source,uint64_t radius,const membership& prefix,
                    const larch3::weighted_collect_options& options,wb::prediction& out,bool proper=false) {
  out={};int32_t assigned[wt::capacity][3]{};if(!source.score(out.baseline,out.ua,assigned))return false;
  wt::pair pairs[wt::pair_capacity]{};size_t count{};if(!source.enumerate(radius,pairs,count))return false;out.pairs=count;
  for(uint64_t i=0;i<count;++i)if(pairs[i].valid){++out.valid;const auto delta=int64_t(pairs[i].score)-int64_t(out.baseline);
    if(!options.all_scored&&delta>options.delta_ceiling)continue;
    auto changed=source;changed.apply(pairs[i].src,pairs[i].dst);
    const auto novelty=options.novelty_coefficient?prefix.novelty(changed,proper):0;
    const auto cost=int64_t(options.parsimony_coefficient)*delta+int64_t(options.novelty_coefficient)*int64_t(novelty);
    ++out.evaluated;out.last=i;if(cost>=0)continue;wb::recipe value{pairs[i],i,novelty,delta,cost};uint64_t at=out.negative++;
    while(at){const auto& prior=out.best[at-1];const bool less=value.cost<prior.cost||(value.cost==prior.cost&&
      (value.move.src<prior.move.src||(value.move.src==prior.move.src&&(value.move.dst<prior.move.dst||
      (value.move.dst==prior.move.dst&&value.index<prior.index)))));if(!less)break;out.best[at]=prior;--at;}out.best[at]=value;}
  return true;
}
inline fc::model proper_complete() {
  auto out=wb::proper_expected();out.nodes=15;out.state[13][0]=out.state[14][0]=1;
  fc::add(out,1,13,0,-0.0f);fc::add(out,2,13,0,-0.0f);fc::add(out,13,14,1,1);
  fc::add(out,13,7,0,1);fc::add(out,14,8,0,1);fc::add(out,14,6,1,1);return out;
}
// Genotype plus descendant leaves alone cannot distinguish binary/star roots
// or the three CAA/ABC partitions. Build identities ONLY from literal semantics.
inline bool science(const graph& g,const fc::model& expected,memory_budget& scratch,error& err,uint8_t max_leaf='f') {
  if(expected.nodes>fc::node_cap||expected.edges>fc::edge_cap)return false;
  cp::union_model model{};model.nodes=expected.nodes;model.edges=expected.edges;uint64_t masks[fc::node_cap]{};
  for(uint64_t n=0;n<expected.nodes;++n)if(expected.name[n])masks[n]=uint64_t{1}<<(expected.name[n]-'a');
  for(uint64_t pass=0;pass<expected.nodes;++pass)for(uint64_t e=0;e<expected.edges;++e)
    masks[expected.arcs[e].parent]|=masks[expected.arcs[e].child];
  for(uint64_t n=0;n<expected.nodes;++n){auto& role=model.roles[n];role.kind=!n?node_kind::ua:expected.name[n]?node_kind::leaf:node_kind::inner;
    role.name=expected.name[n];role.leaves=masks[n];for(unsigned s=0;s<3;++s)role.bases[s]=expected.state[n][s];
    for(uint64_t e=0;e<expected.edges;++e)if(expected.arcs[e].parent==n){const auto mask=masks[expected.arcs[e].child];uint64_t at{};
      while(at<role.degree&&role.parts[at]!=mask)++at;if(at==role.degree){if(at==16)return false;role.parts[role.degree++]=mask;}}
    cp::union_model::sort(role);
  }
  for(uint64_t e=0;e<expected.edges;++e){const auto& arc=expected.arcs[e];const auto& parent=model.roles[arc.parent];uint64_t clade{};
    while(clade<parent.degree&&parent.parts[clade]!=masks[arc.child])++clade;
    if(clade==parent.degree||clade!=arc.clade)return false;model.arcs[e]={arc.parent,arc.child,arc.weight};}
  return model.matches(g,max_leaf)&&validate_semantics(g,{.memory=&scratch},err)&&validate_semantics_dense(g,{.memory=&scratch},err);
}
} // namespace weighted_radii_test
