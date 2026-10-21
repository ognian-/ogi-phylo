#pragma once
// Test-only literal DNA/topology and ordered-parent/Sankoff oracle. Never calls
// production enumeration, proposal, apply, scoring or snapshot operations.
#include "fitch_fixture.hpp"
#include <ogi_phylo/spr.hpp>
namespace radius_test {
using namespace ogi_phylo;
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20,capacity=64,pair_capacity=128;
constexpr uint64_t r1_src[4]{2,3,4,5},r1_dst[4]{3,2,5,4};
constexpr uint64_t r2_src[8]{2,3,3,3,4,4,5,5},r2_dst[8]{3,2,4,5,5,3,4,3};
constexpr uint64_t r2_scores[8]{none,none,2,1,none,2,none,1}; // none = invalid, not a production cost sentinel
// kind0 improving three-leaf TREE;1 all-A;2 A/A versus C/C;3 polytomy;
// kind4 genuine DAG: extra X=C alternative costs3 versus selected X=A costs2.
inline bool fixture(graph& g,const load_options& requested,error& err,unsigned kind=0,bool fixed_ua=false) {
  uint64_t parents[12]{0,1,1,2,2},children[12]{1,2,3,4,5},clades[12]{0,0,1,0,1};
  uint8_t bases[12]{0,0,0,1,0,1},names[12]{}; names[3]='c'; names[4]='a'; names[5]='b'; uint64_t nodes=6,edges=5,samples=3;
  if (kind==1) for (unsigned n=0;n<6;++n) bases[n]=0;
  if (kind==2) { nodes=8; edges=7; samples=4; const uint64_t p[]{0,1,1,2,2,3,3};
    for (unsigned e=0;e<7;++e) { parents[e]=p[e]; children[e]=e+1; clades[e]=e ? (e-1)%2 : 0; }
    for (unsigned n=0;n<8;++n) { bases[n]=n==3 || n>=6 ? 1 : 0; names[n]=n>=4 ? uint8_t('a'+n-4) : 0; }
  }
  if (kind==3) { samples=4; for (unsigned e=0;e<5;++e) { parents[e]=e ? 1 : 0; children[e]=e+1; clades[e]=e ? e-1 : 0; }
    for (unsigned n=0;n<6;++n) { bases[n]=n>=4 ? 1 : 0; names[n]=n>=2 ? uint8_t('a'+n-2) : 0; }
  }
  if (kind==4) { nodes=7; bases[6]=1; parents[5]=1; children[5]=6; clades[5]=0; parents[6]=parents[7]=6; children[6]=4; children[7]=5; clades[6]=0; clades[7]=1; edges=8; }
  if (fixed_ua) bases[0]=1;
  memory_budget seed_memory{8*mib}; storage_pool seed_pool{}; genome_store seed_store{}; genome_handle seed{};
  if (!seed_pool.initialize(seed_memory,storage_backend::chain,err) || !seed_store.initialize(seed_memory,seed_pool,genome_mode::shared,err)) return false;
  const genome_entry entry{1,1}; if (!seed_store.from_entries(&entry,fixed_ua ? 1 : 0,seed,err)) return false;
  auto options=requested; if (fixed_ua) options.root_boundary={&seed_store,seed};
  uint64_t mutations{}; for (uint64_t e=0;e<edges;++e) mutations+=bases[parents[e]]!=bases[children[e]];
  if (!g.initialize({.nodes=nodes,.edges=edges,.mutations=mutations,.alleles=mutations,.strings=64,.samples=samples,.annotations=2},options,err)) return false;
  for (uint64_t s=0;s<64;++s) g.strings[s]='.'; memcpy(&g.strings[0],"AAAref",6); memcpy(&g.strings[32],"abcd",4); memcpy(&g.strings[40],"tagxy",5);
  g.reference_sequence={0,3}; g.reference_id={3,3}; g.annotations[0]={40,3}; g.annotations[1]={43,2};
  for (uint64_t s=0;s<samples;++s) g.samples[s]={32+s,1};
  for (uint64_t n=0;n<nodes;++n) { auto& node=g.nodes[n]; node.source_id=int64_t(9000+31*n); g.strings[16+n]=uint8_t('A'+n); node.label={16+n,1}; node.annotations_begin=n%2; node.annotation_count=1;
    if (names[n]) { node.samples_begin=names[n]-'a'; node.sample_count=1; node.compat_sample_present=true; node.compat_sample=g.samples[node.samples_begin]; }
  }
  uint64_t at{}; for (uint64_t e=0;e<edges;++e) { auto& edge=g.edges[e]; edge={.source_id=int64_t(1000+17*e),.parent=parents[e],.child=children[e],.clade=clades[e],.mutation_begin=at,.weight=e ? float(e+1) : -0.0f};
    if (bases[parents[e]]!=bases[children[e]]) { edge.mutation_count=1; g.mutations[at]={.position=1,.parent=bases[parents[e]],.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1,.chromosome={40,3}}; g.alleles[at++]=bases[children[e]]; }
  }
  return at==mutations && finalize_graph(g,options,err);
}
struct node { uint64_t parent{none},incoming{none},children[capacity]{},degree{}; int32_t bases[3]{}; node_kind kind{}; bool active{}; };
struct edge { uint64_t parent{},child{}; float weight{}; bool active{}; };
struct pair { uint64_t src{},dst{},lca{},score{},ua{}; bool valid{}; };
struct model {
  node nodes[capacity]{}; edge edges[4*capacity]{}; uint64_t active[capacity]{},count{},slots{},edge_slots{},root{},source_nodes{};
  bool initialize(const graph& source) {
    if (source.nodes.size()>24 || source.edges.size()+1!=source.nodes.size() || source.reference_sequence.size!=3) return false;
    root=source.root; slots=count=source_nodes=source.nodes.size(); edge_slots=source.edges.size();
    for (uint64_t n=0;n<slots;++n) { auto& out=nodes[n]; out.active=true; out.kind=source.nodes[n].kind; active[n]=n;
      for (unsigned p=0;p<3;++p) out.bases[p]=fitch_test::base(source,n,int32_t(p+1));
      if (n!=root) { if (source.nodes[n].incoming_count!=1) return false; out.incoming=source.incoming[source.nodes[n].incoming_begin]; out.parent=source.edges[out.incoming].parent; }
      for (uint64_t c=0;c<source.nodes[n].outgoing_count;++c) out.children[out.degree++]=source.edges[source.outgoing[source.nodes[n].outgoing_begin+c]].child;
    }
    for (uint64_t e=0;e<edge_slots;++e) edges[e]={source.edges[e].parent,source.edges[e].child,source.edges[e].weight,true}; return true;
  }
  bool valid(uint64_t src,uint64_t dst) const {
    if (src>=slots || dst>=slots || !nodes[src].active || !nodes[dst].active || src==root || dst==root || src==dst || src==nodes[root].children[0]) return false;
    const auto p=nodes[src].parent; if (nodes[p].degree==2 && (dst==p || nodes[dst].parent==p)) return false;
    for (auto n=dst;n!=root;n=nodes[n].parent) if (n==src) return false; return true;
  }
  void remove(uint64_t p,uint64_t child) { auto& n=nodes[p]; uint64_t at{}; while (at<n.degree && n.children[at]!=child) ++at; for (uint64_t k=at+1;k<n.degree;++k) n.children[k-1]=n.children[k]; --n.degree; }
  uint64_t add(uint64_t p,uint64_t child) { const auto e=edge_slots++; edges[e]={p,child,1.0f,true}; nodes[p].children[nodes[p].degree++]=child; nodes[child].parent=p; nodes[child].incoming=e; return e; }
  spr_result apply(uint64_t src,uint64_t dst) {
    const auto p=nodes[src].parent,dp=nodes[dst].parent,graft=slots++; const bool suppress=nodes[p].degree==2;
    spr_result move{.src=src,.dst=dst,.old_parent=p,.old_destination_parent=dp,.new_parent=graft,.suppressed=suppress}; move.removed_edges[move.removed_count++]=nodes[src].incoming; uint64_t grand=none;
    if (suppress) { grand=nodes[p].parent; move.bridge_child=nodes[p].children[nodes[p].children[0]==src ? 1 : 0]; move.removed_edges[move.removed_count++]=nodes[p].incoming; move.removed_edges[move.removed_count++]=nodes[move.bridge_child].incoming; }
    move.removed_edges[move.removed_count++]=nodes[dst].incoming; nodes[graft]={}; nodes[graft].active=true; nodes[graft].kind=node_kind::inner;
    for (unsigned site=0;site<3;++site) nodes[graft].bases[site]=nodes[dp].bases[site]; remove(p,src); remove(dp,dst);
    for (unsigned k=0;k<move.removed_count;++k) edges[move.removed_edges[k]].active=false;
    if (suppress) { remove(grand,p); nodes[p].active=false; uint64_t at{}; while (active[at]!=p) ++at; active[at]=active[--count]; move.new_edges[move.new_count++]=add(grand,move.bridge_child); }
    active[count++]=graft; move.new_edges[move.new_count++]=add(dp,graft); move.new_edges[move.new_count++]=add(graft,dst); move.new_edges[move.new_count++]=add(graft,src); return move;
  }
  bool score(uint64_t& score,uint64_t& ua,int32_t (&assigned)[capacity][3]) const {
    uint64_t order[capacity]{root},n=1; for (uint64_t at=0;at<n;++at) for (uint64_t c=0;c<nodes[order[at]].degree;++c) { if (n==capacity) return false; order[n++]=nodes[order[at]].children[c]; } if (n!=count) return false;
    score=ua=0; uint64_t costs[capacity][4]{}; uint8_t masks[capacity]{};
    for (unsigned site=0;site<3;++site) { for (uint64_t at=n;at-- >0;) { const auto id=order[at]; uint64_t best=none; uint8_t mask{};
        for (int32_t b=0;b<4;++b) { uint64_t cost{}; if (nodes[id].kind==node_kind::leaf) cost=nodes[id].bases[site]==b ? 0 : 1000000;
          else for (uint64_t c=0;c<nodes[id].degree;++c) { const auto child=nodes[id].children[c]; uint64_t low=none; for (int32_t d=0;d<4;++d) { const auto value=costs[child][d]+uint64_t(b!=d); if (value<low) low=value; } cost+=low; }
          costs[id][b]=cost; if (cost<best) { best=cost; mask=uint8_t(1u<<b); } else if (cost==best) mask|=uint8_t(1u<<b);
        } masks[id]=mask;
      }
      const auto fixed=nodes[root].bases[site]; score+=costs[root][fixed];
      for (uint64_t at=0;at<n;++at) { const auto id=order[at]; int32_t chosen=fixed; if (id!=root) { chosen=assigned[nodes[id].parent][site]; if (!(masks[id]&(1u<<chosen))) { chosen=0; while (!(masks[id]&(1u<<chosen))) ++chosen; } } assigned[id][site]=chosen; }
      for (uint64_t c=0;c<nodes[root].degree;++c) ua+=assigned[root][site]!=assigned[nodes[root].children[c]][site];
    } return true;
  }
  uint64_t endpoint() const { uint64_t out{}; for (uint64_t e=0;e<edge_slots;++e) if (edges[e].active) for (unsigned p=0;p<3;++p) out+=nodes[edges[e].parent].bases[p]!=nodes[edges[e].child].bases[p]; return out; }
  bool descend(uint64_t src,uint64_t dst,uint64_t lca,uint64_t remaining,pair* output,size_t& size) const {
    if (size==pair_capacity) return false; auto& value=output[size++]; value={.src=src,.dst=dst,.lca=lca,.valid=valid(src,dst)};
    if (value.valid) { auto candidate=*this; candidate.apply(src,dst); int32_t assigned[capacity][3]{}; if (!candidate.score(value.score,value.ua,assigned)) return false; }
    if (remaining) for (uint64_t c=0;c<nodes[dst].degree;++c) if (!descend(src,nodes[dst].children[c],lca,remaining-1,output,size)) return false; return true;
  }
  bool enumerate(uint64_t radius,pair* output,size_t& size) const {
    size=0; for (uint64_t src=0;src<slots;++src) if (nodes[src].active && src!=root && src!=nodes[root].children[0]) { auto current=nodes[src].parent,prev=src;
      for (uint64_t up=1;up<=radius;++up) { for (uint64_t c=0;c<nodes[current].degree;++c) { const auto sibling=nodes[current].children[c]; if (sibling!=prev && !descend(src,sibling,current,radius-up,output,size)) return false; }
        if (current==nodes[root].children[0]) break; prev=current; current=nodes[current].parent;
      }
    } return true;
  }
};
struct expected { uint64_t baseline{},baseline_ua{},best{},best_ua{},best_index{none},src{none},dst{none},lca{none},pairs{},invalid{},scored{},ties{},worse{},improving{},queries{1}; bool complete{},committed{}; spr_result move{}; };
inline bool scan(model& active,uint64_t radius,uint64_t cap,expected& out) {
  out={}; int32_t assigned[capacity][3]{}; if (!active.score(out.baseline,out.baseline_ua,assigned)) return false; out.best=out.baseline; out.best_ua=out.baseline_ua;
  pair values[pair_capacity]{}; size_t count{}; if (!active.enumerate(radius,values,count)) return false; out.complete=count<=cap; out.pairs=count<cap ? count : cap;
  for (uint64_t i=0;i<out.pairs;++i) { const auto& p=values[i]; if (!p.valid) { ++out.invalid; continue; } const auto before=active; active.apply(p.src,p.dst); uint64_t score{},ua{};
    if (!active.score(score,ua,assigned)) return false; ++out.scored; ++out.queries; if (score<out.baseline) ++out.improving; else if (score==out.baseline) ++out.ties; else ++out.worse;
    if (score<out.best || (out.best_index!=none && score==out.best && (p.src<out.src || (p.src==out.src && p.dst<out.dst)))) { out.best=score; out.best_ua=ua; out.best_index=i; out.src=p.src; out.dst=p.dst; out.lca=p.lca; }
    const auto slots=active.slots,edges=active.edge_slots; active=before; active.slots=slots; active.edge_slots=edges;
  }
  if (out.complete && out.best<out.baseline) { out.move=active.apply(out.src,out.dst); out.committed=true; } return true;
}
inline bool exact_output(const graph& source,const model& m,const graph& output) {
  uint64_t score{},ua{}; int32_t assigned[capacity][3]{}; if (!m.score(score,ua,assigned) || output.nodes.size()!=m.count || output.edges.size()+1!=m.count || output.mutations.size()!=score || output.alleles.size()!=score || output.newick.size) return false;
  if (!fitch_test::same_text(source,source.reference_sequence,output,output.reference_sequence) || !fitch_test::same_text(source,source.reference_id,output,output.reference_id)) return false;
  uint64_t remap[capacity]{},at{}; for (uint64_t n=0;n<m.slots;++n) if (m.nodes[n].active) { remap[n]=at; const auto& out=output.nodes[at++]; if (out.source_id!=int64_t(n) || out.kind!=m.nodes[n].kind) return false;
    if (n<m.source_nodes) { const auto& old=source.nodes[n]; if (out.sample_count!=old.sample_count || out.annotation_count!=old.annotation_count || out.compat_sample_present!=old.compat_sample_present || !fitch_test::same_text(source,old.label,output,out.label) || !fitch_test::same_text(source,old.compat_sample,output,out.compat_sample)) return false;
      for (uint64_t k=0;k<old.sample_count;++k) if (!fitch_test::same_text(source,source.samples[old.samples_begin+k],output,output.samples[out.samples_begin+k])) return false;
      for (uint64_t k=0;k<old.annotation_count;++k) if (!fitch_test::same_text(source,source.annotations[old.annotations_begin+k],output,output.annotations[out.annotations_begin+k])) return false;
    } else if (out.label.size || out.compat_sample_present || out.sample_count || out.annotation_count) return false;
    for (unsigned p=0;p<3;++p) if (fitch_test::base(output,at-1,int32_t(p+1))!=assigned[n][p]) return false;
  }
  if (output.root!=remap[m.root]) return false; uint64_t ecount{};
  for (uint64_t n=0;n<m.slots;++n) if (m.nodes[n].active) for (uint64_t c=0;c<m.nodes[n].degree;++c) { const auto child=m.nodes[n].children[c],id=m.nodes[child].incoming; const auto& edge=output.edges[ecount++];
    uint32_t actual{},wanted{}; memcpy(&actual,&edge.weight,4); memcpy(&wanted,&m.edges[id].weight,4);
    if (edge.parent!=remap[n] || edge.child!=remap[child] || edge.source_id!=int64_t(id) || edge.clade!=c || actual!=wanted) return false; uint64_t cursor{};
    for (unsigned p=0;p<3;++p) if (assigned[n][p]!=assigned[child][p]) { if (cursor>=edge.mutation_count) return false; const auto& mutation=output.mutations[edge.mutation_begin+cursor++];
      if (mutation.position!=int32_t(p+1) || mutation.parent!=assigned[n][p] || !mutation.has_reference || mutation.reference || mutation.allele_count!=1 || mutation.chromosome.size || output.alleles[mutation.alleles_begin]!=assigned[child][p]) return false;
    } if (cursor!=edge.mutation_count) return false;
  } return ecount==output.edges.size();
}
} // namespace radius_test
