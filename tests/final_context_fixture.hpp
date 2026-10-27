#pragma once
// Focused literal science shared by the NEW native/resident final-context
// tests. No production merger builds the oracle, and no historical runner is
// included. Dense arrays are deliberately tiny-test-only.
#include "fitch_fixture.hpp"
#include <ogi_phylo/anchored.hpp>
#include <ogi_phylo/merge.hpp>

namespace final_context_test {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
constexpr size_t node_cap=32,edge_cap=128;
struct arc { uint64_t parent{},child{},clade{}; float weight{}; };
struct model { size_t nodes{},edges{}; uint8_t state[node_cap][3]{},name[node_cap]{}; arc arcs[edge_cap]{}; };
inline void add(model& value,uint64_t parent,uint64_t child,uint64_t clade,float weight) {
  value.arcs[value.edges++]={parent,child,clade,weight};
}
inline uint32_t bits(float value) { uint32_t out{}; memcpy(&out,&value,sizeof(out)); return out; }
inline model four(unsigned variant=0) {
  model out{}; out.nodes=8; out.state[1][0]=1;
  out.name[4]='a'; out.name[5]='b'; out.name[6]='c'; out.name[7]='d';
  add(out,0,1,0,11); add(out,1,2,0,-0.0f); add(out,1,7,1,14);
  add(out,2,3,0,17); add(out,2,6,1,18); add(out,3,4,0,19); add(out,3,5,1,20);
  if (variant==1 || variant==2) {
    out.state[2][0]=3; out.state[2][1]=1; out.name[5]='c'; out.name[6]='b'; out.state[3][0]=2;
    if (variant==2) { out.state[3][0]=0; out.state[3][2]=3; }
  } else if (variant==3 || variant==4 || variant==5) {
    out.state[2][0]=3; out.state[2][1]=1;
    if (variant==4) out.state[3][2]=3;
    if (variant==5) out.state[4][0]=2; // Valid tree, incompatible fixed a genome.
  }
  return out;
}
inline model unmatched() {
  model out{}; out.nodes=8; out.state[1][0]=1; out.state[2][0]=2; out.state[2][1]=1;
  out.name[4]='a'; out.name[5]='d'; out.name[6]='b'; out.name[7]='c';
  add(out,0,1,0,11); add(out,1,2,0,7); add(out,1,3,1,8);
  add(out,2,4,0,5); add(out,2,5,1,6); add(out,3,6,0,9); add(out,3,7,1,10);
  return out;
}
inline model order_expected(bool final=true) {
  auto out=four(); out.nodes=10; out.state[8][0]=3; out.state[8][1]=1; out.state[9][2]=3;
  add(out,1,8,0,-0.0f); add(out,8,3,0,17); add(out,8,6,1,18);
  add(out,2,9,0,17); add(out,9,4,0,19); add(out,9,5,1,20);
  if (final) add(out,8,9,0,17);
  return out;
}
inline model first_expected() {
  auto out=four(); out.nodes=9; out.state[8][0]=3; out.state[8][1]=1;
  add(out,1,8,0,-0.0f); add(out,8,3,0,17); add(out,8,6,1,18); return out;
}
inline model prerequisite_expected() {
  auto out=four(); out.nodes=11; out.state[8][0]=3; out.state[8][1]=1; out.state[9][0]=2; out.state[10][2]=3;
  add(out,1,8,0,-0.0f); add(out,8,9,0,17); add(out,8,5,1,18);
  add(out,9,4,0,19); add(out,9,6,1,20); add(out,8,10,0,17); add(out,10,4,0,19); add(out,10,6,1,20);
  return out;
}
inline bool emit(const model& value,graph& output,const load_options& requested,error& err) {
  if (value.nodes>node_cap || value.edges>edge_cap) return false;
  memory_budget boundary_memory{8*mib}; storage_pool boundary_pool{}; genome_store boundary{};
  if (!boundary_pool.initialize(boundary_memory,storage_backend::chain,err) ||
      !boundary.initialize(boundary_memory,boundary_pool,genome_mode::shared,err)) return false;
  genome_entry entries[3]{}; size_t count{};
  for (int32_t p=1;p<=3;++p) if (value.state[0][p-1]) entries[count++]={p,value.state[0][p-1]};
  genome_handle seed{}; if (!boundary.from_entries(entries,count,seed,err)) return false;
  auto options=requested; if (count) options.root_boundary={&boundary,seed};
  uint64_t mutations{},samples{};
  for (size_t n=0;n<value.nodes;++n) samples+=bool(value.name[n]);
  for (size_t e=0;e<value.edges;++e) for (size_t p=0;p<3;++p)
    mutations+=value.state[value.arcs[e].parent][p]!=value.state[value.arcs[e].child][p];
  if (!output.initialize({.nodes=value.nodes,.edges=value.edges,.mutations=mutations,.alleles=mutations,
      .strings=3+samples,.samples=samples},options,err)) return false;
  for (unsigned p=0;p<3;++p) output.strings[p]='A'; output.reference_sequence={0,3};
  uint64_t sample{},mutation{};
  for (uint64_t n=0;n<value.nodes;++n) {
    auto& node=output.nodes[n]; node.source_id=int64_t(n);
    if (!value.name[n]) continue;
    output.strings[3+sample]=value.name[n]; output.samples[sample]={3+sample,1};
    node.compat_sample_present=true; node.compat_sample=output.samples[sample]; node.samples_begin=sample++; node.sample_count=1;
  }
  for (uint64_t e=0;e<value.edges;++e) {
    const auto& input=value.arcs[e]; auto& edge=output.edges[e];
    edge={.source_id=int64_t(e),.parent=input.parent,.child=input.child,.clade=input.clade,
      .mutation_begin=mutation,.weight=input.weight};
    for (int32_t p=1;p<=3;++p) {
      const auto from=value.state[input.parent][p-1],to=value.state[input.child][p-1]; if (from==to) continue;
      output.mutations[mutation]={.position=p,.parent=from,.reference=0,.has_reference=true,
        .alleles_begin=mutation,.allele_count=1}; output.alleles[mutation++]=to; ++edge.mutation_count;
    }
  }
  return finalize_graph(output,options,err);
}
inline model fragment(const model& source,uint64_t root) {
  model out{}; uint64_t parent[node_cap]{},order[node_cap]{},map[node_cap]{};
  for (size_t e=0;e<source.edges;++e) parent[source.arcs[e].child]=source.arcs[e].parent;
  order[0]=root; uint64_t count=1;
  for (uint64_t at=0;at<count;++at) for (size_t e=0;e<source.edges;++e)
    if (source.arcs[e].parent==order[at]) order[count++]=source.arcs[e].child;
  out.nodes=count+1;
  for (unsigned p=0;p<3;++p) out.state[0][p]=source.state[parent[root]][p];
  for (uint64_t at=0;at<count;++at) {
    const auto n=order[at]; map[n]=at+1; out.name[at+1]=source.name[n];
    for (unsigned p=0;p<3;++p) out.state[at+1][p]=source.state[n][p];
  }
  for (size_t e=0;e<source.edges;++e) if (source.arcs[e].child==root)
    add(out,0,1,0,source.arcs[e].weight);
  for (uint64_t at=0;at<count;++at) for (size_t e=0;e<source.edges;++e)
    if (source.arcs[e].parent==order[at]) add(out,map[source.arcs[e].parent],map[source.arcs[e].child],source.arcs[e].clade,source.arcs[e].weight);
  return out;
}
inline uint8_t name(const graph& graph,uint64_t n) {
  const auto& node=graph.nodes[n]; const auto ref=node.compat_sample_present ? node.compat_sample :
    node.sample_count ? graph.samples[node.samples_begin] : text_ref{};
  return ref.size==1 ? graph.strings[ref.offset] : 0;
}
inline bool science(const graph& graph,const model& expected,memory_budget& scratch,error& err) {
  if (!graph.finalized || graph.nodes.size()!=expected.nodes || graph.edges.size()!=expected.edges ||
      graph.reference_sequence.size!=3) return false;
  for (unsigned p=0;p<3;++p) if (graph.strings[graph.reference_sequence.offset+p]!='A') return false;
  uint8_t wanted[node_cap]{},actual[node_cap]{}; uint64_t mapping[node_cap]{}; bool used[node_cap]{};
  for (size_t n=0;n<expected.nodes;++n) if (expected.name[n]) wanted[n]=uint8_t(1u<<(expected.name[n]-'a'));
  for (size_t pass=0;pass<expected.nodes;++pass) for (size_t e=0;e<expected.edges;++e)
    wanted[expected.arcs[e].parent]|=wanted[expected.arcs[e].child];
  for (uint64_t n=0;n<graph.nodes.size();++n) if (graph.nodes[n].kind==node_kind::leaf) {
    const auto named=name(graph,n); if (named<'a' || named>'d') return false; actual[n]=uint8_t(1u<<(named-'a'));
  }
  for (uint64_t pass=0;pass<graph.nodes.size();++pass) for (uint64_t e=0;e<graph.edges.size();++e)
    actual[graph.edges[e].parent]|=actual[graph.edges[e].child];
  for (uint64_t n=0;n<graph.nodes.size();++n) {
    mapping[n]=none;
    for (uint64_t k=0;k<expected.nodes;++k) {
      const auto kind=!k ? node_kind::ua : expected.name[k] ? node_kind::leaf : node_kind::inner;
      if (used[k] || graph.nodes[n].kind!=kind || actual[n]!=wanted[k] || (expected.name[k] && name(graph,n)!=expected.name[k])) continue;
      bool equal=true;
      for (int32_t p=1;p<=3;++p) equal&=fitch_test::base(graph,n,p)==expected.state[k][p-1];
      if (equal) { mapping[n]=k; used[k]=true; break; }
    }
    if (mapping[n]==none) return false;
  }
  bool seen[edge_cap]{}; uint64_t total{};
  for (uint64_t e=0;e<graph.edges.size();++e) {
    const auto& edge=graph.edges[e]; uint64_t match=none;
    for (uint64_t k=0;k<expected.edges;++k) if (!seen[k] && expected.arcs[k].parent==mapping[edge.parent] &&
        expected.arcs[k].child==mapping[edge.child] && expected.arcs[k].clade==edge.clade && bits(expected.arcs[k].weight)==bits(edge.weight)) { match=k; break; }
    if (match==none) return false; seen[match]=true; const auto& wanted_edge=expected.arcs[match]; uint64_t at{};
    for (int32_t p=1;p<=3;++p) {
      const auto from=expected.state[wanted_edge.parent][p-1],to=expected.state[wanted_edge.child][p-1]; if (from==to) continue;
      if (at>=edge.mutation_count) return false; const auto& mutation=graph.mutations[edge.mutation_begin+at++];
      if (mutation.position!=p || mutation.parent!=from || mutation.has_reference || mutation.reference || mutation.allele_count!=1 ||
          graph.alleles[mutation.alleles_begin]!=to || mutation.chromosome.size) return false;
    }
    if (at!=edge.mutation_count) return false; total+=at;
  }
  return total==graph.mutations.size() && total==graph.alleles.size() && validate_semantics(graph,{.memory=&scratch},err) &&
    validate_semantics_dense(graph,{.memory=&scratch},err);
}
inline void legacy_unchanged(const merge_metrics& before,const merge_metrics& after,bool& same) {
#define FINAL_SAME(field) same&=before.field==after.field
  FINAL_SAME(graphs_added); FINAL_SAME(source_nodes); FINAL_SAME(source_edges); FINAL_SAME(add_calls); FINAL_SAME(add_successes);
  FINAL_SAME(fragment_calls); FINAL_SAME(fragment_successes); FINAL_SAME(fragment_failures); FINAL_SAME(fragment_attempt_ns);
  FINAL_SAME(fragment_setup_ns); FINAL_SAME(fragment_validation_ns); FINAL_SAME(fragment_local_ns); FINAL_SAME(fragment_context_ns);
  FINAL_SAME(fragment_statistics_ns); FINAL_SAME(fragment_local_nodes); FINAL_SAME(fragment_internal_edges);
  FINAL_SAME(fragment_context_attachments); FINAL_SAME(fragment_context_node_scans); FINAL_SAME(fragment_context_partition_probes);
  FINAL_SAME(fragment_statistics_leaf_sets); FINAL_SAME(anchored_calls); FINAL_SAME(anchored_logical_nodes); FINAL_SAME(anchored_logical_edges);
#undef FINAL_SAME
  same&=!memcmp(&before.fragment_projection_work,&after.fragment_projection_work,sizeof(merge_add_projection_work));
}
inline bool timing(const fragment_context_batch_report& report) {
  uint64_t remaining=report.total_ns;
  const uint64_t phases[]{report.work.setup_ns,report.work.validation_ns,report.work.local_ns,report.work.context_ns,report.work.statistics_ns};
  for (auto phase:phases) { if (phase>remaining) return false; remaining-=phase; }
  remaining=report.total_ns;
  for (const auto& row:report.inputs) {
    if (row.stage_ns>remaining) return false; remaining-=row.stage_ns;
    if (row.attach_ns>remaining) return false; remaining-=row.attach_ns;
  }
  return true;
}
} // namespace final_context_test
