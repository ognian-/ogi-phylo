#pragma once

#include "rs_part_family_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Independent literal trees, legal moves and endpoint-state assignments.
// This helper includes no production SPR, context, envelope or RNG reduction.
namespace rs_locus_round_test {
using namespace ogi_phylo;
namespace f=rs_part_family_test;
namespace l=larch3;
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20;
inline const char* stage="setup";
[[noreturn]] inline void failed(const char* text,int line) {
  fprintf(stderr,"RS locus round:%d %s stage=%s\n",line,text,stage);abort();
}
#define ROUND_CHECK(x) do {if(!(x))::rs_locus_round_test::failed(#x,__LINE__);} while(false)

inline f::data strict_data() {
  f::data data{};data.sites=2;data.identity="round-independent-two-site-reference";
  const uint8_t columns[2][8]{{2,1,2,1,1,1,1,1},{1,1,1,2,1,2,1,1}};
  for(unsigned c=0;c<2;++c)for(unsigned leaf=0;leaf<8;++leaf)data.masks[leaf][c]=columns[c][leaf];
  return data;
}
inline f::data neutral_data() {
  auto data=strict_data();for(auto& row:data.masks)row[0]=row[1]=15;return data;
}
inline f::tree empty_pair_domain() {
  f::tree tree{};for(unsigned leaf=0;leaf<8;++leaf)tree.nodes[leaf].leaf=int(leaf);
  const auto left=f::join(tree,0,1),right=f::join(tree,2,3);
  tree.anchor=f::join(tree,left,right);auto root=tree.anchor;
  for(unsigned leaf=4;leaf<8;++leaf)root=f::join(tree,root,int(leaf));
  tree.root=root;ROUND_CHECK(tree.count==15);return tree;
}
inline f::tree fallback_domain() {
  f::tree tree{};for(unsigned leaf=0;leaf<8;++leaf)tree.nodes[leaf].leaf=int(leaf);
  const auto left=f::join(tree,0,1),pair=f::join(tree,2,3),right=f::join(tree,pair,4);
  tree.anchor=f::join(tree,left,right);auto root=tree.anchor;
  for(unsigned leaf=5;leaf<8;++leaf)root=f::join(tree,root,int(leaf));
  tree.root=root;ROUND_CHECK(tree.count==15);return tree;
}
inline void write_fixture(const char* path,const f::tree& tree,const f::data& data) {
  memory_budget raw{16*mib};{
    graph input{};error err{};
    ROUND_CHECK(f::fixture(input,{.memory=&raw},err,tree,data)&&save_native(input,path,raw,err));
  }ROUND_CHECK(!raw.current());
}
inline l::workspace_options options(storage_backend backend=storage_backend::chain) {
  l::workspace_options out{};out.storage=backend;out.workers=1;
  out.max_nodes=1024;out.max_edges=4096;out.aggregate_bytes=512*mib;
  out.controller_bytes=64*mib;out.seed_bytes=8*mib;out.working_bytes=8*mib;
  out.score_bytes=8*mib;out.merge_bytes=32*mib;out.output_bytes=32*mib;
  out.max_node_site_work=1000000000;out.tile_sites=2;return out;
}
inline byte_view text(const char* value) {
  return {reinterpret_cast<const uint8_t*>(value),strlen(value)};
}
inline l::rs_fold_handle load(l::workspace& workspace,const char* name,const char* path) {
  error err{};l::object_handle raw{};l::rs_fold_handle result{};l::resident_rs_fold_report report{};
  ROUND_CHECK(workspace.load("raw",path,raw,err)&&
    workspace.create_rs_fold(name,raw,rs_normalization::input_order_left_comb,{},result,report,err)&&
    workspace.drop_graph(raw,err));return result;
}
inline l::rs_part_bank_handle begin(l::workspace& workspace,l::rs_fold_handle carrier,
    uint64_t leaves=6,rs_part_family_limits limits={}) {
  l::rs_part_bank_handle bank{};l::resident_rs_part_bank_report report{};error err{};
  ROUND_CHECK(workspace.begin_rs_part_bank("bank",carrier,
    {text("family-complete-original-leaf-a"),leaves},limits,bank,report,err));
  ROUND_CHECK(report.completed&&report.published&&report.after.version==1&&
    report.after.family.derivations==1&&report.after.family.seed_verified);return bank;
}
inline l::workspace_snapshot snapshot(l::workspace& workspace) {
  l::workspace_snapshot result{};error err{};ROUND_CHECK(workspace.list_objects(result,err));return result;
}
inline l::rs_part_bank_stats inspect(l::workspace& workspace,l::rs_part_bank_handle bank) {
  l::rs_part_bank_stats result{};error err{};ROUND_CHECK(workspace.inspect_rs_part_bank(bank,result,err));return result;
}
inline void stable(const l::rs_part_bank_stats& before,const l::rs_part_bank_stats& after) {
  ROUND_CHECK(after.handle.owner==before.handle.owner&&after.handle.generation==before.handle.generation&&
    after.version==before.version&&after.anchor_cut==before.anchor_cut&&after.donor_count==before.donor_count&&
    after.family.partition_count==before.family.partition_count&&after.family.derivations==before.family.derivations&&
    after.family.slot_options[0]==before.family.slot_options[0]&&after.family.slot_options[1]==before.family.slot_options[1]&&
    after.family.seed_verified==before.family.seed_verified&&after.family.seed_score==before.family.seed_score&&
    after.family.seed_ua_score==before.family.seed_ua_score&&after.owned_bytes==before.owned_bytes&&
    after.reserved_bytes==before.reserved_bytes&&after.controller.current_bytes==before.controller.current_bytes);
}
inline void empty(l::workspace& workspace) {
  const auto state=snapshot(workspace);ROUND_CHECK(!workspace.object_count()&&!state.fold_count&&
    !state.graph_count&&!state.has_part_bank&&!state.private_owned_bytes&&!state.private_reserved_bytes);
}

struct literal {
  unsigned count{};uint64_t root{none};
  uint64_t parent[16]{},left[16]{},right[16]{},leaf[16]{};
  literal() {for(unsigned i=0;i<16;++i)parent[i]=left[i]=right[i]=leaf[i]=none;}
};
inline literal read(const rs_fold& fold) {
  literal tree{};tree.count=unsigned(fold.node_count());tree.root=fold.root();
  ROUND_CHECK(tree.count==15&&tree.root<tree.count);
  for(unsigned id=0;id<tree.count;++id) {
    const auto* node=fold.node(id);ROUND_CHECK(node);tree.leaf[id]=node->logical_leaf;
    if(node->logical_leaf!=none) {ROUND_CHECK(node->logical_leaf<8&&!node->partition_count);continue;}
    ROUND_CHECK(node->partition_count==1);const auto* part=fold.partition(node->partitions_begin);
    ROUND_CHECK(part&&part->slot_count==2);
    uint64_t* children[]{&tree.left[id],&tree.right[id]};
    for(unsigned side=0;side<2;++side) {
      const auto* slot=fold.slot(part->slots_begin+side);ROUND_CHECK(slot&&slot->alternative_count==1);
      *children[side]=fold.alternative(slot->alternatives_begin);ROUND_CHECK(*children[side]<tree.count);
      ROUND_CHECK(tree.parent[*children[side]]==none);tree.parent[*children[side]]=id;
    }
  }ROUND_CHECK(tree.parent[tree.root]==none);return tree;
}
inline uint64_t members(const literal& tree,uint64_t node) {
  ROUND_CHECK(node<tree.count);
  return tree.leaf[node]!=none?uint64_t{1}<<tree.leaf[node]:
    members(tree,tree.left[node])|members(tree,tree.right[node]);
}
inline uint64_t find(const literal& tree,uint64_t mask) {
  uint64_t found=none;for(unsigned id=0;id<tree.count;++id)if(members(tree,id)==mask) {
    ROUND_CHECK(found==none);found=id;
  }ROUND_CHECK(found!=none);return found;
}
inline bool within(const literal& tree,uint64_t node,uint64_t root) {
  for(unsigned steps=0;node!=none&&steps<=tree.count;++steps) {
    if(node==root)return true;node=tree.parent[node];
  }return false;
}
struct pair {uint64_t cut{},target{};};
struct domain {pair pairs[256]{};unsigned count{};};
inline domain legal(const literal& tree,uint64_t slot_root) {
  domain result{};
  // Delete the cut subtree and its parent. Every remaining node still inside
  // the original slot supplies one incoming edge, including the slot stem.
  // The sibling's incoming edge is precisely the excluded identity bridge.
  for(uint64_t cut=0;cut<tree.count;++cut) {
    if(cut==slot_root||!within(tree,cut,slot_root))continue;
    const auto parent=tree.parent[cut];ROUND_CHECK(parent!=none);
    const auto sibling=tree.left[parent]==cut?tree.right[parent]:tree.left[parent];
    for(uint64_t target=0;target<tree.count;++target) {
      if(!within(tree,target,slot_root)||within(tree,target,cut)||target==parent||target==sibling)continue;
      ROUND_CHECK(result.count<256);result.pairs[result.count++]={cut,target};
    }
  }return result;
}
inline literal move(literal tree,pair selected) {
  const auto cut=selected.cut,target=selected.target,parent=tree.parent[cut];
  ROUND_CHECK(parent!=none&&parent!=tree.root&&target!=parent&&!within(tree,target,cut));
  const auto sibling=tree.left[parent]==cut?tree.right[parent]:tree.left[parent];
  const auto grand=tree.parent[parent];ROUND_CHECK(grand!=none&&target!=sibling);
  if(tree.left[grand]==parent)tree.left[grand]=sibling;else {ROUND_CHECK(tree.right[grand]==parent);tree.right[grand]=sibling;}
  tree.parent[sibling]=grand;
  const auto above=tree.parent[target];ROUND_CHECK(above!=none);
  if(tree.left[above]==target)tree.left[above]=parent;else {ROUND_CHECK(tree.right[above]==target);tree.right[above]=parent;}
  tree.parent[parent]=above;tree.left[parent]=target;tree.right[parent]=cut;
  tree.parent[target]=tree.parent[cut]=parent;return tree;
}
inline bool equal(const literal& a,uint64_t x,const literal& b,uint64_t y) {
  if(a.leaf[x]!=none||b.leaf[y]!=none)return a.leaf[x]==b.leaf[y];
  return equal(a,a.left[x],b,b.left[y])&&equal(a,a.right[x],b,b.right[y]);
}
inline bool same_unordered(const literal& a,uint64_t x,const literal& b,uint64_t y) {
  if(a.leaf[x]!=none||b.leaf[y]!=none)return a.leaf[x]==b.leaf[y];
  return (same_unordered(a,a.left[x],b,b.left[y])&&same_unordered(a,a.right[x],b,b.right[y]))||
    (same_unordered(a,a.left[x],b,b.right[y])&&same_unordered(a,a.right[x],b,b.left[y]));
}
inline f::objective exhaustive(const literal& tree,const f::data& data) {
  f::objective result{};unsigned internal[8]{},count{};
  for(unsigned id=0;id<tree.count;++id)if(tree.leaf[id]==none)internal[count++]=id;
  ROUND_CHECK(count==7);
  // All4^7 INTERNAL assignments, independently minimizing ambiguous terminals.
  for(uint64_t site=0;site<data.sites;++site) {
    uint64_t best=none;uint8_t roots{};
    for(uint64_t code=0;code<(uint64_t{1}<<(2*count));++code) {
      uint8_t states[16]{};for(unsigned i=0;i<count;++i)states[internal[i]]=uint8_t((code>>(2*i))&3);
      uint64_t cost{};
      for(unsigned id=0;id<tree.count;++id)if(tree.parent[id]!=none) {
        if(tree.leaf[id]!=none)cost+=!(data.masks[tree.leaf[id]][site]&(1u<<states[tree.parent[id]]));
        else cost+=states[id]!=states[tree.parent[id]];
      }
      const auto root=states[tree.root];
      if(cost<best) {best=cost;roots=uint8_t(1u<<root);}else if(cost==best)roots|=uint8_t(1u<<root);
    }
    const auto ua=uint64_t(!(roots&(1u<<data.reference[site])));
    result.site_total[site]=best+ua;result.site_ua[site]=ua;result.total+=best+ua;result.ua+=ua;
  }return result;
}
inline uint64_t random(uint64_t& state) {
  state+=0x9e3779b97f4a7c15ULL;auto value=state;
  value=(value^(value>>30))*0xbf58476d1ce4e5b9ULL;
  value=(value^(value>>27))*0x94d049bb133111ebULL;return value^(value>>31);
}
inline uint64_t sample(uint64_t& state,uint64_t bound,uint64_t& draws) {
  ROUND_CHECK(bound);if(bound==1)return 0;const auto threshold=(uint64_t{0}-bound)%bound;
  for(;;) {const auto value=random(state);++draws;if(value>=threshold)return value%bound;}
}
inline bool cherry(const literal& tree,unsigned a,unsigned b) {
  uint64_t x=none,y=none;for(unsigned id=0;id<tree.count;++id) {
    if(tree.leaf[id]==a)x=id;if(tree.leaf[id]==b)y=id;
  }ROUND_CHECK(x!=none&&y!=none);return tree.parent[x]==tree.parent[y];
}
struct prediction {uint64_t seed{},final_state{},draws{},ordinals[2]{};pair selected[2]{};literal donors[2]{};};
inline prediction strict_prediction(const literal& tree,uint64_t anchor) {
  const auto left=legal(tree,tree.left[anchor]),right=legal(tree,tree.right[anchor]);
  ROUND_CHECK(left.count==6&&right.count==6);
  // Choose the test seed wholly in the independent model BEFORE invoking any
  // production proposal. Both desired single-slot cherries must be generated.
  for(uint64_t seed=0;seed<4096;++seed) {
    prediction result{};result.seed=seed;result.final_state=seed;
    result.ordinals[0]=sample(result.final_state,left.count,result.draws);
    result.ordinals[1]=sample(result.final_state,right.count,result.draws);
    result.selected[0]=left.pairs[result.ordinals[0]];result.selected[1]=right.pairs[result.ordinals[1]];
    result.donors[0]=move(tree,result.selected[0]);result.donors[1]=move(tree,result.selected[1]);
    if(cherry(result.donors[0],0,2)&&cherry(result.donors[1],3,5))return result;
  }ROUND_CHECK(false);return prediction{};
}
inline void observations(const rs_fold& fold,const f::data& data) {
  error err{};ROUND_CHECK(fold.node_count()==15&&fold.observations().leaf_count()==8&&
    fold.observations().site_count()==data.sites);
  const auto reference=fold.observations().reference_identity();
  ROUND_CHECK(reference.size==strlen(data.identity)&&!memcmp(reference.data,data.identity,reference.size));
  for(unsigned leaf=0;leaf<8;++leaf) {
    char name[64]{};const auto length=snprintf(name,sizeof name,"family-complete-original-leaf-%c",'a'+int(leaf));
    const auto actual=fold.name(leaf);ROUND_CHECK(length>0&&actual.size==unsigned(length)&&!memcmp(actual.data,name,size_t(length)));
    for(uint64_t site=0;site<data.sites;++site) {uint8_t mask{};
      ROUND_CHECK(fold.mask(leaf,site+1,mask,err)&&mask==data.masks[leaf][site]);
    }
  }
}
} // namespace rs_locus_round_test
