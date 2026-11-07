#pragma once
#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/rs_context.hpp>
#include <ogi_phylo/rs_local_spr.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Test-only literal topology, ordinary whole-tree four-state costs and legal
// suppression/graft enumeration. No producer context row, local score, move
// list or whole-score packet supplies an expected scientific result.
namespace local357 {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
constexpr unsigned max_nodes=64,max_leaves=32,pattern_count=8;
inline const char* phase="setup";
[[noreturn]] inline void failed(const char* text,int line) {
  fprintf(stderr,"local357:%d %s phase=%s\n",line,text,phase);abort();
}
#define CHECK357(x) do{if(!(x))::local357::failed(#x,__LINE__);}while(false)
struct node {int parent{-1},left{-1},right{-1},leaf{-1};bool live{true};};
struct tree {node nodes[max_nodes]{};unsigned leaves{},count{};int root{-1},part{-1},anchor{-1};};
struct data {
  uint64_t weights[pattern_count]{1,7,3,11,2,1,5,17};
  bool identity_ties{},wrong_mask{},wrong_reference{};
  const char* identity{"local357-original-outside-v1"};
  uint64_t sites() const {uint64_t total{};for(auto n:weights){CHECK357(n&&n<=none-total);total+=n;}return total;}
  unsigned pattern(uint64_t site) const {
    CHECK357(site<sites());for(unsigned p=0;p<pattern_count;++p){if(site<weights[p])return p;site-=weights[p];}
    failed("unreachable site",__LINE__);
  }
  uint8_t reference(unsigned p) const {
    constexpr uint8_t refs[]{0,1,3,0,0,0,0,3};
    return wrong_reference&&p==0?2:identity_ties?0:refs[p];
  }
  uint8_t mask(unsigned leaf,unsigned p) const {
    if(identity_ties)return 1;
    if(wrong_mask&&leaf==19&&p==7)return 1;
    constexpr uint8_t a[]{1,2,1,2},b[]{2,1,2,1},ambiguous[]{3,1,15,2};
    if(p==0)return leaf<4?a[leaf]:uint8_t((leaf-4)%2?2:1);
    if(p==1)return leaf<4?b[leaf]:uint8_t((leaf-4)%2?1:2);
    if(p==2){constexpr uint8_t outside[]{3,5,10,15};return leaf<4?ambiguous[leaf]:outside[(leaf-4)%4];}
    if(p==3)return 1;
    if(p==4)return leaf<4?1:2;
    if(p==5)return leaf<4?1:uint8_t((leaf-4)%2?2:1);
    if(p==6)return leaf<4?2:8;
    CHECK357(p==7);return 8;
  }
};
inline int join(tree& t,int left,int right) {
  CHECK357(t.count<max_nodes&&left>=0&&right>=0&&unsigned(left)<t.count&&unsigned(right)<t.count&&left!=right);
  const auto id=int(t.count++);t.nodes[unsigned(id)]={-1,left,right,-1,true};
  t.nodes[unsigned(left)].parent=id;t.nodes[unsigned(right)].parent=id;return id;
}
inline tree make_tree(bool balanced=false,unsigned outside_pairs=8) {
  CHECK357(outside_pairs<=8);tree t{};t.leaves=t.count=4+2*outside_pairs;
  for(unsigned i=0;i<t.leaves;++i)t.nodes[i].leaf=int(i);
  const int first=join(t,0,1);
  if(balanced){const int second=join(t,2,3);t.part=join(t,first,second);}
  else{const int second=join(t,first,2);t.part=join(t,second,3);}
  if(!outside_pairs){t.root=t.part;return t;}
  int roots[16]{};for(unsigned p=0;p<outside_pairs;++p)roots[p]=join(t,int(4+2*p),int(5+2*p));
  unsigned count=outside_pairs;
  while(count>1){unsigned next{};for(unsigned i=0;i<count;i+=2)roots[next++]=i+1<count?join(t,roots[i],roots[i+1]):roots[i];count=next;}
  t.root=join(t,t.part,roots[0]);CHECK357(t.count==2*t.leaves-1);return t;
}
inline tree workspace_tree() {
  // A proper five-leaf named anchor has the selected four-leaf part in slot0.
  // Sixteen other leaves remain in eight discordant cherries, with two more
  // outside terminals. Thus the frozen outside baseline still exceeds localN.
  tree t{};t.leaves=t.count=22;for(unsigned leaf=0;leaf<t.leaves;++leaf)t.nodes[leaf].leaf=int(leaf);
  const int a=join(t,0,1),b=join(t,a,2);t.part=join(t,b,3);t.anchor=join(t,t.part,4);
  int roots[16]{};roots[0]=5;
  for(unsigned p=0;p<8;++p)roots[p+1]=join(t,int(6+2*p),int(7+2*p));
  unsigned count=9;
  while(count>1){unsigned next{};for(unsigned i=0;i<count;i+=2)roots[next++]=i+1<count?join(t,roots[i],roots[i+1]):roots[i];count=next;}
  t.root=join(t,t.anchor,roots[0]);CHECK357(t.count==43);return t;
}
inline uint64_t members(const tree& t,int id) {
  CHECK357(id>=0&&unsigned(id)<t.count&&t.nodes[unsigned(id)].live);
  const auto& n=t.nodes[unsigned(id)];return n.leaf>=0?uint64_t{1}<<unsigned(n.leaf):members(t,n.left)|members(t,n.right);
}
inline void live_subtree(tree& t,int id,bool value) {
  auto& n=t.nodes[unsigned(id)];n.live=value;if(n.leaf<0){live_subtree(t,n.left,value);live_subtree(t,n.right,value);}
}
inline tree residual(const tree& source,unsigned cut,int& bridge) {
  CHECK357(cut<source.count&&int(cut)!=source.part);
  tree out=source;const int parent=source.nodes[cut].parent;CHECK357(parent>=0);
  const auto& p=source.nodes[unsigned(parent)];bridge=p.left==int(cut)?p.right:p.left;CHECK357(bridge>=0);
  live_subtree(out,int(cut),false);out.nodes[unsigned(parent)].live=false;
  out.nodes[unsigned(bridge)].parent=p.parent;
  if(p.parent<0)out.root=bridge;
  else {auto& g=out.nodes[unsigned(p.parent)];if(g.left==parent)g.left=bridge;else{CHECK357(g.right==parent);g.right=bridge;}}
  if(parent==source.part)out.part=bridge;return out;
}
inline tree graft(const tree& source,const tree& residual_tree,unsigned cut,unsigned target) {
  tree out=residual_tree;CHECK357(target<out.count&&out.nodes[target].live);
  const int inserted=source.nodes[cut].parent,above=out.nodes[target].parent;CHECK357(inserted>=0);
  live_subtree(out,int(cut),true);out.nodes[unsigned(inserted)]={above,int(cut),int(target),-1,true};
  out.nodes[cut].parent=inserted;out.nodes[target].parent=inserted;
  if(above<0)out.root=inserted;
  else {auto& p=out.nodes[unsigned(above)];if(p.left==int(target))p.left=inserted;else{CHECK357(p.right==int(target));p.right=inserted;}}
  if(int(target)==residual_tree.part)out.part=inserted;
  CHECK357(members(out,out.part)==members(source,source.part));return out;
}
struct move {unsigned cut{},target{};bool stem{};};
struct moves {move rows[256]{};unsigned count{},cuts{},eligible_cuts{},stems{};};
inline moves enumerate(const tree& t) {
  moves out{};const auto local=members(t,t.part);
  for(unsigned cut=0;cut<t.count;++cut) {
    const auto set=members(t,int(cut));if((set&local)!=set||int(cut)==t.part)continue;
    ++out.cuts;int bridge{};const auto rest=residual(t,cut,bridge);bool eligible{};
    for(unsigned target=0;target<t.count;++target) {
      if(!rest.nodes[target].live||int(target)==bridge)continue;
      const auto original_members=members(t,int(target));if((original_members&local)!=original_members)continue;
      CHECK357(out.count<256);const bool stem=int(target)==rest.part;
      out.rows[out.count++]={cut,target,stem};out.stems+=stem;eligible=true;
      const auto changed=graft(t,rest,cut,target);CHECK357(members(changed,changed.root)==members(t,t.root));
    }
    out.eligible_cuts+=eligible;
  }
  return out;
}
constexpr uint64_t infinity=uint64_t{1}<<50;
struct row {uint64_t state[4]{};};
inline row whole_states(const tree& t,const data& input,unsigned pattern,int id,int boundary=-1,int fixed=-1) {
  CHECK357(id>=0&&unsigned(id)<t.count&&t.nodes[unsigned(id)].live);
  row out{};
  if(id==boundary){for(unsigned s=0;s<4;++s)out.state[s]=int(s)==fixed?0:infinity;return out;}
  const auto& n=t.nodes[unsigned(id)];
  if(n.leaf>=0){for(unsigned s=0;s<4;++s)out.state[s]=input.mask(unsigned(n.leaf),pattern)&(1u<<s)?0:infinity;return out;}
  const auto a=whole_states(t,input,pattern,n.left,boundary,fixed),b=whole_states(t,input,pattern,n.right,boundary,fixed);
  for(unsigned s=0;s<4;++s){uint64_t left=infinity,right=infinity;
    for(unsigned x=0;x<4;++x){const auto av=a.state[x]+uint64_t(x!=s),bv=b.state[x]+uint64_t(x!=s);if(av<left)left=av;if(bv<right)right=bv;}
    out.state[s]=left+right;}
  return out;
}
inline uint64_t minimum(const row& r){uint64_t value=r.state[0];for(unsigned s=1;s<4;++s)if(r.state[s]<value)value=r.state[s];return value;}
inline uint64_t closed(const row& r,unsigned reference){uint64_t best=infinity;for(unsigned s=0;s<4;++s){const auto candidate=r.state[s]+uint64_t(s!=reference);if(candidate<best)best=candidate;}return best;}
struct objective {uint64_t total{},ua{},pattern_total[pattern_count]{},pattern_ua[pattern_count]{};};
inline objective score(const tree& t,const data& input) {
  objective out{};
  for(unsigned p=0;p<pattern_count;++p){const auto values=whole_states(t,input,p,t.root);
    out.pattern_total[p]=closed(values,input.reference(p));out.pattern_ua[p]=values.state[input.reference(p)]!=minimum(values);
    CHECK357(out.pattern_total[p]<=none/input.weights[p]);CHECK357(out.pattern_ua[p]<=none/input.weights[p]);
    const auto total=out.pattern_total[p]*input.weights[p],ua=out.pattern_ua[p]*input.weights[p];
    CHECK357(total<=none-out.total&&ua<=none-out.ua);out.total+=total;out.ua+=ua;}
  return out;
}
inline row outside(const tree& t,const data& input,unsigned pattern) {
  row out{};for(unsigned s=0;s<4;++s)out.state[s]=closed(whole_states(t,input,pattern,t.root,t.part,int(s)),input.reference(pattern));return out;
}
inline bool same_unordered(const tree& a,int ai,const tree& b,int bi) {
  const auto& x=a.nodes[unsigned(ai)];const auto& y=b.nodes[unsigned(bi)];
  if(x.leaf>=0||y.leaf>=0)return x.leaf==y.leaf;
  return (same_unordered(a,x.left,b,y.left)&&same_unordered(a,x.right,b,y.right))||
         (same_unordered(a,x.left,b,y.right)&&same_unordered(a,x.right,b,y.left));
}
inline unsigned population(uint8_t mask){unsigned n{};for(unsigned s=0;s<4;++s)n+=bool(mask&(1u<<s));return n;}
inline void name(unsigned leaf,char (&text)[40]) {CHECK357(snprintf(text,sizeof text,"local357-leaf-%03u",leaf)>0);}
inline bool graph_for(graph& g,const load_options& options,error& e,const tree& t,const data& input) {
  const auto sites=input.sites();CHECK357(sites<=100000&&t.leaves<=max_leaves);
  uint64_t strings=sites+strlen(input.identity),alleles{};char names[max_leaves][40]{};uint64_t lengths[max_leaves]{};
  for(unsigned leaf=0;leaf<t.leaves;++leaf){name(leaf,names[leaf]);lengths[leaf]=strlen(names[leaf]);strings+=lengths[leaf];
    for(unsigned p=0;p<pattern_count;++p)alleles+=population(input.mask(leaf,p))*input.weights[p];}
  if(!g.initialize({.nodes=t.count+1,.edges=t.count,.mutations=t.leaves*sites,.alleles=alleles,.strings=strings,.samples=t.leaves},options,e))return false;
  for(uint64_t s=0;s<sites;++s)g.strings[s]=uint8_t("ACGT"[input.reference(input.pattern(s))]);g.reference_sequence={0,sites};
  uint64_t text=sites;g.reference_id={text,strlen(input.identity)};
  for(size_t i=0;i<strlen(input.identity);++i)g.strings[text++]=uint8_t(input.identity[i]);
  for(unsigned leaf=0;leaf<t.leaves;++leaf){g.samples[leaf]={text,lengths[leaf]};
    for(uint64_t i=0;i<lengths[leaf];++i)g.strings[text++]=uint8_t(names[leaf][i]);
    auto& n=g.nodes[leaf+1];n.samples_begin=leaf;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=g.samples[leaf];}
  uint64_t edge{},mutation{},allele{};
  const auto add=[&](uint64_t parent,int child,unsigned side){auto& out=g.edges[edge];
    out={.source_id=int64_t(700001+37*edge),.parent=parent,.child=uint64_t(child)+1,.clade=side,.mutation_begin=mutation,.weight=9};++edge;
    const auto leaf=t.nodes[unsigned(child)].leaf;if(leaf<0)return;
    for(uint64_t s=0;s<sites;++s){const auto p=input.pattern(s);const auto mask=input.mask(unsigned(leaf),p),ref=input.reference(p);
      g.mutations[mutation++]={.position=int32_t(s+1),.parent=int32_t(ref),.reference=int32_t(ref),.has_reference=true,.alleles_begin=allele,.allele_count=population(mask)};
      for(unsigned state=0;state<4;++state)if(mask&(1u<<state))g.alleles[allele++]=int32_t(state);++out.mutation_count;}};
  add(0,t.root,0);for(unsigned id=t.leaves;id<t.count;++id){add(id+1,t.nodes[id].left,0);add(id+1,t.nodes[id].right,1);}
  return edge==t.count&&mutation==t.leaves*sites&&allele==alleles&&text==strings&&finalize_graph(g,options,e);
}
inline void coordinates(const rs_fold& fold,uint64_t actual,const tree& literal,int expected,uint64_t (&ids)[max_nodes]) {
  const auto* n=fold.node(actual);CHECK357(n);ids[unsigned(expected)]=actual;
  const auto& x=literal.nodes[unsigned(expected)];
  if(x.leaf>=0){CHECK357(n->logical_leaf==unsigned(x.leaf)&&!n->partition_count);return;}
  CHECK357(n->logical_leaf==none&&n->partition_count==1);const auto* part=fold.partition(n->partitions_begin);CHECK357(part&&part->slot_count==2);
  const auto* left=fold.slot(part->slots_begin);const auto* right=fold.slot(part->slots_begin+1);
  CHECK357(left&&right&&left->alternative_count==1&&right->alternative_count==1);
  coordinates(fold,fold.alternative(left->alternatives_begin),literal,x.left,ids);
  coordinates(fold,fold.alternative(right->alternatives_begin),literal,x.right,ids);
}
inline void check_observations(const rs_fold& fold,const tree& t,const data& input) {
  CHECK357(fold.observations().leaf_count()==t.leaves&&fold.observations().site_count()==input.sites());
  const auto identity=fold.observations().reference_identity();CHECK357(identity.size==strlen(input.identity)&&!memcmp(identity.data,input.identity,identity.size));
  error e{};
  for(unsigned leaf=0;leaf<t.leaves;++leaf){char expected[40]{};name(leaf,expected);const auto actual=fold.name(leaf);
    CHECK357(actual.size==strlen(expected)&&!memcmp(actual.data,expected,actual.size));
    for(uint64_t s=0;s<input.sites();++s){uint8_t mask{};CHECK357(fold.mask(leaf,s+1,mask,e)&&mask==input.mask(leaf,input.pattern(s)));}}
  unsigned classes{},representatives[pattern_count]{},which[pattern_count]{};uint64_t weights[pattern_count]{},positions[pattern_count]{};
  uint64_t at{};
  for(unsigned p=0;p<pattern_count;++p){positions[p]=at;at+=input.weights[p];unsigned c{};
    for(;c<classes;++c){const auto old=representatives[c];bool same=input.reference(p)==input.reference(old);
      for(unsigned leaf=0;leaf<t.leaves;++leaf)same=same&&input.mask(leaf,p)==input.mask(leaf,old);if(same)break;}
    if(c==classes)representatives[classes++]=p;which[p]=c;weights[c]+=input.weights[p];}
  CHECK357(fold.observations().class_count()==classes);uint64_t ids[pattern_count]{};
  for(unsigned c=0;c<classes;++c){const auto p=representatives[c];ids[c]=fold.observations().site_class(positions[p]+1);
    for(unsigned before=0;before<c;++before)CHECK357(ids[c]!=ids[before]);
    const auto* info=fold.observations().class_info(ids[c]);CHECK357(info&&info->weight==weights[c]&&info->reference==input.reference(p));}
  for(unsigned p=0;p<pattern_count;++p)for(uint64_t i=0;i<input.weights[p];++i)
    CHECK357(fold.observations().site_class(positions[p]+i+1)==ids[which[p]]);
}
inline void initialize(rs_fold& fold,memory_budget& owner,const tree& t,const data& input,storage_backend storage=storage_backend::chain) {
  memory_budget raw{256*mib};
  {graph g{};error e{};rs_fold_metrics built{};CHECK357(graph_for(g,{.memory=&raw,.storage=storage},e,t,input));
   rs_limits limits{};if(input.sites()>1000)limits.max_work=1000000000;
   CHECK357(fold.initialize(g,{.memory=&owner,.storage=storage},rs_normalization::input_order_left_comb,limits,built,e));}
  CHECK357(!raw.current()&&fold.node_count()==t.count);uint64_t ids[max_nodes]{};coordinates(fold,fold.root(),t,t.root,ids);check_observations(fold,t,input);
}
inline void write(const char* path,const tree& t,const data& input) {
  memory_budget raw{256*mib};{graph g{};error e{};CHECK357(graph_for(g,{.memory=&raw},e,t,input));CHECK357(save_native(g,path,raw,e));}
  CHECK357(!raw.current());
}
inline int read_node(const rs_fold& source,uint64_t id,tree& out,uint64_t& leaves) {
  const auto* n=source.node(id);CHECK357(n);
  if(n->logical_leaf!=none){CHECK357(n->logical_leaf<out.leaves&&!n->partition_count);
    const auto bit=uint64_t{1}<<n->logical_leaf;CHECK357(!(leaves&bit));leaves|=bit;return int(n->logical_leaf);}
  CHECK357(n->partition_count==1);const auto* p=source.partition(n->partitions_begin);CHECK357(p&&p->slot_count==2);
  const auto* a=source.slot(p->slots_begin);const auto* b=source.slot(p->slots_begin+1);
  CHECK357(a&&b&&a->alternative_count==1&&b->alternative_count==1);
  const int left=read_node(source,source.alternative(a->alternatives_begin),out,leaves);
  const int right=read_node(source,source.alternative(b->alternatives_begin),out,leaves);
  return join(out,left,right);
}
inline tree read_tree(const rs_fold& source) {
  tree out{};out.leaves=out.count=unsigned(source.observations().leaf_count());CHECK357(out.leaves<=max_leaves);
  for(unsigned l=0;l<out.leaves;++l)out.nodes[l].leaf=int(l);
  uint64_t leaves{};out.root=read_node(source,source.root(),out,leaves);
  CHECK357(leaves==(uint64_t{1}<<out.leaves)-1&&out.count==source.node_count());
  for(unsigned i=0;i<out.count;++i)if(members(out,int(i))==15)out.part=int(i);
  return out;
}
inline objective verify(const rs_fold& actual,const tree& expected,const data& input) {
  const auto observed=read_tree(actual);CHECK357(same_unordered(observed,observed.root,expected,expected.root));
  check_observations(actual,expected,input);const auto truth=score(expected,input);
  memory_budget query{64*mib};rs_score_metrics result{};error e{};
  CHECK357(actual.score({},result,e,&query)&&result.completed&&result.score==truth.total&&result.ua_score==truth.ua);
  CHECK357(!query.current()&&!query.scratch_current());return truth;
}
} // namespace local357
