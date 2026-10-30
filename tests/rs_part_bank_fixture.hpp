#pragma once
#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/rs_fold.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Nine named observations: seven inside the proper part and two outside.
// Literal topology/endpoint oracles never borrow the native RS messages.
namespace rs_part_bank_test {
using namespace ogi_phylo;
constexpr uint64_t none=__UINT64_MAX__;constexpr unsigned capacity=40;
struct node {int left{-1},right{-1},parent{-1},leaf{-1};};
struct tree {node nodes[17]{};unsigned count{9};int left{-1},right{-1},anchor{-1},root{-1};};
struct data {unsigned sites{34};uint8_t reference[capacity]{},masks[9][capacity]{};const char* identity{"bank-original-reference-v1"};};
[[noreturn]] inline void failed(const char* text,int line){fprintf(stderr,"bank fixture:%d %s\n",line,text);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
inline int join(tree& t,int a,int b){CHECK(t.count<17);const auto id=int(t.count++);t.nodes[unsigned(id)].left=a;t.nodes[unsigned(id)].right=b;t.nodes[unsigned(a)].parent=id;t.nodes[unsigned(b)].parent=id;return id;}
inline tree display(unsigned left,unsigned right,bool donor=false){CHECK(left<5&&right<3);tree t{};for(unsigned i=0;i<9;++i)t.nodes[i].leaf=int(i);
  if(!left){const auto a=join(t,0,1),b=join(t,2,3);t.left=join(t,a,b);}else if(left==4){const auto a=join(t,0,2),b=join(t,1,3);t.left=join(t,a,b);}else{const unsigned mate=left==1?1:left==2?2:3,third=left==1?2:1,last=left==3?2:3;const auto a=join(t,0,int(mate)),b=join(t,a,int(third));t.left=join(t,b,int(last));}
  if(right<2){const auto a=join(t,4,right?6:5);t.right=join(t,a,right?5:6);}else{const auto a=join(t,5,6);t.right=join(t,4,a);}
  t.anchor=join(t,t.left,t.right);if(donor){const auto a=join(t,7,8);t.root=join(t,t.anchor,a);}else{const auto a=join(t,t.anchor,7);t.root=join(t,a,8);}CHECK(t.count==17&&t.left==11&&t.right==13&&t.anchor==14&&t.root==16);return t;
}
inline uint64_t members(const tree& t,int id){const auto& n=t.nodes[unsigned(id)];return n.leaf>=0?uint64_t{1}<<unsigned(n.leaf):members(t,n.left)|members(t,n.right);}
inline data observations(){data d{};for(unsigned c=0;c<16;++c)for(unsigned leaf=0;leaf<9;++leaf)d.masks[leaf][c]=uint8_t(leaf<4&&(c&(1u<<leaf))?2:1);for(unsigned c=0;c<8;++c)for(unsigned leaf=0;leaf<9;++leaf)d.masks[leaf][16+c]=uint8_t(leaf>=4&&leaf<7&&(c&(1u<<(leaf-4)))?2:1);
  // Four weighted copies favor LEFT3/RIGHT2; another four favor LEFT4/RIGHT2.
  // Complete binary columns distinguish every attached response profile.
  for(unsigned c=24;c<28;++c)for(unsigned leaf=0;leaf<9;++leaf)d.masks[leaf][c]=uint8_t(leaf==0||leaf==3||leaf==5||leaf==6?2:1);
  const uint8_t ambiguous[]{3,1,2,15,4,2,4,8,3};for(unsigned leaf=0;leaf<9;++leaf){d.masks[leaf][28]=ambiguous[leaf];d.masks[leaf][29]=2;}d.reference[28]=3;for(unsigned c=30;c<34;++c)for(unsigned leaf=0;leaf<9;++leaf)d.masks[leaf][c]=uint8_t(leaf==0||leaf==2||leaf==5||leaf==6?2:1);return d;
}
inline data early_tail(){data d{};d.sites=3;d.reference[1]=1;d.reference[2]=2;for(auto& row:d.masks){row[0]=2;row[1]=row[2]=15;}return d;}
inline data ua_tie(){data d{};d.sites=1;const uint8_t masks[]{1,1,2,2,1,1,2,2,15};for(unsigned leaf=0;leaf<9;++leaf)d.masks[leaf][0]=masks[leaf];return d;}
inline unsigned population(uint8_t mask){unsigned n{};for(unsigned s=0;s<4;++s)n+=bool(mask&(1u<<s));return n;}
inline bool fixture(graph& out,const load_options& options,error& err,const tree& t,const data& d,bool permuted=false){CHECK(d.sites&&d.sites<=capacity);uint64_t strings=d.sites+strlen(d.identity),alleles{};char names[9][64]{};uint64_t lengths[9]{};for(unsigned leaf=0;leaf<9;++leaf){const auto n=snprintf(names[leaf],sizeof names[leaf],"bank-complete-original-leaf-%c",'a'+int(leaf));CHECK(n>0&&n<int(sizeof names[leaf]));lengths[leaf]=unsigned(n);strings+=unsigned(n);for(unsigned c=0;c<d.sites;++c){CHECK(d.masks[leaf][c]&&d.masks[leaf][c]<=15&&d.reference[c]<4);alleles+=population(d.masks[leaf][c]);}}
  if(!out.initialize({.nodes=18,.edges=17,.mutations=9*d.sites,.alleles=alleles,.strings=strings,.samples=9},options,err))return false;const auto map=[&](uint64_t id){return permuted?(id*5+3)%18:id;};for(unsigned c=0;c<d.sites;++c)out.strings[c]=uint8_t("ACGT"[d.reference[c]]);out.reference_sequence={0,d.sites};uint64_t text=d.sites;out.reference_id={text,strlen(d.identity)};for(size_t k=0;k<strlen(d.identity);++k)out.strings[text+k]=uint8_t(d.identity[k]);text+=strlen(d.identity);
  for(unsigned leaf=0;leaf<9;++leaf){out.samples[leaf]={text,lengths[leaf]};for(uint64_t k=0;k<lengths[leaf];++k)out.strings[text+k]=uint8_t(names[leaf][k]);text+=lengths[leaf];auto& n=out.nodes[map(leaf+1)];n.samples_begin=leaf;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=out.samples[leaf];}
  uint64_t at{},mutation{},allele{};const auto edge=[&](uint64_t parent,int child,uint64_t slot){auto& e=out.edges[permuted?16-at:at];e={.source_id=int64_t(10000+37*at),.parent=map(parent),.child=map(uint64_t(child)+1),.clade=slot,.mutation_begin=mutation,.weight=7};++at;const auto leaf=t.nodes[unsigned(child)].leaf;if(leaf>=0)for(unsigned c=0;c<d.sites;++c){const auto mask=d.masks[unsigned(leaf)][c];out.mutations[mutation++]={.position=int32_t(c+1),.parent=int32_t(d.reference[c]),.reference=int32_t(d.reference[c]),.has_reference=true,.alleles_begin=allele,.allele_count=population(mask)};for(unsigned s=0;s<4;++s)if(mask&(1u<<s))out.alleles[allele++]=int32_t(s);++e.mutation_count;}};
  edge(0,t.root,0);for(unsigned id=9;id<17;++id){edge(id+1,t.nodes[id].left,0);edge(id+1,t.nodes[id].right,1);}return at==17&&mutation==9*d.sites&&allele==alleles&&text==strings&&finalize_graph(out,options,err);
}
struct objective {uint64_t total{},ua{};};
inline objective endpoints(const tree& t,const data& d,unsigned site){uint64_t best=none;uint8_t roots{};
  // Exactly 4^8 INTERNAL assignments per literal full tree/class. This oracle
  // reads no RS messages, family option tables, contexts, or native bounds.
  // Ambiguous terminals minimize their own single edge.
  for(uint64_t code=0;code<(uint64_t{1}<<16);++code){uint8_t states[17]{};for(unsigned id=9;id<17;++id)states[id]=uint8_t((code>>(2*(id-9)))&3);uint64_t cost{};for(unsigned id=0;id<17;++id){const auto& n=t.nodes[id];if(n.leaf>=0)cost+=!(d.masks[unsigned(n.leaf)][site]&(1u<<states[unsigned(n.parent)]));else if(n.parent>=0)cost+=states[id]!=states[unsigned(n.parent)];}const auto root=states[16];if(cost<best){best=cost;roots=uint8_t(1u<<root);}else if(cost==best)roots|=uint8_t(1u<<root);}
  const auto ua=uint64_t(!(roots&(1u<<d.reference[site])));return {best+ua,ua};
}
inline void inside(const tree& t,int id,const data& d,unsigned c,uint64_t (&cost)[4]){const auto& n=t.nodes[unsigned(id)];if(n.leaf>=0){for(unsigned s=0;s<4;++s)cost[s]=(d.masks[unsigned(n.leaf)][c]&(1u<<s))?0:100000;return;}uint64_t a[4]{},b[4]{};inside(t,n.left,d,c,a);inside(t,n.right,d,c,b);for(unsigned p=0;p<4;++p){uint64_t x=none,y=none;for(unsigned s=0;s<4;++s){if(a[s]+uint64_t(p!=s)<x)x=a[s]+uint64_t(p!=s);if(b[s]+uint64_t(p!=s)<y)y=b[s]+uint64_t(p!=s);}cost[p]=x+y;}}
#undef CHECK
} // namespace rs_part_bank_test
