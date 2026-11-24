#pragma once
// Independent fixture and raw-column oracle inherited from the qualified
// continuation Original. No endpoint implementation or endpoint score is used.
#include "../grammar_native_continuation_original/fixtures.hpp"

namespace grammar_endpoint_original {
using namespace grammar_continuation_test;

// Literal unordered rooted shape. Node arity and every unary level are part
// of identity; leaf ranks are derived from full names rather than physical IDs.
struct named_shape {uint64_t token[2*max_nodes]{};size_t count{};};
inline bool shape_less(const named_shape& a,const named_shape& b);
inline bool shape_less(const named_shape& a,const named_shape& b){for(size_t i=0;i<a.count&&i<b.count;++i)if(a.token[i]!=b.token[i])return a.token[i]<b.token[i];return a.count<b.count;}
inline void shape_put(named_shape& out,uint64_t x){NC_CHECK(out.count<2*max_nodes);out.token[out.count++]=x;}
inline named_shape shape_at(const fixture& f,uint64_t edges,size_t n,uint64_t& seen,unsigned depth=0){NC_CHECK(depth<max_nodes&&!has(seen,n));seen|=uint64_t{1}<<n;named_shape out{};if(f.leaf(n)){NC_CHECK(f.names[n]);size_t rank{};for(size_t k=0;k<f.node_count;++k)if(f.leaf(k)){NC_CHECK(f.names[k]);if(k!=n)NC_CHECK(strcmp(f.names[k],f.names[n]));rank+=strcmp(f.names[k],f.names[n])<0;}shape_put(out,0);shape_put(out,rank);return out;}named_shape children[max_nodes]{};size_t count{};for(size_t e=0;e<f.edge_count;++e)if(has(edges,e)&&f.edges[e].parent==n){NC_CHECK(count<max_nodes);children[count++]=shape_at(f,edges,f.edges[e].child,seen,depth+1);}NC_CHECK(count);for(size_t i=1;i<count;++i){const auto value=children[i];size_t j=i;while(j&&shape_less(value,children[j-1])){children[j]=children[j-1];--j;}children[j]=value;}shape_put(out,1);shape_put(out,count);for(size_t i=0;i<count;++i)for(size_t j=0;j<children[i].count;++j)shape_put(out,children[i].token[j]);return out;}
inline named_shape topology(const fixture& f,uint64_t selected){uint64_t seen{};auto out=shape_at(f,selected,0,seen);for(size_t n=0;n<f.node_count;++n)if(f.leaf(n))NC_CHECK(has(seen,n));return out;}
inline bool same_topology(const named_shape& a,const named_shape& b){if(a.count!=b.count)return false;for(size_t i=0;i<a.count;++i)if(a.token[i]!=b.token[i])return false;return true;}

inline void literal_controls() {
 const unsigned panels[]{1,3};
 for(unsigned columns:panels){
  const fixture frames[]{siblings(columns),after_a(columns),
   after_b(siblings(columns)),after_b(after_a(columns))};
  const uint64_t expected[]{4,4,4,3};const size_t parses[]{1,2,2,4};
  for(size_t k=0;k<4;++k){const auto truth=whole(frames[k]);
   const auto brute=exhaustive(frames[k]);
   NC_CHECK(truth.count==parses[k]&&brute.count==truth.count&&
    truth.minimum==expected[k]*columns&&brute.minimum==truth.minimum);
   for(size_t i=0;i<truth.count;++i){bool found=false;
    for(size_t j=0;j<brute.count;++j)if(truth.trees[i].edges==brute.trees[j].edges){
     NC_CHECK(truth.trees[i].total==brute.trees[j].score);found=true;
    }
    NC_CHECK(found);(void)topology(frames[k],truth.trees[i].edges);
   }
  }
 }
}
}
namespace grammar_endpoint_original {
struct production_panel {fixture source{},target{};const char* name{};};
inline fixture without_port(fixture f,size_t parent,size_t clade){size_t kept{};for(size_t e=0;e<f.edge_count;++e)if(f.edges[e].parent!=parent||f.edges[e].clade!=clade)f.edges[kept++]=f.edges[e];f.edge_count=kept;return f;}
inline fixture proper_star(size_t tips,const char* reference,bool varied){fixture f{"proper-literal-star",reference,tips+4};add(f,0,1,0);add(f,1,2,0);add(f,1,tips+3,1);static constexpr const char* names[]{"a","b","c","d","e","f"};for(size_t k=0;k<tips;++k){add(f,2,3+k,k);f.names[3+k]=names[k];f.states[3+k]=varied?(k<3?"AAG":"CCG"):"A";}f.names[tips+3]="outside";f.states[tips+3]=varied?"GGG":"A";return f;}
inline production_panel panel(const char* which){production_panel p{};p.name=which;
 if(!strcmp(which,"star")||!strcmp(which,"unary")||!strcmp(which,"double-unary")){p.source=proper_star(6,"GGT",true);p.target=without_port(p.source,1,0);const size_t n=p.source.node_count;if(!strcmp(which,"star")){p.target.node_count+=3;for(size_t k=0;k<3;++k){add(p.target,n,3+k,k);add(p.target,n+1,6+k,k);}add(p.target,n+2,n,0);add(p.target,n+2,n+1,1);add(p.target,1,n+2,0);}else{p.target.node_count+=!strcmp(which,"unary")?1:2;add(p.target,n,2,0);if(!strcmp(which,"unary"))add(p.target,1,n,0);else{add(p.target,n+1,n,0);add(p.target,1,n+1,0);}}return p;}
 if(!strcmp(which,"chain")){p.source=proper_star(5,"G",false);p.target=without_port(p.source,1,0);const size_t n=p.source.node_count;p.target.node_count+=4;add(p.target,n,3,0);add(p.target,n,4,1);for(size_t k=1;k<4;++k){add(p.target,n+k,n+k-1,0);add(p.target,n+k,4+k,1);}add(p.target,1,n+3,0);return p;}
 if(!strcmp(which,"coherent")){fixture f{"clades-without-coherent-target","G",13};add(f,0,1,0);add(f,1,2,0);add(f,1,5,0);add(f,1,12,1);add(f,2,3,0);add(f,2,11,1);add(f,3,4,0);add(f,3,10,1);add(f,4,8,0);add(f,4,9,1);add(f,5,6,0);add(f,5,9,1);add(f,6,8,0);add(f,6,7,1);add(f,7,10,0);add(f,7,11,1);const char* names[]{"a","b","c","d","outside"};for(size_t k=0;k<5;++k){f.names[8+k]=names[k];f.states[8+k]="A";}f.states[1]="A";f.states[2]="C";p.source=f;p.target=without_port(f,1,0);p.target.node_count=14;add(p.target,13,4,0);add(p.target,13,7,1);add(p.target,1,13,0);return p;}
 if(!strcmp(which,"edge-dependency")){auto f=siblings();f.name="existing-node-new-edge-prerequisite";f.node_count=22;f=without_port(f,0,0);add(f,0,17,0);add(f,17,1,0);add(f,17,18,1);f.names[18]="outer";for(size_t n=0;n<f.node_count;++n)if(f.names[n])f.states[n]="A";f.states[1]=f.states[17]=f.states[21]="A";add(f,19,5,0);add(f,19,6,1);add(f,20,19,0);add(f,20,4,1);add(f,21,20,0);add(f,21,10,1);add(f,21,13,2);add(f,21,16,3);add(f,21,18,4);add(f,0,21,0);p.source=f;p.target=without_port(without_port(f,0,0),1,0);p.target=without_port(p.target,17,0);p.target.node_count=23;add(p.target,0,17,0);add(p.target,1,20,0);add(p.target,22,1,0);add(p.target,17,22,0);return p;}
 if(!strcmp(which,"goal-distracted")){auto f=panel("edge-dependency").source;f.name="missing-goal-with-unrelated-ready-ports";f.reference="GGG";for(size_t n=0;n<f.node_count;++n)if(f.states[n])f.states[n]="AAA";f.names[18]=nullptr;f.node_count=28;const char* names[]{"x0","x1","x2"};for(size_t k=0;k<3;++k){f.names[22+k]=names[k];f.states[22+k]="AAA";add(f,18,22+k,k);}add(f,25,22,0);add(f,25,23,1);add(f,26,25,0);add(f,26,24,1);add(f,27,20,0);add(f,27,10,1);add(f,27,13,2);add(f,27,16,3);add(f,27,26,4);add(f,0,27,0);p.source=f;p.target=without_port(without_port(without_port(without_port(f,0,0),1,0),17,0),17,1);p.target.node_count=29;add(p.target,0,17,0);add(p.target,1,20,0);add(p.target,28,1,0);add(p.target,17,28,0);add(p.target,17,26,1);return p;}
 NC_CHECK(false);return p;}
// Independent complete-family expectations, not a production recipe replay.
inline fixture goal_family(unsigned stage){NC_CHECK(stage<4);auto f=panel("goal-distracted").source;if(stage==1||stage==2)add(f,1,20,0);if(stage==2){f.node_count=29;add(f,28,1,0);add(f,17,28,0);}if(stage==3){add(f,17,26,1);add(f,21,26,4);}return f;}
inline void constant_A_columns(const fixture& f,const truth& all){NC_CHECK(f.sites()==3&&all.count);for(size_t s=0;s<f.sites();++s){NC_CHECK(f.reference[s]=='G');for(size_t n=0;n<f.node_count;++n)if(f.leaf(n))NC_CHECK(f.sequence(n)[s]=='A');}for(size_t t=0;t<all.count;++t){uint64_t reached{};(void)shape_at(f,all.trees[t].edges,0,reached);size_t ua_edges{};for(size_t e=0;e<f.edge_count;++e)if(has(all.trees[t].edges,e))ua_edges+=f.edges[e].parent==0;NC_CHECK(ua_edges==1);for(size_t s=0;s<f.sites();++s)NC_CHECK(all.trees[t].sites[s]==1);NC_CHECK(all.trees[t].total==3);}}
inline bool literal_member(const fixture& f,const fixture& one){const auto all=whole(f),wanted=whole(one);NC_CHECK(wanted.count==1);const auto key=topology(one,wanted.trees[0].edges);for(size_t t=0;t<all.count;++t)if(same_topology(topology(f,all.trees[t].edges),key))return true;return false;}
// Independent exhaustive LABELS cross-check of the independent Sankoff tree
// oracle. Local extension allows up to10 free nodes; old qualified limits stay.
inline void original_column_check(const fixture& f){const auto rows=whole(f);NC_CHECK(rows.count);for(size_t t=0;t<rows.count;++t){const auto edges=rows.trees[t].edges;uint64_t reached{};(void)shape_at(f,edges,0,reached);size_t free[max_nodes]{},count{};for(size_t n=1;n<f.node_count;++n)if(has(reached,n)&&!f.leaf(n))free[count++]=n;NC_CHECK(count<=10);const uint64_t assignments=uint64_t{1}<<(2*count);uint64_t sum{};for(size_t site=0;site<f.sites();++site){uint8_t states[max_nodes]{};states[0]=base(f.reference[site]);for(size_t n=1;n<f.node_count;++n)if(f.leaf(n))states[n]=base(f.sequence(n)[site]);uint64_t minimum=UINT64_MAX;for(uint64_t code=0;code<assignments;++code){auto digits=code;for(size_t k=0;k<count;++k){states[free[k]]=uint8_t(digits&3);digits>>=2;}uint64_t cost{};for(size_t e=0;e<f.edge_count;++e)if(has(edges,e))cost+=states[f.edges[e].parent]!=states[f.edges[e].child];if(cost<minimum)minimum=cost;}NC_CHECK(minimum==rows.trees[t].sites[site]);sum+=minimum;}NC_CHECK(sum==rows.trees[t].total);}}
inline void production_literal_controls(const production_panel& p){const auto a=whole(p.source),b=whole(p.target);NC_CHECK(b.count==1&&!literal_member(p.source,p.target));if(!strcmp(p.name,"goal-distracted")){NC_CHECK(p.source.node_count==28&&p.source.edge_count==41&&a.count==3&&a.minimum==3&&b.minimum==3);original_column_check(p.source);constant_A_columns(p.source,a);constant_A_columns(p.target,b);const size_t parses[]{3,4,6,5};for(unsigned stage=0;stage<4;++stage){const auto f=goal_family(stage);const auto rows=whole(f);NC_CHECK(rows.count==parses[stage]&&rows.minimum==3);constant_A_columns(f,rows);}return;}original_column_check(p.source);original_column_check(p.target);if(!strcmp(p.name,"star"))NC_CHECK(a.count==1&&a.minimum==9&&b.minimum==5);else if(!strcmp(p.name,"unary")||!strcmp(p.name,"double-unary"))NC_CHECK(a.count==1&&a.minimum==9&&b.minimum==9);else NC_CHECK(a.minimum==1&&b.minimum==1);if(!strcmp(p.name,"coherent")||!strcmp(p.name,"edge-dependency"))NC_CHECK(a.count==2);if(!strcmp(p.name,"chain"))NC_CHECK(a.count==1);}
} // namespace grammar_endpoint_original
