#include "fitch_fixture.hpp"
#include <ogi_phylo/anchored.hpp>
#include <ogi_phylo/merge.hpp>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value, int line) {
  if (!value) { printf("Context-fragment assertion failed at %d\n", line); ++failures; }
}
#define CHECK(value) check(bool(value), __LINE__)
constexpr uint64_t absent = __UINT64_MAX__;
constexpr size_t node_cap = 96, edge_cap = 192, site_cap = 64;
constexpr storage_backend pools[]{storage_backend::chain, storage_backend::cdra};
constexpr genome_mode modes[]{genome_mode::copied, genome_mode::shared};
struct arc { uint64_t parent{}, child{}, clade{}; float weight{}; };
// This is an independent literal scientific model, not a materialized output
// from either production merge path. Dense state/leaf arrays are tiny-test only.
struct model {
  size_t nodes{}, edges{}, sites{3};
  uint8_t state[node_cap][site_cap]{}, name[node_cap]{};
  arc arcs[edge_cap]{};
};
uint32_t bits(float value) { uint32_t result{}; memcpy(&result, &value, sizeof(result)); return result; }
uint64_t runtime(size_t n, size_t count, bool reordered) { return !n || !reordered ? n : count-n; }
void add_arc(model& value, uint64_t parent, uint64_t child, uint64_t clade, float weight) {
  CHECK(value.edges < edge_cap); value.arcs[value.edges++] = {parent,child,clade,weight};
}
model base_model(size_t contexts = 2, bool scaled = false) {
  model value{}; value.sites = scaled ? site_cap : 3;
  const auto x=contexts+1, a=x+1, b=x+2, c=x+3;
  value.nodes=contexts+5; value.name[a]='a'; value.name[b]='b'; value.name[c]='c';
  for (size_t i=0; i<contexts; ++i) {
    const auto p=i+1;
    if (scaled) value.state[p][i]=1;
    else value.state[p][0]=uint8_t(i+1);
    add_arc(value,0,p,0,float(11+i));
    add_arc(value,p,x,0,float(13+i*2));
    add_arc(value,p,c,1,float(14+i*2));
  }
  add_arc(value,x,a,0,17.0f); add_arc(value,x,b,1,18.0f);
  return value;
}
model fragment_model(bool existing = false, bool singleton = false, bool scaled = false) {
  model value{}; value.sites=scaled ? site_cap : 3;
  value.state[0][0]=1; // Explicit boundary agrees only with the first context.
  if (singleton) {
    value.nodes=2; value.name[1]='a'; add_arc(value,0,1,0,-0.0f); return value;
  }
  value.nodes=4; value.name[2]='a'; value.name[3]='b';
  if (!existing) {
    value.state[1][scaled ? site_cap-1 : 0]=3;
    if (!scaled) value.state[1][1]=1;
  }
  add_arc(value,0,1,0,-0.0f); add_arc(value,1,2,0,5.0f); add_arc(value,1,3,1,6.0f);
  return value;
}
bool emit(const model& value, graph& g, const load_options& requested, error& err,
          bool reordered=false, bool spare_sample=false) {
  if (value.nodes>node_cap || value.edges>edge_cap || value.sites>site_cap) return false;
  memory_budget boundary_memory{uint64_t{8}<<20}; storage_pool boundary_pool{}; genome_store boundary{};
  if (!boundary_pool.initialize(boundary_memory,storage_backend::chain,err) ||
      !boundary.initialize(boundary_memory,boundary_pool,genome_mode::shared,err)) return false;
  genome_entry entries[site_cap]{}; size_t count{};
  for (size_t p=0; p<value.sites; ++p) if (value.state[0][p]) entries[count++]={int32_t(p+1),value.state[0][p]};
  genome_handle seed{}; if (!boundary.from_entries(entries,count,seed,err)) return false;
  auto options=requested;
  if (count) options.root_boundary={&boundary,seed};
  uint64_t mutations{}, samples{};
  for (size_t n=0; n<value.nodes; ++n) samples+=bool(value.name[n]);
  for (size_t e=0; e<value.edges; ++e) for (size_t p=0; p<value.sites; ++p)
    mutations+=value.state[value.arcs[e].parent][p]!=value.state[value.arcs[e].child][p];
  if (!g.initialize({.nodes=value.nodes,.edges=value.edges,.mutations=mutations,.alleles=mutations,
      .strings=value.sites+samples,.samples=samples+uint64_t(spare_sample)},options,err)) return false;
  for (size_t p=0; p<value.sites; ++p) g.strings[p]='A';
  g.reference_sequence={0,value.sites}; uint64_t sample{}, mutation{};
  for (size_t n=0; n<value.nodes; ++n) {
    auto& out=g.nodes[runtime(n,value.nodes,reordered)]; out.source_id=n%2 ? -17 : 991;
    if (!value.name[n]) continue;
    g.strings[value.sites+sample]=value.name[n]; g.samples[sample]={value.sites+sample,1};
    out.compat_sample_present=true; out.compat_sample=g.samples[sample];
    out.samples_begin=sample++; out.sample_count=1;
  }
  if (spare_sample) g.samples[samples]=g.samples[0];
  for (size_t e=0; e<value.edges; ++e) {
    const auto& input=value.arcs[e]; auto& out=g.edges[reordered ? value.edges-1-e : e];
    out={.source_id=e%2 ? -99 : 711,.parent=runtime(input.parent,value.nodes,reordered),
      .child=runtime(input.child,value.nodes,reordered),.clade=input.clade,
      .mutation_begin=mutation,.weight=input.weight};
    for (size_t p=0; p<value.sites; ++p) {
      const auto from=value.state[input.parent][p], to=value.state[input.child][p];
      if (from==to) continue;
      g.mutations[mutation]={.position=int32_t(p+1),.parent=from,.reference=0,.has_reference=true,
        .alleles_begin=mutation,.allele_count=1};
      g.alleles[mutation++]=to; ++out.mutation_count;
    }
  }
  return finalize_graph(g,options,err);
}
uint8_t named(const graph& g, uint64_t n) {
  const auto& v=g.nodes[n]; const auto ref=v.compat_sample_present ? v.compat_sample :
    v.sample_count ? g.samples[v.samples_begin] : text_ref{};
  return ref.size==1 ? g.strings[ref.offset] : 0;
}
void model_masks(const model& value, uint8_t* masks) {
  for (size_t n=0; n<value.nodes; ++n) masks[n]=value.name[n] ? uint8_t(1u<<(value.name[n]-'a')) : 0;
  for (size_t pass=0; pass<value.nodes; ++pass) for (size_t e=0; e<value.edges; ++e)
    masks[value.arcs[e].parent]|=masks[value.arcs[e].child];
}
bool science(const graph& g, const model& expected, memory_budget& scratch, error& err) {
  if (!g.finalized || g.nodes.size()!=expected.nodes || g.edges.size()!=expected.edges ||
      g.reference_sequence.size!=expected.sites || g.nodes.size()>node_cap) return false;
  uint8_t wanted[node_cap]{}, actual[node_cap]{}; uint64_t mapping[node_cap]{};
  model_masks(expected,wanted);
  for (uint64_t n=0; n<g.nodes.size(); ++n) {
    mapping[n]=absent;
    if (g.nodes[n].kind==node_kind::leaf) {
      const auto name=named(g,n); if (name<'a' || name>'c') return false;
      actual[n]=uint8_t(1u<<(name-'a'));
    }
  }
  for (uint64_t pass=0; pass<g.nodes.size(); ++pass) for (uint64_t e=0; e<g.edges.size(); ++e)
    actual[g.edges[e].parent]|=actual[g.edges[e].child];
  bool used[node_cap]{};
  for (uint64_t n=0; n<g.nodes.size(); ++n) {
    for (size_t k=0; k<expected.nodes; ++k) {
      const auto kind=!k ? node_kind::ua : expected.name[k] ? node_kind::leaf : node_kind::inner;
      if (used[k] || g.nodes[n].kind!=kind || actual[n]!=wanted[k] ||
          (kind==node_kind::leaf && named(g,n)!=expected.name[k])) continue;
      bool equal=true;
      for (size_t p=0; p<expected.sites; ++p)
        equal&=fitch_test::base(g,n,int32_t(p+1))==expected.state[k][p];
      if (!equal) continue;
      // Child clades are compared as literal descendant-name sets. Alternatives
      // within one clade must agree, and every expected partition is present.
      uint8_t got_parts[8]{}, want_parts[8]{};
      for (uint64_t i=0; i<g.nodes[n].outgoing_count; ++i) {
        const auto& edge=g.edges[g.outgoing[g.nodes[n].outgoing_begin+i]];
        if (edge.clade>=8) return false;
        if (got_parts[edge.clade] && got_parts[edge.clade]!=actual[edge.child]) return false;
        got_parts[edge.clade]=actual[edge.child];
      }
      for (size_t e=0; e<expected.edges; ++e) if (expected.arcs[e].parent==k)
        want_parts[expected.arcs[e].clade]=wanted[expected.arcs[e].child];
      if (memcmp(got_parts,want_parts,sizeof(got_parts))) continue;
      mapping[n]=k; used[k]=true; break;
    }
    if (mapping[n]==absent) return false;
  }
  bool seen[edge_cap]{}; uint64_t mutation_total{};
  for (uint64_t e=0; e<g.edges.size(); ++e) {
    const auto& edge=g.edges[e]; size_t found=edge_cap;
    for (size_t k=0; k<expected.edges; ++k) {
      const auto& want=expected.arcs[k];
      if (mapping[edge.parent]==want.parent && mapping[edge.child]==want.child && edge.clade==want.clade) {
        if (seen[k] || bits(edge.weight)!=bits(want.weight)) return false;
        found=k; break;
      }
    }
    if (found==edge_cap) return false; seen[found]=true;
    uint64_t position{}; const auto& want=expected.arcs[found];
    for (size_t p=0; p<expected.sites; ++p) {
      const auto from=expected.state[want.parent][p], to=expected.state[want.child][p];
      if (from==to) continue;
      if (position>=edge.mutation_count) return false;
      const auto& m=g.mutations[edge.mutation_begin+position++];
      // Merge snapshots normalize endpoint differences, not archival mutation
      // payloads: their optional reference field is absent (default zero).
      if (m.position!=int32_t(p+1) || m.parent!=from || m.has_reference || m.reference ||
          m.allele_count!=1 || g.alleles[m.alleles_begin]!=to || m.chromosome.size) return false;
    }
    if (position!=edge.mutation_count) return false; mutation_total+=position;
  }
  return mutation_total==g.mutations.size() && mutation_total==g.alleles.size() &&
    validate_semantics(g,{.memory=&scratch},err) && validate_semantics_dense(g,{.memory=&scratch},err);
}
void add_expected_fragment(model& expected, size_t contexts, bool existing=false, bool singleton=false,
                           float attachment=-0.0f, float left=5.0f, float right=6.0f) {
  const auto x=contexts+1, a=x+1, b=x+2;
  const auto root=singleton ? a : existing ? x : expected.nodes;
  if (!singleton && !existing) {
    CHECK(expected.nodes<node_cap);
    if (expected.sites==site_cap) expected.state[expected.nodes][site_cap-1]=3;
    else { expected.state[expected.nodes][0]=3; expected.state[expected.nodes][1]=1; }
    ++expected.nodes; add_arc(expected,root,a,0,left); add_arc(expected,root,b,1,right);
  }
  auto put=[&](uint64_t p,uint64_t c,uint64_t clade,float weight) {
    for (size_t i=0; i<expected.edges; ++i) if (expected.arcs[i].parent==p && expected.arcs[i].child==c) {
      if (weight<expected.arcs[i].weight) expected.arcs[i].weight=weight; return;
    }
    add_arc(expected,p,c,clade,weight);
  };
  if (singleton) {
    // All existing inner {a}|{b} nodes match; the leaf's pseudo-partition does not.
    put(x,a,0,attachment);
    if (expected.nodes>contexts+5) put(expected.nodes-1,a,0,attachment);
  } else {
    if (existing) { put(x,a,0,left); put(x,b,1,right); }
    for (size_t i=0; i<contexts; ++i) put(i+1,root,0,attachment);
  }
}
uint64_t find_edge(const merge_dag& owner, uint64_t parent, uint64_t child) {
  for (uint64_t e=0; e<owner.edge_count(); ++e)
    if (owner.edge_at(e).parent==parent && owner.edge_at(e).child==child) return e;
  return absent;
}
struct prefix {
  uint64_t role[8]{}, nodes{}, edges{};
  merge_node node[16]{}; merge_edge edge[24]{};
  const merge_node* node_pointer[16]{}; const merge_edge* edge_pointer[24]{};
};
prefix capture(const merge_dag& owner) {
  prefix saved{}; saved.nodes=owner.node_count(); saved.edges=owner.edge_count();
  for (auto& id:saved.role) id=absent; saved.role[0]=0;
  // Unique literal weights label this initial graph independently of opaque
  // genome/partition IDs. These labels are captured BEFORE weights can change.
  for (uint64_t e=0; e<owner.edge_count(); ++e) {
    const auto& v=owner.edge_at(e);
    if (bits(v.weight)==bits(11.0f) && !v.parent) saved.role[1]=v.child;
    if (bits(v.weight)==bits(12.0f) && !v.parent) saved.role[2]=v.child;
  }
  for (uint64_t e=0; e<owner.edge_count(); ++e) {
    const auto& v=owner.edge_at(e);
    if (v.parent==saved.role[1] && bits(v.weight)==bits(13.0f)) saved.role[3]=v.child;
    if (v.parent==saved.role[1] && bits(v.weight)==bits(14.0f)) saved.role[6]=v.child;
  }
  for (uint64_t e=0; e<owner.edge_count(); ++e) {
    const auto& v=owner.edge_at(e);
    if (v.parent==saved.role[3] && bits(v.weight)==bits(17.0f)) saved.role[4]=v.child;
    if (v.parent==saved.role[3] && bits(v.weight)==bits(18.0f)) saved.role[5]=v.child;
  }
  for (size_t r=0; r<7; ++r) CHECK(saved.role[r]!=absent);
  CHECK(saved.nodes<16 && saved.edges<24);
  for (uint64_t n=0; n<saved.nodes; ++n) { saved.node[n]=owner.node_at(n); saved.node_pointer[n]=&owner.node_at(n); }
  for (uint64_t e=0; e<saved.edges; ++e) { saved.edge[e]=owner.edge_at(e); saved.edge_pointer[e]=&owner.edge_at(e); }
  return saved;
}
void prefix_occurrences(const merge_dag& owner, const prefix& saved, uint64_t a_increments,
                        uint64_t b_increments, uint64_t x_increments=0,
                        uint64_t internal_a_increments=0, uint64_t internal_b_increments=0,
                        uint64_t context_increments=0) {
  for (uint64_t n=0; n<saved.nodes; ++n) {
    const auto& old=saved.node[n]; const auto& now=owner.node_at(n);
    CHECK(&now==saved.node_pointer[n]);
    const auto expected=old.source_count+(n==saved.role[4] ? a_increments : n==saved.role[5] ? b_increments :
      n==saved.role[3] ? x_increments : 0);
    CHECK(now.source_count==expected && now.genome==old.genome && now.partition==old.partition &&
      now.sample==old.sample && now.leaves==old.leaves && now.kind==old.kind);
  }
  for (uint64_t e=0; e<saved.edges; ++e) {
    const auto& old=saved.edge[e]; const auto& now=owner.edge_at(e);
    CHECK(&now==saved.edge_pointer[e] && now.parent==old.parent && now.child==old.child);
    const auto extra=old.parent==saved.role[3] ?
      (old.child==saved.role[4] ? internal_a_increments : internal_b_increments) :
      ((old.parent==saved.role[1] || old.parent==saved.role[2]) && old.child==saved.role[3]) ? context_increments : 0;
    CHECK(now.source_count==old.source_count+extra);
  }
}
void unchanged_complete(const merge_metrics& after, const merge_metrics& before) {
#define SAME(field) CHECK(after.field==before.field)
  SAME(graphs_added); SAME(source_nodes); SAME(source_edges); SAME(add_calls); SAME(add_successes); SAME(add_failures);
  SAME(add_ns); SAME(add_attempt_ns); SAME(add_rank_builds); SAME(add_rank_reuses); SAME(add_rank_sort_calls);
  SAME(anchored_calls); SAME(anchored_successes); SAME(anchored_failures); SAME(anchored_local_nodes);
  SAME(anchored_local_edges); SAME(anchored_outside_node_scans); SAME(anchored_outside_edge_scans);
  SAME(anchored_outside_nodes); SAME(anchored_outside_edges); SAME(anchored_logical_nodes); SAME(anchored_logical_edges);
#undef SAME
}
void envelope(const merge_metrics& m) {
  CHECK(m.fragment_calls==m.fragment_successes+m.fragment_failures);
  uint64_t remaining=m.fragment_attempt_ns;
  const uint64_t phases[]{m.fragment_setup_ns,m.fragment_validation_ns,m.fragment_local_ns,
    m.fragment_context_ns,m.fragment_statistics_ns};
  for (auto phase:phases) { CHECK(phase<=remaining); if (phase<=remaining) remaining-=phase; }
}
void matrix(storage_backend source_pool, storage_backend owner_pool, genome_mode source_mode,
            genome_mode owner_mode, bool collision, bool reordered) {
  memory_budget sm{uint64_t{32}<<20}, fm{uint64_t{16}<<20}, mm{uint64_t{64}<<20},
    om{uint64_t{32}<<20}, scratch{uint64_t{16}<<20}; error err{}; graph retained{};
  const load_options so{.memory=&sm,.storage=source_pool,.genomes=source_mode,.force_hash_collisions=collision};
  const load_options fo{.memory=&fm,.storage=source_pool,.genomes=source_mode,.force_hash_collisions=collision};
  const load_options mo{.memory=&mm,.storage=owner_pool,.genomes=owner_mode,.force_hash_collisions=collision};
  auto oo=mo; oo.memory=&om; auto expected=base_model();
  {
    merge_dag owner{}; CHECK(owner.initialize(mo,err));
    {
      graph base{}, fragment{}; CHECK(emit(expected,base,so,err,reordered));
      CHECK(emit(fragment_model(),fragment,fo,err,reordered));
      fitch_test::frozen base_frozen{base}, fragment_frozen{fragment};
      CHECK(owner.add(base,err)); graph initial{}; CHECK(owner.snapshot(initial,oo,err));
      CHECK(science(initial,expected,scratch,err)); const auto saved=capture(owner); const auto baseline=owner.metrics;
      const auto before=owner.metrics; CHECK(owner.add_fragment_contexts(fragment,err));
      CHECK(owner.node_count()==8 && owner.edge_count()==12);
      prefix_occurrences(owner,saved,1,1);
      CHECK(owner.node_at(saved.nodes).kind==node_kind::inner && owner.node_at(saved.nodes).source_count==1);
      const auto t=saved.nodes;
      const uint64_t new_edges[]{find_edge(owner,t,saved.role[4]),find_edge(owner,t,saved.role[5]),
        find_edge(owner,saved.role[1],t),find_edge(owner,saved.role[2],t)};
      for (auto id:new_edges) { CHECK(id!=absent); if (id!=absent) CHECK(owner.edge_at(id).source_count==1); }
      CHECK(find_edge(owner,0,t)==absent);
      unchanged_complete(owner.metrics,before);
      CHECK(owner.metrics.fragment_calls==1 && owner.metrics.fragment_successes==1 && !owner.metrics.fragment_failures);
      CHECK(owner.metrics.fragment_local_nodes==3 && owner.metrics.fragment_internal_edges==2 &&
        owner.metrics.fragment_context_attachments==2 && owner.metrics.fragment_context_node_scans==saved.nodes-1);
      CHECK(owner.metrics.fragment_projection_work.edges==3 && owner.metrics.fragment_context_partition_probes>0);
      add_expected_fragment(expected,2); graph first{}; CHECK(owner.snapshot(first,oo,err)); CHECK(science(first,expected,scratch,err));
      CHECK(base_frozen.unchanged(base) && fragment_frozen.unchanged(fragment));
      // Repeat equal +0 attachments after -0: minimum ties preserve first bits.
      fragment.edges[reordered ? fragment.edges.size()-1 : 0].weight=0.0f;
      CHECK(owner.add_fragment_contexts(fragment,err)); prefix_occurrences(owner,saved,2,2);
      CHECK(owner.node_count()==8 && owner.edge_count()==12 && owner.node_at(t).source_count==2);
      for (auto id:new_edges) if (id!=absent) CHECK(owner.edge_at(id).source_count==2);
      const uint64_t context_edges[]{new_edges[2],new_edges[3]};
      for (auto id:context_edges) if (id!=absent) CHECK(bits(owner.edge_at(id).weight)==0x80000000U);
      // Existing-root fragment reuses X, and changes minimum weights without
      // importing/recounting any outside complete-DAG occurrence.
      graph existing{}; auto existing_model=fragment_model(true);
      existing_model.arcs[1].weight=-5.0f; existing_model.arcs[2].weight=-6.0f;
      CHECK(emit(existing_model,existing,fo,err,reordered)); CHECK(owner.add_fragment_contexts(existing,err));
      add_expected_fragment(expected,2,true,false,-0.0f,-5.0f,-6.0f);
      prefix_occurrences(owner,saved,3,3,1,1,1,1); CHECK(owner.node_count()==8 && owner.edge_count()==12);
      graph current{}; CHECK(owner.snapshot(current,oo,err)); CHECK(science(current,expected,scratch,err));
      // A singleton is legal. X and T both own an {a} child clade; leaf a
      // itself must never be treated as a matching pseudo-partition context.
      graph singleton{}; CHECK(emit(fragment_model(false,true),singleton,fo,err,reordered));
      const auto singleton_before=owner.metrics; CHECK(owner.add_fragment_contexts(singleton,err));
      CHECK(owner.metrics.fragment_local_nodes-singleton_before.fragment_local_nodes==1 &&
        owner.metrics.fragment_internal_edges==singleton_before.fragment_internal_edges &&
        owner.metrics.fragment_context_attachments-singleton_before.fragment_context_attachments==2 &&
        owner.metrics.fragment_context_node_scans-singleton_before.fragment_context_node_scans==7);
      prefix_occurrences(owner,saved,4,3,1,2,1,1);
      CHECK(owner.node_at(t).source_count==2 && owner.edge_at(new_edges[0]).source_count==3);
      CHECK(find_edge(owner,saved.role[4],saved.role[4])==absent);
      add_expected_fragment(expected,2,false,true);
      CHECK(base_frozen.unchanged(base)); unchanged_complete(owner.metrics,baseline); envelope(owner.metrics);
      CHECK(!sm.scratch_current() && !fm.scratch_current() && !mm.scratch_current());
    }
    CHECK(sm.current()==0 && fm.current()==0); CHECK(owner.snapshot(retained,oo,err));
    CHECK(science(retained,expected,scratch,err));
  }
  CHECK(mm.current()==0 && !mm.scratch_current()); CHECK(science(retained,expected,scratch,err));
}
void poisoned(merge_dag& owner, const graph& fragment, const load_options& output, error& err) {
  CHECK(!owner.usable()); const auto before=owner.metrics;
  CHECK(!owner.add_fragment_contexts(fragment,err) && err.code==errc::invalid_graph);
  CHECK(owner.metrics.fragment_calls==before.fragment_calls+1 && owner.metrics.fragment_failures==before.fragment_failures+1);
  unchanged_complete(owner.metrics,before); graph no_output{}; CHECK(!owner.snapshot(no_output,output,err)); envelope(owner.metrics);
  CHECK(!owner.add(fragment,err) && err.code==errc::invalid_graph && !owner.usable());
}
void reject_case(storage_backend pool, genome_mode mode, unsigned kind) {
  memory_budget sm{uint64_t{24}<<20},fm{uint64_t{24}<<20},mm{uint64_t{64}<<20},om{uint64_t{24}<<20},
    scratch{uint64_t{16}<<20}; error err{};
  load_options so{.memory=&sm},fo{.memory=&fm},mo{.memory=&mm,.storage=pool,.genomes=mode,.force_hash_collisions=true};
  auto oo=mo; oo.memory=&om; auto base=base_model(); auto bad=fragment_model();
  if (kind==1) bad.name[2]='z';
  if (kind==2) bad.state[2][2]=1;
  if (kind==3) bad.name[3]='c'; // Known subset {a,c}, but no such child clade.
  if (kind==4) { bad.nodes=5; bad.name[4]='c'; add_arc(bad,1,4,2,7); }
  if (kind==5) { // Unary real fragment root, with a valid branching descendant.
    bad.nodes=5; for (size_t p=0;p<bad.sites;++p) bad.state[4][p]=bad.state[1][p];
    bad.arcs[0].child=4; add_arc(bad,4,1,0,1);
  }
  if (kind==6) { // Matching existing unary context must reject, not be skipped.
    base.nodes=8; base.arcs[1].child=7; // P -> U, U -> X has the same {a,b} clade.
    add_arc(base,7,3,0,21);
  }
  if (kind==7) mo.max_nodes=7;
  if (kind==8) mo.max_edges=8;
  if (kind==20) mo.max_edges=11; // Two local edges and one context fit; the second context fails.
  graph original{}, fragment{}, earlier{}; CHECK(emit(base,original,so,err));
  CHECK(emit(bad,fragment,fo,err,false,kind==15));
  merge_dag owner{}; CHECK(owner.initialize(mo,err));
  if (kind!=0) CHECK(owner.add(original,err));
  if (kind!=0) CHECK(owner.snapshot(earlier,oo,err));
  const auto node_before=kind ? owner.node_at(0).source_count : 0;
  if (kind==9) fragment.finalized=false;
  if (kind==10) fragment.strings[0]='C';
  if (kind==11) fragment.nodes[0].genome={absent,absent};
  if (kind==12) fragment.nodes[1].genome=fragment.nodes[2].genome;
  if (kind==13) fragment.mutations[0].position=0;
  if (kind==14) fragment.edges[1].weight=__builtin_inff();
  if (kind==15) fragment.nodes[2].sample_count=2;
  if (kind==16) fragment.nodes[2].compat_sample={};
  if (kind==17) fragment.nodes[2].compat_sample=fragment.nodes[3].compat_sample;
  if (kind==18) { fragment.nodes[2].compat_sample_present=false; fragment.nodes[2].sample_count=0; }
  const auto before=owner.metrics; const auto owned=mm.current(); uint64_t charged{};
  if (kind==19) { charged=mm.limit()-mm.current(); CHECK(mm.charge(charged,err)); }
  fitch_test::frozen source_frozen{original}, fragment_frozen{fragment};
  CHECK(!owner.add_fragment_contexts(fragment,err));
  if (kind==19) mm.uncharge(charged);
  CHECK(!owner.usable() && owner.metrics.fragment_calls==before.fragment_calls+1 &&
    owner.metrics.fragment_failures==before.fragment_failures+1 && owner.metrics.fragment_successes==before.fragment_successes);
  if (kind==7 || kind==8 || kind==19 || kind==20) CHECK(err.code==errc::resource_limit);
  if (kind==20) CHECK(owner.metrics.fragment_internal_edges==2 && owner.metrics.fragment_context_attachments==2);
  unchanged_complete(owner.metrics,before); CHECK(owner.node_at(0).source_count==node_before);
  CHECK(source_frozen.unchanged(original) && fragment_frozen.unchanged(fragment) && !mm.scratch_current());
  if (kind==19) CHECK(mm.current()==owned);
  poisoned(owner,fragment,oo,err);
  if (kind) CHECK(science(earlier,base,scratch,err));
}
void identity_representations() {
  {
    memory_budget fm{uint64_t{16}<<20},om{uint64_t{16}<<20}; error err{}; graph fragment{};
    CHECK(emit(fragment_model(),fragment,{.memory=&fm},err)); merge_dag uninitialized{};
    CHECK(!uninitialized.add_fragment_contexts(fragment,err));
    CHECK(uninitialized.metrics.fragment_calls==1 && uninitialized.metrics.fragment_failures==1);
    poisoned(uninitialized,fragment,{.memory=&om},err);
  }
  for (unsigned kind=0; kind<3; ++kind) {
    memory_budget sm{uint64_t{24}<<20},fm{uint64_t{16}<<20},mm{uint64_t{32}<<20},om{uint64_t{24}<<20},scratch{uint64_t{16}<<20};
    error err{}; graph source{}, fragment{}, out{}; auto expected=base_model();
    CHECK(emit(expected,source,{.memory=&sm},err)); CHECK(emit(fragment_model(),fragment,{.memory=&fm},err));
    if (kind==0) for (uint64_t n=2;n<4;++n) fragment.nodes[n].compat_sample_present=false;
    if (kind==1) for (uint64_t n=2;n<4;++n) fragment.nodes[n].sample_count=0;
    if (kind==2) { // Empty explicit boundary is valid; reconstruct the same root.
      auto empty_boundary=fragment_model(); for (auto& state:empty_boundary.state[0]) state=0;
      graph empty{}; CHECK(emit(empty_boundary,empty,{.memory=&fm},err));
      merge_dag owner{}; CHECK(owner.initialize({.memory=&mm},err) && owner.add(source,err) && owner.add_fragment_contexts(empty,err));
      add_expected_fragment(expected,2); CHECK(owner.snapshot(out,{.memory=&om},err)); CHECK(science(out,expected,scratch,err)); continue;
    }
    merge_dag owner{}; CHECK(owner.initialize({.memory=&mm},err) && owner.add(source,err) && owner.add_fragment_contexts(fragment,err));
    add_expected_fragment(expected,2); CHECK(owner.snapshot(out,{.memory=&om},err)); CHECK(science(out,expected,scratch,err));
  }
}
void bound_map_growth(storage_backend pool, genome_mode mode) {
  memory_budget sm{uint64_t{24}<<20},fm{uint64_t{24}<<20},am{uint64_t{24}<<20},
    mm{uint64_t{64}<<20},rm{uint64_t{64}<<20},om{uint64_t{32}<<20},scratch{uint64_t{24}<<20};
  error err{}; auto expected=base_model(1);
  const load_options so{.memory=&sm,.storage=pool,.genomes=mode,.force_hash_collisions=true};
  auto fo=so;fo.memory=&fm; auto mo=so;mo.memory=&mm; auto ro=mo;ro.memory=&rm; auto oo=mo;oo.memory=&om;
  graph source{},fragment{},candidate{},full_t{},full_u{},actual{},control{};
  CHECK(emit(expected,source,so,err)); CHECK(emit(fragment_model(),fragment,fo,err));
  auto candidate_model=fragment_model();
  for (auto& state:candidate_model.state[1]) state=0;
  candidate_model.state[1][2]=2;
  CHECK(emit(candidate_model,candidate,fo,err));
  // Literal complete-tree controls supply the same scientific alternatives,
  // but deliberately NOT the fragment operation's local occurrence history.
  auto t=base_model(1),u=base_model(1);
  for (size_t p=0;p<t.sites;++p) {
    t.state[2][p]=fragment_model().state[1][p];
    u.state[2][p]=candidate_model.state[1][p];
  }
  t.arcs[1].weight=u.arcs[1].weight=-0.0f;
  t.arcs[t.edges-2].weight=u.arcs[u.edges-2].weight=5;
  t.arcs[t.edges-1].weight=u.arcs[u.edges-1].weight=6;
  CHECK(emit(t,full_t,fo,err) && emit(u,full_u,fo,err));
  fitch_test::frozen source_frozen{source},fragment_frozen{fragment},candidate_frozen{candidate};
  anchored_source atlas{}; CHECK(atlas.initialize(source,1979,{.memory=&am},err));
  merge_dag owner{},reference{}; CHECK(owner.initialize(mo,err) && owner.bind_source(atlas,err));
  CHECK(reference.initialize(ro,err) && reference.add(source,err));
  anchor_handle prepared{}; CHECK(owner.prepare_anchor(2,prepared,err));
  const merge_node* stable_nodes[16]{};const merge_edge* stable_edges[24]{};
  const auto nodes=owner.node_count(),edges=owner.edge_count();
  for (uint64_t n=0;n<nodes;++n) stable_nodes[n]=&owner.node_at(n);
  for (uint64_t e=0;e<edges;++e) stable_edges[e]=&owner.edge_at(e);
  CHECK(owner.add_fragment_contexts(fragment,err)); add_expected_fragment(expected,1);
  CHECK(owner.node_count()==nodes+1 && owner.edge_count()==edges+3);
  // The handle and atlas were prepared BEFORE canonical node/edge growth.
  CHECK(owner.add_anchored(prepared,candidate,err));
  const auto added=expected.nodes++;
  for (size_t p=0;p<expected.sites;++p) expected.state[added][p]=candidate_model.state[1][p];
  add_arc(expected,added,3,0,5);add_arc(expected,added,4,1,6);add_arc(expected,1,added,0,-0.0f);
  CHECK(reference.add(full_t,err) && reference.add(full_u,err));
  CHECK(owner.snapshot(actual,oo,err) && reference.snapshot(control,oo,err));
  CHECK(science(actual,expected,scratch,err) && science(control,expected,scratch,err));
  for (uint64_t n=0;n<nodes;++n) CHECK(stable_nodes[n]==&owner.node_at(n));
  for (uint64_t e=0;e<edges;++e) CHECK(stable_edges[e]==&owner.edge_at(e));
  CHECK(owner.metrics.graphs_added==2 && owner.metrics.add_calls==1 && owner.metrics.anchored_calls==1 &&
    owner.metrics.fragment_successes==1 && owner.metrics.source_nodes==12 && owner.metrics.source_edges==10);
  CHECK(owner.metrics.anchored_outside_node_scans==6 && owner.metrics.anchored_outside_edge_scans==5 &&
    owner.metrics.anchored_outside_nodes==3 && owner.metrics.anchored_outside_edges==2);
  CHECK(source_frozen.unchanged(source) && fragment_frozen.unchanged(fragment) && candidate_frozen.unchanged(candidate));
  CHECK(!mm.scratch_current() && !rm.scratch_current());
}
// Frozen finite evaluation: 2/8/32 literal parents share one {a,b} clade;
// local fragment work stays three nodes while context scanning/attachments
// scale. Informational cost rows are not performance or biological gates.
void evaluation(storage_backend pool, genome_mode mode, size_t contexts) {
  memory_budget sm{uint64_t{64}<<20},fm{uint64_t{16}<<20},mm{uint64_t{128}<<20},om{uint64_t{64}<<20},scratch{uint64_t{32}<<20};
  error err{}; auto expected=base_model(contexts,true); graph source{},fragment{},out{};
  const load_options mo{.memory=&mm,.storage=pool,.genomes=mode}; auto oo=mo;oo.memory=&om;
  CHECK(emit(expected,source,{.memory=&sm},err)); CHECK(emit(fragment_model(false,false,true),fragment,{.memory=&fm},err));
  merge_dag owner{}; CHECK(owner.initialize(mo,err) && owner.add(source,err));
  const auto before=owner.metrics;
  const auto nodes=owner.node_count(), allocations=mm.allocation_count(), copies=mm.tracked_copy_bytes();
  CHECK(owner.add_fragment_contexts(fragment,err)); unchanged_complete(owner.metrics,before); envelope(owner.metrics);
  const auto& m=owner.metrics;
  CHECK(m.fragment_local_nodes==3 && m.fragment_internal_edges==2 && m.fragment_context_attachments==contexts &&
    m.fragment_context_node_scans==nodes-1 && m.fragment_projection_work.edges==3 && !mm.scratch_current());
  const auto fragment_peak=mm.peak(),fragment_allocations=mm.allocation_count()-allocations,
    fragment_copies=mm.tracked_copy_bytes()-copies;
  add_expected_fragment(expected,contexts); CHECK(owner.snapshot(out,oo,err)); CHECK(science(out,expected,scratch,err));
  printf("context_eval\t%s\t%s\t%zu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\n",
    pool==storage_backend::chain ? "chain" : "cdra", mode==genome_mode::copied ? "copied" : "shared", contexts,
    (unsigned long long)m.fragment_attempt_ns,(unsigned long long)m.fragment_context_node_scans,
    (unsigned long long)m.fragment_context_partition_probes,(unsigned long long)m.fragment_context_attachments,
    (unsigned long long)m.fragment_local_nodes,(unsigned long long)m.fragment_internal_edges,
    (unsigned long long)fragment_peak,(unsigned long long)fragment_allocations,(unsigned long long)fragment_copies,
    (unsigned long long)out.nodes.size(),(unsigned long long)out.edges.size(),
    (unsigned long long)out.mutations.size(),(unsigned long long)out.alleles.size());
}
} // namespace
int main() {
  constexpr bool booleans[]{false,true}; constexpr size_t context_counts[]{2,8,32};
  for (auto owner_pool:pools) for (auto owner_mode:modes) for (auto source_pool:pools)
    for (auto source_mode:modes) for (bool collision:booleans) for (bool reorder:booleans)
      matrix(source_pool,owner_pool,source_mode,owner_mode,collision,reorder);
  for (auto pool:pools) for (auto mode:modes) {
    for (unsigned kind=0;kind<21;++kind) reject_case(pool,mode,kind);
    bound_map_growth(pool,mode);
    for (size_t contexts:context_counts) evaluation(pool,mode,contexts);
  }
  identity_representations();
  if (!failures) printf("Context-fragment independent literal science, occurrences, ownership and finite evaluation passed\n");
  return failures ? 1 : 0;
}
