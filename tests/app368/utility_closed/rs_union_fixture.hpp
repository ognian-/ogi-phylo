#pragma once
#include <ogi_phylo/rs_fold.hpp>
#include "rs_tree_fixture.hpp"
#include <stdio.h>
#include <string.h>

namespace rs_union_test {
using namespace ogi_phylo;
constexpr uint64_t none=__UINT64_MAX__;
struct configuration {unsigned left{},right{};bool crossing{},different_mask{};const char* identity{"union-reference"};};
inline uint8_t observation(unsigned leaf,const configuration& c){return c.different_mask&&leaf==0?3:uint8_t(leaf%2?2:1);}
inline bool fixture(graph& g,const load_options& options,error& err,const configuration& c){
  uint64_t parents[12]{},clades[12]{};unsigned groups[2][3]{{0,1,2},{3,4,5}};
  if(c.crossing){groups[0][1]=2;groups[0][2]=3;groups[1][0]=1;groups[1][1]=4;groups[1][2]=5;}
  parents[11]=0;parents[9]=parents[10]=11;
  for(unsigned side=0;side<2;++side){const auto choice=side?c.right:c.left;const uint64_t pair=7+side,root=9+side;parents[pair]=root;
    if(choice){parents[groups[side][0]+1]=root;parents[groups[side][1]+1]=parents[groups[side][2]+1]=pair;}
    else{parents[groups[side][0]+1]=parents[groups[side][1]+1]=pair;parents[groups[side][2]+1]=root;}}
  char names[6][64]{};uint64_t name_lengths[6]{},strings=1+strlen(c.identity),alleles{};
  for(unsigned leaf=0;leaf<6;++leaf){const auto length=snprintf(names[leaf],sizeof names[leaf],"%c-full-original-leaf",'a'+leaf);if(length<=0||length>=int(sizeof names[leaf]))return false;
    name_lengths[leaf]=uint64_t(length);strings+=uint64_t(length);alleles+=rs_tree_test::population(observation(leaf,c));}
  if(!g.initialize({.nodes=12,.edges=11,.mutations=6,.alleles=alleles,.strings=strings,.samples=6},options,err))return false;
  g.strings[0]='A';g.reference_sequence={0,1};uint64_t text=1;g.reference_id={text,strlen(c.identity)};
  for(size_t i=0;i<strlen(c.identity);++i)g.strings[text+i]=uint8_t(c.identity[i]);text+=strlen(c.identity);uint64_t mutation{},allele{};
  for(unsigned leaf=0;leaf<6;++leaf){auto& n=g.nodes[leaf+1];n.samples_begin=leaf;n.sample_count=1;g.samples[leaf]={text,name_lengths[leaf]};
    for(uint64_t k=0;k<name_lengths[leaf];++k)g.strings[text+k]=uint8_t(names[leaf][k]);text+=name_lengths[leaf];}
  for(uint64_t child=1;child<12;++child){auto& edge=g.edges[child-1];edge={.parent=parents[child],.child=child,.clade=clades[parents[child]]++,.mutation_begin=mutation,.weight=float(child+31)};
    if(child<=6){const auto mask=observation(unsigned(child-1),c);g.mutations[mutation++]={.position=1,.parent=0,.reference=0,.has_reference=true,.alleles_begin=allele,.allele_count=rs_tree_test::population(mask)};
      for(unsigned state=0;state<4;++state)if(mask&(1u<<state))g.alleles[allele++]=int32_t(state);edge.mutation_count=1;}}
  return mutation==6&&allele==alleles&&text==strings&&finalize_graph(g,options,err);
}
struct language {
  char trees[32][128]{};uint64_t count{};
  bool add(const char* tree){if(strlen(tree)>=sizeof trees[0])return false;for(uint64_t i=0;i<count;++i)if(!strcmp(trees[i],tree))return true;
    if(count==32)return false;memcpy(trees[count++],tree,strlen(tree)+1);return true;}
  bool has(const char* tree) const{for(uint64_t i=0;i<count;++i)if(!strcmp(trees[i],tree))return true;return false;}
};
// Direct tiny language enumeration over OR partitions and slot products.
inline bool enumerate(const rs_fold& fold,rs_form_ref form,language& output,error& err,unsigned depth=0){
  if(depth>16)return false;rs_form_view node{};if(!fold.form_view(form,node,err))return false;
  if(node.logical_leaf!=none){if(node.logical_leaf>=6||node.partition_count)return false;char leaf[]{char('a'+node.logical_leaf),0};return output.add(leaf);}
  for(uint64_t p=0;p<node.partition_count;++p){rs_partition_ref partition{};rs_partition_view part{};
    if(!fold.partition_at(form,p,partition,err)||!fold.partition_view(partition,part,err)||part.slot_count!=2)return false;
    language rows[2]{};
    for(unsigned s=0;s<2;++s){rs_slot_ref slot{};rs_slot_view choices{};if(!fold.slot_at(partition,s,slot,err)||!fold.slot_view(slot,choices,err))return false;
      for(uint64_t a=0;a<choices.alternative_count;++a){rs_form_ref child{};if(!fold.alternative_at(slot,a,child,err)||!enumerate(fold,child,rows[s],err,depth+1))return false;}}
    for(uint64_t l=0;l<rows[0].count;++l)for(uint64_t r=0;r<rows[1].count;++r){char joined[128]{};const auto size=snprintf(joined,sizeof joined,"(%s,%s)",rows[0].trees[l],rows[1].trees[r]);
      if(size<0||size>=int(sizeof joined)||!output.add(joined))return false;}}
  return output.count!=0;
}
inline bool same(const language& a,const language& b){if(a.count!=b.count)return false;for(uint64_t i=0;i<a.count;++i)if(!b.has(a.trees[i]))return false;return true;}
inline uint64_t members(const rs_fold& fold,rs_clade_ref clade,error& err){
  rs_clade_cursor cursor{};if(!fold.begin_clade(clade,cursor,err))return none;uint64_t rank{},bits{};
  while(fold.next_clade(cursor,rank)){if(rank>=63)return none;bits|=uint64_t{1}<<rank;}return bits;
}
struct objective {uint64_t total{none},ua{none};};
struct parsed_tree {struct node {int left{-1},right{-1},leaf{-1};} nodes[16]{};unsigned count{};int root{-1};};
inline int parse(const char*& text,parsed_tree& tree){
  if(tree.count>=16)return -1;if(*text>='a'&&*text<='f'){const int leaf=*text++-'a';const int id=int(tree.count++);tree.nodes[id].leaf=leaf;return id;}
  if(*text++!='(')return -1;const auto left=parse(text,tree);if(left<0||*text++!=',')return -1;const auto right=parse(text,tree);if(right<0||*text++!=')'||tree.count>=16)return -1;
  const int id=int(tree.count++);tree.nodes[id].left=left;tree.nodes[id].right=right;return id;
}
inline objective exhaustive(const char* text,const configuration& config={}){
  parsed_tree tree{};const char* remaining=text;tree.root=parse(remaining,tree);if(tree.root<0||*remaining)return {};uint8_t states[16]{};uint64_t best=none,best_inside=none;uint8_t root_states{};
  const auto enumerate=[&](auto&& self,unsigned at) ->void {
    if(at==tree.count){uint64_t inside{};for(unsigned id=0;id<tree.count;++id)if(tree.nodes[id].leaf<0){inside+=states[id]!=states[unsigned(tree.nodes[id].left)];inside+=states[id]!=states[unsigned(tree.nodes[id].right)];}
      const auto total=inside+uint64_t(states[unsigned(tree.root)]!=0);if(total<best)best=total;
      if(inside<best_inside){best_inside=inside;root_states=uint8_t(1u<<states[unsigned(tree.root)]);}else if(inside==best_inside)root_states|=uint8_t(1u<<states[unsigned(tree.root)]);return;}
    const auto& node=tree.nodes[at];const uint8_t allowed=node.leaf<0?15:observation(unsigned(node.leaf),config);
    for(unsigned state=0;state<4;++state)if(allowed&(1u<<state)){states[at]=uint8_t(state);self(self,at+1);}
  };enumerate(enumerate,0);return {best,uint64_t(!(root_states&1))};
}
constexpr const char* product_trees[]{
  "(((a,b),c),((d,e),f))","(((a,b),c),(d,(e,f)))",
  "((a,(b,c)),((d,e),f))","((a,(b,c)),(d,(e,f)))"};
constexpr const char* crossing_tree="(((a,c),d),((b,e),f))";
} // namespace rs_union_test
