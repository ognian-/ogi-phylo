#pragma once
#include "rs_fold_fixture.hpp"
#include "rs_union_fixture.hpp"

namespace rs_context_test {
using namespace ogi_phylo;namespace uf=rs_union_test;constexpr uint64_t none=__UINT64_MAX__;
constexpr const char* ranked_carrier="(((a,(b,c)),d),e)";
constexpr const char* ranked_candidate="((((a,b),c),d),e)";
struct domain {uint64_t sites{1};uint8_t reference[8]{},masks[6][8]{};const char* identity{"fixed-context-reference"};
  domain(){for(unsigned leaf=0;leaf<6;++leaf)for(unsigned site=0;site<8;++site)masks[leaf][site]=leaf<2?1:2;}};
inline uint64_t clade(const uf::parsed_tree& tree,int id){const auto& n=tree.nodes[unsigned(id)];return n.leaf>=0?uint64_t{1}<<unsigned(n.leaf):clade(tree,n.left)|clade(tree,n.right);}
inline int find(const uf::parsed_tree& tree,uint64_t bits){for(unsigned id=0;id<tree.count;++id)if(clade(tree,int(id))==bits)return int(id);return -1;}
inline bool parse_shape(const char* shape,uf::parsed_tree& tree){const char* tail=shape;tree.root=uf::parse(tail,tree);return tree.root>=0&&!*tail;}
inline bool fixture(graph& g,const load_options& options,error& err,const char* shape,const domain& data){
  uf::parsed_tree tree{};if(!parse_shape(shape,tree)||!data.sites||data.sites>8)return false;const auto n=tree.count;uint64_t leaves{},alleles{},strings=data.sites+strlen(data.identity);char names[6][64]{};uint64_t lengths[6]{};
  for(unsigned id=0;id<n;++id)if(tree.nodes[id].leaf>=0){const auto leaf=unsigned(tree.nodes[id].leaf);const auto length=snprintf(names[leaf],sizeof names[leaf],"%c-full-context-leaf",'a'+leaf);if(length<=0||length>=int(sizeof names[leaf]))return false;
    lengths[leaf]=uint64_t(length);strings+=uint64_t(length);++leaves;for(uint64_t site=0;site<data.sites;++site){const auto mask=data.masks[leaf][site];if(!mask||mask>15)return false;alleles+=rs_tree_test::population(mask);}}
  if(!g.initialize({.nodes=n+1,.edges=n,.mutations=leaves*data.sites,.alleles=alleles,.strings=strings,.samples=leaves},options,err))return false;
  for(uint64_t site=0;site<data.sites;++site)g.strings[site]=uint8_t("ACGT"[data.reference[site]]);g.reference_sequence={0,data.sites};uint64_t text=data.sites;
  g.reference_id={text,strlen(data.identity)};for(size_t i=0;i<strlen(data.identity);++i)g.strings[text+i]=uint8_t(data.identity[i]);text+=strlen(data.identity);uint64_t sample{};
  for(unsigned id=0;id<n;++id)if(tree.nodes[id].leaf>=0){const auto leaf=unsigned(tree.nodes[id].leaf);g.nodes[id+1].samples_begin=sample;g.nodes[id+1].sample_count=1;g.samples[sample++]={text,lengths[leaf]};
    for(uint64_t k=0;k<lengths[leaf];++k)g.strings[text+k]=uint8_t(names[leaf][k]);text+=lengths[leaf];}
  uint64_t edge_at{},mutation{},allele{};
  const auto edge=[&](uint64_t parent,int child,uint64_t slot)->bool{auto& e=g.edges[edge_at++];e={.parent=parent,.child=uint64_t(child)+1,.clade=slot,.mutation_begin=mutation};const int rank=tree.nodes[unsigned(child)].leaf;
    if(rank>=0)for(uint64_t site=0;site<data.sites;++site){const auto mask=data.masks[unsigned(rank)][site];g.mutations[mutation++]={.position=int32_t(site+1),.parent=int32_t(data.reference[site]),.reference=int32_t(data.reference[site]),
      .has_reference=true,.alleles_begin=allele,.allele_count=rs_tree_test::population(mask)};for(unsigned s=0;s<4;++s)if(mask&(1u<<s))g.alleles[allele++]=int32_t(s);++e.mutation_count;}return true;};
  if(!edge(0,tree.root,0))return false;for(unsigned id=0;id<n;++id)if(tree.nodes[id].leaf<0){if(!edge(id+1,tree.nodes[id].left,0)||!edge(id+1,tree.nodes[id].right,1))return false;}
  return sample==leaves&&edge_at==n&&mutation==leaves*data.sites&&allele==alleles&&text==strings&&finalize_graph(g,options,err);
}
struct row {uint64_t inside[4]{none,none,none,none},outside[4]{none,none,none,none},attachment[4]{none,none,none,none};};
inline void descendants(const uf::parsed_tree& tree,int id,bool (&selected)[16]){selected[unsigned(id)]=true;const auto& node=tree.nodes[unsigned(id)];if(node.leaf<0){descendants(tree,node.left,selected);descendants(tree,node.right,selected);}}
// Direct endpoint assignments in the chosen side, with no reused DP rows.
inline void enumerate(const uf::parsed_tree& tree,const domain& data,uint64_t site,const bool (&selected)[16],int condition,bool include_ua,uint64_t (&costs)[4]){
  uint8_t states[16]{};const auto assign=[&](auto&& self,unsigned at)->void{
    if(at==tree.count){uint64_t cost{};for(unsigned id=0;id<tree.count;++id)if(selected[id]&&tree.nodes[id].leaf<0){const auto& node=tree.nodes[id];
        if(selected[unsigned(node.left)])cost+=states[id]!=states[unsigned(node.left)];if(selected[unsigned(node.right)])cost+=states[id]!=states[unsigned(node.right)];}
      if(include_ua)cost+=states[unsigned(tree.root)]!=data.reference[site];auto& best=costs[states[unsigned(condition)]];if(cost<best)best=cost;return;}
    if(!selected[at]){self(self,at+1);return;}const int leaf=tree.nodes[at].leaf;const uint8_t allowed=leaf<0?15:data.masks[unsigned(leaf)][site];
    for(unsigned state=0;state<4;++state)if(allowed&(1u<<state)){states[at]=uint8_t(state);self(self,at+1);}
  };assign(assign,0);
}
inline row context(const char* shape,uint64_t cut_clade,const domain& data,uint64_t site){row out{};uf::parsed_tree tree{};if(!parse_shape(shape,tree))return out;const int cut=find(tree,cut_clade);if(cut<0)return out;
  bool inside[16]{},outside[16]{};descendants(tree,cut,inside);for(unsigned id=0;id<tree.count;++id)outside[id]=!inside[id];enumerate(tree,data,site,inside,cut,false,out.inside);
  if(cut==tree.root)out.outside[data.reference[site]]=0;
  else{int parent=-1;for(unsigned id=0;id<tree.count;++id)if(tree.nodes[id].left==cut||tree.nodes[id].right==cut)parent=int(id);if(parent<0)return out;enumerate(tree,data,site,outside,parent,true,out.outside);}
  for(unsigned a=0;a<4;++a)for(unsigned t=0;t<4;++t)if(out.outside[t]!=none){const auto cost=out.outside[t]+uint64_t(a!=t);if(cost<out.attachment[a])out.attachment[a]=cost;}return out;
}
struct objective {uint64_t total{},ua{};};
inline objective full_score(const char* shape,const domain& data){objective out{};uf::parsed_tree tree{};if(!parse_shape(shape,tree))return {none,none};
  for(uint64_t site=0;site<data.sites;++site){const auto root=context(shape,clade(tree,tree.root),data,site);uint64_t best=none,inside=none;uint8_t states{};
    for(unsigned a=0;a<4;++a){if(root.inside[a]<inside){inside=root.inside[a];states=uint8_t(1u<<a);}else if(root.inside[a]==inside)states|=uint8_t(1u<<a);
      if(root.inside[a]!=none){const auto score=root.inside[a]+uint64_t(a!=data.reference[site]);if(score<best)best=score;}}
    out.total+=best;out.ua+=!(states&(1u<<data.reference[site]));}return out;
}
inline uint64_t form_for_clade(const rs_fold& fold,uint64_t bits){for(uint64_t id=0;id<fold.node_count();++id)if(rs_fold_test::members(fold,id)==bits)return id;return none;}
inline bool emit(const uf::parsed_tree& tree,int id,int replace,const char* replacement,char* out,size_t capacity){
  if(id==replace)return snprintf(out,capacity,"%s",replacement)>=0&&strlen(replacement)<capacity;const auto& node=tree.nodes[unsigned(id)];
  if(node.leaf>=0)return snprintf(out,capacity,"%c",'a'+node.leaf)==1&&capacity>1;char left[128]{},right[128]{};
  if(!emit(tree,node.left,replace,replacement,left,sizeof left)||!emit(tree,node.right,replace,replacement,right,sizeof right))return false;const auto size=snprintf(out,capacity,"(%s,%s)",left,right);return size>=0&&size<int(capacity);
}
inline bool splice(const char* carrier,uint64_t cut_clade,const char* candidate,char (&out)[128]){uf::parsed_tree a{},b{};if(!parse_shape(carrier,a)||!parse_shape(candidate,b))return false;
  const int cut=find(a,cut_clade),part=find(b,cut_clade);char replacement[128]{};return cut>=0&&part>=0&&emit(b,part,-1,"",replacement,sizeof replacement)&&emit(a,a.root,cut,replacement,out,sizeof out);}
} // namespace rs_context_test
