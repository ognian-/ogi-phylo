#pragma once
#include <ogi_phylo/fitch.hpp>
#include <stdio.h>

namespace fitch_test {
using namespace ogi_phylo;
constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra};
constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};
constexpr bool booleans[]{false,true};
constexpr uint64_t label_bytes=17001, strings_bytes=32+label_bytes;
constexpr uint64_t permutation[]{3,5,1,4,0,2};
constexpr int32_t states[6][6]{{0,1,2,3,0,0},{2,3,1,0,3,1},
  {0,1,1,3,0,1},{0,1,1,3,0,1},{1,2,1,3,0,1},{1,2,1,3,0,1}};
inline uint64_t runtime(uint64_t n,bool reordered){return reordered?permutation[n]:n;}
inline int32_t reference(uint8_t c){switch(c){case'A':case'a':return 0;case'C':case'c':return 1;
  case'G':case'g':return 2;case'T':case't':return 3;default:return 0;}}
inline int32_t base(const graph& g,uint64_t n,int32_t position){
  auto cursor=g.genome_storage.begin(g.nodes[n].genome);genome_entry e{};
  while(g.genome_storage.next(cursor,e))if(e.position==position)return e.base;
  return reference(g.strings[g.reference_sequence.offset+uint64_t(position-1)]);
}
inline bool fixture(graph& g,const load_options& o,error& err,bool reordered=false){
  if(!g.initialize({.nodes=6,.edges=5,.mutations=35,.alleles=60,.strings=strings_bytes,.samples=5,.annotations=2},o,err))return false;
  for(uint64_t i=0;i<strings_bytes;++i)g.strings[i]=uint8_t((i*37)%251);
  for(uint64_t p=0;p<6;++p)g.strings[p]=uint8_t("aCgTNx"[p]);g.reference_sequence={0,6};g.reference_id={6,7};g.newick={13,3};
  g.samples[0]={16,3};g.samples[1]={16,3};g.samples[2]={19,2};g.samples[3]={32,label_bytes};g.samples[4]={19,2};
  g.annotations[0]={19,2};g.annotations[1]={32,label_bytes};
  for(uint64_t n=0;n<6;++n){auto& out=g.nodes[runtime(n,reordered)];out.source_id=n%2?-17:991;
    out.label={32,label_bytes};out.annotations_begin=n%2;out.annotation_count=1;
    if(n>=2){out.samples_begin=n-2;out.sample_count=n==5?2:1;out.compat_sample_present=true;out.compat_sample=g.samples[n-2];}}
  uint64_t m{},a{};
  for(uint64_t e=0;e<5;++e){uint64_t parent=e?1:0,child=e?e+1:1;
    auto& edge=g.edges[reordered?4-e:e];edge={.source_id=e%2?-99:711,.parent=runtime(parent,reordered),
      .child=runtime(child,reordered),.clade=e?e-1:0,.mutation_begin=m,.mutation_count=7,.weight=e?float(e+1):-0.0f};
    g.mutations[m++]={.position=6,.parent=states[parent][5],.reference=3,.has_reference=true,.alleles_begin=a,.chromosome={19,2}};
    for(uint64_t p=6;p-- >0;){g.mutations[m++]={.position=int32_t(p+1),.parent=states[parent][p],.reference=3,
      .has_reference=true,.alleles_begin=a,.allele_count=2,.chromosome={19,2}};
      g.alleles[a++]=states[child][p];g.alleles[a++]=(states[child][p]+1)%4;}}
  return finalize_graph(g,o,err);
}
inline bool same_text(const graph& a,text_ref x,const graph& b,text_ref y){
  if(x.size!=y.size)return false;for(uint64_t i=0;i<x.size;++i)if(a.strings[x.offset+i]!=b.strings[y.offset+i])return false;return true;
}
// Independent dense-by-reference Sankoff oracle. Tests only: tiny bounded input.
inline bool oracle(const graph& source,buffer<int32_t>& assigned,uint64_t& score,uint64_t& ua,error& err){
  const auto n=source.nodes.size(),sites=source.reference_sequence.size;score=ua=0;
  if(!assigned.resize(size_t(n*sites),err))return false;
  memory_budget oracle_memory{uint64_t{32}<<20};buffer<uint64_t> costs{oracle_memory,true};buffer<uint8_t> masks{oracle_memory,true};
  if(!costs.resize(size_t(n*4),err)||!masks.resize(size_t(n),err))return false;
  for(uint64_t p=0;p<sites;++p){
    for(uint64_t j=n;j-- >0;){const auto id=source.topological[j];const auto& node=source.nodes[id];
      uint64_t minimum=__UINT64_MAX__;uint8_t mask{};
      for(int32_t b=0;b<4;++b){uint64_t c{};
        if(node.kind==node_kind::leaf)c=base(source,id,int32_t(p+1))==b?0:1000000000;
        else for(uint64_t k=0;k<node.outgoing_count;++k){const auto child=source.edges[source.outgoing[node.outgoing_begin+k]].child;
          uint64_t best=__UINT64_MAX__;for(int32_t d=0;d<4;++d){auto v=costs[size_t(child*4+uint64_t(d))]+uint64_t(b!=d);if(v<best)best=v;}c+=best;}
        costs[size_t(id*4+uint64_t(b))]=c;if(c<minimum){minimum=c;mask=uint8_t(1u<<b);}else if(c==minimum)mask|=uint8_t(1u<<b);}
      masks[size_t(id)]=mask;}
    const auto ref=reference(source.strings[source.reference_sequence.offset+p]);score+=costs[size_t(source.root*4+uint64_t(ref))];
    for(uint64_t j=0;j<n;++j){const auto id=source.topological[j];int32_t chosen=ref;
      if(id!=source.root){const auto incoming=source.incoming[source.nodes[id].incoming_begin];const auto parent=source.edges[incoming].parent;
        chosen=assigned[size_t(parent*sites+p)];if(!(masks[size_t(id)]&(1u<<chosen))){chosen=0;while(!(masks[size_t(id)]&(1u<<chosen)))++chosen;}}
      assigned[size_t(id*sites+p)]=chosen;}
    for(uint64_t e=0;e<source.edges.size();++e)if(source.edges[e].parent==source.root)
      ua+=uint64_t(assigned[size_t(source.edges[e].parent*sites+p)]!=assigned[size_t(source.edges[e].child*sites+p)]);
  }return true;
}
inline bool payload(const graph& source,const graph& out){
  if(out.nodes.size()!=source.nodes.size()||out.edges.size()!=source.edges.size()||out.root!=source.root||out.newick.size||
    !same_text(source,source.reference_sequence,out,out.reference_sequence)||!same_text(source,source.reference_id,out,out.reference_id))return false;
  for(uint64_t i=0;i<source.nodes.size();++i){const auto& a=source.nodes[i];const auto& b=out.nodes[i];
    if(a.source_id!=b.source_id||a.kind!=b.kind||a.sample_count!=b.sample_count||a.annotation_count!=b.annotation_count||
      a.compat_sample_present!=b.compat_sample_present||!same_text(source,a.label,out,b.label)||!same_text(source,a.compat_sample,out,b.compat_sample))return false;
    for(uint64_t j=0;j<a.sample_count;++j)if(!same_text(source,source.samples[a.samples_begin+j],out,out.samples[b.samples_begin+j]))return false;
    for(uint64_t j=0;j<a.annotation_count;++j)if(!same_text(source,source.annotations[a.annotations_begin+j],out,out.annotations[b.annotations_begin+j]))return false;}
  for(uint64_t i=0;i<source.edges.size();++i){const auto& a=source.edges[i];const auto& b=out.edges[i];uint32_t x{},y{};memcpy(&x,&a.weight,4);memcpy(&y,&b.weight,4);
    if(a.source_id!=b.source_id||a.parent!=b.parent||a.child!=b.child||a.clade!=b.clade||x!=y)return false;}
  return true;
}
inline bool exact(const graph& source,const graph& out,uint64_t& score,uint64_t& ua,error& err){
  memory_budget scratch{uint64_t{32}<<20};buffer<int32_t> assigned{scratch,true};if(!oracle(source,assigned,score,ua,err)||!payload(source,out))return false;
  const auto sites=source.reference_sequence.size;
  for(uint64_t n=0;n<source.nodes.size();++n)for(uint64_t p=0;p<sites;++p)
    if(base(out,n,int32_t(p+1))!=assigned[size_t(n*sites+p)])return false;
  uint64_t changes{};
  for(uint64_t e=0;e<out.edges.size();++e){const auto& edge=out.edges[e];uint64_t cursor{};
    for(uint64_t p=0;p<sites;++p){const auto a=assigned[size_t(edge.parent*sites+p)],b=assigned[size_t(edge.child*sites+p)];if(a==b)continue;
      if(cursor>=edge.mutation_count)return false;const auto& m=out.mutations[edge.mutation_begin+cursor++];
      if(m.position!=int32_t(p+1)||m.parent!=a||!m.has_reference||m.reference!=reference(out.strings[out.reference_sequence.offset+p])||m.allele_count!=1||
        out.alleles[m.alleles_begin]!=b||m.chromosome.size)return false;++changes;}
    if(cursor!=edge.mutation_count)return false;}
  return changes==score&&out.mutations.size()==score&&out.alleles.size()==score;
}
struct frozen {
  uint8_t* bytes{};size_t count{};uint64_t live{},allocations{},copies{};graph_metrics metrics{};genome_metrics genomes{};
  static size_t size(const graph& g){return size_t(g.nodes.size()*sizeof(node)+g.edges.size()*sizeof(edge)+g.mutations.size()*sizeof(mutation)+g.alleles.size()*4+
    g.strings.size()+g.samples.size()*sizeof(text_ref)+g.annotations.size()*sizeof(text_ref)+(g.incoming.size()+g.outgoing.size()+g.topological.size())*8);}
  void transfer(const graph& g,uint8_t* destination,bool& same)const{size_t at{};
    auto part=[&](const auto& table){for(uint64_t i=0;i<table.size();++i){if(destination)memcpy(destination+at,&table[i],sizeof(table[i]));else if(memcmp(bytes+at,&table[i],sizeof(table[i])))same=false;at+=sizeof(table[i]);}};
    part(g.nodes);part(g.edges);part(g.mutations);part(g.alleles);part(g.strings);part(g.samples);part(g.annotations);part(g.incoming);part(g.outgoing);part(g.topological);}
  explicit frozen(const graph& g):count{size(g)},live{g.memory->current()},allocations{g.memory->allocation_count()},copies{g.memory->tracked_copy_bytes()},metrics{g.metrics},genomes{g.genome_storage.metrics()}{
    bytes=static_cast<uint8_t*>(malloc(count));bool same=true;transfer(g,bytes,same);}
  ~frozen(){free(bytes);}
  bool unchanged(const graph& g)const{bool same=size(g)==count;if(same)transfer(g,nullptr,same);
    return same&&live==g.memory->current()&&allocations==g.memory->allocation_count()&&copies==g.memory->tracked_copy_bytes()&&
      !memcmp(&metrics,&g.metrics,sizeof(metrics))&&!memcmp(&genomes,&g.genome_storage.metrics(),sizeof(genomes));}
};
} // namespace fitch_test
