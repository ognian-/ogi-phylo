#pragma once
#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/rs_fold.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Two sibling proper six-leaf clades. Every oracle sees the literal WHOLE
// tree, including the frozen sibling; no native I/M/D/context rows are used.
namespace rs_part_anchor_test {
using namespace ogi_phylo;
constexpr uint64_t none=__UINT64_MAX__;
constexpr unsigned leaves=12,nodes=23,capacity=16;
struct node {int left{-1},right{-1},parent{-1},leaf{-1};};
struct tree {node records[nodes]{};unsigned count{leaves};int root{-1};};
struct data {unsigned sites{};uint8_t reference[capacity]{},masks[leaves][capacity]{};};
[[noreturn]] inline void failed(const char* s,int line){fprintf(stderr,"anchor fixture:%d %s\n",line,s);abort();}
#define ANCHOR_CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
inline int join(tree& t,int a,int b){ANCHOR_CHECK(t.count<nodes);const auto id=int(t.count++);t.records[unsigned(id)].left=a;t.records[unsigned(id)].right=b;t.records[unsigned(a)].parent=t.records[unsigned(b)].parent=id;return id;}
inline int triple(tree& t,unsigned base,unsigned option){ANCHOR_CHECK(option<3);if(!option)return join(t,join(t,int(base),int(base+1)),int(base+2));if(option==1)return join(t,join(t,int(base),int(base+2)),int(base+1));return join(t,int(base),join(t,int(base+1),int(base+2)));}
inline tree display(unsigned al=0,unsigned ar=0,unsigned bl=0,unsigned br=0,bool changed_members=false){tree t{};for(unsigned i=0;i<leaves;++i)t.records[i].leaf=int(i);const auto a=join(t,triple(t,0,al),triple(t,3,ar)),b=join(t,triple(t,6,bl),triple(t,9,br));t.root=join(t,a,b);if(changed_members){t.records[1].leaf=6;t.records[6].leaf=1;}ANCHOR_CHECK(t.count==nodes);return t;}
inline uint64_t members(const tree& t,int id){const auto& n=t.records[unsigned(id)];return n.leaf>=0?uint64_t{1}<<unsigned(n.leaf):members(t,n.left)|members(t,n.right);}
inline void column(data& d,unsigned a,unsigned b,unsigned copies=1){for(unsigned k=0;k<copies;++k){ANCHOR_CHECK(d.sites<capacity);for(unsigned leaf=0;leaf<leaves;++leaf)d.masks[leaf][d.sites]=uint8_t(leaf==a||leaf==b?2:1);++d.sites;}}
inline data observations(bool tie=false){data d{};column(d,0,2,tie?2:3);column(d,1,2,tie?2:1);column(d,3,5,2);column(d,6,8,2);column(d,7,8,1);column(d,9,11,2);for(unsigned leaf=0;leaf<leaves;++leaf)d.masks[leaf][d.sites]=2;d.reference[d.sites++]=3;const uint8_t masks[]{3,1,2,4,15,2,4,8,3,15,1,2};for(unsigned leaf=0;leaf<leaves;++leaf)d.masks[leaf][d.sites]=masks[leaf];d.reference[d.sites++]=2;return d;}
inline data changed_observations(){data d{};column(d,0,6);return d;}
inline void name(unsigned leaf,char (&out)[64]){const auto n=snprintf(out,sizeof out,"anchor-complete-original-leaf-%c",'a'+int(leaf));ANCHOR_CHECK(n>0&&n<int(sizeof out));}
inline unsigned population(uint8_t mask){unsigned n{};for(unsigned s=0;s<4;++s)n+=bool(mask&(1u<<s));return n;}
inline bool fixture(graph& out,const load_options& options,error& err,const tree& t,const data& d,bool permuted=false){ANCHOR_CHECK(d.sites&&d.sites<=capacity);constexpr const char* identity="anchor-original-reference-v1";uint64_t strings=d.sites+strlen(identity),alleles{};char names[leaves][64]{};uint64_t lengths[leaves]{};for(unsigned leaf=0;leaf<leaves;++leaf){name(leaf,names[leaf]);lengths[leaf]=strlen(names[leaf]);strings+=lengths[leaf];for(unsigned c=0;c<d.sites;++c)alleles+=population(d.masks[leaf][c]);}
  if(!out.initialize({.nodes=nodes+1,.edges=nodes,.mutations=leaves*d.sites,.alleles=alleles,.strings=strings,.samples=leaves},options,err))return false;
  const auto map=[&](uint64_t id){return permuted?(id*5+3)%24:id;};for(unsigned c=0;c<d.sites;++c)out.strings[c]=uint8_t("ACGT"[d.reference[c]]);out.reference_sequence={0,d.sites};uint64_t text=d.sites;out.reference_id={text,strlen(identity)};for(size_t k=0;k<strlen(identity);++k)out.strings[text+k]=uint8_t(identity[k]);text+=strlen(identity);
  for(unsigned leaf=0;leaf<leaves;++leaf){out.samples[leaf]={text,lengths[leaf]};for(uint64_t k=0;k<lengths[leaf];++k)out.strings[text+k]=uint8_t(names[leaf][k]);text+=lengths[leaf];}
  for(unsigned id=0;id<leaves;++id){const auto leaf=unsigned(t.records[id].leaf);auto& n=out.nodes[map(id+1)];n.samples_begin=leaf;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=out.samples[leaf];}
  uint64_t at{},mutation{},allele{};const auto edge=[&](uint64_t parent,int child,uint64_t slot){auto& e=out.edges[permuted?nodes-1-at:at];e={.source_id=int64_t(70000+53*at),.parent=map(parent),.child=map(uint64_t(child)+1),.clade=slot,.mutation_begin=mutation,.weight=9};++at;const auto leaf=t.records[unsigned(child)].leaf;if(leaf>=0)for(unsigned c=0;c<d.sites;++c){const auto mask=d.masks[unsigned(leaf)][c];out.mutations[mutation++]={.position=int32_t(c+1),.parent=int32_t(d.reference[c]),.reference=int32_t(d.reference[c]),.has_reference=true,.alleles_begin=allele,.allele_count=population(mask)};for(unsigned s=0;s<4;++s)if(mask&(1u<<s))out.alleles[allele++]=int32_t(s);++e.mutation_count;}};
  edge(0,t.root,0);for(unsigned id=leaves;id<nodes;++id){edge(id+1,t.records[id].left,0);edge(id+1,t.records[id].right,1);}return at==nodes&&mutation==leaves*d.sites&&allele==alleles&&text==strings&&finalize_graph(out,options,err);
}
struct objective {uint64_t total{},ua{};};
inline void inside(const tree& t,int id,const data& d,unsigned site,uint64_t (&cost)[4]){const auto& n=t.records[unsigned(id)];if(n.leaf>=0){for(unsigned s=0;s<4;++s)cost[s]=(d.masks[unsigned(n.leaf)][site]&(1u<<s))?0:1000000;return;}uint64_t a[4]{},b[4]{};inside(t,n.left,d,site,a);inside(t,n.right,d,site,b);for(unsigned p=0;p<4;++p){uint64_t x=none,y=none;for(unsigned s=0;s<4;++s){const auto ca=a[s]+uint64_t(p!=s),cb=b[s]+uint64_t(p!=s);if(ca<x)x=ca;if(cb<y)y=cb;}cost[p]=x+y;}}
inline objective score(const tree& t,const data& d){objective out{};for(unsigned site=0;site<d.sites;++site){uint64_t row[4]{},best=none;inside(t,t.root,d,site,row);for(auto value:row)if(value<best)best=value;const auto closure=uint64_t(row[d.reference[site]]!=best);out.total+=best+closure;out.ua+=closure;}return out;}
inline unsigned classes(const data& d){unsigned count{},representative[capacity]{};for(unsigned site=0;site<d.sites;++site){unsigned c{};for(;c<count;++c){bool same=d.reference[site]==d.reference[representative[c]];for(unsigned leaf=0;leaf<leaves;++leaf)same=same&&d.masks[leaf][site]==d.masks[leaf][representative[c]];if(same)break;}if(c==count)representative[count++]=site;}return count;}
#undef ANCHOR_CHECK
} // namespace rs_part_anchor_test
