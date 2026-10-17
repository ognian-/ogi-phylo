#include <ogi_phylo/merge.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value, int line) {
  if (!value) { printf("snapshot key integration assertion failed at %d\n", line); ++failures; }
}
#define CHECK(value) check(bool(value), __LINE__)
constexpr storage_backend backends[]{storage_backend::chain, storage_backend::cdra};
constexpr genome_mode modes[]{genome_mode::copied, genome_mode::shared};
constexpr bool collisions[]{false, true};
constexpr uint8_t n0[]{'b'}, n1[]{'a','a'}, n2[]{'a',0}, n3[]{'a'}, n4[]{'z'}, n5[]{'A'}, n6[]{0xc3,0xa9}, n7[]{'a',0xff};
struct name { const uint8_t* data; uint64_t size; };
constexpr name names[]{{n0,1},{n1,2},{n2,2},{n3,1},{n4,1},{n5,1},{n6,2},{n7,2}};
struct planned_edge { uint64_t parent{}, child{}, clade{}; };

// A balanced DAG with two genomic alternatives at each inner group. The two
// genomes [(1,C)] and [(1,C),(2,G)] exercise proper-prefix entry ordering. Every
// partition occurs twice, and every named leaf has the empty reference genome.
bool fixture(graph& g, const load_options& options, error& err, bool earlier = false, bool permute = false,
             bool sparse_partition = false) {
  planned_edge edges[42]{}; uint64_t used{};
  auto append = [&](uint64_t parent, uint64_t child, uint64_t clade) { edges[used++] = {parent,child,clade}; };
  auto node = [](uint64_t group, uint64_t variant) { return 1 + (group-1)*2 + variant; };
  append(0,1,0); append(0,2,0);
  for (uint64_t group = 1; group <= 7; ++group) for (uint64_t variant = 0; variant < 2; ++variant)
    for (uint64_t side = 0; side < 2; ++side) {
      const auto child_group = group*2+side, clade = permute ? 1-side : side;
      if (child_group < 8) { append(node(group,variant),node(child_group,0),clade); append(node(group,variant),node(child_group,1),clade); }
      else {
        auto leaf = child_group-8;
        if (permute && (leaf == 0 || leaf == 4)) leaf ^= 4;
        append(node(group,variant),15+leaf,clade);
      }
    }
  if (sparse_partition) {
    // Remove just the G alternative of the final cherry. Its C alternative
    // still reaches both leaves, but that one partition now occurs only once.
    uint64_t retained{};
    for (uint64_t i=0;i<used;++i) if (edges[i].parent!=14 && edges[i].child!=14) edges[retained++]=edges[i];
    used=retained;
  }
  auto base = [&](uint64_t id, uint64_t site) -> int32_t {
    if (!id || id >= 15 || (earlier && id == 1)) return 0;
    return site == 0 ? 1 : (id-1)%2 ? 2 : 0;
  };
  uint64_t changes{}, strings = 2;
  for (uint64_t i=0;i<used;++i) for (uint64_t site = 0; site < 2; ++site)
    changes += base(edges[i].parent,site) != base(edges[i].child,site);
  for (auto text : names) strings += text.size;
  const uint64_t nodes=sparse_partition?22:23;
  if (used != (sparse_partition?38:42) || !g.initialize({.nodes = nodes,.edges = used,.mutations = changes,.alleles = changes,
                                  .strings = strings,.samples = 8},options,err)) return false;
  g.strings[0] = g.strings[1] = 'A'; g.reference_sequence = {0,2};
  uint64_t offset = 2;
  for (uint64_t i = 0; i < 8; ++i) {
    auto& n = g.nodes[15+i-uint64_t(sparse_partition)]; n.compat_sample_present = true; n.compat_sample = {offset,names[i].size};
    n.samples_begin = i; n.sample_count = 1; g.samples[i] = n.compat_sample;
    for (uint64_t j = 0; j < names[i].size; ++j) g.strings[offset++] = names[i].data[j];
  }
  for (uint64_t i = 0; i < nodes; ++i) g.nodes[i].source_id = int64_t(permute ? 700000-i*17 : 1000+i*19);
  uint64_t mutation{};
  for (uint64_t i = 0; i < used; ++i) {
    const auto& source = edges[permute ? used-i-1 : i]; auto& e = g.edges[i];
    e = {.source_id = int64_t(3000+i*7),.parent = source.parent-uint64_t(sparse_partition&&source.parent>14),
         .child = source.child-uint64_t(sparse_partition&&source.child>14),.clade = source.clade,
         .mutation_begin = mutation,.weight = 1.0f};
    for (uint64_t site = 0; site < 2; ++site) if (base(source.parent,site) != base(source.child,site)) {
      g.mutations[mutation] = {.position = int32_t(site+1),.parent = base(source.parent,site),
                               .alleles_begin = mutation,.allele_count = 1};
      g.alleles[mutation++] = base(source.child,site); ++e.mutation_count;
    }
  }
  return mutation == changes && finalize_graph(g,options,err);
}

int text_compare(const graph& g, text_ref a, text_ref b) {
  for (uint64_t i = 0; i < a.size && i < b.size; ++i) {
    const auto x = g.strings[a.offset+i], y = g.strings[b.offset+i];
    if (x != y) return x < y ? -1 : 1;
  }
  return a.size == b.size ? 0 : a.size < b.size ? -1 : 1;
}
int set_compare(uint64_t a, uint64_t b) {
  while (a && b) {
    const auto x = __builtin_ctzll(a), y = __builtin_ctzll(b);
    if (x != y) return x < y ? -1 : 1;
    a &= a-1; b &= b-1;
  }
  return a == b ? 0 : a ? 1 : -1;
}
struct partition { uint64_t sets[8]{}, count{}; };
int partition_compare(const partition& a, const partition& b) {
  for (uint64_t i = 0; i < a.count && i < b.count; ++i) {
    const auto compared = set_compare(a.sets[i],b.sets[i]); if (compared) return compared;
  }
  return a.count == b.count ? 0 : a.count < b.count ? -1 : 1;
}

// Independent materialized genome + flat-bitset partition order. This neither
// imports nor calls the rank helper, Patricia comparators or merger internals.
void independent_order(const graph& g, memory_budget& memory, error& err) {
  CHECK(g.nodes.size() < 128 && g.root == 0); if (g.nodes.size() >= 128) return;
  uint64_t leaves[8]{}, leaf_count{}, descendants[128]{}; partition partitions[128]{};
  for (uint64_t i = 1; i < g.nodes.size(); ++i) if (g.nodes[i].kind == node_kind::leaf) {
    CHECK(leaf_count < 8); if (leaf_count < 8) leaves[leaf_count++] = i;
  }
  for (uint64_t i = 1; i < leaf_count; ++i) {
    auto value = leaves[i], at = i;
    while (at && text_compare(g,g.nodes[value].compat_sample,g.nodes[leaves[at-1]].compat_sample) < 0) {
      leaves[at] = leaves[at-1]; --at;
    }
    leaves[at] = value;
  }
  for (uint64_t i = 0; i < leaf_count; ++i) {
    CHECK(leaves[i] == g.nodes.size()-leaf_count+i); descendants[leaves[i]] = uint64_t{1} << i;
    if (i) CHECK(text_compare(g,g.nodes[leaves[i-1]].compat_sample,g.nodes[leaves[i]].compat_sample) < 0);
  }
  for (uint64_t order = g.topological.size(); order-- > 0;) {
    const auto id = g.topological[order]; const auto& n = g.nodes[id];
    if (!n.outgoing_count) continue;
    auto& p = partitions[id]; uint64_t last = __UINT64_MAX__, clade_set{};
    for (uint64_t j = 0; j < n.outgoing_count; ++j) {
      const auto& e = g.edges[g.outgoing[n.outgoing_begin+j]];
      if (e.clade == last) CHECK(clade_set == descendants[e.child]);
      else {
        CHECK(p.count < 8); CHECK(!(descendants[id] & descendants[e.child]));
        if (p.count < 8) p.sets[p.count++] = descendants[e.child];
        descendants[id] |= descendants[e.child]; clade_set = descendants[e.child];
      }
      last = e.clade;
    }
    for (uint64_t i = 1; i < p.count; ++i) {
      auto value = p.sets[i], at = i;
      while (at && set_compare(value,p.sets[at-1]) < 0) { p.sets[at] = p.sets[at-1]; --at; }
      p.sets[at] = value;
    }
  }
  CHECK(descendants[g.root] == (uint64_t{1} << leaf_count)-1);
  buffer<genome_entry> a{memory,true}, b{memory,true};
  for (uint64_t i = 1; i < g.nodes.size()-leaf_count; ++i) {
    CHECK(g.nodes[i].kind == node_kind::inner);
    if (i == 1) continue;
    CHECK(materialize_genome(g,i-1,a,err)); CHECK(materialize_genome(g,i,b,err)); int compared{};
    size_t j{};
    while (j < a.size() && j < b.size() && !compared) {
      if (a[j].position != b[j].position) compared = a[j].position < b[j].position ? -1 : 1;
      else if (a[j].base != b[j].base) compared = a[j].base < b[j].base ? -1 : 1;
      ++j;
    }
    if (!compared && a.size() != b.size()) compared = a.size() < b.size() ? -1 : 1;
    if (!compared) compared = partition_compare(partitions[i-1],partitions[i]);
    CHECK(compared < 0);
  }
  CHECK(validate_semantics(g,{.memory=&memory},err)); CHECK(validate_semantics_dense(g,{.memory=&memory},err));
}

bool equal_dump(const graph& left, const graph& right, error& err) {
  auto* a = tmpfile(); auto* b = tmpfile();
  if (!a || !b) { if (a) fclose(a); if (b) fclose(b); return false; }
  bool equal = dump_graph(left,fileno(a),err) && dump_graph(right,fileno(b),err);
  if (equal) equal = !fseek(a,0,SEEK_SET) && !fseek(b,0,SEEK_SET);
  while (equal) { const auto x=fgetc(a), y=fgetc(b); if (x!=y) { equal=false; break; } if (x==EOF) { equal=!ferror(a)&&!ferror(b); break; } }
  if (fclose(a)) equal=false;
  if (fclose(b)) equal=false;
  return equal;
}

void lifecycle(storage_backend backend, genome_mode mode, bool collision) {
  memory_budget owner_memory{uint64_t{16}<<20}, output_memory{uint64_t{32}<<20}; error err{};
  load_options owner{.memory=&owner_memory,.storage=backend,.genomes=mode,.force_hash_collisions=collision};
  load_options output{.memory=&output_memory,.storage=backend,.genomes=mode,.force_hash_collisions=collision};
  {
    graph saved{};
    {
      merge_dag merged{}; CHECK(merged.initialize(owner,err));
      { graph source{}; CHECK(fixture(source,owner,err)); CHECK(merged.add(source,err)); }
      const auto* stable_node=&merged.node_at(1); const auto* stable_edge=&merged.edge_at(0);
      const auto owner_bytes=owner_memory.current(), owner_allocs=owner_memory.allocation_count();
      graph first{}, repeated{}; CHECK(merged.snapshot(first,output,err)); independent_order(first,output_memory,err);
      CHECK(merged.metrics.snapshot_leaf_placements==8 && merged.metrics.snapshot_internal_nodes==14);
      CHECK(merged.metrics.snapshot_genome_key_selected_keys==2 && merged.metrics.snapshot_genome_key_selected_references==14);
      CHECK(merged.metrics.snapshot_genome_key_candidate_keys==2 && merged.metrics.snapshot_genome_key_candidate_references==14);
      CHECK(merged.metrics.snapshot_genome_key_coverage_rejections==0);
      CHECK(merged.metrics.snapshot_partition_key_selected_keys==7 && merged.metrics.snapshot_partition_key_selected_references==14);
      CHECK(merged.metrics.snapshot_partition_key_candidate_keys==7 && merged.metrics.snapshot_partition_key_candidate_references==14);
      CHECK(merged.metrics.snapshot_partition_key_coverage_rejections==0);
      CHECK(merged.metrics.snapshot_genome_cached_comparisons>0 && merged.metrics.snapshot_partition_cached_comparisons>0);
      CHECK(merged.metrics.snapshot_mutation_count_edges==first.edges.size() && merged.metrics.snapshot_mutation_write_edges==first.edges.size());
      CHECK(merged.metrics.snapshot_mutation_count==first.mutations.size() && merged.metrics.snapshot_mutation_write==first.mutations.size());
      CHECK(merged.metrics.genome_branch_visits==merged.metrics.snapshot_key_work.branch_visits+merged.metrics.snapshot_order_work.branch_visits+
        merged.metrics.snapshot_mutation_count_work.branch_visits+merged.metrics.snapshot_mutation_write_work.branch_visits);
      CHECK(merged.metrics.snapshot_key_plan_bytes>0 && output_memory.scratch_peak()>=merged.metrics.snapshot_key_plan_bytes);
      CHECK(merged.snapshot(repeated,output,err)); CHECK(equal_dump(first,repeated,err));
      CHECK(merged.metrics.snapshot_genome_key_selected_keys==4 && merged.metrics.snapshot_partition_key_selected_keys==14);
      CHECK(owner_memory.current()==owner_bytes && owner_memory.allocation_count()==owner_allocs && output_memory.scratch_current()==0);
      const auto successful_ns=merged.metrics.snapshot_ns, successful_work=merged.metrics.genome_branch_visits;
      const auto failures_before=merged.metrics.snapshot_failures;
      constexpr uint64_t limits[]{1000,8192};
      for (auto limit : limits) {
        memory_budget limited{limit};
        {
          load_options bounded{.memory=&limited,.storage=backend,.genomes=mode}; graph failed{};
          const auto emit_before=merged.metrics.snapshot_emit_ns;
          CHECK(!merged.snapshot(failed,bounded,err)); CHECK(err.code==errc::resource_limit && merged.usable());
          CHECK(merged.metrics.snapshot_ns==successful_ns && merged.metrics.genome_branch_visits==successful_work);
          if (limit==1000) CHECK(merged.metrics.snapshot_emit_ns==emit_before);
          else CHECK(merged.metrics.snapshot_emit_ns>emit_before);
        }
        CHECK(limited.current()==0 && limited.scratch_current()==0);
      }
      CHECK(merged.metrics.snapshot_failures==failures_before+2);
      graph retry{}; CHECK(merged.snapshot(retry,output,err)); CHECK(equal_dump(first,retry,err));
      // Corrupted private-plan diagnostics fail before dereferencing a bad rank.
      uint64_t leaf=0;
      for (uint64_t i=1;i<merged.node_count();++i) if (merged.node_at(i).kind==node_kind::leaf) { leaf=i; break; }
      auto& leaf_record=const_cast<merge_node&>(merged.node_at(leaf)); const auto prior_sample=leaf_record.sample;
      leaf_record.sample=__UINT64_MAX__;
      { graph invalid{}; CHECK(!merged.snapshot(invalid,output,err)); CHECK(err.code==errc::invalid_graph && merged.usable()); }
      leaf_record.sample=prior_sample;
      // This adds an internal reference to the ALREADY existing empty genome,
      // formerly used only on leaves. A fresh snapshot must include that key.
      const auto prior_genomes=merged.metrics.unique_genomes;
      { graph earlier{}; CHECK(fixture(earlier,owner,err,true)); CHECK(merged.add(earlier,err)); }
      CHECK(merged.metrics.unique_genomes==prior_genomes);
      const auto candidate_keys_before=merged.metrics.snapshot_genome_key_candidate_keys;
      const auto candidate_refs_before=merged.metrics.snapshot_genome_key_candidate_references;
      const auto selected_before=merged.metrics.snapshot_genome_key_selected_keys;
      const auto comparisons_before=merged.metrics.snapshot_genome_key_comparisons;
      const auto cached_before=merged.metrics.snapshot_genome_cached_comparisons;
      const auto direct_before=merged.metrics.snapshot_genome_direct_comparisons;
      const auto rejected_before=merged.metrics.snapshot_genome_key_coverage_rejections;
      const auto partition_candidates_before=merged.metrics.snapshot_partition_key_candidate_keys;
      graph grown{}; CHECK(merged.snapshot(grown,output,err)); independent_order(grown,output_memory,err);
      CHECK(grown.nodes.size()==24 && grown.edges.size()==47);
      // The new singleton internal genome makes coverage partial (14/15 refs).
      // Reject speculative ranks before exact ordering, use direct queries,
      // and retain the discovered repeated-key counts for honest accounting.
      CHECK(merged.metrics.snapshot_genome_key_candidate_keys==candidate_keys_before+2);
      CHECK(merged.metrics.snapshot_genome_key_candidate_references==candidate_refs_before+14);
      CHECK(merged.metrics.snapshot_genome_key_coverage_rejections==rejected_before+1);
      CHECK(merged.metrics.snapshot_genome_key_selected_keys==selected_before && merged.metrics.snapshot_genome_key_comparisons==comparisons_before);
      CHECK(merged.metrics.snapshot_genome_cached_comparisons==cached_before && merged.metrics.snapshot_genome_direct_comparisons>direct_before);
      CHECK(merged.metrics.snapshot_partition_key_candidate_keys==partition_candidates_before);
      { graph permuted{}; CHECK(fixture(permuted,owner,err,true,true)); CHECK(merged.add(permuted,err)); CHECK(merged.add(permuted,err)); }
      CHECK(merged.snapshot(saved,output,err)); independent_order(saved,output_memory,err);
      CHECK(stable_node==&merged.node_at(1) && stable_edge==&merged.edge_at(0));
      independent_order(first,output_memory,err);
      merge_dag reverse{}; CHECK(reverse.initialize(owner,err));
      { graph x{},y{},z{}; CHECK(fixture(x,owner,err,true,true)); CHECK(fixture(y,owner,err,true)); CHECK(fixture(z,owner,err));
        CHECK(reverse.add(x,err)); CHECK(reverse.add(y,err)); CHECK(reverse.add(z,err)); }
      graph opposite{}; CHECK(reverse.snapshot(opposite,output,err)); CHECK(equal_dump(saved,opposite,err));
    }
    independent_order(saved,output_memory,err); CHECK(owner_memory.current()==0 && output_memory.scratch_current()==0);
  }
  CHECK(owner_memory.current()==0 && output_memory.current()==0 && output_memory.scratch_current()==0);
}

void partial_base_plans(storage_backend backend) {
  memory_budget memory{uint64_t{16}<<20};
  {
    load_options options{.memory=&memory,.storage=backend}; error err{}; graph source{};
    CHECK(fixture(source,options,err));
    struct bounded_case { uint64_t budget, payload; };
    // Each allocation includes its 16-byte header. Fail the first/second/third
    // base allocation, then the first key allocation after all base arrays fit.
    constexpr bounded_case cases[]{{199,0},{200,23*8},{400,23*16},{439,23*17}};
    for (auto test:cases) {
      merge_dag merged{}; CHECK(merged.initialize(options,err)); CHECK(merged.add(source,err));
      memory_budget output{test.budget};
      {
        load_options bounded{.memory=&output,.storage=backend}; graph failed{};
        CHECK(!merged.snapshot(failed,bounded,err)); CHECK(err.code==errc::resource_limit && merged.usable());
        CHECK(merged.metrics.snapshot_calls==1 && merged.metrics.snapshot_failures==1);
        CHECK(merged.metrics.snapshot_plan_bytes==test.payload && merged.metrics.snapshot_key_plan_bytes==0);
        CHECK(merged.metrics.snapshot_ns==0 && merged.metrics.genome_branch_visits==0 && merged.metrics.genome_leaf_visits==0);
      }
      CHECK(output.current()==0 && output.scratch_current()==0);
    }
  }
  CHECK(memory.current()==0 && memory.scratch_current()==0);
}

void partial_partition_plan(storage_backend backend, genome_mode mode, bool collision) {
  memory_budget memory{uint64_t{16}<<20};
  {
    load_options options{.memory=&memory,.storage=backend,.genomes=mode,.force_hash_collisions=collision};
    error err{}; graph source{}; CHECK(fixture(source,options,err,false,false,true));
    merge_dag merged{}; CHECK(merged.initialize(options,err)); CHECK(merged.add(source,err));
    graph result{}; CHECK(merged.snapshot(result,options,err)); independent_order(result,memory,err);
    CHECK(result.nodes.size()==22 && result.edges.size()==38);
    CHECK(merged.metrics.snapshot_genome_key_candidate_keys==2 && merged.metrics.snapshot_genome_key_candidate_references==13);
    CHECK(merged.metrics.snapshot_genome_key_selected_keys==2 && merged.metrics.snapshot_genome_key_coverage_rejections==0);
    CHECK(merged.metrics.snapshot_genome_cached_comparisons>0);
    CHECK(merged.metrics.snapshot_partition_key_eligible_references==13);
    CHECK(merged.metrics.snapshot_partition_key_candidate_keys==6 && merged.metrics.snapshot_partition_key_candidate_references==12);
    CHECK(merged.metrics.snapshot_partition_key_coverage_rejections==1);
    CHECK(merged.metrics.snapshot_partition_key_selected_keys==0 && merged.metrics.snapshot_partition_key_comparisons==0);
    CHECK(merged.metrics.snapshot_partition_cached_comparisons==0 && merged.metrics.snapshot_partition_direct_comparisons>0);
    CHECK(memory.scratch_current()==0);
  }
  CHECK(memory.current()==0 && memory.scratch_current()==0);
}
} // namespace

int main() {
  for (auto backend:backends) for (auto mode:modes) for (auto collision:collisions) {
    lifecycle(backend,mode,collision); partial_partition_plan(backend,mode,collision);
  }
  for (auto backend:backends) partial_base_plans(backend);
  if (!failures) printf("snapshot key integration tests passed\n");
  return failures ? 1 : 0;
}
