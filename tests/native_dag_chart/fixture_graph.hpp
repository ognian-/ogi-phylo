#pragma once
#include "tiny_oracle.hpp"
#include <ogi_phylo/graph.hpp>

namespace native_chart_test {
using namespace ogi_phylo;
inline constexpr uint64_t mib=uint64_t{1}<<20;
inline load_options options(memory_budget& memory){return {.memory=&memory,.max_nodes=4096,.max_edges=16384};}
inline text_ref append_text(graph& g,size_t& at,const char* p,size_t n){
  NC_CHECK(at<=g.strings.size()&&n<=g.strings.size()-at);text_ref r{at,n};
  for(size_t i=0;i<n;++i)g.strings[at+i]=uint8_t(p[i]);at+=n;return r;}
inline void build_fixture(const fixture& f,memory_budget& memory,graph& g,error& err){
  size_t leaves{},strings=f.sites()+3+7*f.node_count,mutations{};
  for(size_t n=0;n<f.node_count;++n)if(f.leaf(n)){NC_CHECK(f.names[n]);++leaves;strings+=strlen(f.names[n]);}
  for(size_t e=0;e<f.edge_count;++e){const auto a=f.edges[e];for(size_t s=0;s<f.sites();++s)mutations+=f.sequence(a.parent)[s]!=f.sequence(a.child)[s];}
  NC_CHECK(g.initialize({.nodes=f.node_count,.edges=f.edge_count,.mutations=mutations,.alleles=mutations,
    .strings=strings,.samples=leaves,.annotations=f.node_count},options(memory),err));
  size_t text{},sample{},mutation_index{};
  g.reference_sequence=append_text(g,text,f.reference,f.sites());g.reference_id=append_text(g,text,"ref",3);
  for(size_t n=0;n<f.node_count;++n){auto& out=g.nodes[n];out.source_id=int64_t(1000+n);
    const char label[]{'N',char('a'+n/26),char('a'+n%26)};
    const char annotation[]{'a','n',char('a'+n/26),char('a'+n%26)};
    out.label=append_text(g,text,label,sizeof label);out.annotations_begin=n;out.annotation_count=1;
    g.annotations[n]=append_text(g,text,annotation,sizeof annotation);
    if(f.leaf(n)){out.compat_sample_present=true;out.compat_sample=append_text(g,text,f.names[n],strlen(f.names[n]));
      out.samples_begin=sample;out.sample_count=1;g.samples[sample++]=out.compat_sample;}}
  for(size_t e=0;e<f.edge_count;++e){const auto a=f.edges[e];const size_t first=mutation_index;
    for(size_t s=0;s<f.sites();++s)if(f.sequence(a.parent)[s]!=f.sequence(a.child)[s]){
      g.mutations[mutation_index]={.position=int32_t(s+1),.parent=base(f.sequence(a.parent)[s]),
        .reference=base(f.reference[s]),.has_reference=true,.alleles_begin=mutation_index,.allele_count=1};
      g.alleles[mutation_index++]=base(f.sequence(a.child)[s]);}
    g.edges[e]={.source_id=int64_t(2000+e),.parent=a.parent,.child=a.child,.clade=a.clade,
      .mutation_begin=first,.mutation_count=mutation_index-first,.weight=float(e)+0.25f};}
  NC_CHECK(text==strings&&sample==leaves&&mutation_index==mutations);
  NC_CHECK(finalize_graph(g,options(memory),err));NC_CHECK(validate_semantics(g,options(memory),err));
}
inline bool text_equal(const graph& a,text_ref x,const graph& b,text_ref y){
  if(x.size!=y.size)return false;for(uint64_t i=0;i<x.size;++i)if(a.strings[x.offset+i]!=b.strings[y.offset+i])return false;return true;}
inline uint64_t hash_bytes(uint64_t h,const void* ptr,size_t n){const auto* p=static_cast<const unsigned char*>(ptr);
  for(size_t i=0;i<n;++i){h^=p[i];h*=1099511628211ULL;}return h;}
inline uint64_t fingerprint(const graph& g){uint64_t h=1469598103934665603ULL;
  const auto table_hash=[&]<class T>(const table<T>& t){for(uint64_t i=0;i<t.size();++i)h=hash_bytes(h,&t[i],sizeof(T));};
  table_hash(g.nodes);table_hash(g.edges);table_hash(g.mutations);table_hash(g.alleles);table_hash(g.strings);
  table_hash(g.samples);table_hash(g.annotations);table_hash(g.outgoing);table_hash(g.incoming);table_hash(g.topological);
  h=hash_bytes(h,&g.root,sizeof(g.root));h=hash_bytes(h,&g.finalized,sizeof(g.finalized));
  h=hash_bytes(h,&g.reference_id,sizeof(g.reference_id));h=hash_bytes(h,&g.reference_sequence,sizeof(g.reference_sequence));
  h=hash_bytes(h,&g.plan,sizeof(g.plan));h=hash_bytes(h,&g.metrics,sizeof(g.metrics));return h;}
inline void exact_leaf_observations(const fixture& f,const graph& g,error& err){
  size_t found{};bool named[max_nodes]{};
  for(uint64_t n=0;n<g.nodes.size();++n)if(g.nodes[n].kind==node_kind::leaf){const auto& leaf=g.nodes[n];
    NC_CHECK(leaf.sample_count==1&&leaf.compat_sample_present);size_t source=f.node_count;
    for(size_t k=0;k<f.node_count;++k)if(f.leaf(k)&&g.text_equal(leaf.compat_sample,
      {reinterpret_cast<const uint8_t*>(f.names[k]),strlen(f.names[k])})){source=k;break;}
    NC_CHECK(source<f.node_count&&!named[source]);named[source]=true;++found;
    for(size_t s=0;s<f.sites();++s){bool present{};int32_t code{};
      NC_CHECK(g.genome_storage.lookup(leaf.genome,int32_t(s+1),present,code,err));
      NC_CHECK((present?code:base(char(g.strings[g.reference_sequence.offset+s])))==base(f.sequence(source)[s]));}
    auto cursor=g.genome_storage.begin(leaf.genome);genome_entry entry{};
    while(g.genome_storage.next(cursor,entry))NC_CHECK(entry.position>0&&uint64_t(entry.position)<=f.sites());}
  size_t expected{};for(size_t n=0;n<f.node_count;++n)expected+=f.leaf(n);NC_CHECK(found==expected);
  NC_CHECK(g.reference_sequence.size==f.sites());for(size_t s=0;s<f.sites();++s)NC_CHECK(g.strings[g.reference_sequence.offset+s]==f.reference[s]);
}
} // namespace native_chart_test
