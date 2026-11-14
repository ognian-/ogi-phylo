#pragma once
// Independent Original fixture. Public ordinary-SPR interfaces only.
#include <ogi_phylo/radius_spr_prefix.hpp>
#include "exact_source.hpp"
#include <stdio.h>

namespace promotion_original {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20, none=__UINT64_MAX__;
constexpr unsigned sites=9, bound=48, steps=4, packet_size=4;
constexpr uint8_t observations[4][sites]{
  {0,0,0,1,0,2,3,0,1},
  {0,1,1,1,2,2,0,0,3},
  {1,0,2,2,0,3,3,0,1},
  {1,1,3,3,2,3,0,0,3}
};
constexpr uint8_t boundary_bases[sites]{3,0,1,2,0,0,0,2,0};

struct tiny_node {
  uint64_t parent{none};
  uint64_t children[bound]{};
  unsigned degree{};
  int leaf{-1};
  bool active{};
};

// Topology and original observations originate here, independently of graph
// traversal, scorer discovery, support rows or reported numerical answers.
struct literal_tree {
  tiny_node nodes[bound]{};
  unsigned slots{}, live{};
  bool fixed{}, uniform{};
  bool initialize(bool polytomy,bool fixed_ua,bool all_reference) {
    *this={}; fixed=fixed_ua; uniform=all_reference;
    slots=live=polytomy ? 6 : 8;
    const uint64_t binary_parent[8]{none,0,1,1,2,2,3,3};
    const uint64_t poly_parent[6]{none,0,1,1,1,1};
    for (unsigned id=0;id<slots;++id) {
      nodes[id].active=true;
      nodes[id].parent=polytomy ? poly_parent[id] : binary_parent[id];
      if(id) { auto& p=nodes[nodes[id].parent]; p.children[p.degree++]=id; }
      if(id>=(polytomy ? 2u : 4u)) nodes[id].leaf=int(id-(polytomy ? 2u : 4u));
    }
    return true;
  }
  uint8_t base(unsigned leaf,unsigned position) const {
    return uniform ? 0 : observations[leaf][position];
  }
  uint8_t ua_base(unsigned position) const { return fixed ? boundary_bases[position] : 0; }
  void remove(uint64_t parent,uint64_t child) {
    auto& p=nodes[parent]; unsigned at=0;
    while(at<p.degree && p.children[at]!=child) ++at;
    if(at==p.degree) return;
    for(unsigned i=at+1;i<p.degree;++i) p.children[i-1]=p.children[i];
    --p.degree;
  }
  void add(uint64_t parent,uint64_t child) {
    auto& p=nodes[parent]; p.children[p.degree++]=child; nodes[child].parent=parent;
  }
  bool valid(uint64_t src,uint64_t dst) const {
    if(src>=slots || dst>=slots || !nodes[src].active || !nodes[dst].active ||
       !src || !dst || src==dst || src==nodes[0].children[0]) return false;
    const auto p=nodes[src].parent;
    if(nodes[p].degree==2 && (dst==p || nodes[dst].parent==p)) return false;
    for(auto n=dst;n!=none;n=nodes[n].parent) if(n==src) return false;
    return true;
  }
  bool apply(uint64_t src,uint64_t dst,uint64_t graft=none) {
    if(!valid(src,dst)) return false;
    if(graft==none) graft=slots;
    if(graft!=slots || slots>=bound) return false;
    const auto p=nodes[src].parent, dp=nodes[dst].parent;
    const bool suppress=nodes[p].degree==2;
    const auto grand=nodes[p].parent;
    const auto sibling=suppress ? nodes[p].children[nodes[p].children[0]==src ? 1 : 0] : none;
    remove(p,src); remove(dp,dst);
    if(suppress) { remove(grand,p); nodes[p].active=false; --live; add(grand,sibling); }
    nodes[graft]={}; nodes[graft].active=true; ++slots; ++live;
    add(dp,graft); add(graft,dst); add(graft,src);
    return true;
  }
  bool score(uint64_t& total,uint64_t& ua,uint8_t (&assigned)[bound][sites]) const {
    uint64_t order[bound]{0}; unsigned count=1;
    for(unsigned at=0;at<count;++at) for(unsigned c=0;c<nodes[order[at]].degree;++c) {
      if(count>=bound) return false;
      order[count++]=nodes[order[at]].children[c];
    }
    if(count!=live) return false;
    total=ua=0;
    for(unsigned position=0;position<sites;++position) {
      uint64_t costs[bound][4]{}; uint8_t optimum[bound]{};
      for(unsigned at=count;at-- >0;) {
        const auto id=order[at]; const auto& n=nodes[id]; uint64_t low=none;
        for(unsigned state=0;state<4;++state) {
          uint64_t cost=0;
          if(n.leaf>=0) cost=base(unsigned(n.leaf),position)==state ? 0 : 1000000;
          else for(unsigned c=0;c<n.degree;++c) {
            uint64_t child_low=none;
            for(unsigned child_state=0;child_state<4;++child_state) {
              const auto candidate=costs[n.children[c]][child_state]+uint64_t(state!=child_state);
              if(candidate<child_low) child_low=candidate;
            }
            cost+=child_low;
          }
          costs[id][state]=cost;
          if(cost<low) { low=cost; optimum[id]=uint8_t(1u<<state); }
          else if(cost==low) optimum[id]|=uint8_t(1u<<state);
        }
      }
      const auto fixed_state=ua_base(position); total+=costs[0][fixed_state];
      for(unsigned c=0;c<nodes[0].degree;++c)
        ua+=uint64_t(!(optimum[nodes[0].children[c]]&(1u<<fixed_state)));
      assigned[0][position]=fixed_state;
      for(unsigned at=1;at<count;++at) {
        const auto id=order[at]; auto state=assigned[nodes[id].parent][position];
        if(!(optimum[id]&(1u<<state))) { state=0; while(!(optimum[id]&(1u<<state))) ++state; }
        assigned[id][position]=state;
      }
    }
    return true;
  }
  bool matches(const working_tree& work) const {
    if(work.root()!=0 || work.node_slots()!=slots || work.live_node_count()!=live ||
       work.live_edge_count()+1!=live || work.trial_pending()) return false;
    for(unsigned id=0;id<slots;++id) {
      const auto& actual=work.node_at(id); const auto& wanted=nodes[id];
      if(actual.active!=wanted.active) return false;
      if(!wanted.active) continue;
      if(actual.child_count!=wanted.degree || (actual.kind==node_kind::leaf)!=(wanted.leaf>=0)) return false;
      if(id && work.edge_at(actual.parent_edge).parent!=wanted.parent) return false;
    }
    return true;
  }
};

inline bool make_source(graph& source,const load_options& requested,const literal_tree& literal,error& err) {
  // A temporary independent boundary provider is retired before any WORK or
  // retained query exists. Finalization must copy its exact concrete states.
  memory_budget seed_memory{8*mib}; storage_pool seed_pool{}; genome_store seed_store{};
  genome_handle seed{}; genome_entry seed_entries[sites]{}; unsigned seed_count=0;
  for(unsigned p=0;p<sites;++p) if(literal.ua_base(p)) seed_entries[seed_count++]={int32_t(p+1),literal.ua_base(p)};
  if(!seed_pool.initialize(seed_memory,requested.storage,err) ||
     !seed_store.initialize(seed_memory,seed_pool,requested.genomes,err) ||
     !seed_store.from_entries(seed_entries,seed_count,seed,err)) return false;
  auto options=requested; if(literal.fixed) options.root_boundary={&seed_store,seed};
  uint64_t mutations=0;
  for(unsigned id=1;id<literal.slots;++id) for(unsigned p=0;p<sites;++p) {
    const auto parent=literal.nodes[id].parent;
    const auto before=parent ? 0 : literal.ua_base(p);
    const auto after=literal.nodes[id].leaf>=0 ? literal.base(unsigned(literal.nodes[id].leaf),p) : 0;
    mutations+=before!=after;
  }
  if(!source.initialize({.nodes=literal.slots,.edges=literal.slots-1,.mutations=mutations,
      .alleles=mutations,.strings=sites+4,.samples=4},options,err)) return false;
  for(unsigned p=0;p<sites;++p) source.strings[p]='A';
  source.reference_sequence={0,sites};
  for(unsigned leaf=0;leaf<4;++leaf) { source.strings[sites+leaf]=uint8_t('a'+leaf); source.samples[leaf]={sites+leaf,1}; }
  uint64_t mutation_at=0;
  for(unsigned id=0;id<literal.slots;++id) {
    auto& node=source.nodes[id]; node.source_id=1000+int64_t(id)*19;
    if(literal.nodes[id].leaf>=0) {
      node.samples_begin=uint64_t(literal.nodes[id].leaf); node.sample_count=1;
      node.compat_sample_present=true; node.compat_sample=source.samples[node.samples_begin];
    }
    if(!id) continue;
    const auto parent=literal.nodes[id].parent; uint64_t clade=0;
    while(literal.nodes[parent].children[clade]!=id) ++clade;
    auto& link=source.edges[id-1];
    link={.source_id=2000+int64_t(id)*23,.parent=parent,.child=id,.clade=clade,
          .mutation_begin=mutation_at,.weight=id==1 ? -0.0f : float(id+1)};
    for(unsigned p=0;p<sites;++p) {
      const auto before=parent ? 0 : literal.ua_base(p);
      const auto after=literal.nodes[id].leaf>=0 ? literal.base(unsigned(literal.nodes[id].leaf),p) : 0;
      if(before==after) continue;
      source.mutations[mutation_at]={.position=int32_t(p+1),.parent=before,.reference=0,.has_reference=true,
        .alleles_begin=mutation_at,.allele_count=1};
      source.alleles[mutation_at++]=after; ++link.mutation_count;
    }
  }
  return mutation_at==mutations && finalize_graph(source,options,err);
}

inline load_options source_options(graph& source,memory_budget& memory,storage_backend pool,genome_mode mode) {
  load_options options{.memory=&memory,.storage=pool,.genomes=mode};
  options.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
  return options;
}

inline bool projected_base(const graph& graph,uint64_t id,unsigned p,uint8_t& result,error& err) {
  bool present=false; int32_t state=0;
  if(!graph.genome_storage.lookup(graph.nodes[id].genome,int32_t(p+1),present,state,err)) return false;
  if(!present) {
    const auto symbol=graph.strings[graph.reference_sequence.offset+p];
    state=symbol=='A' ? 0 : symbol=='C' ? 1 : symbol=='G' ? 2 : symbol=='T' ? 3 : -1;
  }
  if(state<0 || state>3) return false;
  result=uint8_t(state); return true;
}

inline bool exact_name(const graph& source,text_ref name,uint8_t expected) {
  return name.size==1 && name.offset<source.strings.size() && source.strings[name.offset]==expected;
}

// Every original source node has a literal complete genome: the latched UA,
// each concrete leaf, and reference-only bootstrap ancestors. Exact sparse
// sequence comparison includes EOF, so entries outside the reference and
// redundant reference-identical entries are refused as well.
inline bool exact_source_genomes(const literal_tree& literal,const graph& source) {
  if(!source.finalized || source.nodes.size()!=literal.slots || source.root!=0 ||
     source.reference_sequence.size!=sites || source.samples.size()!=4 ||
     source.reference_sequence.offset>source.strings.size() ||
     sites>source.strings.size()-source.reference_sequence.offset) return false;
  uint8_t reference[sites]{};
  for(unsigned p=0;p<sites;++p) if(source.strings[source.reference_sequence.offset+p]!='A') return false;
  for(unsigned leaf=0;leaf<4;++leaf)
    if(!exact_name(source,source.samples[leaf],uint8_t('a'+leaf))) return false;
  for(unsigned id=0;id<literal.slots;++id) {
    uint8_t expected[sites]{}; const auto leaf=literal.nodes[id].leaf; const auto& node=source.nodes[id];
    for(unsigned p=0;p<sites;++p)
      expected[p]=!id ? literal.ua_base(p) : leaf>=0 ? literal.base(unsigned(leaf),p) : 0;
    if(!app384_exact::genome(source,id,expected,reference,sites)) return false;
    if(leaf>=0 && (node.sample_count!=1 || node.samples_begin>=source.samples.size() ||
       !node.compat_sample_present || !exact_name(source,node.compat_sample,uint8_t('a'+leaf)) ||
       !exact_name(source,source.samples[node.samples_begin],uint8_t('a'+leaf)))) return false;
  }
  return true;
}

inline bool exact_assigned_output(const literal_tree& literal,const graph& output,error& err) {
  if(!output.finalized || output.nodes.size()!=literal.live || output.edges.size()+1!=literal.live ||
     output.reference_sequence.size!=sites || output.samples.size()!=4 ||
     output.reference_sequence.offset>output.strings.size() ||
     sites>output.strings.size()-output.reference_sequence.offset) return false;
  uint8_t assigned[bound][sites]{}; uint64_t total=0,ua=0;
  if(!literal.score(total,ua,assigned) || output.mutations.size()!=total || output.alleles.size()!=total) return false;
  uint8_t reference[sites]{};
  uint64_t remap[bound]{}; for(unsigned id=0;id<bound;++id) remap[id]=none;
  for(uint64_t id=0;id<output.nodes.size();++id) {
    const auto original=output.nodes[id].source_id;
    if(original<0 || uint64_t(original)>=literal.slots || !literal.nodes[original].active || remap[original]!=none) return false;
    remap[original]=id;
    if(!app384_exact::genome(output,id,assigned[original],reference,sites)) return false;
    for(unsigned p=0;p<sites;++p) { uint8_t state=0;
      if(!projected_base(output,id,p,state,err) || state!=assigned[original][p]) return false;
    }
    const auto leaf=literal.nodes[original].leaf; const auto& n=output.nodes[id];
    if(leaf>=0) {
      if(n.kind!=node_kind::leaf || n.sample_count!=1 || !n.compat_sample_present || n.compat_sample.size!=1 ||
         n.compat_sample.offset>=output.strings.size() || n.samples_begin>=output.samples.size() ||
         output.strings[n.compat_sample.offset]!=uint8_t('a'+leaf)) return false;
      if(!exact_name(output,output.samples[n.samples_begin],uint8_t('a'+leaf))) return false;
    } else if(n.kind==node_kind::leaf) return false;
  }
  if(output.root!=remap[0]) return false;
  for(uint64_t id=0;id<output.edges.size();++id) {
    const auto& edge=output.edges[id];
    const auto parent=output.nodes[edge.parent].source_id,child=output.nodes[edge.child].source_id;
    if(child<0 || literal.nodes[child].parent!=uint64_t(parent)) return false;
  }
  for(unsigned p=0;p<sites;++p) if(output.strings[output.reference_sequence.offset+p]!='A') return false;
  return true;
}

// Additional diagnostic only. Exact source equality is app384_exact::image;
// complete scientific genomes are checked against independent literal states.
inline uint64_t source_digest(const graph& source,error& err) {
  uint64_t value=1469598103934665603ULL;
  const auto mix=[&](uint64_t x) { value^=x; value*=1099511628211ULL; };
  mix(source.nodes.size()); mix(source.edges.size()); mix(source.mutations.size());
  for(uint64_t n=0;n<source.nodes.size();++n) {
    mix(uint64_t(source.nodes[n].source_id)); mix(uint64_t(source.nodes[n].kind));
    for(unsigned p=0;p<sites;++p) { uint8_t state=0; if(!projected_base(source,n,p,state,err)) return 0; mix(state); }
  }
  for(uint64_t e=0;e<source.edges.size();++e) { const auto& x=source.edges[e];
    mix(x.parent); mix(x.child); mix(x.clade); mix(x.mutation_begin); mix(x.mutation_count);
    uint32_t bits=0; memcpy(&bits,&x.weight,sizeof(bits)); mix(bits);
  }
  for(uint64_t i=0;i<source.strings.size();++i) mix(source.strings[i]);
  return value;
}
} // namespace promotion_original
