#pragma once
// Independent exact-count family: each disjoint named-leaf clade chooses
// between two DISTINCT unary paths. No parent has a duplicate child.
#include <ogi_phylo/sampling_view.hpp>
namespace counted_guard_test {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20;
inline bool emit(size_t choices,bool irrelevant,graph& g,const load_options& o,error& e){
  if(!choices||choices>64)return false;
  const uint64_t prefix=irrelevant?3:2,bad=irrelevant?2:1,leaf=prefix+2*choices;
  const uint64_t nodes=prefix+3*choices,edges=(irrelevant?2:1)+(irrelevant?5:4)*choices;
  if(!g.initialize({.nodes=nodes,.edges=edges,.mutations=irrelevant?1u:0u,.alleles=irrelevant?1u:0u,
      .strings=3+3*choices,.samples=choices},o,e))return false;
  g.strings[0]=g.strings[1]=g.strings[2]='A';g.reference_sequence={0,3};
  for(size_t i=0;i<choices;++i){const auto offset=3+3*i;g.strings[offset]='L';
    g.strings[offset+1]=uint8_t('0'+i/10);g.strings[offset+2]=uint8_t('0'+i%10);g.samples[i]={offset,3};
    auto& n=g.nodes[leaf+i];n.samples_begin=i;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=g.samples[i];}
  for(uint64_t i=0;i<nodes;++i)g.nodes[i].source_id=int64_t(1000+i);
  uint64_t at{};const auto add=[&](uint64_t p,uint64_t c,uint64_t clade){const auto id=at++;
    g.edges[id]={.source_id=int64_t(2000+id),.parent=p,.child=c,.clade=clade,.mutation_begin=irrelevant&&id>1?1u:0u,.weight=id?float(id):-0.0f};};
  add(0,irrelevant?1:bad,0);
  if(irrelevant){add(0,bad,0);g.edges[1].mutation_count=1;
    // A real stored no-op record makes this entire 2^64 subtree cost1,
    // while the direct good root costs0. All absolute genotypes remain AAA.
    g.mutations[0]={.position=1,.parent=0,.reference=0,.has_reference=true,.alleles_begin=0,.allele_count=1};g.alleles[0]=0;
    for(size_t i=0;i<choices;++i)add(1,leaf+i,i);}
  for(size_t i=0;i<choices;++i){const auto a=prefix+2*i;add(bad,a,i);add(bad,a+1,i);}
  for(size_t i=0;i<choices;++i){const auto a=prefix+2*i;add(a,leaf+i,0);add(a+1,leaf+i,0);}
  return at==edges&&finalize_graph(g,o,e);
}
inline bool all_a(const graph& g,size_t leaves,memory_budget& scratch,error& e){
  sampling_consumer_metrics c{};return consume_sample(g,c,e)&&c.leaves==leaves&&!c.mutations&&!c.genome_entries&&
    validate_semantics(g,{.memory=&scratch},e)&&validate_semantics_dense(g,{.memory=&scratch},e);
}
} // namespace counted_guard_test
