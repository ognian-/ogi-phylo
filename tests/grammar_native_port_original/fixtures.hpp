#pragma once
#include "../native_dag_chart/fixture_graph.hpp"
#include <ogi_phylo/native_grammar_outside.hpp>
#include <ogi_phylo/native_grammar_patch.hpp>
namespace grammar_port_test {
using namespace native_chart_test;
#define GP_CALL(x) do {if(!(x)){fprintf(stderr,"grammar-port err=%u message=%s\n",unsigned(err.code),err.message);NC_CHECK(false);}}while(false)
inline dag_fitch_chart_limits chart_limits(){return {.max_work=50000000,.max_combinations=100000,.max_states=100000,.max_patterns=16,.max_nodes=32,.max_edges=64};}
inline native_grammar_outside_limits outside_limits(){return {.max_nodes=32,.max_edges=64,.max_patterns=16,.max_work=50000000,.max_products=100000,.max_rows=10000,.max_context_edges=100000};}
inline native_grammar_patch_limits patch_limits(){return {.max_source_nodes=32,.max_source_edges=64,.max_output_nodes=32,.max_output_edges=64,.max_work=50000000};}
inline native_grammar_tree_limits tree_limits(){return {.max_source_nodes=32,.max_source_edges=64,.max_output_nodes=32,.max_output_edges=64,.max_work=50000000};}
inline fixture weighted_outside(bool bypass=false){
 fixture f{bypass?"weighted-outside-bypass":"weighted-outside","CCGA",bypass?20u:16u};
 add(f,0,6,0);add(f,0,7,0);add(f,1,2,0);add(f,1,3,0);
 add(f,2,4,0);add(f,2,12,1);add(f,4,10,0);add(f,4,11,1);
 add(f,3,5,0);add(f,3,11,1);add(f,5,10,0);add(f,5,12,1);
 add(f,6,1,0);add(f,6,13,1);add(f,6,14,2);add(f,6,15,3);
 add(f,7,8,0);add(f,7,9,1);add(f,8,1,0);add(f,8,15,1);add(f,9,13,0);add(f,9,14,1);
 const char* names[]{"a0","a1","a2","x","y","z"};const char* states[]{"AAAA","AAAA","CCCA","AAAA","AAAA","CCCA"};
 for(size_t i=0;i<6;++i){f.names[10+i]=names[i];f.states[10+i]=states[i];}
 if(bypass){add(f,0,16,0);for(size_t i=0;i<3;++i){add(f,16,17+i,i);add(f,17+i,10+i,0);add(f,17+i,13+i,1);}}return f;
}
inline fixture coherent_outside(){
 fixture f{"coherent-exterior-topologies","GG",20};
 add(f,0,1,0);add(f,1,2,0);add(f,1,3,0);add(f,1,4,1);add(f,1,5,1);
 add(f,2,6,0);add(f,2,12,1);add(f,2,13,2);add(f,6,14,0);add(f,6,15,1);
 add(f,3,7,0);add(f,3,14,1);add(f,3,15,2);add(f,7,12,0);add(f,7,13,1);
 add(f,4,8,0);add(f,4,17,1);add(f,8,9,0);add(f,8,16,1);add(f,9,18,0);add(f,9,19,1);
 add(f,5,10,0);add(f,5,19,1);add(f,10,11,0);add(f,10,18,1);add(f,11,16,0);add(f,11,17,1);
 const char* names[]{"ra0","ra1","rc0","rc1","oa","ob","oc","od"};const char* states[]{"AA","AA","CC","CC","AC","AC","CA","CA"};
 for(size_t i=0;i<8;++i){f.names[12+i]=names[i];f.states[12+i]=states[i];}return f;
}
inline fixture three_blocks(bool families=false,unsigned collision=0){
 fixture f{"direct-three-blocks","C",collision?12u:(families?10u:8u)};
 add(f,0,1,0);add(f,1,2,0);add(f,1,7,1);add(f,2,3,0);add(f,2,6,1);add(f,3,4,0);add(f,3,5,1);
 f.names[4]="a";f.states[4]="A";f.names[5]="c";f.states[5]="C";f.names[6]="b";f.states[6]="A";f.names[7]="d";f.states[7]="C";
 if(families){add(f,3,8,0);add(f,8,4,0);add(f,2,9,1);add(f,9,6,0);}
 if(collision){NC_CHECK(families);add(f,1,11,0);add(f,11,10,0);add(f,11,5,1);add(f,10,4,0);add(f,10,6,1);if(collision==2){add(f,10,8,0);add(f,10,9,1);}}return f;
}
inline native_grammar_patch_request request(native_grammar_reassociation r=native_grammar_reassociation::a_with_c){return {.parent=1,.clade=0,.root=2,.nested_edge=3,.reassociation=r};}
struct raw_profile {uint64_t base{};uint8_t masks[max_sites]{};};
inline bool same_profile(const raw_profile& a,const raw_profile& b,size_t sites){if(a.base!=b.base)return false;for(size_t i=0;i<sites;++i)if(a.masks[i]!=b.masks[i])return false;return true;}
inline uint64_t descendants(const fixture& f,uint64_t selected,size_t root){uint64_t result{};for(size_t e=0;e<f.edge_count;++e)if(has(selected,e)&&f.edges[e].parent==root){result|=uint64_t{1}<<e;result|=descendants(f,selected,f.edges[e].child);}return result;}
// Actual-edge assignment enumeration, independent of chart masks/compact law.
inline raw_profile enumerate_profile(const fixture& f,uint64_t edges,size_t root){
 uint64_t nodes=uint64_t{1}<<root;for(size_t e=0;e<f.edge_count;++e)if(has(edges,e))nodes|=(uint64_t{1}<<f.edges[e].parent)|(uint64_t{1}<<f.edges[e].child);
 size_t free[max_nodes]{},count{};for(size_t n=1;n<f.node_count;++n)if(has(nodes,n)&&!f.leaf(n))free[count++]=n;NC_CHECK(count<=8);
 raw_profile result{};const uint64_t assignments=uint64_t{1}<<(2*count);
 for(size_t site=0;site<f.sites();++site){uint8_t labels[max_nodes]{};labels[0]=base(f.reference[site]);for(size_t n=1;n<f.node_count;++n)if(f.leaf(n))labels[n]=base(f.sequence(n)[site]);
  uint64_t minimum=UINT64_MAX;uint8_t mask{};for(uint64_t code=0;code<assignments;++code){uint64_t digits=code;for(size_t i=0;i<count;++i){labels[free[i]]=uint8_t(digits&3);digits>>=2;}
   uint64_t cost{};for(size_t e=0;e<f.edge_count;++e)if(has(edges,e))cost+=labels[f.edges[e].parent]!=labels[f.edges[e].child];
   if(cost<minimum){minimum=cost;mask=uint8_t(1u<<labels[root]);}else if(cost==minimum)mask|=uint8_t(1u<<labels[root]);}NC_CHECK(mask);result.base+=minimum;result.masks[site]=mask;
 }return result;
}
struct candidate {raw_profile profile{};uint64_t minimum{UINT64_MAX},root{},cut_edge{},tree_edges{};};
struct context {raw_profile profile{};uint64_t edges{};};
struct port_oracle {oracle_result whole{};candidate candidates[8]{};context contexts[16]{};size_t candidate_count{},context_count{},containing{};};
inline port_oracle enumerate_port(const fixture& f,native_grammar_port port){
 port_oracle out;out.whole=exhaustive(f);
 for(size_t t=0;t<out.whole.count;++t){const auto& tree=out.whole.trees[t];size_t cut=f.edge_count;
  for(size_t e=0;e<f.edge_count;++e)if(has(tree.edges,e)&&f.edges[e].parent==port.parent&&f.edges[e].clade==port.clade){NC_CHECK(cut==f.edge_count);cut=e;}
  if(cut==f.edge_count)continue;++out.containing;const auto root=f.edges[cut].child;
  const auto inside=descendants(f,tree.edges,root),exterior=tree.edges&~(inside|(uint64_t{1}<<cut));
  const auto ip=enumerate_profile(f,inside,root),op=enumerate_profile(f,exterior,port.parent);
  size_t c{};while(c<out.candidate_count&&!same_profile(out.candidates[c].profile,ip,f.sites()))++c;
  if(c==out.candidate_count){NC_CHECK(c<8);out.candidates[c]={ip,UINT64_MAX,root,cut,tree.edges};++out.candidate_count;}
  if(tree.score<out.candidates[c].minimum){out.candidates[c].minimum=tree.score;out.candidates[c].tree_edges=tree.edges;}
  size_t k{};while(k<out.context_count){bool masks=true;for(size_t s=0;s<f.sites();++s)masks&=out.contexts[k].profile.masks[s]==op.masks[s];if(masks)break;++k;}
  if(k==out.context_count){NC_CHECK(k<16);out.contexts[k]={op,exterior};++out.context_count;}
  else if(op.base<out.contexts[k].profile.base)out.contexts[k]={op,exterior};
 }return out;
}
inline fixture graph_fixture(const fixture& observed,const graph& g){
 NC_CHECK(g.nodes.size()<=max_nodes&&g.edges.size()<=max_edges);fixture f{"owned-runtime-tree",observed.reference,size_t(g.nodes.size())};
 for(size_t e=0;e<g.edges.size();++e)add(f,g.edges[e].parent,g.edges[e].child,g.edges[e].clade);
 for(size_t n=0;n<g.nodes.size();++n)if(g.nodes[n].kind==node_kind::leaf){size_t k{};
  while(k<observed.node_count&&(!observed.leaf(k)||!g.text_equal(g.nodes[n].compat_sample,{reinterpret_cast<const uint8_t*>(observed.names[k]),strlen(observed.names[k])})))++k;
  NC_CHECK(k<observed.node_count);f.names[n]=observed.names[k];f.states[n]=observed.states[k];}
 NC_CHECK(g.root==0);return f;
}
inline uint64_t edge_mask(const uint64_t* edges,size_t count,size_t bound){uint64_t result{};for(size_t i=0;i<count;++i){NC_CHECK(edges[i]<bound&&!has(result,edges[i]));result|=uint64_t{1}<<edges[i];}return result;}
struct harness {
 fixture f;memory_budget source_memory{32*mib},inside_memory{32*mib},scratch{32*mib};graph source;dag_fitch_chart inside;error err{};
 explicit harness(const fixture& input):f{input}{build_fixture(f,source_memory,source,err);dag_fitch_chart_metrics m{};GP_CALL(inside.initialize(source,source,inside_memory,scratch,chart_limits(),m,err));GP_CALL(inside.solve(scratch,m,err));NC_CHECK(m.completed&&m.optimal&&!scratch.current());}
};
inline size_t patterns(const dag_fitch_chart& chart,dag_fitch_chart_pattern_descriptor* out,error& err){size_t count{};GP_CALL(chart.copy_patterns(0,out,max_sites,count,err));return count;}
inline void compressed_masks(const raw_profile& p,const dag_fitch_chart_pattern_descriptor* d,size_t count,uint8_t* masks){for(size_t i=0;i<count;++i){NC_CHECK(d[i].representative_site>0&&d[i].representative_site<=max_sites);masks[i]=p.masks[d[i].representative_site-1];}}
}
