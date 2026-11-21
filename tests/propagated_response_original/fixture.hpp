#pragma once
#include "../native_dag_chart/fixture_graph.hpp"
#include <ogi_phylo/dag_fitch_chart.hpp>

namespace propagated_response_original {
using namespace ogi_phylo;
using fixture = native_chart_test::fixture;
using native_chart_test::add;
using native_chart_test::base;
using native_chart_test::build_fixture;
using native_chart_test::fingerprint;
using native_chart_test::mib;
using native_chart_test::options;
inline const char*& stage = native_chart_test::stage;
#define PR_CHECK(x) NC_CHECK(x)
inline void require(bool ok, const error& err) {
  if (!ok) fprintf(stderr, "propagated_response error=%u offset=%llu message=%s\n",
                   unsigned(err.code), (unsigned long long)err.offset, err.message);
  PR_CHECK(ok);
}
enum literal_variant : unsigned {primary_a=1, expensive_ac=2, cheap_ac=4};

// Same observations in all variants: a,b=A; c,d=C. Parent1/group0 is the
// carrier, group1 a sibling. Responses: ((C,C),A,A)=A/B1, star=AC/B2,
// ((A,A),(C,C))=AC/B1. These are proper inside costs, without an incoming edge.
inline fixture literal_family(unsigned variants, char sibling='A') {
  PR_CHECK(variants && !(variants & ~7u));
  fixture f{"literal-propagated-response", "A", 7};
  add(f,0,1,0);
  const char* names[]{"a","b","c","d","outside"};
  const char* states[]{"A","A","C","C","A"};
  for(size_t k=0;k<5;++k){f.names[2+k]=names[k];f.states[2+k]=states[k];}
  f.states[6]=sibling=='A'?"A":sibling=='C'?"C":sibling=='G'?"G":"T";
  size_t cc{},aa{};
  if(variants & (primary_a|cheap_ac)){cc=f.node_count++;add(f,cc,4,0);add(f,cc,5,1);}
  if(variants & cheap_ac){aa=f.node_count++;add(f,aa,2,0);add(f,aa,3,1);}
  if(variants & primary_a){const auto root=f.node_count++;add(f,1,root,0);add(f,root,cc,0);add(f,root,2,1);add(f,root,3,2);}
  if(variants & expensive_ac){const auto root=f.node_count++;add(f,1,root,0);for(size_t k=0;k<4;++k)add(f,root,2+k,k);}
  if(variants & cheap_ac){const auto root=f.node_count++;add(f,1,root,0);add(f,root,aa,0);add(f,root,cc,1);}
  add(f,1,6,1);
  return f;
}
inline fixture weighted_family(unsigned variants, char sibling='A') {
  auto f=literal_family(variants,sibling);
  f.name="weighted-invariant-original-response";
  f.reference="AAAAAC";
  for(size_t n=0;n<f.node_count;++n)if(f.leaf(n)){
    const char old=f.sequence(n)[0];
    f.states[n]=old=='A'?"AAAACA":old=='C'?"CCCACC":old=='G'?"GGGACG":"TTTACT";
  }
  return f;
}
inline fixture literal_unary() {
  fixture f{"proper-unary-excludes-UA","A",4};
  add(f,0,1,0);add(f,1,2,0);add(f,2,3,0);
  f.names[3]="only";f.states[3]="C";return f;
}
// Same literal grammar/observations under unrelated runtime node/group IDs.
// The returned explicit old->new map is test input, never inferred from counts.
inline fixture permuted_fixture(const fixture& original,uint64_t* old_to_new){
  fixture f{original.name,original.reference,original.node_count};
  size_t group_counts[32]{};
  for(size_t n=0;n<original.node_count;++n){bool groups[64]{};
    for(size_t e=0;e<original.edge_count;++e)if(original.edges[e].parent==n){const auto g=original.edges[e].clade;if(!groups[g]){groups[g]=true;++group_counts[n];}}
    for(size_t g=0;g<group_counts[n];++g)PR_CHECK(groups[g]);
  }
  for(size_t n=0;n<original.node_count;++n){old_to_new[n]=n?original.node_count-n:0;
    f.names[old_to_new[n]]=original.names[n];f.states[old_to_new[n]]=original.states[n];}
  for(size_t e=0;e<original.edge_count;++e){const auto a=original.edges[e];
    PR_CHECK(a.clade<group_counts[a.parent]);
    add(f,old_to_new[a.parent],old_to_new[a.child],group_counts[a.parent]-1-a.clade);}
  return f;
}
inline fixture with_grandparent(fixture f,char far='A'){
  PR_CHECK(f.sites()==1);
  const size_t parent=f.node_count++,leaf=f.node_count++;
  PR_CHECK(f.node_count<=native_chart_test::max_nodes);
  size_t ua_edges{};for(size_t e=0;e<f.edge_count;++e)if(!f.edges[e].parent){f.edges[e].child=uint8_t(parent);++ua_edges;}
  PR_CHECK(ua_edges==1);add(f,parent,1,0);add(f,parent,leaf,1);
  f.names[leaf]="far";f.states[leaf]=far=='A'?"A":far=='C'?"C":far=='G'?"G":"T";return f;
}
inline fixture two_parent_paths(fixture f,uint64_t* parents){
  PR_CHECK(f.sites()==1);const size_t first=f.node_count;
  f=with_grandparent(f,'A');const size_t other=f.node_count++;
  PR_CHECK(f.node_count<=native_chart_test::max_nodes);f.states[other]="C";
  add(f,0,other,0);add(f,other,1,0);add(f,other,first+1,1);
  parents[0]=first;parents[1]=other;return f;
}
struct wide_family {
  fixture f;
  char reference[66]{},sequences[32][66]{};
  explicit wide_family(unsigned variants=primary_a|expensive_ac) : f(literal_family(variants)) {
    f.name="65-full-original-classes";
    for(size_t s=0;s<65;++s){
      reference[s]='A';const unsigned code=unsigned(s);
      for(size_t n=0;n<f.node_count;++n)if(f.leaf(n)){
        const size_t leaf=n-2;
        const unsigned state=leaf<4?((code>>(2*leaf))&3):0;
        sequences[n][s]="ACGT"[state];
      }
    }
    f.reference=reference;
    for(size_t n=0;n<f.node_count;++n)if(f.leaf(n))f.states[n]=sequences[n];
  }
};
inline dag_fitch_chart_limits chart_limits() {
  return {.max_work=1000000000,.max_combinations=100000,.max_states=100000,
          .max_patterns=1000,.max_nodes=4096,.max_edges=16384,.relaxation=false};
}
struct charted {
  memory_budget source_memory{64*mib};
  graph source;
  memory_budget owner{128*mib},scratch{64*mib};
  dag_fitch_chart chart;
  dag_fitch_chart_metrics metrics{};
  error err{};
  explicit charted(const fixture& f, dag_fitch_chart_limits limits=chart_limits()){
    build_fixture(f,source_memory,source,err);
    require(chart.initialize(source,source,owner,scratch,limits,metrics,err),err);
    if(metrics.initialized)require(chart.solve(scratch,metrics,err),err);
    PR_CHECK(!scratch.current());
  }
  void exact() const {PR_CHECK(metrics.completed&&metrics.optimal);}
};
} // namespace propagated_response_original
