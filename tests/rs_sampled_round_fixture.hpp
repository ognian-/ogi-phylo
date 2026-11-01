#pragma once

#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/rs_locus_round.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// A separate18-name/8-site literal fixture. No production SPR, RNG, locus,
// context, partitioned-family or endpoint reduction participates in its model.
namespace rs_sampled_round_test {
using namespace ogi_phylo;
namespace l=larch3;
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20;
constexpr unsigned capacity=64,max_leaves=18,max_sites=8;
constexpr uint64_t increment=0x9e3779b97f4a7c15ULL;
constexpr uint64_t rejection_seed=0x61c8864680b583ebULL;
inline const char* stage="setup";
[[noreturn]] inline void failed(const char* text,int line) {
  fprintf(stderr,"RS sampled round:%d %s stage=%s\n",line,text,stage);abort();
}
#define SAMPLED_CHECK(x) do {if(!(x))::rs_sampled_round_test::failed(#x,__LINE__);} while(false)
struct node {int left{-1},right{-1},parent{-1},leaf{-1};};
struct tree {node nodes[capacity]{};unsigned leaves{},count{};int root{-1};};
struct data {
  uint64_t sites{2};uint8_t reference[max_sites]{},masks[max_leaves][max_sites]{};
  const char* identity{"sampled-independent-original-reference"};
};
inline tree start(unsigned leaves) {
  SAMPLED_CHECK(leaves&&leaves<=max_leaves);tree out{};out.leaves=out.count=leaves;
  for(unsigned i=0;i<leaves;++i)out.nodes[i].leaf=int(i);return out;
}
inline int join(tree& out,int a,int b) {
  SAMPLED_CHECK(out.count<capacity&&a>=0&&b>=0&&unsigned(a)<out.count&&unsigned(b)<out.count);
  const auto id=int(out.count++);out.nodes[unsigned(id)].left=a;out.nodes[unsigned(id)].right=b;
  out.nodes[unsigned(a)].parent=out.nodes[unsigned(b)].parent=id;return id;
}
inline int triple(tree& out,unsigned a) {const auto ab=join(out,int(a),int(a+1));return join(out,ab,int(a+2));}
inline int six(tree& out,unsigned a) {const auto x=triple(out,a),y=triple(out,a+3);return join(out,x,y);}
inline tree three_loci() {
  auto out=start(18);const auto a=six(out,0),b=six(out,6),c=six(out,12);
  const auto ab=join(out,a,b);out.root=join(out,ab,c);return out;
}
inline tree two_loci() {
  auto out=start(14);const auto a=six(out,0),b=triple(out,6);
  auto c=join(out,9,10);for(unsigned i=11;i<14;++i)c=join(out,c,int(i));
  const auto right=join(out,b,c);out.root=join(out,a,right);return out;
}
inline tree singleton() {
  auto out=start(8);auto root=six(out,0);root=join(out,root,6);out.root=join(out,root,7);return out;
}
inline tree comb() {
  auto out=start(18);auto root=join(out,0,1);
  for(unsigned i=2;i<18;++i)root=join(out,root,int(i));out.root=root;return out;
}
inline data strict_data() {
  data out{};for(auto& row:out.masks)for(auto& mask:row)mask=1;
  out.masks[6][0]=out.masks[8][0]=2;out.masks[10][1]=out.masks[11][1]=2;return out;
}
inline data neutral_data() {auto out=strict_data();for(auto& row:out.masks)for(auto& mask:row)mask=15;return out;}
inline data weighted_data() {
  auto out=strict_data();out.sites=5;out.reference[3]=1;out.reference[4]=3;
  for(unsigned leaf=0;leaf<max_leaves;++leaf) {
    out.masks[leaf][2]=out.masks[leaf][0];out.masks[leaf][3]=2;
    out.masks[leaf][4]=uint8_t(leaf%3==0?15:leaf%3==1?3:8);
  }return out;
}
inline unsigned population(uint64_t mask) {unsigned n{};for(;mask;mask&=mask-1)++n;return n;}
inline void leaf_name(unsigned leaf,char (&name)[48]) {
  const auto n=snprintf(name,sizeof name,"sampled-leaf-%02u",leaf);
  SAMPLED_CHECK(n>0&&unsigned(n)<sizeof name);
}
inline bool fixture(graph& out,const load_options& options,error& err,const tree& input,const data& obs) {
  SAMPLED_CHECK(input.leaves<=max_leaves&&input.count==2*input.leaves-1&&obs.sites&&obs.sites<=max_sites);
  uint64_t strings=obs.sites+strlen(obs.identity),alleles{};char names[max_leaves][48]{};uint64_t lengths[max_leaves]{};
  for(unsigned leaf=0;leaf<input.leaves;++leaf) {
    leaf_name(leaf,names[leaf]);lengths[leaf]=strlen(names[leaf]);strings+=lengths[leaf];
    for(uint64_t site=0;site<obs.sites;++site) {
      SAMPLED_CHECK(obs.masks[leaf][site]&&obs.masks[leaf][site]<=15&&obs.reference[site]<4);
      alleles+=population(obs.masks[leaf][site]);
    }
  }
  if(!out.initialize({.nodes=input.count+1,.edges=input.count,.mutations=input.leaves*obs.sites,
      .alleles=alleles,.strings=strings,.samples=input.leaves},options,err))return false;
  for(uint64_t site=0;site<obs.sites;++site)out.strings[site]=uint8_t("ACGT"[obs.reference[site]]);
  out.reference_sequence={0,obs.sites};uint64_t at=obs.sites;
  out.reference_id={at,strlen(obs.identity)};
  for(size_t k=0;k<strlen(obs.identity);++k)out.strings[at+k]=uint8_t(obs.identity[k]);at+=strlen(obs.identity);
  for(unsigned leaf=0;leaf<input.leaves;++leaf) {
    out.samples[leaf]={at,lengths[leaf]};for(uint64_t k=0;k<lengths[leaf];++k)out.strings[at+k]=uint8_t(names[leaf][k]);
    at+=lengths[leaf];auto& current=out.nodes[leaf+1];current.samples_begin=leaf;current.sample_count=1;
    current.compat_sample_present=true;current.compat_sample=out.samples[leaf];
  }
  uint64_t edge_count{},mutations{},allele{};
  const auto edge=[&](uint64_t parent,int child,uint64_t slot) {
    auto& edge=out.edges[edge_count];edge={.source_id=int64_t(9000+29*edge_count),.parent=parent,
      .child=uint64_t(child)+1,.clade=slot,.mutation_begin=mutations,.weight=3};++edge_count;
    const auto leaf=input.nodes[unsigned(child)].leaf;if(leaf<0)return;
    for(uint64_t site=0;site<obs.sites;++site) {
      const auto mask=obs.masks[unsigned(leaf)][site];
      out.mutations[mutations++]={.position=int32_t(site+1),.parent=int32_t(obs.reference[site]),
        .reference=int32_t(obs.reference[site]),.has_reference=true,.alleles_begin=allele,.allele_count=population(mask)};
      for(unsigned state=0;state<4;++state)if(mask&(1u<<state))out.alleles[allele++]=int32_t(state);++edge.mutation_count;
    }
  };
  edge(0,input.root,0);for(unsigned id=0;id<input.count;++id)if(input.nodes[id].leaf<0) {
    edge(id+1,input.nodes[id].left,0);edge(id+1,input.nodes[id].right,1);
  }
  return edge_count==input.count&&mutations==input.leaves*obs.sites&&allele==alleles&&at==strings&&finalize_graph(out,options,err);
}
inline void write_fixture(const char* path,const tree& input,const data& obs) {
  memory_budget memory{16*mib};{graph raw{};error err{};
    SAMPLED_CHECK(fixture(raw,{.memory=&memory},err,input,obs)&&save_native(raw,path,memory,err));
  }SAMPLED_CHECK(!memory.current());
}
inline l::workspace_options options(storage_backend backend=storage_backend::chain) {
  l::workspace_options out{};out.storage=backend;out.workers=1;out.max_nodes=1024;out.max_edges=4096;
  out.aggregate_bytes=768*mib;out.controller_bytes=64*mib;out.seed_bytes=8*mib;out.working_bytes=8*mib;
  out.score_bytes=16*mib;out.merge_bytes=32*mib;out.output_bytes=32*mib;
  out.max_node_site_work=1000000000;out.tile_sites=2;return out;
}
inline byte_view text(const char* value) {return {reinterpret_cast<const uint8_t*>(value),strlen(value)};}
inline l::rs_fold_handle load(l::workspace& workspace,const char* name,const char* path) {
  error err{};l::object_handle raw{};l::rs_fold_handle fold{};l::resident_rs_fold_report report{};
  SAMPLED_CHECK(workspace.load("raw",path,raw,err)&&workspace.create_rs_fold(name,raw,
    rs_normalization::input_order_left_comb,{},fold,report,err)&&workspace.drop_graph(raw,err));return fold;
}
inline l::workspace_snapshot snapshot(l::workspace& workspace) {
  l::workspace_snapshot out{};error err{};SAMPLED_CHECK(workspace.list_objects(out,err));return out;
}
inline void empty(l::workspace& workspace) {
  const auto state=snapshot(workspace);SAMPLED_CHECK(!workspace.object_count()&&!state.fold_count&&
    !state.graph_count&&!state.has_part_bank&&!state.private_owned_bytes&&!state.private_reserved_bytes);
}
struct literal {
  unsigned count{},leaves{};uint64_t root{none};
  uint64_t parent[capacity]{},left[capacity]{},right[capacity]{},leaf[capacity]{};
  literal() {for(unsigned i=0;i<capacity;++i)parent[i]=left[i]=right[i]=leaf[i]=none;}
};
inline literal read(const rs_fold& fold) {
  literal out{};out.count=unsigned(fold.node_count());out.leaves=unsigned(fold.observations().leaf_count());out.root=fold.root();
  SAMPLED_CHECK(out.count<capacity&&out.leaves<=max_leaves&&out.count==2*out.leaves-1&&out.root<out.count);
  for(unsigned id=0;id<out.count;++id) {
    const auto* node=fold.node(id);SAMPLED_CHECK(node);out.leaf[id]=node->logical_leaf;
    if(node->logical_leaf!=none) {SAMPLED_CHECK(node->logical_leaf<out.leaves&&!node->partition_count);continue;}
    SAMPLED_CHECK(node->partition_count==1);const auto* part=fold.partition(node->partitions_begin);
    SAMPLED_CHECK(part&&part->slot_count==2);uint64_t* children[]{&out.left[id],&out.right[id]};
    for(unsigned side=0;side<2;++side) {
      const auto* slot=fold.slot(part->slots_begin+side);SAMPLED_CHECK(slot&&slot->alternative_count==1);
      *children[side]=fold.alternative(slot->alternatives_begin);SAMPLED_CHECK(*children[side]<out.count);
      SAMPLED_CHECK(out.parent[*children[side]]==none);out.parent[*children[side]]=id;
    }
  }SAMPLED_CHECK(out.parent[out.root]==none);return out;
}
inline uint64_t members(const literal& tree,uint64_t id) {
  SAMPLED_CHECK(id<tree.count);return tree.leaf[id]!=none?uint64_t{1}<<tree.leaf[id]:
    members(tree,tree.left[id])|members(tree,tree.right[id]);
}
inline uint64_t find(const literal& tree,uint64_t mask) {
  uint64_t result=none;for(unsigned id=0;id<tree.count;++id)if(members(tree,id)==mask) {
    SAMPLED_CHECK(result==none);result=id;
  }SAMPLED_CHECK(result!=none);return result;
}
struct loci {uint64_t ids[capacity]{};unsigned count{};};
inline loci eligible(const literal& tree,uint64_t min,uint64_t max) {
  loci out{};SAMPLED_CHECK(min&&min<=max);
  for(unsigned id=0;id<tree.count;++id) {
    if(id==tree.root||tree.leaf[id]!=none)continue;
    const auto size=population(members(tree,id));
    if(size>=min&&size<=max&&population(members(tree,tree.left[id]))>=3&&population(members(tree,tree.right[id]))>=3)
      out.ids[out.count++]=id;
  }return out;
}
inline bool within(const literal& tree,uint64_t id,uint64_t root) {
  for(unsigned steps=0;id!=none&&steps<=tree.count;++steps) {if(id==root)return true;id=tree.parent[id];}return false;
}
struct pair {uint64_t cut{},target{};};
struct pairs {pair values[capacity*capacity]{};unsigned count{};};
inline pairs legal(const literal& tree,uint64_t root) {
  pairs out{};
  for(uint64_t cut=0;cut<tree.count;++cut) {
    if(cut==root||!within(tree,cut,root))continue;
    const auto parent=tree.parent[cut];SAMPLED_CHECK(parent!=none);
    const auto sibling=tree.left[parent]==cut?tree.right[parent]:tree.left[parent];
    for(uint64_t target=0;target<tree.count;++target) {
      if(!within(tree,target,root)||within(tree,target,cut)||target==parent||target==sibling)continue;
      SAMPLED_CHECK(out.count<capacity*capacity);out.values[out.count++]={cut,target};
    }
  }return out;
}
inline literal move(literal out,pair chosen) {
  const auto cut=chosen.cut,target=chosen.target,parent=out.parent[cut];
  SAMPLED_CHECK(parent!=none&&parent!=out.root&&target!=parent&&!within(out,target,cut));
  const auto sibling=out.left[parent]==cut?out.right[parent]:out.left[parent],grand=out.parent[parent];
  SAMPLED_CHECK(grand!=none&&target!=sibling);
  if(out.left[grand]==parent)out.left[grand]=sibling;else {SAMPLED_CHECK(out.right[grand]==parent);out.right[grand]=sibling;}
  out.parent[sibling]=grand;const auto above=out.parent[target];SAMPLED_CHECK(above!=none);
  if(out.left[above]==target)out.left[above]=parent;else {SAMPLED_CHECK(out.right[above]==target);out.right[above]=parent;}
  out.parent[parent]=above;out.left[parent]=target;out.right[parent]=cut;out.parent[target]=out.parent[cut]=parent;return out;
}
inline bool equal(const literal& a,uint64_t x,const literal& b,uint64_t y) {
  if(a.leaf[x]!=none||b.leaf[y]!=none)return a.leaf[x]==b.leaf[y];
  return equal(a,a.left[x],b,b.left[y])&&equal(a,a.right[x],b,b.right[y]);
}
inline bool outside(const literal& a,uint64_t x,const literal& b,uint64_t y,uint64_t anchor) {
  const auto am=members(a,x),bm=members(b,y);if(am==anchor||bm==anchor)return am==bm;
  if(a.leaf[x]!=none||b.leaf[y]!=none)return a.leaf[x]==b.leaf[y];
  return outside(a,a.left[x],b,b.left[y],anchor)&&outside(a,a.right[x],b,b.right[y],anchor);
}
struct endpoint {uint64_t value[4]{};};
inline endpoint assignments(const literal& tree,uint64_t id,const data& obs,uint64_t site) {
  endpoint out{};
  if(tree.leaf[id]!=none) {
    for(unsigned state=0;state<4;++state)out.value[state]=(obs.masks[tree.leaf[id]][site]&(1u<<state))?0:1000000;
    return out;
  }
  // Recurse by actual topology: graft IDs need not be bottom-up after a move.
  const auto left=assignments(tree,tree.left[id],obs,site),right=assignments(tree,tree.right[id],obs,site);
  for(unsigned state=0;state<4;++state) {
    uint64_t a=none,b=none;
    for(unsigned child=0;child<4;++child) {
      const auto x=left.value[child]+uint64_t(state!=child),y=right.value[child]+uint64_t(state!=child);
      if(x<a)a=x;if(y<b)b=y;
    }out.value[state]=a+b;
  }return out;
}
struct objective {uint64_t total{},ua{},site_total[max_sites]{},site_ua[max_sites]{};};
inline objective score(const literal& tree,const data& obs) {
  objective out{};for(uint64_t site=0;site<obs.sites;++site) {
    const auto endpoint=assignments(tree,tree.root,obs,site);uint64_t best=none;
    for(const auto value:endpoint.value)if(value<best)best=value;
    const auto ua=uint64_t(endpoint.value[obs.reference[site]]!=best);
    out.site_total[site]=best+ua;out.site_ua[site]=ua;out.total+=best+ua;out.ua+=ua;
  }return out;
}
inline uint64_t raw(uint64_t& state) {
  state+=increment;auto value=state;value=(value^(value>>30))*0xbf58476d1ce4e5b9ULL;
  value=(value^(value>>27))*0x94d049bb133111ebULL;return value^(value>>31);
}
inline uint64_t sample(uint64_t& state,uint64_t bound,uint64_t& draws) {
  SAMPLED_CHECK(bound);if(bound==1)return 0;const auto threshold=(uint64_t{0}-bound)%bound;
  for(;;){const auto value=raw(state);++draws;if(value>=threshold)return value%bound;}
}
struct prediction {
  uint64_t ordinal{},cut{},selection_state{},selection_draws{},final_state{},draws{};
  uint64_t proposal_ordinals[2]{},proposal_initial[2]{},proposal_final[2]{},proposal_draws[2]{};
  pair chosen[2]{};literal donors[2]{},combined{};objective baseline{},single[2]{},joint{};
};
inline prediction predict(const literal& source,const data& obs,uint64_t seed,uint64_t min,uint64_t max) {
  prediction out{};const auto loci=eligible(source,min,max);SAMPLED_CHECK(loci.count);
  out.selection_state=seed;out.ordinal=sample(out.selection_state,loci.count,out.selection_draws);out.cut=loci.ids[out.ordinal];
  out.final_state=out.selection_state;out.baseline=score(source,obs);out.combined=source;
  const uint64_t roots[]{source.left[out.cut],source.right[out.cut]};
  for(unsigned side=0;side<2;++side) {
    const auto domain=legal(source,roots[side]);SAMPLED_CHECK(domain.count);
    out.proposal_initial[side]=out.final_state;
    out.proposal_ordinals[side]=sample(out.final_state,domain.count,out.proposal_draws[side]);out.draws+=out.proposal_draws[side];
    out.proposal_final[side]=out.final_state;out.chosen[side]=domain.values[out.proposal_ordinals[side]];
    out.donors[side]=move(source,out.chosen[side]);out.single[side]=score(out.donors[side],obs);
    out.combined=move(out.combined,out.chosen[side]);
  }out.joint=score(out.combined,obs);return out;
}
inline void observations(const rs_fold& fold,const data& obs,unsigned leaves) {
  error err{};SAMPLED_CHECK(fold.observations().leaf_count()==leaves&&fold.observations().site_count()==obs.sites);
  const auto identity=fold.observations().reference_identity();
  SAMPLED_CHECK(identity.size==strlen(obs.identity)&&!memcmp(identity.data,obs.identity,identity.size));
  for(unsigned leaf=0;leaf<leaves;++leaf) {
    char expected[48]{};leaf_name(leaf,expected);const auto name=fold.name(leaf);
    SAMPLED_CHECK(name.size==strlen(expected)&&!memcmp(name.data,expected,name.size));
    for(uint64_t site=0;site<obs.sites;++site) {uint8_t mask{};
      SAMPLED_CHECK(fold.mask(leaf,site+1,mask,err)&&mask==obs.masks[leaf][site]);
    }
  }
  uint64_t classes{};
  for(uint64_t site=0;site<obs.sites;++site) {
    uint64_t first=site,weight{};
    for(uint64_t other=0;other<obs.sites;++other) {
      bool same=obs.reference[site]==obs.reference[other];
      for(unsigned leaf=0;leaf<leaves;++leaf)if(obs.masks[leaf][site]!=obs.masks[leaf][other])same=false;
      if(same){if(other<first)first=other;++weight;}
    }
    const auto class_id=fold.observations().site_class(site+1);
    const auto* info=fold.observations().class_info(class_id);
    SAMPLED_CHECK(info&&info->reference==obs.reference[site]&&info->representative_site==first+1&&info->weight==weight);
    if(first==site){SAMPLED_CHECK(class_id==classes);++classes;}
    else SAMPLED_CHECK(class_id==fold.observations().site_class(first+1));
  }SAMPLED_CHECK(classes==fold.observations().class_count());
}
} // namespace rs_sampled_round_test
