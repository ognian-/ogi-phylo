#pragma once
// Literal costs and physical-tree listings, independent of producer DP.
#include "uniform_minimum_fixture.hpp"
namespace ua_free_sampling_test {
using namespace ogi_phylo;
namespace mt=minimum_test;
namespace um=uniform_minimum_test;
enum class kind { reversal,tied,boundary,cdf };
inline mt::model model(kind which) {
  if (which==kind::cdf) { auto m=um::model(um::variant::four); m.state[0][0]=1; return m; }
  mt::model m{}; m.nodes=7; for (unsigned p=0;p<3;++p) m.state[1][p]=1;
  for (unsigned n=3;n<5;++n) for (unsigned p=0;p<3;++p) m.state[n][p]=1;
  if (which!=kind::tied) m.state[5][0]=1;
  if (which==kind::boundary) m.state[0][0]=2;
  for (unsigned n=3;n<7;++n) m.name[n]=uint8_t('a'+n-3);
  mt::add(m,0,1,0,-0.0f); mt::add(m,0,2,0,-19.25f);
  for (uint64_t root=1;root<3;++root) for (uint64_t leaf=3;leaf<7;++leaf)
    mt::add(m,root,leaf,leaf-3,float(root*8+leaf)/2); return m;
}
inline uint64_t node_id(const mt::model& m,uint64_t logical,bool reorder) {
  constexpr uint64_t permutation[]{6,3,1,5,2,0,4};
  return reorder && m.nodes==7 ? permutation[logical] : logical;
}
inline uint64_t edge_id(const mt::model& m,uint64_t logical,bool reorder) { return reorder ? m.edges-1-logical : logical; }
inline load_options options(memory_budget& memory,storage_backend storage=storage_backend::chain,
                            genome_mode genomes=genome_mode::shared,const graph* source=nullptr) {
  load_options o{.memory=&memory,.storage=storage,.genomes=genomes,.workers=1,.max_nodes=128,.max_edges=512};
  if (source) o.root_boundary={&source->genome_storage,source->nodes[source->root].genome}; return o;
}
inline bool emit(const mt::model& m,graph& g,const load_options& requested,error& e,bool reorder=false,bool noops=false) {
  memory_budget boundary_memory{8*mt::mib}; storage_pool pool{}; genome_store boundary{}; genome_handle seed{};
  if (!pool.initialize(boundary_memory,storage_backend::chain,e) || !boundary.initialize(boundary_memory,pool,genome_mode::shared,e)) return false;
  genome_entry entries[3]{}; size_t size{};
  for (int32_t p=1;p<=3;++p) if (m.state[0][p-1]) entries[size++]={p,m.state[0][p-1]};
  if (!boundary.from_entries(entries,size,seed,e)) return false;
  auto o=requested; if (size) o.root_boundary={&boundary,seed};
  uint64_t mutations=noops ? 2 : 0,alleles=noops ? 3 : 0,samples{};
  for (uint64_t n=0;n<m.nodes;++n) samples+=bool(m.name[n]);
  for (uint64_t a=0;a<m.edges;++a) for (unsigned p=0;p<3;++p) if (m.state[m.arcs[a].parent][p]!=m.state[m.arcs[a].child][p]) { ++mutations; ++alleles; }
  if (!g.initialize({.nodes=m.nodes,.edges=m.edges,.mutations=mutations,.alleles=alleles,.strings=64,.samples=samples,.annotations=2},o,e)) return false;
  for (uint64_t i=0;i<64;++i) g.strings[i]='.';
  memcpy(&g.strings[0],"AAAref",6); memcpy(&g.strings[32],"abcd",4); memcpy(&g.strings[40],"tagxy(.)",8);
  g.reference_sequence={0,3}; g.reference_id={3,3}; g.newick={45,3};
  for (uint64_t n=0;n<samples;++n) g.samples[n]={32+n,1}; g.annotations[0]={40,3}; g.annotations[1]={43,2};
  for (uint64_t n=0;n<m.nodes;++n) {
    auto& out=g.nodes[ua_free_sampling_test::node_id(m,n,reorder)]; g.strings[10+n]=uint8_t('A'+n); out.source_id=int64_t(9000+31*n);
    out.label={10+n,1}; out.annotations_begin=n%2; out.annotation_count=1;
    if (m.name[n]) { out.samples_begin=m.name[n]-'a'; out.sample_count=1; out.compat_sample_present=true; out.compat_sample=g.samples[out.samples_begin]; }
  }
  uint64_t mutation{},allele{};
  for (uint64_t a=0;a<m.edges;++a) {
    const auto& arc=m.arcs[a]; auto& edge=g.edges[ua_free_sampling_test::edge_id(m,a,reorder)];
    edge={.source_id=int64_t(70000+17*a),.parent=ua_free_sampling_test::node_id(m,arc.parent,reorder),.child=ua_free_sampling_test::node_id(m,arc.child,reorder),
      .clade=arc.clade,.mutation_begin=mutation,.weight=arc.weight};
    const auto append=[&](unsigned p,int32_t from,int32_t to,uint64_t count) {
      g.mutations[mutation++]={.position=int32_t(p+1),.parent=from,.reference=0,.has_reference=true,.alleles_begin=allele,.allele_count=count,.chromosome={40,3}};
      for (uint64_t i=0;i<count;++i) g.alleles[allele++]=i ? int32_t((to+i)%4) : to; ++edge.mutation_count;
    };
    // Two UA no-op records remain raw payload, including unused alleles.
    if (noops && !a) { append(2,0,0,0); append(2,0,0,3); }
    for (unsigned p=0;p<3;++p) if (m.state[arc.parent][p]!=m.state[arc.child][p])
      append(p,m.state[arc.parent][p],m.state[arc.child][p],1);
  }
  return mutation==mutations && allele==alleles && finalize_graph(g,o,e);
}
struct oracle {
  mt::worlds worlds{}; uint64_t minimum{},optimal{};
  bool nodes[mt::node_cap]{},edges[mt::edge_cap]{};
  bool initialize(const graph& source,bool exclude) {
    *this={}; if (!worlds.enumerate(source)) return false; minimum=mt::none;
    for (uint64_t i=0;i<worlds.count;++i) {
      auto& tree=worlds.values[i]; uint64_t objective{};
      for (uint64_t j=0;j<tree.edge_count;++j) { const auto& edge=source.edges[tree.edges[j]];
        if (!exclude || edge.parent!=source.root) objective+=edge.mutation_count; }
      tree.cost=objective; if (objective<minimum) minimum=objective;
    }
    for (uint64_t i=0;i<worlds.count;++i) if (worlds.values[i].cost==minimum) {
      ++optimal; for (uint64_t n=0;n<worlds.values[i].node_count;++n) nodes[worlds.values[i].nodes[n]]=true;
      for (uint64_t j=0;j<worlds.values[i].edge_count;++j) edges[worlds.values[i].edges[j]]=true;
    }
    return optimal!=0;
  }
  bool choose(const graph& source,kind which,uint64_t id,bool counted,mt::tree& out) const {
    return which==kind::cdf ? um::oracle(source,worlds,um::variant::four,id,counted,out) : mt::oracle(source,worlds,1979,id,out);
  }
};
inline uint64_t fitch_score(const mt::model& m) {
  uint64_t total{};
  for (unsigned p=0;p<3;++p) { uint64_t best=mt::none;
    for (unsigned state=0;state<4;++state) { uint64_t cost=m.state[0][p]!=state;
      for (uint64_t n=0;n<m.nodes;++n) if (m.name[n]) cost+=m.state[n][p]!=state;
      if (cost<best) best=cost; } total+=best; }
  return total;
}
} // namespace ua_free_sampling_test
