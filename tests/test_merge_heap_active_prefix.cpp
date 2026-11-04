#include "structural_merge_fixture.hpp"
#include <stdio.h>
#include <string.h>

using namespace ogi_phylo;
namespace sm = structural_merge_test;
namespace {
int failures{};
void check(bool v, int line) {
  if (!v) { fprintf(stderr, "merge active-prefix assertion at %d\n", line); ++failures; }
}
#define CHECK(v) check(bool(v), __LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false, __LINE__); return; } } while (false)
load_options options(memory_budget& m) {
  return {.memory=&m, .storage=storage_backend::chain, .force_hash_collisions=true,
          .workers=1, .max_nodes=64, .max_edges=128};
}
struct ledger { uint64_t current, peak, allocations, copies, scratch, scratch_peak; };
ledger observe(const memory_budget& m) {
  return {m.current(), m.peak(), m.allocation_count(), m.tracked_copy_bytes(),
          m.scratch_current(), m.scratch_peak()};
}
bool same(ledger a, ledger b) {
  return a.current==b.current && a.peak==b.peak && a.allocations==b.allocations &&
         a.copies==b.copies && a.scratch==b.scratch && a.scratch_peak==b.scratch_peak;
}
struct owner_bytes {
  merge_metrics metrics{}; merge_node nodes[16]{}; merge_edge edges[24]{};
  uint64_t n{}, e{}, revision{}; bool bounded{};
  explicit owner_bytes(const merge_dag& m)
      : n{m.node_count()}, e{m.edge_count()}, revision{m.mutation_revision()},
        bounded{n<=16 && e<=24} {
    ::memcpy(&metrics, &m.metrics, sizeof metrics);
    if (bounded) {
      for (uint64_t i=0; i<n; ++i) ::memcpy(&nodes[i], &m.node_at(i), sizeof(merge_node));
      for (uint64_t i=0; i<e; ++i) ::memcpy(&edges[i], &m.edge_at(i), sizeof(merge_edge));
    }
  }
  bool unchanged(const merge_dag& m) const {
    if (!bounded || n!=m.node_count() || e!=m.edge_count() ||
        revision!=m.mutation_revision() || ::memcmp(&metrics, &m.metrics, sizeof metrics)) return false;
    for (uint64_t i=0; i<n; ++i)
      if (::memcmp(&nodes[i], &m.node_at(i), sizeof(merge_node))) return false;
    for (uint64_t i=0; i<e; ++i)
      if (::memcmp(&edges[i], &m.edge_at(i), sizeof(merge_edge))) return false;
    return true;
  }
};
void query(const merge_dag& owner, const merge_partition_view& view, const graph& flat,
           memory_budget& scratch, uint64_t existing, uint64_t novel) {
  error e{}; merge_partition_novelty_report report{};
  REQUIRE(owner.count_novel_tree_partitions(view, flat, scratch, report, e));
  CHECK(e.code==errc::none && report.attempted && report.complete && report.problem==errc::none &&
        report.problem_offset==0 && report.partition_prefix==view.partition_prefix &&
        report.leaves==4 && report.inner_nodes==2 && report.unknown_leaves==0 &&
        report.existing_partitions==existing && report.novel_partitions==novel);
  CHECK(!scratch.current() && !scratch.scratch_current() && scratch.allocation_count());
}
void scenario(memory_budget& sources, memory_budget& flat_memory, memory_budget& binary_memory,
              memory_budget& query_memory, memory_budget& validation) {
  // Literal child clades: flat a|b|c, abc|d; binary a|b, ab|c, abc|d.
  sm::model flat_model{}; flat_model.nodes=7;
  for (unsigned i=0; i<4; ++i) flat_model.taxon[3+i]=uint8_t(i+1);
  sm::add(flat_model, 0, 2, 0, -0.0f);
  sm::add(flat_model, 2, 1, 0, 1); sm::add(flat_model, 2, 6, 1, 2);
  sm::add(flat_model, 1, 3, 0, 3); sm::add(flat_model, 1, 4, 1, 4); sm::add(flat_model, 1, 5, 2, 5);
  sm::model binary_model{}; binary_model.nodes=8;
  for (unsigned i=0; i<4; ++i) binary_model.taxon[4+i]=uint8_t(i+1);
  sm::add(binary_model, 0, 1, 0, -0.0f);
  sm::add(binary_model, 1, 2, 0, 1); sm::add(binary_model, 1, 7, 1, 2);
  sm::add(binary_model, 2, 3, 0, 3); sm::add(binary_model, 2, 6, 1, 4);
  sm::add(binary_model, 3, 4, 0, 5); sm::add(binary_model, 3, 5, 1, 6);
  error e{}; graph flat{}, binary{};
  REQUIRE(sm::emit(flat_model, flat, options(sources), e) &&
          sm::emit(binary_model, binary, options(sources), e));
  REQUIRE(sm::science(flat, flat_model, sm::labels::letters, validation, e) &&
          sm::science(binary, binary_model, sm::labels::letters, validation, e));
  // Physical inner1 precedes root2 despite root2 being its topological parent.
  CHECK(flat.root==0 && flat.nodes[1].kind==node_kind::inner && flat.nodes[1].outgoing_count==3 &&
        flat.nodes[2].kind==node_kind::inner && flat.nodes[2].outgoing_count==2);
  fitch_test::frozen flat_before{flat}, binary_before{binary};
  const auto source_ledger=observe(sources);
  merge_dag flat_owner{}, binary_owner{};
  REQUIRE(flat_owner.initialize(options(flat_memory), e) && flat_owner.add(flat, e) &&
          binary_owner.initialize(options(binary_memory), e) && binary_owner.add(binary, e));
  const owner_bytes flat_bytes{flat_owner}, binary_bytes{binary_owner};
  const auto flat_ledger=observe(flat_memory), binary_ledger=observe(binary_memory);
  merge_partition_view flat_view{}, binary_view{};
  REQUIRE(flat_owner.capture_partition_view(flat_view, e) &&
          binary_owner.capture_partition_view(binary_view, e));
  const auto flat_prefix=flat_view.partition_prefix, binary_prefix=binary_view.partition_prefix;
  CHECK(flat_view.owner==&flat_owner && binary_view.owner==&binary_owner && flat_prefix && binary_prefix);
  query(flat_owner, flat_view, flat, query_memory, 2, 0);
  query(binary_owner, binary_view, flat, query_memory, 1, 1);
  CHECK(flat_bytes.unchanged(flat_owner) && binary_bytes.unchanged(binary_owner) &&
        same(flat_ledger, observe(flat_memory)) && same(binary_ledger, observe(binary_memory)) &&
        flat_before.unchanged(flat) && binary_before.unchanged(binary) && same(source_ledger, observe(sources)) &&
        flat_view.owner==&flat_owner && flat_view.partition_prefix==flat_prefix &&
        binary_view.owner==&binary_owner && binary_view.partition_prefix==binary_prefix &&
        !validation.current() && !validation.scratch_current());
}
} // namespace
int main() {
  memory_budget sources{32*sm::mib}, flat{32*sm::mib}, binary{32*sm::mib},
                query_memory{16*sm::mib}, validation{16*sm::mib};
  scenario(sources, flat, binary, query_memory, validation);
  CHECK(!sources.current() && !sources.scratch_current() && !flat.current() && !flat.scratch_current() &&
        !binary.current() && !binary.scratch_current() && !query_memory.current() &&
        !query_memory.scratch_current() && !validation.current() && !validation.scratch_current());
  if (!failures) puts("flat child-prefix membership: self 2 existing/0 novel; binary 1 existing/1 novel; owners held");
  return failures ? 1 : 0;
}
