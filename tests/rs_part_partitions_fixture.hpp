#pragma once
#include "rs_part_family_fixture.hpp"

// Literal eight-leaf trees and complete original observations.  The oracle
// enumerates states of the seven actual internal vertices; it does not read
// an rs_fold score, response row, context row, or family implementation.
namespace rs_part_partitions_test {
using namespace ogi_phylo;
using tree=rs_part_family_test::tree;
using data=rs_part_family_test::data;
using objective=rs_part_family_test::objective;
constexpr uint64_t none=__UINT64_MAX__;
[[noreturn]] inline void failed(const char* text,int line){fprintf(stderr,"part-partitions fixture:%d %s\n",line,text);abort();}
#define PARTITIONS_CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
inline tree display(unsigned partition=0,unsigned left=0,unsigned right=0,bool donor=false,bool reversed=false){
  PARTITIONS_CHECK(partition<2&&left<2&&right<2&&(!partition?(!left&&!right):true));
  tree out{};for(unsigned leaf=0;leaf<8;++leaf)out.nodes[leaf].leaf=int(leaf);
  const auto join=[&](int a,int b){return rs_part_family_test::join(out,a,b);};
  int a{},b{};
  if(!partition){a=join(join(0,1),2);b=join(join(3,4),5);}
  else {a=left?join(join(0,1),3):join(join(0,3),1);b=right?join(join(2,4),5):join(join(2,5),4);}
  out.anchor=join(reversed?b:a,reversed?a:b);
  if(donor)out.root=join(out.anchor,join(6,7));
  else out.root=join(join(out.anchor,6),7);
  PARTITIONS_CHECK(out.count==15&&out.anchor==12&&out.root==14);return out;
}
inline data observations(bool early_order=false){
  auto out=rs_part_family_test::observations();
  if(early_order){const auto r=out.reference[6];out.reference[6]=out.reference[7];out.reference[7]=r;
    for(unsigned leaf=0;leaf<8;++leaf){const auto m=out.masks[leaf][6];out.masks[leaf][6]=out.masks[leaf][7];out.masks[leaf][7]=m;}}
  return out;
}
// Every display has TOTAL3. Identity has UA1; the next three displays have
// UA0 and the last has UA1, so a TOTAL-only stable tie must retain identity.
inline data ua_tie(){data out{};out.sites=1;const uint8_t masks[]{1,1,1,2,1,2,2,3};for(unsigned leaf=0;leaf<8;++leaf)out.masks[leaf][0]=masks[leaf];return out;}
inline uint64_t members(const tree& t,int id){const auto& n=t.nodes[unsigned(id)];return n.leaf>=0?uint64_t{1}<<unsigned(n.leaf):rs_part_partitions_test::members(t,n.left)|rs_part_partitions_test::members(t,n.right);}
inline bool fixture(graph& out,const load_options& options,error& err,const tree& t,const data& d,bool wire=false){return rs_part_family_test::fixture(out,options,err,t,d,wire);}
struct class_table {unsigned count{},representative[8]{},weight[8]{},site_class[8]{};};
inline class_table weighted_classes(const data& d){class_table out{};for(unsigned site=0;site<d.sites;++site){unsigned c{};for(;c<out.count;++c){const auto prior=out.representative[c];bool equal=d.reference[site]==d.reference[prior];for(unsigned leaf=0;leaf<8;++leaf)equal=equal&&d.masks[leaf][site]==d.masks[leaf][prior];if(equal)break;}if(c==out.count)out.representative[out.count++]=site;out.site_class[site]=c;++out.weight[c];}return out;}
inline unsigned classes(const data& d){return weighted_classes(d).count;}
inline objective exhaustive(const tree& t,const data& d){objective out{};PARTITIONS_CHECK(t.count==15&&d.sites&&d.sites<=8);
  for(unsigned site=0;site<d.sites;++site){uint64_t best=none;uint8_t root_states{};
    for(uint64_t assignment=0;assignment<(uint64_t{1}<<14);++assignment){uint8_t state[16]{};for(unsigned id=8;id<15;++id)state[id]=uint8_t((assignment>>(2*(id-8)))&3);uint64_t changes{};
      for(unsigned id=0;id<15;++id){const auto& n=t.nodes[id];if(n.leaf>=0)changes+=!(d.masks[unsigned(n.leaf)][site]&(1u<<state[unsigned(n.parent)]));else if(n.parent>=0)changes+=state[id]!=state[unsigned(n.parent)];}
      const auto root=state[unsigned(t.root)];if(changes<best){best=changes;root_states=uint8_t(1u<<root);}else if(changes==best)root_states|=uint8_t(1u<<root);
    }
    const auto ua=uint64_t(!(root_states&(1u<<d.reference[site])));out.site_total[site]=best+ua;out.site_ua[site]=ua;out.total+=best+ua;out.ua+=ua;
  }return out;
}
inline void internal_vertices(const tree& t,int id,unsigned (&ids)[7],unsigned& count){const auto& n=t.nodes[unsigned(id)];if(n.leaf<0){PARTITIONS_CHECK(count<7);ids[count++]=unsigned(id);internal_vertices(t,n.left,ids,count);internal_vertices(t,n.right,ids,count);}}
struct response {uint64_t raw[4]{none,none,none,none},attached[4]{none,none,none,none};};
// Exhaust all states inside a literal child, then charge exactly one edge
// to each possible attachment state.  No reference closure occurs here.
inline response profile(const tree& t,int root,const data& d,unsigned site){response out{};unsigned ids[7]{},count{};internal_vertices(t,root,ids,count);const auto domain=rs_part_partitions_test::members(t,root);
  if(!count){for(unsigned a=0;a<4;++a)out.raw[a]=(d.masks[unsigned(t.nodes[unsigned(root)].leaf)][site]&(1u<<a))?0:none;}
  else for(uint64_t assignment=0;assignment<(uint64_t{1}<<(2*count));++assignment){uint8_t state[16]{};for(unsigned k=0;k<count;++k)state[ids[k]]=uint8_t((assignment>>(2*k))&3);uint64_t changes{};
    for(unsigned leaf=0;leaf<8;++leaf)if(domain&(uint64_t{1}<<unsigned(t.nodes[leaf].leaf)))changes+=!(d.masks[unsigned(t.nodes[leaf].leaf)][site]&(1u<<state[unsigned(t.nodes[leaf].parent)]));
    for(unsigned k=0;k<count;++k)if(ids[k]!=unsigned(root))changes+=state[ids[k]]!=state[unsigned(t.nodes[ids[k]].parent)];
    auto& best=out.raw[state[unsigned(root)]];if(changes<best)best=changes;
  }
  for(unsigned parent=0;parent<4;++parent)for(unsigned child=0;child<4;++child)if(out.raw[child]!=none){const auto value=out.raw[child]+uint64_t(parent!=child);if(value<out.attached[parent])out.attached[parent]=value;}
  return out;
}
// Enumerate only the two frozen outside vertices of ((anchor,G),H),
// including the one reference edge at the whole root.
inline void frozen_context(const data& d,unsigned site,uint64_t (&outside)[4]){for(auto& value:outside)value=none;for(unsigned anchor=0;anchor<4;++anchor)for(unsigned x=0;x<4;++x)for(unsigned root=0;root<4;++root){const auto value=uint64_t(anchor!=x)+uint64_t(!(d.masks[6][site]&(1u<<x)))+uint64_t(x!=root)+uint64_t(!(d.masks[7][site]&(1u<<root)))+uint64_t(root!=d.reference[site]);if(value<outside[anchor])outside[anchor]=value;}}
struct prefix_bounds {uint64_t total[2]{},class_total[2][8]{},relaxed{};class_table classes{};};
inline prefix_bounds bounds(const data& d){prefix_bounds out{};out.classes=weighted_classes(d);for(unsigned c=0;c<out.classes.count;++c){const auto site=out.classes.representative[c];uint64_t right_min[4]{none,none,none,none},outside[4]{};frozen_context(d,site,outside);
    for(unsigned right=0;right<2;++right){const auto t=display(1,0,right);const auto row=profile(t,t.nodes[unsigned(t.anchor)].right,d,site);for(unsigned a=0;a<4;++a)if(row.attached[a]<right_min[a])right_min[a]=row.attached[a];}
    auto relaxed=none;for(unsigned left=0;left<2;++left){const auto t=display(1,left,0);const auto row=profile(t,t.nodes[unsigned(t.anchor)].left,d,site);auto best=none;for(unsigned a=0;a<4;++a){const auto value=row.attached[a]+right_min[a]+outside[a];if(value<best)best=value;}out.class_total[left][c]=best*out.classes.weight[c];out.total[left]+=out.class_total[left][c];if(best<relaxed)relaxed=best;}
    out.relaxed+=relaxed*out.classes.weight[c];
  }return out;
}
#undef PARTITIONS_CHECK
} // namespace rs_part_partitions_test
