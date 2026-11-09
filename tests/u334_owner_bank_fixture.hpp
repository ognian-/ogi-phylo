#pragma once
// Preserved closed-10d641c tiny emission/Sankoff/splice/occurrence/trial oracles.
// Session ownership and failure-prefix tests are authored separately.
#include "session_fixture.hpp"
#include "sampling_fixture.hpp"
#include <ogi_phylo/anchored_retained_session.hpp>
#include <ogi_phylo/scored_spr_session.hpp>
#include <ogi_phylo/sampling_session.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <stdio.h>
#include <unistd.h>
#include <sys/stat.h>
#include <dirent.h>

namespace u334_test {
using namespace ogi_phylo;
constexpr uint64_t none=__UINT64_MAX__;
struct link {uint64_t parent{},child{},clade{};float weight{};};
struct model {uint64_t nodes{},edges{};int32_t states[64][3]{};uint8_t names[64]{};link links[64]{};};
bool emit(const model& v,graph& g,const load_options& o,error& err){
  uint64_t mutations{},samples{};
  for(uint64_t n=0;n<v.nodes;++n)samples+=v.names[n]!=0;
  for(uint64_t e=0;e<v.edges;++e)for(unsigned p=0;p<3;++p)mutations+=v.states[v.links[e].parent][p]!=v.states[v.links[e].child][p];
  if(!g.initialize({.nodes=v.nodes,.edges=v.edges,.mutations=mutations,.alleles=mutations,.strings=3+samples,.samples=samples},o,err))return false;
  g.strings[0]=g.strings[1]=g.strings[2]='A';g.reference_sequence={0,3};uint64_t sample{},mutation{};
  for(uint64_t n=0;n<v.nodes;++n){g.nodes[n].source_id=n%2?-17:991;
    if(v.names[n]){g.strings[3+sample]=v.names[n];g.samples[sample]={3+sample,1};
      auto& node=g.nodes[n];node.compat_sample_present=true;node.compat_sample=g.samples[sample];node.samples_begin=sample++;node.sample_count=1;}}
  for(uint64_t e=0;e<v.edges;++e){const auto& in=v.links[e];auto& out=g.edges[e];
    out={.source_id=e%2?-99:711,.parent=in.parent,.child=in.child,.clade=in.clade,.mutation_begin=mutation,.weight=in.weight};
    for(unsigned p=0;p<3;++p){const auto a=v.states[in.parent][p],b=v.states[in.child][p];if(a==b)continue;
      g.mutations[mutation]={.position=int32_t(p+1),.parent=a,.reference=0,.has_reference=true,.alleles_begin=mutation,.allele_count=1};
      g.alleles[mutation++]=b;++out.mutation_count;}}
  return finalize_graph(g,o,err);
}
bool retained_fixture(graph& g,const load_options& o,error& err,bool zero=false){
  model v{};v.nodes=16;v.edges=15;
  constexpr uint64_t parents[]{none,0,1,2,3,3,2,6,6,1,9,10,10,9,13,13};
  constexpr uint64_t leaves[]{4,5,7,8,11,12,14,15};uint64_t clades[16]{};
  for(uint64_t n=1;n<16;++n){v.states[n][0]=zero?0:2;v.states[n][1]=zero?0:1;v.states[n][2]=zero?0:3;
    v.links[n-1]={parents[n],n,clades[parents[n]]++,n==2?-0.0f:float(n+1)};}
  for(unsigned i=0;i<8;++i){const auto n=leaves[i];v.names[n]=uint8_t('a'+i);v.states[n][0]=zero?0:int32_t(i%2);v.states[n][2]=0;}
  return emit(v,g,o,err);
}

uint32_t bits(float n){uint32_t out{};memcpy(&out,&n,4);return out;}
bool same_trial(const retained_spr_trial& a,const retained_spr_trial& b){
#define SAME(field) if(a.field!=b.field)return false
  SAME(state_before);SAME(state_after);SAME(attempts);SAME(invalid_proposals);SAME(incumbent_score);SAME(incumbent_ua_score);
  SAME(candidate_score);SAME(candidate_ua_score);SAME(accepted);SAME(node_slots);SAME(edge_slots);SAME(candidate_nodes);SAME(candidate_edges);
  SAME(retained_nodes);SAME(retained_edges);
#undef SAME
  const auto& x=a.move;const auto& y=b.move;
  if(x.src!=y.src||x.dst!=y.dst||x.old_parent!=y.old_parent||x.old_destination_parent!=y.old_destination_parent||
      x.new_parent!=y.new_parent||x.bridge_child!=y.bridge_child||x.suppressed!=y.suppressed||
      x.removed_count!=y.removed_count||x.new_count!=y.new_count)return false;
  for(unsigned i=0;i<4;++i)if(x.removed_edges[i]!=y.removed_edges[i]||x.new_edges[i]!=y.new_edges[i])return false;
  return true;
}
// Independent full-reference Sankoff with the fragment's NONREFERENCE fixed UA.
bool exact_assignment(const graph& in,const graph& out){
  if(in.nodes.size()!=out.nodes.size()||in.edges.size()!=out.edges.size())return false;
  uint64_t score{},ua{};int32_t assigned[64]{};uint64_t costs[64][4]{};uint8_t masks[64]{};
  if(in.nodes.size()>64)return false;
  for(int32_t p=1;p<=3;++p){for(uint64_t k=in.nodes.size();k-- >0;){const auto n=in.topological[k];const auto& node=in.nodes[n];
      uint64_t minimum=none;uint8_t mask{};
      for(int32_t b=0;b<4;++b){uint64_t c{};
        if(node.kind==node_kind::leaf)c=fitch_test::base(in,n,p)==b?0:1000000;
        else for(uint64_t j=0;j<node.outgoing_count;++j){const auto child=in.edges[in.outgoing[node.outgoing_begin+j]].child;
          uint64_t best=none;for(int32_t d=0;d<4;++d){const auto v=costs[child][d]+uint64_t(b!=d);if(v<best)best=v;}c+=best;}
        costs[n][b]=c;if(c<minimum){minimum=c;mask=uint8_t(1u<<b);}else if(c==minimum)mask|=uint8_t(1u<<b);}
      masks[n]=mask;}
    const auto fixed=fitch_test::base(in,in.root,p);score+=costs[in.root][fixed];
    for(uint64_t k=0;k<in.nodes.size();++k){const auto n=in.topological[k];int32_t chosen=fixed;
      if(n!=in.root){const auto e=in.incoming[in.nodes[n].incoming_begin];chosen=assigned[in.edges[e].parent];
        if(!(masks[n]&(1u<<chosen))){chosen=0;while(!(masks[n]&(1u<<chosen)))++chosen;}}
      assigned[n]=chosen;if(fitch_test::base(out,n,p)!=chosen)return false;}
    for(uint64_t e=0;e<in.edges.size();++e)if(in.edges[e].parent==in.root)ua+=assigned[in.root]!=assigned[in.edges[e].child];
  }
  uint64_t observed{},observed_ua{};for(uint64_t e=0;e<out.edges.size();++e){observed+=out.edges[e].mutation_count;
    if(out.edges[e].parent==out.root)observed_ua+=out.edges[e].mutation_count;}
  return score==observed&&ua==observed_ua;
}
bool full_variant(const graph& source,const anchored_source& atlas,const anchor_handle& a,const graph& local,
    graph& output,const load_options& o,error& err){
  model v{};uint64_t source_map[64]{},local_map[64]{};
  auto outside=[&](uint64_t n){const auto rank=atlas.preorder_rank(n);return rank<a.preorder_begin()||rank>=a.preorder_end();};
  auto copy=[&](const graph& g,uint64_t n,uint64_t id){for(int32_t p=1;p<=3;++p)v.states[id][p-1]=fitch_test::base(g,n,p);
    if(g.nodes[n].kind==node_kind::leaf)v.names[id]=g.strings[g.nodes[n].compat_sample.offset];};
  for(uint64_t n=0;n<source.nodes.size();++n)if(outside(n)){source_map[n]=v.nodes;copy(source,n,v.nodes++);}
  for(uint64_t n=1;n<local.nodes.size();++n){local_map[n]=v.nodes;copy(local,n,v.nodes++);}
  for(uint64_t e=0;e<source.edges.size();++e){const auto& x=source.edges[e];if(outside(x.child))
    v.links[v.edges++]={source_map[x.parent],source_map[x.child],x.clade,x.weight};}
  for(uint64_t e=0;e<local.edges.size();++e){const auto& x=local.edges[e];v.links[v.edges++]={
    x.parent?local_map[x.parent]:source_map[a.source_parent()],local_map[x.child],
    x.parent?x.clade:source.edges[a.source_edge()].clade,x.weight};}
  return emit(v,output,o,err);
}
bool same_occurrences(const merge_dag& a,const merge_dag& b){
  if(a.node_count()!=b.node_count()||a.edge_count()!=b.edge_count()||a.node_count()>512)return false;uint64_t map[512]{};
  for(uint64_t i=0;i<a.node_count();++i){const auto& x=a.node_at(i);bool found{};
    for(uint64_t j=0;j<b.node_count();++j){const auto& y=b.node_at(j);if(x.kind==y.kind&&x.genome==y.genome&&x.partition==y.partition&&x.sample==y.sample&&x.leaves==y.leaves){
      if(x.source_count!=y.source_count)return false;map[i]=j;found=true;break;}}if(!found)return false;}
  for(uint64_t i=0;i<a.edge_count();++i){const auto& x=a.edge_at(i);bool found{};
    for(uint64_t j=0;j<b.edge_count();++j){const auto& y=b.edge_at(j);if(map[x.parent]==y.parent&&map[x.child]==y.child){
      if(x.source_count!=y.source_count||bits(x.weight)!=bits(y.weight))return false;found=true;break;}}if(!found)return false;}
  return true;
}

bool anchored_fixture(graph& g,const load_options& options,error& err){
  model value{};value.nodes=10;value.edges=9;
  constexpr uint64_t parent[]{none,0,1,2,2,3,3,4,4,1};
  constexpr int32_t states[10][3]{{0,0,0},{2,1,3},{2,1,3},{2,1,3},{2,1,3},
    {0,1,0},{1,1,0},{0,1,0},{1,1,0},{0,0,0}};
  uint64_t clade[10]{};
  for(uint64_t n=0;n<10;++n){for(unsigned p=0;p<3;++p)value.states[n][p]=states[n][p];
    if(n)value.links[n-1]={parent[n],n,clade[parent[n]]++,n==2?-0.0f:float(n+1)};}
  constexpr uint64_t leaves[]{5,6,7,8,9};
  for(unsigned i=0;i<5;++i)value.names[leaves[i]]=uint8_t('a'+i);
  return emit(value,g,options,err);
}
} // namespace u334_test

