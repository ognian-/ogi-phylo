#include "fitch_fixture.hpp"
#include <ogi_phylo/anchored.hpp>
#include <ogi_phylo/merge.hpp>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay, int line) {
  if (!okay) { printf("Anchored merge assertion failed at %d\n", line); ++failures; }
}
#define CHECK(x) check(bool(x), __LINE__)
constexpr uint64_t none = __UINT64_MAX__;
uint32_t bits(float value) { uint32_t result{}; memcpy(&result, &value, sizeof(result)); return result; }
struct link { uint64_t parent{}, child{}, clade{}; float weight{}; };
// A bounded independent full-tree oracle. It stores concrete states at all
// reference positions, not production leaf-set/genome/canonical handles.
struct model {
  uint64_t nodes{}, edges{};
  int32_t states[32][3]{};
  uint8_t names[32]{};
  link links[32]{};
};
bool emit(const model& value, graph& g, const load_options& options, error& err) {
  uint64_t mutations{}, samples{};
  for (uint64_t n = 0; n < value.nodes; ++n) samples += value.names[n] != 0;
  for (uint64_t e = 0; e < value.edges; ++e) for (unsigned p = 0; p < 3; ++p)
    mutations += value.states[value.links[e].parent][p] != value.states[value.links[e].child][p];
  if (!g.initialize({.nodes=value.nodes,.edges=value.edges,.mutations=mutations,.alleles=mutations,
      .strings=3+samples,.samples=samples}, options, err)) return false;
  g.strings[0] = g.strings[1] = g.strings[2] = 'A'; g.reference_sequence = {0,3};
  uint64_t sample{}, mutation{};
  for (uint64_t n = 0; n < value.nodes; ++n) {
    auto& out = g.nodes[n]; out.source_id = n % 2 ? -17 : 991;
    if (!value.names[n]) continue;
    g.strings[3+sample] = value.names[n]; g.samples[sample] = {3+sample,1};
    out.compat_sample_present = true; out.compat_sample = g.samples[sample];
    out.samples_begin = sample++; out.sample_count = 1;
  }
  for (uint64_t e = 0; e < value.edges; ++e) {
    const auto& input = value.links[e]; auto& out = g.edges[e];
    out = {.source_id=e % 2 ? -99 : 711,.parent=input.parent,.child=input.child,.clade=input.clade,
           .mutation_begin=mutation,.weight=input.weight};
    for (unsigned p = 0; p < 3; ++p) {
      const auto from = value.states[input.parent][p], to = value.states[input.child][p];
      if (from == to) continue;
      g.mutations[mutation] = {.position=int32_t(p+1),.parent=from,.reference=0,.has_reference=true,
                              .alleles_begin=mutation,.allele_count=1};
      g.alleles[mutation++] = to; ++out.mutation_count;
    }
  }
  return finalize_graph(g, options, err);
}
bool source_fixture(graph& g, const load_options& options, error& err) {
  model value{}; value.nodes = 12; value.edges = 11;
  constexpr uint64_t parents[]{none,0,1,2,2,3,3,4,4,1,9,9};
  constexpr int32_t states[12][3]{{0,0,0},{2,1,3},{2,1,3},{2,1,3},{2,1,3},
    {0,1,0},{1,1,0},{0,1,0},{1,1,0},{0,1,3},{0,0,0},{3,0,0}};
  uint64_t clades[12]{};
  for (uint64_t n = 0; n < 12; ++n) {
    for (unsigned p = 0; p < 3; ++p) value.states[n][p] = states[n][p];
    if (n) value.links[n-1] = {parents[n],n,clades[parents[n]]++,n == 2 ? -0.0f : float(n+1)};
  }
  constexpr uint64_t leaves[]{5,6,7,8,10,11};
  for (unsigned i = 0; i < 6; ++i) value.names[leaves[i]] = uint8_t('a'+i);
  return emit(value, g, options, err);
}
model concrete(const graph& g) {
  model value{}; value.nodes = g.nodes.size(); value.edges = g.edges.size();
  for (uint64_t n = 0; n < value.nodes; ++n) {
    for (unsigned p = 0; p < 3; ++p) value.states[n][p] = fitch_test::base(g,n,int32_t(p+1));
    if (g.nodes[n].kind == node_kind::leaf) {
      const auto name = g.nodes[n].compat_sample;
      value.names[n] = g.strings[name.offset];
    }
  }
  for (uint64_t e = 0; e < value.edges; ++e) {
    const auto& edge = g.edges[e]; value.links[e] = {edge.parent,edge.child,edge.clade,edge.weight};
  }
  return value;
}
bool replacement(const graph& original, graph& out, const load_options& options, error& err,
                 int32_t inner_state, bool swap = false, bool change_leaf = false, bool unary = false) {
  auto value = concrete(original);
  for (uint64_t n = 1; n < value.nodes; ++n)
    if (original.nodes[n].kind == node_kind::inner) value.states[n][2] = inner_state;
  if (swap) for (uint64_t e = 0; e < value.edges; ++e) {
    if (value.links[e].child == 4) value.links[e].child = 6;
    else if (value.links[e].child == 6) value.links[e].child = 4;
  }
  if (change_leaf) for (uint64_t n = 1; n < value.nodes; ++n) if (value.names[n]) {
    value.states[n][0] = (value.states[n][0]+1) % 4; break;
  }
  if (unary) {
    const auto added = value.nodes++; const auto old = value.links[0].child;
    for (unsigned p = 0; p < 3; ++p) value.states[added][p] = value.states[old][p];
    value.links[0].child = added; value.links[value.edges++] = {added,old,0,1.0f};
  }
  return emit(value,out,options,err);
}
// Construct the scientific full-tree replacement independently. Whole-source
// arrays are deliberately confined to this tiny oracle, never a worker path.
bool equivalent_full(const graph& source, const anchored_source& atlas, const anchor_handle& anchor,
                     const graph& candidate, graph& out, const load_options& options, error& err) {
  model value{}; uint64_t source_map[32]{}, local_map[32]{};
  const auto outside = [&](uint64_t n) {
    const auto rank = atlas.preorder_rank(n);
    return rank < anchor.preorder_begin() || rank >= anchor.preorder_end();
  };
  const auto copy = [&](const graph& input, uint64_t n, uint64_t target) {
    for (unsigned p = 0; p < 3; ++p) value.states[target][p] = fitch_test::base(input,n,int32_t(p+1));
    if (input.nodes[n].kind == node_kind::leaf) value.names[target] = input.strings[input.nodes[n].compat_sample.offset];
  };
  for (uint64_t n = 0; n < source.nodes.size(); ++n) if (outside(n)) {
    source_map[n] = value.nodes; copy(source,n,value.nodes++);
  }
  for (uint64_t n = 1; n < candidate.nodes.size(); ++n) {
    local_map[n] = value.nodes; copy(candidate,n,value.nodes++);
  }
  for (uint64_t e = 0; e < source.edges.size(); ++e) {
    const auto& old = source.edges[e]; if (!outside(old.child)) continue;
    value.links[value.edges++] = {source_map[old.parent],source_map[old.child],old.clade,old.weight};
  }
  for (uint64_t e = 0; e < candidate.edges.size(); ++e) {
    const auto& old = candidate.edges[e];
    value.links[value.edges++] = {old.parent ? local_map[old.parent] : source_map[anchor.source_parent()],
      local_map[old.child],old.parent ? old.clade : source.edges[anchor.source_edge()].clade,old.weight};
  }
  return emit(value,out,options,err);
}
bool same_snapshot(const graph& a, const graph& b) {
  if (a.nodes.size() != b.nodes.size() || a.edges.size() != b.edges.size() ||
      a.mutations.size() != b.mutations.size()) return false;
  for (uint64_t n = 0; n < a.nodes.size(); ++n) {
    if (a.nodes[n].kind != b.nodes[n].kind ||
        !fitch_test::same_text(a,a.nodes[n].compat_sample,b,b.nodes[n].compat_sample)) return false;
    for (unsigned p = 0; p < 3; ++p)
      if (fitch_test::base(a,n,int32_t(p+1)) != fitch_test::base(b,n,int32_t(p+1))) return false;
  }
  for (uint64_t e = 0; e < a.edges.size(); ++e) {
    const auto& x = a.edges[e]; const auto& y = b.edges[e];
    if (x.parent != y.parent || x.child != y.child || x.clade != y.clade ||
        bits(x.weight) != bits(y.weight) || x.mutation_count != y.mutation_count) return false;
    for (uint64_t j = 0; j < x.mutation_count; ++j) {
      const auto& m = a.mutations[x.mutation_begin+j]; const auto& n = b.mutations[y.mutation_begin+j];
      if (m.position != n.position || m.parent != n.parent || m.reference != n.reference ||
          m.has_reference != n.has_reference || m.allele_count != n.allele_count) return false;
      for (uint64_t k = 0; k < m.allele_count; ++k)
        if (a.alleles[m.alleles_begin+k] != b.alleles[n.alleles_begin+k]) return false;
    }
  }
  return true;
}
// Both owners start with the same source and receive the same local visitation
// order; unchanged outside records introduce no new interner IDs. Also compare
// canonical scientific snapshots independently of these owner-local IDs.
bool same_occurrences(const merge_dag& a, const merge_dag& b) {
  if (a.node_count() != b.node_count() || a.edge_count() != b.edge_count()) return false;
  uint64_t map[64]{};
  for (uint64_t i = 0; i < a.node_count(); ++i) {
    const auto& x = a.node_at(i); bool found{};
    for (uint64_t j = 0; j < b.node_count(); ++j) {
      const auto& y = b.node_at(j);
      if (x.kind == y.kind && x.genome == y.genome && x.partition == y.partition &&
          x.sample == y.sample && x.leaves == y.leaves) {
        if (x.source_count != y.source_count) return false;
        map[i] = j; found = true; break;
      }
    }
    if (!found) return false;
  }
  for (uint64_t i = 0; i < a.edge_count(); ++i) {
    const auto& x = a.edge_at(i); bool found{};
    for (uint64_t j = 0; j < b.edge_count(); ++j) {
      const auto& y = b.edge_at(j);
      if (map[x.parent] == y.parent && map[x.child] == y.child) {
        if (x.source_count != y.source_count || bits(x.weight) != bits(y.weight)) return false;
        found = true; break;
      }
    }
    if (!found) return false;
  }
  return true;
}
void equivalence(storage_backend pool, genome_mode source_mode, genome_mode owner_mode, bool collision) {
  memory_budget sm{uint64_t{32}<<20},am{uint64_t{16}<<20},mm{uint64_t{32}<<20},rm{uint64_t{32}<<20};
  load_options so{.memory=&sm,.storage=pool,.genomes=source_mode,.force_hash_collisions=collision};
  load_options ao{.memory=&am},mo{.memory=&mm,.storage=pool,.genomes=owner_mode,.force_hash_collisions=collision};
  auto ro=mo; ro.memory=&rm; graph source{}; error err{};
  CHECK(source_fixture(source,so,err)); fitch_test::frozen frozen{source};
  anchored_source atlas{}; CHECK(atlas.initialize(source,17,ao,err));
  merge_dag owner{},reference{}; CHECK(owner.initialize(mo,err) && owner.bind_source(atlas,err));
  CHECK(reference.initialize(ro,err) && reference.add(source,err));
  const auto* stable_ua=&owner.node_at(0); const merge_node* stable_leaf{};
  for (uint64_t i=0;i<owner.node_count();++i) if(owner.node_at(i).kind==node_kind::leaf){stable_leaf=&owner.node_at(i);break;}
  anchor_handle invalid{}; CHECK(!owner.prepare_anchor(source.root,invalid,err) && owner.usable());
  CHECK(owner.metrics.anchored_map_bytes==(source.nodes.size()+source.edges.size())*sizeof(uint64_t));
  constexpr uint64_t anchors[]{2,2,3,9,5,1};
  constexpr int32_t inner[]{0,0,1,2,0,0};
  uint64_t local_nodes{},local_edges{},outside_nodes{},outside_edges{},logical_nodes{},logical_edges{};
  for(unsigned round=0;round<6;++round){
    memory_budget em{uint64_t{16}<<20},cm{uint64_t{16}<<20},fm{uint64_t{16}<<20},om{uint64_t{32}<<20},pm{uint64_t{32}<<20};
    load_options eo{.memory=&em,.storage=pool,.genomes=source_mode,.force_hash_collisions=collision};
    auto co=eo;co.memory=&cm;auto fo=eo;fo.memory=&fm;auto oo=mo;oo.memory=&om;auto po=oo;po.memory=&pm;
    anchor_handle handle{};CHECK(owner.prepare_anchor(anchors[round],handle,err));
    graph extracted{},candidate{},full{},actual{},expected{};anchored_extraction_metrics extraction{};
    CHECK(atlas.extract(handle,extracted,eo,extraction,err));co.root_boundary=atlas.boundary(handle);
    CHECK(replacement(extracted,candidate,co,err,inner[round],round<2));
    // Repeated equal-weight +0 must retain the initially stored -0 sign.
    if(round==1)candidate.edges[0].weight=0.0f;
    CHECK(equivalent_full(source,atlas,handle,candidate,full,fo,err));
    CHECK(owner.add_anchored(handle,candidate,err) && reference.add(full,err));
    CHECK(owner.snapshot(actual,oo,err) && reference.snapshot(expected,po,err));
    CHECK(same_snapshot(actual,expected) && same_occurrences(owner,reference));
    CHECK(validate_semantics_dense(actual,oo,err) && validate_semantics_dense(expected,po,err));
    local_nodes+=candidate.nodes.size()-1;local_edges+=candidate.edges.size();
    const auto removed=handle.preorder_end()-handle.preorder_begin();
    outside_nodes+=source.nodes.size()-removed;outside_edges+=source.edges.size()-removed;
    logical_nodes+=full.nodes.size();logical_edges+=full.edges.size();
    CHECK(owner.metrics.graphs_added==reference.metrics.graphs_added && owner.metrics.source_nodes==reference.metrics.source_nodes &&
      owner.metrics.source_edges==reference.metrics.source_edges && owner.metrics.duplicate_nodes==reference.metrics.duplicate_nodes &&
      owner.metrics.duplicate_edges==reference.metrics.duplicate_edges && owner.metrics.logical_leaf_memberships==reference.metrics.logical_leaf_memberships);
    CHECK(!mm.scratch_current() && frozen.unchanged(source));
  }
  const auto& m=owner.metrics;
  CHECK(m.anchored_calls==6 && m.anchored_successes==6 && !m.anchored_failures && m.add_calls==1 && m.add_rank_builds==1 && !m.add_rank_reuses);
  CHECK(m.anchored_local_nodes==local_nodes && m.anchored_local_edges==local_edges && m.anchored_projection_work.edges==local_nodes);
  CHECK(m.anchored_outside_node_scans==6*source.nodes.size() && m.anchored_outside_edge_scans==6*source.edges.size());
  CHECK(m.anchored_outside_nodes==outside_nodes && m.anchored_outside_edges==outside_edges &&
    m.anchored_logical_nodes==logical_nodes && m.anchored_logical_edges==logical_edges);
  CHECK(stable_ua->source_count==7 && stable_leaf && stable_leaf->source_count==7);
}
void rejection(unsigned kind) {
  memory_budget sm{uint64_t{16}<<20},am{uint64_t{16}<<20},mm{uint64_t{16}<<20},other_memory{uint64_t{16}<<20};
  memory_budget em{uint64_t{16}<<20},cm{uint64_t{16}<<20},pm{uint64_t{16}<<20},om{uint64_t{16}<<20};
  load_options so{.memory=&sm},ao{.memory=&am},mo{.memory=&mm},eo{.memory=&em},co{.memory=&cm},po{.memory=&pm},oo{.memory=&om};
  graph source{},extracted{},candidate{},previous{};error err{};CHECK(source_fixture(source,so,err));
  anchored_source atlas{},different{};CHECK(atlas.initialize(source,17,ao,err) && different.initialize(source,18,ao,err));
  merge_dag owner{},other{};CHECK(owner.initialize(mo,err) && owner.bind_source(atlas,err));
  auto other_options=mo;other_options.memory=&other_memory;
  CHECK(other.initialize(other_options,err) && other.bind_source(kind==2?different:atlas,err));
  anchor_handle handle{},foreign{};CHECK(owner.prepare_anchor(2,handle,err) && other.prepare_anchor(2,foreign,err));
  anchored_extraction_metrics extraction{};CHECK(atlas.extract(handle,extracted,eo,extraction,err));
  co.root_boundary=atlas.boundary(handle);CHECK(replacement(extracted,candidate,co,err,0,false,kind==7,kind==10));
  CHECK(owner.snapshot(previous,po,err));fitch_test::frozen frozen{source};
  if(kind==0)CHECK(atlas.prepare_anchor(2,handle,err)); // Atlas-only, no destination binding.
  if(kind==1 || kind==2)handle=foreign;
  if(kind==3)CHECK(owner.prepare_anchor(9,handle,err)); // Same parent, disjoint clade.
  if(kind==4)candidate.nodes[0].genome={};
  if(kind==5)candidate.strings[0]='C';
  if(kind==6)candidate.strings[candidate.nodes[3].compat_sample.offset]='z';
  if(kind==8){const uint32_t nan=0x7fc00000;memcpy(&candidate.edges[0].weight,&nan,4);}
  if(kind==9)candidate.edges[0].clade=1;
  if(kind==11)candidate.strings[candidate.nodes[6].compat_sample.offset]='a'; // Duplicate equal-genome identity.
  if(kind==12)candidate.outgoing[0]=candidate.edges.size();
  uint64_t occupied{};
  if(kind==13){occupied=mm.limit()-mm.current()-1;CHECK(mm.charge(occupied,err));}
  CHECK(!owner.add_anchored(handle,candidate,err) && !owner.usable());
  if(kind==13){CHECK(err.code==errc::resource_limit);mm.uncharge(occupied);}
  CHECK(owner.metrics.anchored_calls==1 && owner.metrics.anchored_failures==1 && !owner.metrics.anchored_successes && owner.metrics.graphs_added==1);
  graph refused{};CHECK(!owner.snapshot(refused,oo,err) && !owner.add(source,err) && !owner.add_anchored(handle,candidate,err));
  CHECK(validate_semantics_dense(previous,po,err) && frozen.unchanged(source) && !mm.scratch_current());
}
void whole_input_guard() {
  memory_budget sm{uint64_t{16}<<20},am{uint64_t{16}<<20},mm{uint64_t{16}<<20},em{uint64_t{16}<<20};
  graph source{},fragment{};error err{};CHECK(source_fixture(source,{.memory=&sm},err));anchored_source atlas{};
  CHECK(atlas.initialize(source,17,{.memory=&am},err));anchor_handle handle{};CHECK(atlas.prepare_anchor(2,handle,err));
  anchored_extraction_metrics metrics{};CHECK(atlas.extract(handle,fragment,{.memory=&em},metrics,err));
  merge_dag owner{};CHECK(owner.initialize({.memory=&mm},err) && owner.add(source,err));
  CHECK(!owner.add(fragment,err) && !owner.usable());
  merge_dag uninitialized{};CHECK(!uninitialized.add_anchored(handle,fragment,err) && uninitialized.metrics.anchored_failures==1);
}
void reference_ua_guards(storage_backend pool, genome_mode mode) {
  memory_budget sm{uint64_t{16}<<20},am{uint64_t{16}<<20},em{uint64_t{16}<<20};
  load_options so{.memory=&sm,.storage=pool,.genomes=mode},eo{.memory=&em,.storage=pool,.genomes=mode};
  graph source{},fragment{};error err{};CHECK(source_fixture(source,so,err));anchored_source atlas{};
  CHECK(atlas.initialize(source,17,{.memory=&am},err));anchor_handle handle{};CHECK(atlas.prepare_anchor(2,handle,err));
  anchored_extraction_metrics extraction{};CHECK(atlas.extract(handle,fragment,eo,extraction,err));
  CHECK(fragment.nodes[fragment.root].genome.count!=0);
  auto fixed=eo;fixed.root_boundary=atlas.boundary(handle);CHECK(validate_semantics(fragment,fixed,err));
  // A valid finalized fragment must fail even as the FIRST ordinary input,
  // before projection can silently discard its inherited nonreference UA.
  {
    memory_budget mm{uint64_t{16}<<20},om{uint64_t{16}<<20};
    load_options mo{.memory=&mm,.storage=pool,.genomes=mode},oo{.memory=&om,.storage=pool,.genomes=mode};
    merge_dag owner{};CHECK(owner.initialize(mo,err));
    CHECK(!owner.add(fragment,err) && err.code==errc::unsupported && !owner.usable());
    CHECK(owner.metrics.add_calls==1 && owner.metrics.add_failures==1 && !owner.metrics.graphs_added &&
      !owner.metrics.add_projection_work.edges && owner.node_count()==1 && owner.edge_count()==0);
    graph refused{};CHECK(!owner.add(source,err) && !owner.snapshot(refused,oo,err));
  }
  {
    // Ordinary mutation projection still ignores invalid cached genomes at
    // EVERY node, including UA. A valid fixed boundary above is different.
    memory_budget im{uint64_t{16}<<20},mm{uint64_t{16}<<20},rm{uint64_t{16}<<20};
    memory_budget om{uint64_t{16}<<20},pm{uint64_t{16}<<20};
    auto input=so;input.memory=&im;auto mo=so;mo.memory=&mm;auto ro=so;ro.memory=&rm;
    auto oo=so;oo.memory=&om;auto po=so;po.memory=&pm;
    graph invalid_caches{},actual{},expected{};CHECK(source_fixture(invalid_caches,input,err));
    for(uint64_t n=0;n<invalid_caches.nodes.size();++n)invalid_caches.nodes[n].genome={none,none};
    merge_dag owner{},reference{};CHECK(owner.initialize(mo,err) && reference.initialize(ro,err));
    CHECK(owner.add(invalid_caches,err) && owner.usable() && reference.add(source,err));
    CHECK(owner.snapshot(actual,oo,err) && reference.snapshot(expected,po,err));
    CHECK(same_snapshot(actual,expected) && validate_semantics_dense(actual,oo,err));
  }
  const root_genome_boundary seeds[]{
    {&source.genome_storage,source.nodes[1].genome}, // Nonreference fixed seed.
    {&source.genome_storage,{}},                    // Explicit empty fixed seed.
    {nullptr,source.nodes[1].genome}                // Invalid orphan handle too.
  };
  for(const auto& seed:seeds){
    memory_budget mm{uint64_t{16}<<20},om{uint64_t{16}<<20};
    load_options mo{.memory=&mm,.storage=pool,.genomes=mode},oo{.memory=&om,.storage=pool,.genomes=mode};
    auto seeded=mo;seeded.root_boundary=seed;merge_dag owner{};
    CHECK(!owner.initialize(seeded,err) && err.code==errc::unsupported && !owner.usable() && !mm.current());
    CHECK(owner.initialize(mo,err) && owner.add(source,err));
    seeded=oo;seeded.root_boundary=seed;graph refused{},retry{};
    CHECK(!owner.snapshot(refused,seeded,err) && err.code==errc::unsupported && owner.usable());
    CHECK(!refused.memory && !refused.finalized && !refused.nodes.size() && !om.current() &&
      owner.metrics.snapshot_calls==1 && owner.metrics.snapshot_failures==1);
    CHECK(owner.snapshot(retry,oo,err) && !retry.nodes[retry.root].genome.count &&
      validate_semantics_dense(retry,oo,err) && owner.metrics.snapshot_calls==2 && owner.metrics.snapshot_failures==1);
  }
}
} // namespace

int main() {
  for(auto pool:fitch_test::pools)for(auto source_mode:fitch_test::modes)for(auto owner_mode:fitch_test::modes)
    for(bool collision:fitch_test::booleans)equivalence(pool,source_mode,owner_mode,collision);
  for(unsigned kind=0;kind<14;++kind)rejection(kind);
  whole_input_guard();
  for(auto pool:fitch_test::pools)for(auto mode:fitch_test::modes)reference_ua_guards(pool,mode);
  if(!failures)printf("Anchored merge full-equivalent science, eager multiplicity and rejection contracts passed\n");
  return failures?1:0;
}
