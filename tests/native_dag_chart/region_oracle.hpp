#pragma once
#include "fixture_graph.hpp"
#include <ogi_phylo/radius_spr_optimizer.hpp>

// Independent tree/regraft model. Whole scores enumerate every four-state
// internal assignment; no optimizer/index/Fitch reductions are reused.
namespace native_region_test {
using namespace native_chart_test;
using namespace ogi_phylo;
inline constexpr size_t region_slots=1024,region_live=64,region_events=64;
struct region_score {uint64_t total{},ua{};friend bool operator==(const region_score&,const region_score&)=default;};
struct region_model {
  uint64_t parent[region_slots]{},ua{},slots{},carrier{spr_no_id},attachment{spr_no_id};
  int leaf[region_slots]{};bool active[region_slots]{},member[region_slots]{};
  uint64_t original_region_leaves{};
  region_model(){for(size_t n=0;n<region_slots;++n){parent[n]=spr_no_id;leaf[n]=-1;}}
  size_t children(uint64_t node,uint64_t* out) const {size_t count{};for(uint64_t n=0;n<slots;++n)if(active[n]&&parent[n]==node){NC_CHECK(count<region_live);out[count++]=n;}return count;}
  bool below(uint64_t node,uint64_t ancestor) const {size_t guard{};while(node!=spr_no_id){NC_CHECK(node<slots&&++guard<=slots);if(node==ancestor)return true;node=parent[node];}return false;}
  bool strict(uint64_t node,uint64_t ancestor) const{return node!=ancestor&&below(node,ancestor);}
  uint64_t whole_root() const {uint64_t child[region_live]{};NC_CHECK(children(ua,child)==1);return child[0];}
  uint64_t leaves_under(uint64_t root) const {uint64_t leaves{};for(uint64_t n=0;n<slots;++n)if(active[n]&&leaf[n]>=0&&below(n,root)){NC_CHECK(leaf[n]<64);leaves|=uint64_t{1}<<leaf[n];}return leaves;}
  void select_region(uint64_t root){NC_CHECK(root<slots&&active[root]&&root!=ua&&root!=whole_root()&&leaf[root]<0);carrier=root;attachment=parent[root];
    for(uint64_t n=0;n<slots;++n)member[n]=active[n]&&below(n,root);original_region_leaves=leaves_under(root);}
};
inline region_model model_of(const fixture& f,const graph& g){region_model m;NC_CHECK(g.nodes.size()<region_slots);m.slots=g.nodes.size();m.ua=g.root;
  for(uint64_t n=0;n<m.slots;++n){m.active[n]=true;if(g.nodes[n].kind==node_kind::leaf){size_t key=f.node_count;
      for(size_t k=0;k<f.node_count;++k)if(f.leaf(k)&&g.text_equal(g.nodes[n].compat_sample,{reinterpret_cast<const uint8_t*>(f.names[k]),strlen(f.names[k])})){key=k;break;}
      NC_CHECK(key<f.node_count);m.leaf[n]=int(key);}}
  for(uint64_t e=0;e<g.edges.size();++e){const auto edge=g.edges[e];NC_CHECK(m.parent[edge.child]==spr_no_id);m.parent[edge.child]=edge.parent;}return m;}
inline region_model model_of(const fixture& f,const working_tree& w){region_model m;NC_CHECK(w.node_slots()<region_slots);m.slots=w.node_slots();m.ua=w.root();const auto* source=w.source();NC_CHECK(source);
  for(uint64_t n=0;n<m.slots;++n)if(w.node_at(n).active){m.active[n]=true;const auto& node=w.node_at(n);
    if(node.parent_edge!=spr_no_id)m.parent[n]=w.edge_at(node.parent_edge).parent;
    if(node.kind==node_kind::leaf){const auto id=node.source_node;NC_CHECK(id<source->nodes.size());size_t key=f.node_count;
      for(size_t k=0;k<f.node_count;++k)if(f.leaf(k)&&source->text_equal(source->nodes[id].compat_sample,{reinterpret_cast<const uint8_t*>(f.names[k]),strlen(f.names[k])})){key=k;break;}
      NC_CHECK(key<f.node_count);m.leaf[n]=int(key);}}
  return m;}
inline region_score exact_score(const fixture& f,const region_model& m){
  uint64_t inner[region_live]{},count{},active{};const auto root=m.whole_root();
  for(uint64_t n=0;n<m.slots;++n)if(m.active[n]){++active;if(n!=m.ua&&m.leaf[n]<0){NC_CHECK(count<region_live);inner[count++]=n;}}
  NC_CHECK(active<=region_live&&count<=9);const uint64_t assignments=uint64_t{1}<<(2*count);region_score out{};
  for(size_t site=0;site<f.sites();++site){uint8_t label[region_slots]{};label[m.ua]=base(f.reference[site]);
    for(uint64_t n=0;n<m.slots;++n)if(m.active[n]&&m.leaf[n]>=0)label[n]=base(f.sequence(size_t(m.leaf[n]))[site]);
    uint64_t whole_best=UINT64_MAX,inside_best=UINT64_MAX;uint8_t root_mask{};
    for(uint64_t code=0;code<assignments;++code){uint64_t digits=code;for(size_t i=0;i<count;++i){label[inner[i]]=uint8_t(digits&3);digits>>=2;}
      uint64_t cost{},inside{};for(uint64_t n=0;n<m.slots;++n)if(m.active[n]&&n!=m.ua){NC_CHECK(m.parent[n]<m.slots&&m.active[m.parent[n]]);const uint64_t change=label[n]!=label[m.parent[n]];cost+=change;if(m.parent[n]!=m.ua)inside+=change;}
      if(cost<whole_best)whole_best=cost;if(inside<inside_best){inside_best=inside;root_mask=uint8_t(1u<<label[root]);}else if(inside==inside_best)root_mask|=uint8_t(1u<<label[root]);}
    const uint64_t ua=!(root_mask&(1u<<base(f.reference[site])));NC_CHECK(whole_best==inside_best+ua);out.total+=whole_best;out.ua+=ua;
  }return out;
}
struct region_edit {uint64_t src{},dst{},old_parent{},old_destination_parent{},new_parent{},bridge_child{spr_no_id};bool suppressed{};};
inline bool regraft(region_model& m,uint64_t src,uint64_t dst,uint64_t graft,bool regional,region_edit* result=nullptr){
  if(src>=m.slots||dst>=m.slots||!m.active[src]||!m.active[dst]||src==dst||src==m.ua||dst==m.ua||src==m.whole_root()||dst==m.whole_root())return false;
  if(regional&&(!m.member[src]||!m.member[dst]||!m.strict(src,m.carrier)||!m.strict(dst,m.carrier)))return false;
  const auto old=m.parent[src],destination_parent=m.parent[dst];if(old==spr_no_id||destination_parent==spr_no_id||dst==old||m.below(dst,src))return false;
  uint64_t children[region_live]{};const auto degree=m.children(old,children);if(degree<2||(degree==2&&destination_parent==old))return false;
  NC_CHECK(graft>=m.slots&&graft<region_slots&&!m.active[graft]);region_edit edit{src,dst,old,destination_parent,graft};
  if(degree==2){edit.suppressed=true;const auto bridge=children[0]==src?children[1]:children[0];edit.bridge_child=bridge;
    m.parent[bridge]=m.parent[old];m.active[old]=false;m.parent[old]=spr_no_id;if(old==m.carrier)m.carrier=bridge;}
  m.parent[src]=spr_no_id;const auto current_destination_parent=m.parent[dst];NC_CHECK(current_destination_parent!=spr_no_id);
  m.slots=graft+1;m.active[graft]=true;m.parent[graft]=current_destination_parent;m.leaf[graft]=-1;m.member[graft]=regional;
  m.parent[src]=graft;m.parent[dst]=graft;if(result)*result=edit;return true;
}
inline bool same_tree(const region_model& a,uint64_t an,const region_model& b,uint64_t bn,uint64_t collapse_a=spr_no_id,uint64_t collapse_b=spr_no_id){
  if(an==collapse_a||bn==collapse_b)return an==collapse_a&&bn==collapse_b;
  if(a.leaf[an]>=0||b.leaf[bn]>=0)return a.leaf[an]>=0&&a.leaf[an]==b.leaf[bn];
  uint64_t ac[region_live]{},bc[region_live]{};const auto count=a.children(an,ac);if(count!=b.children(bn,bc))return false;bool used[region_live]{};
  for(size_t i=0;i<count;++i){bool matched=false;for(size_t j=0;j<count;++j)if(!used[j]&&same_tree(a,ac[i],b,bc[j],collapse_a,collapse_b)){used[j]=true;matched=true;break;}if(!matched)return false;}return true;
}
struct pair_minimum {uint64_t pairs{},score{UINT64_MAX},src{spr_no_id},dst{spr_no_id};};
inline pair_minimum enumerate_regrafts(const fixture& f,const region_model& initial,bool regional){pair_minimum result{};result.score=exact_score(f,initial).total;
  for(uint64_t src=0;src<initial.slots;++src)for(uint64_t dst=0;dst<initial.slots;++dst){auto trial=initial;
    if(!regraft(trial,src,dst,trial.slots,regional))continue;++result.pairs;const auto score=exact_score(f,trial).total;
    if(score<result.score){result.score=score;result.src=src;result.dst=dst;}}
  return result;
}
inline void region_invariant(const region_model& initial,const region_model& current){
  NC_CHECK(current.carrier<current.slots&&current.active[current.carrier]&&current.parent[current.carrier]==initial.attachment);
  NC_CHECK(current.leaves_under(current.carrier)==initial.original_region_leaves);
  NC_CHECK(same_tree(initial,initial.ua,current,current.ua,initial.carrier,current.carrier));
}
inline fixture inside_aacc(){fixture f{"inside-AACC-positive","A",10};
  add(f,0,1,0);add(f,1,2,0);add(f,1,9,1);add(f,2,3,0);add(f,2,4,1);add(f,3,5,0);add(f,3,6,1);add(f,4,7,0);add(f,4,8,1);
  const char* names[]{"a","c","b","d","outside"};const char* states[]{"A","C","A","C","A"};
  for(size_t k=0;k<5;++k){f.names[5+k]=names[k];f.states[5+k]=states[k];}return f;}
inline fixture exterior_gain(){fixture f{"outside-improvement-forbidden","A",12};
  add(f,0,1,0);add(f,1,2,0);add(f,1,3,1);add(f,2,6,0);add(f,2,7,1);add(f,3,4,0);add(f,3,5,1);add(f,4,8,0);add(f,4,9,1);add(f,5,10,0);add(f,5,11,1);
  const char* names[]{"inside-a","inside-b","outside-a","outside-c","outside-b","outside-d"};const char* states[]{"A","A","A","C","A","C"};
  for(size_t k=0;k<6;++k){f.names[6+k]=names[k];f.states[6+k]=states[k];}return f;}
inline fixture rebase_boundary(){fixture f{"carrier-suppression-whole-UA-change","A",10};
  add(f,0,1,0);add(f,1,2,0);add(f,1,9,1);add(f,2,3,0);add(f,2,4,1);add(f,4,5,0);add(f,4,6,1);add(f,6,7,0);add(f,6,8,1);
  f.names[3]="cut-C";f.states[3]="C";f.names[5]="A-one";f.states[5]="A";f.names[7]="A-two";f.states[7]="A";f.names[8]="destination-C";f.states[8]="C";f.names[9]="outside-C";f.states[9]="C";return f;}
inline fixture neutral_star(){fixture f{"neutral-current-regional-domain","A",8};add(f,0,1,0);add(f,1,2,0);add(f,1,7,1);
  const char* names[]{"a","b","c","d","outside"};for(size_t k=0;k<5;++k){f.names[3+k]=names[k];f.states[3+k]="A";if(k<4)add(f,2,3+k,k);}return f;}
inline region_score endpoint_score(const fixture& f,const graph& g,error& err){region_score out{};
  for(uint64_t e=0;e<g.edges.size();++e)for(size_t s=0;s<f.sites();++s){const auto edge=g.edges[e];bool pp{},cp{};int32_t p{},c{};
    NC_CHECK(g.genome_storage.lookup(g.nodes[edge.parent].genome,int32_t(s+1),pp,p,err)&&g.genome_storage.lookup(g.nodes[edge.child].genome,int32_t(s+1),cp,c,err));
    const bool changed=(pp?p:base(f.reference[s]))!=(cp?c:base(f.reference[s]));out.total+=changed;if(edge.parent==g.root)out.ua+=changed;}
  return out;}
} // namespace native_region_test
