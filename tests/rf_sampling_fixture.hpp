#pragma once
// Tiny physical-tree listings. Clades come from selected sample-name leaves,
// independently of production leaf sets, RF counts, dynamic programs or RNG.
#include "optimizer_source_fixture.hpp"
#include "minimum_sampling_fixture.hpp"

namespace rf_sampling_test {
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace mt=minimum_test;
inline fc::model two() { return optimizer_source_test::source(); }
inline fc::model enriched() { return optimizer_source_test::enriched(); }
inline fc::model star() {
  auto m=two(); m.nodes=12; fc::add(m,0,11,0,-7.5f);
  for (uint64_t n=7;n<11;++n) fc::add(m,11,n,n-7,float(n));
  return m;
}
// All three trees have AB|CD; root families contain one and two completions.
// Different internal genomes retain physical multiplicity without changing RF.
inline fc::model same_topology() {
  fc::model m{}; m.nodes=11; m.state[2][0]=m.state[4][0]=1; m.state[5][0]=2;
  for (unsigned i=0;i<4;++i) m.name[7+i]=uint8_t('a'+i);
  fc::add(m,0,1,0,-0.0f); fc::add(m,0,2,0,-19.25f);
  fc::add(m,1,3,0,2); fc::add(m,1,6,1,3);
  fc::add(m,2,4,0,4); fc::add(m,2,5,0,5); fc::add(m,2,6,1,6);
  for (uint64_t n=3;n<6;++n) { fc::add(m,n,7,0,float(n)); fc::add(m,n,8,1,float(n+1)); }
  fc::add(m,6,9,0,7); fc::add(m,6,10,1,8); return m;
}
// Repeated unary clades are OCCURRENCES in the reference algebra. Their
// aggregated count exceeds T, and the resulting shifted score is negative.
inline fc::model unary() {
  fc::model m{}; m.nodes=4; m.name[3]='a';
  fc::add(m,0,1,0,-0.0f); fc::add(m,1,2,0,-2.5f); fc::add(m,2,3,0,7); return m;
}
inline bool emit(const fc::model& m,graph& output,const load_options& options,error& err) {
  return fc::emit(m,output,options,err);
}
inline load_options options(memory_budget& memory,storage_backend storage=storage_backend::chain,
                            genome_mode mode=genome_mode::shared,const graph* source=nullptr) {
  load_options o{.memory=&memory,.storage=storage,.genomes=mode,.workers=1,.max_nodes=1024,.max_edges=4096};
  if (source) o.root_boundary={&source->genome_storage,source->nodes[source->root].genome};
  return o;
}
inline bool masks(const graph& source,const mt::tree& tree,uint8_t (&out)[mt::node_cap]) {
  memset(out,0,sizeof(out));
  for (uint64_t i=0;i<tree.node_count;++i) {
    const auto id=tree.nodes[i]; if (source.nodes[id].kind!=node_kind::leaf) continue;
    const auto name=fc::name(source,id); if (name<'a' || name>'d') return false;
    out[id]=uint8_t(1u<<(name-'a'));
  }
  for (uint64_t i=tree.edge_count;i;--i) {
    const auto& edge=source.edges[tree.edges[i-1]]; out[edge.parent]|=out[edge.child];
  }
  for (uint64_t i=0;i<tree.node_count;++i) if (!out[tree.nodes[i]]) return false;
  return true;
}
// For ordinary trees this is rooted clade symmetric difference. Counting
// matching occurrence PAIRS also preserves larch2's exact repeated-clade
// formula: |A|+|B|-2*sum_s multiplicity_A(s)*multiplicity_B(s).
inline bool distance(const graph& source,const mt::tree& left,const mt::tree& right,int64_t& out) {
  uint8_t a[mt::node_cap]{},b[mt::node_cap]{};
  if (!masks(source,left,a) || !masks(source,right,b)) return false;
  out=int64_t(left.node_count+right.node_count-2);
  for (uint64_t i=1;i<left.node_count;++i) for (uint64_t j=1;j<right.node_count;++j)
    if (a[left.nodes[i]]==b[right.nodes[j]]) out-=2;
  return true;
}
struct oracle {
  mt::worlds full{};
  int64_t sums[mt::world_cap]{},shift{},optimal{};
  uint64_t count{},occurrences[16]{},completions[mt::node_cap]{};
  bool eligible[mt::edge_cap]{};
  bool initialize(const graph& source,rf_sampling_objective objective) {
    *this={}; if (!full.enumerate(source) || !full.count) return false;
    for (uint64_t i=0;i<full.count;++i) {
      uint8_t leaves[mt::node_cap]{}; if (!masks(source,full.values[i],leaves)) return false;
      shift+=int64_t(full.values[i].node_count-1);
      for (uint64_t n=1;n<full.values[i].node_count;++n) ++occurrences[leaves[full.values[i].nodes[n]]];
      for (uint64_t j=0;j<full.count;++j) { int64_t pair{};
        if (!distance(source,full.values[i],full.values[j],pair)) return false; sums[i]+=pair; }
      if (!i || (objective==rf_sampling_objective::minimum_sum ? sums[i]<optimal : sums[i]>optimal)) optimal=sums[i];
    }
    for (uint64_t i=0;i<full.count;++i) if (sums[i]==optimal) {
      ++count; for (uint64_t e=0;e<full.values[i].edge_count;++e) eligible[full.values[i].edges[e]]=true;
    }
    // List each subtree once, avoiding the outside multiplicity of a shared
    // node. The edge union of complete extremal worlds defines its admission.
    for (uint64_t n=0;n<source.nodes.size();++n) {
      mt::worlds sub{}; mt::tree first{}; first.nodes[first.node_count++]=n;
      if (!sub.expand(source,first,0,0)) return false;
      for (uint64_t i=0;i<sub.count;++i) { bool good=true;
        for (uint64_t e=0;e<sub.values[i].edge_count;++e) good&=eligible[sub.values[i].edges[e]];
        completions[n]+=good;
      }
    }
    return completions[source.root]==count;
  }
  bool score(const graph& source,const mt::tree& tree,int64_t& out) const {
    out=0; for (uint64_t i=0;i<full.count;++i) { int64_t value{};
      if (!distance(source,tree,full.values[i],value)) return false; out+=value; }
    return true;
  }
};
inline uint64_t draw(uint64_t& state,uint64_t bound,uint64_t& draws) {
  if (bound==1) return 0;
  for (;;) { state+=0x9e3779b97f4a7c15ULL; ++draws; const auto value=mt::mix(state);
    if (value>=(uint64_t{0}-bound)%bound) return value%bound; }
}
inline bool choose(const graph& source,const oracle& all,uint64_t id,bool counted,mt::tree& out) {
  constexpr uint64_t step=0x9e3779b97f4a7c15ULL,prime=0x100000001b3ULL;
  out={}; out.nodes[out.node_count++]=source.root; out.signature=(0xcbf29ce484222325ULL^source.root)*prime;
  uint64_t state=1979^mt::mix(id+step);
  for (uint64_t head=0;head<out.node_count;++head) {
    const auto& node=source.nodes[out.nodes[head]];
    for (uint64_t begin=0;begin<node.outgoing_count;) {
      auto end=begin+1; const auto clade=source.edges[source.outgoing[node.outgoing_begin+begin]].clade;
      while (end<node.outgoing_count && source.edges[source.outgoing[node.outgoing_begin+end]].clade==clade) ++end;
      uint64_t edges[mt::edge_cap]{},weights[mt::edge_cap]{},count{},total{};
      for (auto at=begin;at<end;++at) { const auto edge=source.outgoing[node.outgoing_begin+at];
        if (!all.eligible[edge]) continue; edges[count]=edge;
        weights[count]=counted ? all.completions[source.edges[edge].child] : 1;
        if (!weights[count]) return false; total+=weights[count++]; }
      if (!count) return false; ++out.clades; out.examined+=end-begin; uint64_t pick{};
      if (count>1) { ++out.choice_groups; auto ticket=draw(state,total,out.draws);
        while (ticket>=weights[pick]) ticket-=weights[pick++]; }
      const auto edge=edges[pick]; out.edges[out.edge_count++]=edge; out.nodes[out.node_count++]=source.edges[edge].child;
      out.cost+=source.edges[edge].mutation_count; out.signature=(out.signature^edge)*prime; begin=end;
    }
  }
  return true;
}
} // namespace rf_sampling_test
