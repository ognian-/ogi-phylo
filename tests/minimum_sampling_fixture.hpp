#pragma once
// Tiny, exhaustive test-only worlds. No production cost/selection kernel builds
// the oracle: enumerate every embedded tree, then filter its literal record sum.
#include "sampling_fixture.hpp"
#include "fitch_fixture.hpp"
namespace minimum_test {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
constexpr size_t node_cap=16,edge_cap=32,world_cap=8;
struct arc { uint64_t parent{},child{},clade{}; float weight{}; };
struct model { uint64_t nodes{},edges{}; uint8_t state[node_cap][3]{},name[node_cap]{}; arc arcs[edge_cap]{}; };
inline void add(model& m,uint64_t p,uint64_t c,uint64_t clade,float weight) { m.arcs[m.edges++]={p,c,clade,weight}; }
inline model trap(bool boundary=false) {
  model m{}; m.nodes=8; m.state[0][0]=boundary ? 1 : 0;
  m.state[3][1]=m.state[4][1]=m.state[5][1]=m.state[6][1]=1; m.state[6][0]=1;
  m.name[5]='a'; m.name[6]='b'; m.name[7]='c';
  add(m,0,1,0,99); add(m,1,2,0,-9); add(m,1,3,0,99); add(m,1,4,0,100); add(m,1,7,1,-0.0f);
  add(m,2,5,0,1); add(m,2,6,1,2); add(m,3,5,0,3); add(m,3,6,1,4); add(m,4,5,0,5); add(m,4,6,1,6); return m;
}
inline model tied() {
  model m{}; m.nodes=9; m.name[6]='a'; m.name[7]='b'; m.name[8]='c';
  add(m,0,1,0,-0.0f); add(m,0,2,0,999); add(m,1,6,0,1); add(m,1,7,1,2); add(m,1,8,2,3);
  add(m,2,3,0,4); add(m,2,4,0,5); add(m,2,8,1,6); add(m,3,5,0,7); add(m,4,5,0,8);
  add(m,5,6,0,9); add(m,5,7,1,10); return m;
}
inline uint64_t node_id(const model& m,uint64_t n,bool reorder) { return reorder && n ? m.nodes-n : n; }
inline uint64_t edge_id(const model& m,uint64_t e,bool reorder) { return reorder ? m.edges-1-e : e; }
inline bool emit(const model& m,graph& g,const load_options& requested,error& err,bool records=false,bool reorder=false) {
  if (m.nodes>node_cap || m.edges>edge_cap || (records && m.nodes!=8)) return false;
  memory_budget boundary_memory{8*mib}; storage_pool boundary_pool{}; genome_store boundary{}; genome_handle seed{};
  if (!boundary_pool.initialize(boundary_memory,storage_backend::chain,err) || !boundary.initialize(boundary_memory,boundary_pool,genome_mode::shared,err)) return false;
  genome_entry entries[3]{}; size_t count{};
  for (int32_t p=1;p<=3;++p) if (m.state[0][p-1]) entries[count++]={p,m.state[0][p-1]};
  if (!boundary.from_entries(entries,count,seed,err)) return false;
  auto options=requested; if (count) options.root_boundary={&boundary,seed};
  uint64_t mutations=records ? 2 : 0,alleles=records ? 5 : 0;
  for (uint64_t e=0;e<m.edges;++e) for (unsigned p=0;p<3;++p) if (m.state[m.arcs[e].parent][p]!=m.state[m.arcs[e].child][p]) { ++mutations; ++alleles; }
  if (!g.initialize({.nodes=m.nodes,.edges=m.edges,.mutations=mutations,.alleles=alleles,.strings=64,.samples=3,.annotations=2},options,err)) return false;
  for (uint64_t i=0;i<64;++i) g.strings[i]='.';
  memcpy(&g.strings[0],"AAAref",6); memcpy(&g.strings[32],"abc",3); memcpy(&g.strings[40],"tagxy(.)",8);
  g.reference_sequence={0,3}; g.reference_id={3,3}; g.newick={45,3};
  for (uint64_t i=0;i<3;++i) g.samples[i]={32+i,1}; g.annotations[0]={40,3}; g.annotations[1]={43,2};
  for (uint64_t n=0;n<m.nodes;++n) { const auto runtime=node_id(m,n,reorder); auto& out=g.nodes[runtime];
    g.strings[10+n]=uint8_t('A'+n); out.source_id=int64_t(9000+n*31); out.label={10+n,1}; out.annotations_begin=n%2; out.annotation_count=1;
    if (m.name[n]) { out.samples_begin=m.name[n]-'a'; out.sample_count=1; out.compat_sample_present=true; out.compat_sample=g.samples[out.samples_begin]; }
  }
  uint64_t mutation{},allele{};
  for (uint64_t e=0;e<m.edges;++e) { const auto& input=m.arcs[e]; auto& out=g.edges[edge_id(m,e,reorder)];
    out={.source_id=int64_t(70000+17*e),.parent=node_id(m,input.parent,reorder),.child=node_id(m,input.child,reorder),.clade=input.clade,.mutation_begin=mutation,.weight=input.weight};
    auto append=[&](unsigned p,int32_t from,int32_t to,unsigned n) {
      g.mutations[mutation++]={.position=int32_t(p+1),.parent=from,.reference=0,.has_reference=true,.alleles_begin=allele,.allele_count=n,.chromosome={40,3}};
      for (unsigned a=0;a<n;++a) g.alleles[allele++]=a ? int32_t((to+a)%4) : to; ++out.mutation_count;
    };
    // Two no-op RECORDS are not endpoint changes; first-allele semantics retain A.
    if (records && !e) { append(2,0,0,0); append(2,0,0,3); }
    for (unsigned p=0;p<3;++p) if (m.state[input.parent][p]!=m.state[input.child][p])
      append(p,m.state[input.parent][p],m.state[input.child][p],records && e==2 ? 3 : 1);
  }
  return mutation==mutations && allele==alleles && finalize_graph(g,options,err);
}
struct tree {
  uint64_t nodes[node_cap]{},edges[edge_cap]{},node_count{},edge_count{},cost{};
  uint64_t draws{},clades{},choice_groups{},examined{},signature{};
};
struct worlds {
  tree values[world_cap]{}; uint64_t count{};
  bool expand(const graph& source,tree value,uint64_t head,uint64_t begin) {
    if (head==value.node_count) { if (count==world_cap) return false; values[count++]=value; return true; }
    const auto& parent=source.nodes[value.nodes[head]];
    if (begin==parent.outgoing_count) return expand(source,value,head+1,0);
    uint64_t end=begin+1; const auto clade=source.edges[source.outgoing[parent.outgoing_begin+begin]].clade;
    while (end<parent.outgoing_count && source.edges[source.outgoing[parent.outgoing_begin+end]].clade==clade) ++end;
    for (uint64_t k=begin;k<end;++k) { const auto edge=source.outgoing[parent.outgoing_begin+k]; const auto& selected=source.edges[edge]; auto next=value;
      if (next.node_count==node_cap || next.edge_count==edge_cap) return false;
      for (uint64_t n=0;n<next.node_count;++n) if (next.nodes[n]==selected.child) return false;
      next.nodes[next.node_count++]=selected.child; next.edges[next.edge_count++]=edge;
      if (!checked_add(next.cost,selected.mutation_count,next.cost) || !expand(source,next,head,end)) return false;
    }
    return true;
  }
  bool enumerate(const graph& source) { count=0; tree first{}; first.nodes[first.node_count++]=source.root; return expand(source,first,0,0); }
  uint64_t minimum() const { uint64_t best=none; for (uint64_t i=0;i<count;++i) if (values[i].cost<best) best=values[i].cost; return best; }
  bool eligible(uint64_t edge) const {
    const auto best=minimum(); for (uint64_t i=0;i<count;++i) if (values[i].cost==best) for (uint64_t e=0;e<values[i].edge_count;++e) if (values[i].edges[e]==edge) return true;
    return false;
  }
};
inline uint64_t mix(uint64_t x) { x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL; x=(x^(x>>27))*0x94d049bb133111ebULL; return x^(x>>31); }
inline bool oracle(const graph& source,const worlds& all,uint64_t seed,uint64_t id,tree& result,bool minimum=true) {
  constexpr uint64_t increment=0x9e3779b97f4a7c15ULL,prime=0x100000001b3ULL;
  result={}; result.nodes[result.node_count++]=source.root; result.signature=(0xcbf29ce484222325ULL^source.root)*prime;
  uint64_t state=seed^mix(id+increment);
  for (uint64_t head=0;head<result.node_count;++head) { const auto& n=source.nodes[result.nodes[head]];
    for (uint64_t begin=0;begin<n.outgoing_count;) { uint64_t end=begin+1,eligible[edge_cap]{},count{};
      const auto clade=source.edges[source.outgoing[n.outgoing_begin+begin]].clade;
      while (end<n.outgoing_count && source.edges[source.outgoing[n.outgoing_begin+end]].clade==clade) ++end;
      for (uint64_t k=begin;k<end;++k) { const auto edge=source.outgoing[n.outgoing_begin+k]; if (!minimum || all.eligible(edge)) eligible[count++]=edge; }
      if (!count || result.node_count==node_cap || result.edge_count==edge_cap) return false;
      ++result.clades; result.examined+=end-begin; uint64_t selected{};
      if (count>1) { ++result.choice_groups; uint64_t draw{}; do { state+=increment; draw=mix(state); ++result.draws; } while (draw<(uint64_t{0}-count)%count); selected=draw%count; }
      const auto edge=eligible[selected]; result.edges[result.edge_count++]=edge; result.nodes[result.node_count++]=source.edges[edge].child;
      result.signature=(result.signature^edge)*prime; if (!checked_add(result.cost,source.edges[edge].mutation_count,result.cost)) return false; begin=end;
    }
  }
  return true;
}
inline bool exact(const graph& source,const graph& output,const tree& expected) {
  if (output.nodes.size()!=expected.node_count || output.edges.size()!=expected.edge_count || output.mutations.size()!=expected.cost || !sampling_test::exact_payloads(source,output)) return false;
  for (uint64_t n=0;n<expected.node_count;++n) {
    if (output.nodes[n].source_id!=int64_t(expected.nodes[n])) return false;
    auto a=source.genome_storage.begin(source.nodes[expected.nodes[n]].genome),b=output.genome_storage.begin(output.nodes[n].genome);
    for (;;) { genome_entry x{},y{}; const bool ax=source.genome_storage.next(a,x),by=output.genome_storage.next(b,y); if (ax!=by) return false; if (!ax) break; if (x.position!=y.position || x.base!=y.base) return false; }
  }
  for (uint64_t e=0;e<expected.edge_count;++e) if (output.edges[e].source_id!=int64_t(expected.edges[e])) return false;
  return true;
}
inline bool observations(const sampling_metrics& observed,const tree& expected) {
  return observed.selected_nodes==expected.node_count && observed.selected_edges==expected.edge_count && observed.selected_mutations==expected.cost &&
    observed.rng_draws==expected.draws && observed.clades==expected.clades && observed.choice_groups==expected.choice_groups &&
    observed.source_edges_examined==expected.examined && observed.selection_signature==expected.signature;
}
} // namespace minimum_test
