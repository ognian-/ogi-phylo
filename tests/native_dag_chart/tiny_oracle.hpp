#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Independent TINY oracle: enumerate all topologies and every four-state
// internal-node assignment, without chart/Fitch/Sankoff/pattern reductions.
namespace native_chart_test {
inline const char* stage="setup";
#define NC_CHECK(x) do { if(!(x)) { fprintf(stderr,"native_dag_chart:%d: %s stage=%s\n",__LINE__,#x,native_chart_test::stage);abort();} } while(false)
inline constexpr size_t max_nodes=32,max_edges=64,max_sites=16,max_trees=256;
struct arc {uint8_t parent{},child{},clade{};};
struct fixture {
  const char* name{};const char* reference{};size_t node_count{},edge_count{};
  arc edges[max_edges]{};
  const char* states[max_nodes]{};
  const char* names[max_nodes]{};
  size_t sites() const{return strlen(reference);}
  bool leaf(size_t n) const{for(size_t e=0;e<edge_count;++e)if(edges[e].parent==n)return false;return true;}
  const char* sequence(size_t n) const{return states[n]?states[n]:reference;}
};
inline uint8_t base(char c){switch(c){case 'A':return 0;case 'C':return 1;case 'G':return 2;case 'T':return 3;}NC_CHECK(false);return 0;}
inline bool has(uint64_t mask,size_t bit){return bool(mask&(uint64_t{1}<<bit));}
inline void add(fixture& f,size_t p,size_t c,size_t k){NC_CHECK(f.edge_count<max_edges&&p<max_nodes&&c<max_nodes&&k<max_edges);f.edges[f.edge_count++]={uint8_t(p),uint8_t(c),uint8_t(k)};}
struct topology {uint64_t edges{},nodes{},score{},fixed_score{},site_scores[max_sites]{};};
struct oracle_result {topology trees[max_trees]{};size_t count{};uint64_t minimum{UINT64_MAX},fixed_minimum{UINT64_MAX},independent_site_minimum{},witness{};};
class exhaustive_oracle {
  const fixture& f_;oracle_result& result_;
  struct group {uint8_t parent{},clade{};size_t count{},edges[max_edges]{};};
  group groups_[max_edges]{};size_t group_count_{},choices_[max_edges]{};
  void collect(size_t n,uint64_t& edges,uint64_t& nodes){
    NC_CHECK(!has(nodes,n));nodes|=uint64_t{1}<<n;
    for(size_t g=0;g<group_count_;++g)if(groups_[g].parent==n){const size_t e=groups_[g].edges[choices_[g]];edges|=uint64_t{1}<<e;collect(f_.edges[e].child,edges,nodes);}}
  void score(topology& t){
    size_t internal[max_nodes]{},count{};
    for(size_t n=1;n<f_.node_count;++n)if(has(t.nodes,n)&&!f_.leaf(n))internal[count++]=n;
    NC_CHECK(count<=8);const uint64_t assignments=uint64_t{1}<<(2*count);
    for(size_t s=0;s<f_.sites();++s){uint8_t labels[max_nodes]{};labels[0]=base(f_.reference[s]);
      for(size_t n=1;n<f_.node_count;++n)if(f_.leaf(n))labels[n]=base(f_.sequence(n)[s]);
      uint64_t best=UINT64_MAX;
      for(uint64_t code=0;code<assignments;++code){uint64_t digits=code;
        for(size_t i=0;i<count;++i){labels[internal[i]]=uint8_t(digits&3);digits>>=2;}
        uint64_t cost{};for(size_t e=0;e<f_.edge_count;++e)if(has(t.edges,e))cost+=labels[f_.edges[e].parent]!=labels[f_.edges[e].child];
        if(cost<best)best=cost;}
      t.site_scores[s]=best;t.score+=best;}
    for(size_t e=0;e<f_.edge_count;++e)if(has(t.edges,e)){const auto a=f_.edges[e];for(size_t s=0;s<f_.sites();++s)t.fixed_score+=f_.sequence(a.parent)[s]!=f_.sequence(a.child)[s];}}
  void record(){topology t{};collect(0,t.edges,t.nodes);
    for(size_t n=0;n<f_.node_count;++n)if(f_.leaf(n))NC_CHECK(has(t.nodes,n));
    for(size_t i=0;i<result_.count;++i)if(result_.trees[i].edges==t.edges)return;
    NC_CHECK(result_.count<max_trees);score(t);result_.trees[result_.count++]=t;
    if(t.score<result_.minimum){result_.minimum=t.score;result_.witness=t.edges;}
    if(t.fixed_score<result_.fixed_minimum)result_.fixed_minimum=t.fixed_score;}
  void enumerate(size_t next){if(next==group_count_){record();return;}for(size_t c=0;c<groups_[next].count;++c){choices_[next]=c;enumerate(next+1);}}
 public:
  exhaustive_oracle(const fixture& f,oracle_result& r):f_{f},result_{r}{}
  void run(){NC_CHECK(f_.node_count>1&&f_.node_count<=max_nodes&&f_.edge_count<=max_edges&&f_.sites()>0&&f_.sites()<=max_sites&&f_.sequence(0)==f_.reference);
    for(size_t n=0;n<f_.node_count;++n){NC_CHECK(strlen(f_.sequence(n))==f_.sites());for(size_t s=0;s<f_.sites();++s)(void)base(f_.sequence(n)[s]);if(f_.leaf(n))NC_CHECK(f_.states[n]&&f_.names[n]);}
    for(size_t e=0;e<f_.edge_count;++e){const auto a=f_.edges[e];NC_CHECK(a.parent<f_.node_count&&a.child<f_.node_count);size_t g{};
      for(;g<group_count_;++g)if(groups_[g].parent==a.parent&&groups_[g].clade==a.clade)break;
      if(g==group_count_){NC_CHECK(g<max_edges);groups_[g].parent=a.parent;groups_[g].clade=a.clade;++group_count_;}groups_[g].edges[groups_[g].count++]=e;}
    enumerate(0);NC_CHECK(result_.count);
    for(size_t s=0;s<f_.sites();++s){uint64_t best=UINT64_MAX;for(size_t t=0;t<result_.count;++t)if(result_.trees[t].site_scores[s]<best)best=result_.trees[t].site_scores[s];result_.independent_site_minimum+=best;}}
};
inline oracle_result exhaustive(const fixture& f){oracle_result r{};exhaustive_oracle{f,r}.run();return r;}
inline fixture quartet(const char* name,const char* ref,const char* a,const char* b,const char* c,const char* d){
  fixture f{name,ref,11};add(f,0,1,0);add(f,0,2,0);
  add(f,1,3,0);add(f,1,4,1);add(f,2,5,0);add(f,2,6,1);
  add(f,3,7,0);add(f,3,8,1);add(f,4,9,0);add(f,4,10,1);
  add(f,5,7,0);add(f,5,9,1);add(f,6,8,0);add(f,6,10,1);
  f.states[7]=a;f.states[8]=b;f.states[9]=c;f.states[10]=d;
  f.names[7]="a";f.names[8]="b";f.names[9]="c";f.names[10]="d";return f;}
inline fixture cross_pattern(){return quartet("cross-pattern-coherence","AA","AA","AC","CA","CC");}
inline fixture outside_fixed_minimum(){auto f=quartet("outside-fixed-minimum","A","A","A","C","C");f.states[1]="C";f.states[3]="C";return f;}
inline fixture star(bool binary=false){fixture f{binary?"binary-resolution":"native-four-way","A",binary?8u:6u};add(f,0,1,0);
  if(binary){add(f,1,2,0);add(f,1,3,1);add(f,2,4,0);add(f,2,5,1);add(f,3,6,0);add(f,3,7,1);}else for(size_t i=0;i<4;++i)add(f,1,2+i,i);
  const size_t first=binary?4:2;const char* names[]{"a","b","c","d"};const char* states[]{"A","A","C","C"};
  for(size_t i=0;i<4;++i){f.states[first+i]=states[i];f.names[first+i]=names[i];}return f;}
inline fixture unary(){fixture f{"unary-UA-once","A",4};add(f,0,1,0);add(f,1,2,0);add(f,2,3,0);f.states[3]="C";f.names[3]="only";return f;}
inline fixture weighted_reference_classes(){fixture f{"reference-aware-column-weights","ACAAAC",5};add(f,0,1,0);add(f,1,2,0);add(f,1,3,1);add(f,1,4,2);
  f.states[2]=f.states[3]="CCCCCC";f.states[4]="AAAAAA";f.names[2]="left";f.names[3]="middle";f.names[4]="right";return f;}
inline fixture nested_shared(){fixture f{"nested-choices-shared-internal","A",13};
  add(f,0,1,0);add(f,0,2,0);add(f,1,3,0);add(f,1,4,1);add(f,2,3,0);add(f,2,5,1);
  add(f,3,6,0);add(f,3,7,0);add(f,3,10,1);add(f,4,11,0);add(f,4,12,1);
  add(f,5,4,0);add(f,6,9,0);add(f,7,8,0);add(f,8,9,0);
  const char* states[]{"A","C","G","T"};const char* names[]{"a","b","c","d"};
  for(size_t i=0;i<4;++i){f.states[9+i]=states[i];f.names[9+i]=names[i];}return f;}
// The two included inputs are (bad-left,good-right) and (good-left,bad-right).
// Their union also displays (good-left,good-right), strictly better than both.
inline fixture recombination(){fixture f{"recombination-beats-both-inputs","A",22};add(f,0,1,0);
  add(f,1,2,0);add(f,1,3,0);add(f,1,4,1);add(f,1,5,1);
  for(size_t g=0;g<2;++g){const size_t good=2+2*g,bad=good+1,p=6+4*g,l=14+4*g;
    add(f,good,p,0);add(f,good,p+1,1);add(f,bad,p+2,0);add(f,bad,p+3,1);
    add(f,p,l,0);add(f,p,l+1,1);add(f,p+1,l+2,0);add(f,p+1,l+3,1);
    add(f,p+2,l,0);add(f,p+2,l+2,1);add(f,p+3,l+1,0);add(f,p+3,l+3,1);}
  const char* names[]{"a","b","c","d","e","f","g","h"};
  for(size_t i=0;i<8;++i){f.states[14+i]=(i%4<2)?"A":"C";f.names[14+i]=names[i];}return f;}
} // namespace native_chart_test
