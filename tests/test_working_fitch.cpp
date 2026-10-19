#include "fitch_fixture.hpp"
#include <ogi_phylo/working_fitch.hpp>
#include <ogi_phylo/sampling_view.hpp>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value, int line) {
  if (!value) { printf("working Fitch assertion failed at %d\n", line); ++failures; }
}
#define CHECK(value) check(bool(value), __LINE__)
constexpr storage_backend pools[]{storage_backend::chain, storage_backend::cdra};
constexpr genome_mode modes[]{genome_mode::copied, genome_mode::shared};
constexpr bool booleans[]{false, true};

bool fixture(graph& source, const load_options& options, error& err, bool reordered = false) {
  if (!fitch_test::fixture(source, options, err, reordered)) return false;
  // The reassignment fixture intentionally contains duplicate names; mutable
  // trees require unique explicit sample identities, not arbitrary CG labels.
  for (uint64_t i = 0; i < 5; ++i) source.samples[i] = {16 + i, 1};
  for (uint64_t i = 2; i < 6; ++i)
    source.nodes[fitch_test::runtime(i, reordered)].compat_sample = source.samples[i - 2];
  return true;
}

struct frozen_working {
  memory_budget own{uint64_t{1} << 20};
  buffer<spr_node> nodes{own};
  buffer<spr_edge> edges{own};
  uint64_t live{}, allocations{}, copies{}, peak{}, scratch_live{}, scratch_peak{};
  spr_metrics metrics{};
  const spr_node* node_address{};
  const spr_edge* edge_address{};
  explicit frozen_working(const working_tree& tree) {
    error err{};
    CHECK(nodes.resize(size_t(tree.node_slots()), err) && edges.resize(size_t(tree.edge_slots()), err));
    for (uint64_t i = 0; i < tree.node_slots(); ++i) memcpy(&nodes[size_t(i)], &tree.node_at(i), sizeof(spr_node));
    for (uint64_t i = 0; i < tree.edge_slots(); ++i) memcpy(&edges[size_t(i)], &tree.edge_at(i), sizeof(spr_edge));
    auto& memory = *tree.memory(); live = memory.current(); allocations = memory.allocation_count();
    copies = memory.tracked_copy_bytes(); peak = memory.peak(); scratch_live = memory.scratch_current();
    scratch_peak = memory.scratch_peak(); metrics = tree.metrics;
    node_address = &tree.node_at(0); edge_address = &tree.edge_at(0);
  }
  bool unchanged(const working_tree& tree) const {
    if (tree.node_slots() != nodes.size() || tree.edge_slots() != edges.size() ||
        node_address != &tree.node_at(0) || edge_address != &tree.edge_at(0)) return false;
    for (size_t i = 0; i < nodes.size(); ++i) if (memcmp(&nodes[i], &tree.node_at(i), sizeof(spr_node))) return false;
    for (size_t i = 0; i < edges.size(); ++i) if (memcmp(&edges[i], &tree.edge_at(i), sizeof(spr_edge))) return false;
    auto& memory = *tree.memory();
    return live == memory.current() && allocations == memory.allocation_count() && copies == memory.tracked_copy_bytes() &&
      peak == memory.peak() && scratch_live == memory.scratch_current() && scratch_peak == memory.scratch_peak() &&
      !memcmp(&metrics, &tree.metrics, sizeof(metrics));
  }
};

int32_t working_base(const working_tree& tree, uint64_t id, int32_t position, error& err) {
  bool present{}; int32_t base{}; const auto& source = *tree.source();
  CHECK(source.genome_storage.lookup(tree.node_at(id).genome, position, present, base, err));
  return present ? base : fitch_test::reference(source.strings[source.reference_sequence.offset + uint64_t(position - 1)]);
}

// Independent four-state Sankoff costs over ALL reference sites, with no site
// discovery, optimum-mask support counts or owned graph in common with scorer.
bool oracle(const working_tree& tree, uint64_t& score, uint64_t& ua, error& err) {
  memory_budget memory{uint64_t{4} << 20}; buffer<uint64_t> order{memory}, costs{memory};
  if (!order.push(tree.root(), err) || !costs.resize(size_t(tree.node_slots() * 4), err)) return false;
  for (size_t head = 0; head < order.size(); ++head)
    for (auto edge = tree.node_at(order[head]).first_child; edge != spr_no_id; edge = tree.edge_at(edge).next)
      if (!order.push(tree.edge_at(edge).child, err)) return false;
  score = ua = 0;
  for (uint64_t position = 1; position <= tree.source()->reference_sequence.size; ++position) {
    for (size_t at = order.size(); at-- > 0;) {
      const auto id = order[at]; const auto& node = tree.node_at(id);
      for (int32_t base = 0; base < 4; ++base) {
        uint64_t cost{};
        if (node.kind == node_kind::leaf) cost = uint64_t(working_base(tree, id, int32_t(position), err) != base) * 1000000000;
        else for (auto edge = node.first_child; edge != spr_no_id; edge = tree.edge_at(edge).next) {
          const auto child = tree.edge_at(edge).child; uint64_t best = __UINT64_MAX__;
          for (uint64_t state = 0; state < 4; ++state) {
            const auto candidate = costs[size_t(child * 4 + state)] + uint64_t(uint64_t(base) != state);
            if (candidate < best) best = candidate;
          }
          cost += best;
        }
        costs[size_t(id * 4 + uint64_t(base))] = cost;
      }
    }
    const auto fixed = uint64_t(working_base(tree, tree.root(), int32_t(position), err));
    score += costs[size_t(tree.root() * 4 + fixed)];
    for (auto edge = tree.node_at(tree.root()).first_child; edge != spr_no_id; edge = tree.edge_at(edge).next) {
      const auto child = tree.edge_at(edge).child; uint64_t minimum = __UINT64_MAX__;
      for (uint64_t state = 0; state < 4; ++state) if (costs[size_t(child * 4 + state)] < minimum) minimum = costs[size_t(child * 4 + state)];
      ua += uint64_t(costs[size_t(child * 4 + fixed)] != minimum);
    }
  }
  return true;
}

bool control(const working_tree& tree, storage_backend pool, genome_mode mode,
             const fitch_options& algorithm, uint64_t& score, uint64_t& ua,
             uint64_t& discovered, error& err) {
  memory_budget snapshot_memory{uint64_t{32} << 20}, output_memory{uint64_t{32} << 20};
  load_options snapshot_options{.memory=&snapshot_memory,.storage=pool,.genomes=mode};
  load_options output_options{.memory=&output_memory,.storage=pool,.genomes=mode};
  graph snapshot{}, output{};
  if (!tree.snapshot(snapshot, snapshot_options, err) || !tree.verify_snapshot(snapshot, err)) return false;
  snapshot_options.root_boundary = {&snapshot.genome_storage, snapshot.nodes[snapshot.root].genome};
  if (!validate_semantics(snapshot, snapshot_options, err)) return false;
  tree_fitch owner{}; fitch_metrics metrics{};
  if (!owner.initialize(snapshot, snapshot_options, err) || !owner.reassign(output, output_options, algorithm, metrics, err) ||
      !owner.verify(output, output_options, algorithm, err)) return false;
  score = metrics.score; ua = metrics.ua_score; discovered = metrics.active_sites;
  return true;
}

void crossing(storage_backend source_pool, storage_backend working_pool, genome_mode mode,
              bool reordered, bool from_view, uint64_t moves) {
  memory_budget source_memory{uint64_t{32} << 20}, working_memory{uint64_t{32} << 20};
  load_options source_options{.memory=&source_memory,.storage=source_pool,.genomes=mode,.force_hash_collisions=reordered};
  load_options working_options{.memory=&working_memory,.storage=working_pool,.genomes=mode}; error err{};
  {
    graph source{}; CHECK(fixture(source, source_options, err, reordered)); if (!source.finalized) return;
    working_tree tree{};
    if (from_view) {
      memory_budget view_memory{uint64_t{8} << 20}; auto view_options = source_options; view_options.memory = &view_memory;
      tree_sampler sampler{}; sampled_tree_view view{}; sampling_metrics selected{};
      CHECK(sampler.initialize(source, source_options, err) && sampler.sample_view(1979, 12, view, view_options, selected, err));
      CHECK(tree.initialize(view, working_options, err, {.additional_node_slots=moves}));
    } else CHECK(tree.initialize(source, working_options, err, {.additional_node_slots=moves}));
    if (!tree.usable()) return;
    uint64_t random = 2718;
    for (uint64_t i = 0; i < moves; ++i) { spr_result result{}; CHECK(tree.random_step(random, 1000, result, err)); }
    CHECK(tree.validate(err));
    uint64_t expected{}, expected_ua{}; CHECK(oracle(tree, expected, expected_ua, err));
    if (!moves) CHECK(expected == 6 && expected_ua == 2);
    uint64_t expected_control{}, control_ua{}, control_sites{};
    CHECK(control(tree, working_pool, mode, {}, expected_control, control_ua, control_sites, err));
    CHECK(expected == expected_control && expected_ua == control_ua && control_sites >= 4);
    if (!moves) CHECK(control_sites == 6);
    fitch_test::frozen frozen_source{source}; frozen_working frozen_tree{tree};
    const auto source_peak = source_memory.peak(), source_scratch_peak = source_memory.scratch_peak();
    constexpr uint64_t widths[]{1, 4, __UINT64_MAX__};
    for (uint64_t width : widths) {
      memory_budget scratch{uint64_t{8} << 20}; working_fitch_metrics metrics{};
      const fitch_options algorithm{.tile_sites=width,.max_active_sites=4,.max_node_site_work=tree.metrics.live_nodes*4};
      const auto success = score_working_tree(tree, scratch, algorithm, metrics, err);
      if (!success) printf("working score error %u %s\n", unsigned(err.code), err.message);
      CHECK(success); CHECK(metrics.score == expected && metrics.ua_score == expected_ua && metrics.active_sites == 4);
      CHECK(metrics.nodes == tree.metrics.live_nodes && metrics.edges == metrics.nodes - 1 && metrics.leaves == 4);
      CHECK(metrics.node_slots == tree.node_slots() && metrics.edge_slots == tree.edge_slots());
      CHECK(metrics.dp_passes == 1 && metrics.node_site_cells == metrics.nodes * 4 && metrics.edge_site_cells == metrics.edges * 4);
      CHECK(metrics.leaf_lookups == 16 && metrics.tiles == (width == 1 ? 4 : 1) && metrics.workspace_bytes > 0);
      CHECK(metrics.topology_ns + metrics.discovery_ns + metrics.score_ns <= metrics.total_ns);
      CHECK(!scratch.current() && !scratch.scratch_current() && scratch.peak() == scratch.scratch_peak());
      CHECK(frozen_source.unchanged(source) && frozen_tree.unchanged(tree));
      CHECK(source_memory.peak() == source_peak && source_memory.scratch_peak() == source_scratch_peak);
    }
    if (moves) CHECK(tree.node_slots() > tree.metrics.live_nodes && tree.edge_slots() > tree.metrics.live_edges);
  }
  CHECK(!source_memory.current() && !working_memory.current());
}

bool simple(graph& source, const load_options& options, error& err, unsigned pattern,
            bool ancestral_only = false) {
  const auto mutations = ancestral_only ? uint64_t{3} : uint64_t{2};
  if (!source.initialize({.nodes=4,.edges=3,.mutations=mutations,.alleles=mutations,.strings=4,.samples=2}, options, err)) return false;
  source.strings[0] = source.strings[1] = 'A'; source.strings[2] = 'x'; source.strings[3] = 'y';
  source.reference_sequence = {0, 2}; source.samples[0] = {2, 1}; source.samples[1] = {3, 1};
  for (uint64_t id = 2; id < 4; ++id) { source.nodes[id].samples_begin = id - 2; source.nodes[id].sample_count = 1; }
  uint64_t at{};
  for (uint64_t edge = 0; edge < 3; ++edge) {
    auto& link = source.edges[edge]; link = {.parent=edge ? uint64_t{1} : uint64_t{0},.child=edge+1,.clade=edge ? edge-1 : 0,.mutation_begin=at,.weight=edge ? 17.0f : -0.0f};
    if (ancestral_only || edge) {
      source.mutations[at] = {.position=1,.parent=ancestral_only && edge ? 1 : 0,.alleles_begin=at,.allele_count=1};
      source.alleles[at++] = ancestral_only ? edge ? 0 : 1 : int32_t((pattern >> (2 * (edge - 1))) & 3);
      ++link.mutation_count;
    }
  }
  return finalize_graph(source, options, err);
}

void exhaustive_and_limits() {
  for (unsigned pattern = 0; pattern < 16; ++pattern) {
    memory_budget source_memory{uint64_t{16} << 20}, working_memory{uint64_t{16} << 20}, scratch{uint64_t{1} << 20};
    load_options source_options{.memory=&source_memory}, working_options{.memory=&working_memory}; error err{};
    graph source{}; CHECK(simple(source, source_options, err, pattern)); working_tree tree{};
    CHECK(tree.initialize(source, working_options, err));
    uint64_t minimum = 99, subtree_minimum = 99, expected_ua{};
    const auto a = int32_t(pattern & 3), b = int32_t((pattern >> 2) & 3);
    for (int32_t internal = 0; internal < 4; ++internal) {
      const auto subtree = uint64_t(internal != a) + uint64_t(internal != b);
      const auto value = subtree + uint64_t(internal != 0); if (value < minimum) minimum = value;
      if (subtree < subtree_minimum) subtree_minimum = subtree;
    }
    expected_ua = uint64_t(uint64_t(a != 0) + uint64_t(b != 0) != subtree_minimum);
    working_fitch_metrics metrics{}; CHECK(score_working_tree(tree, scratch, {}, metrics, err));
    CHECK(metrics.score == minimum && metrics.ua_score == expected_ua);
    uint64_t oracle_score{}, oracle_ua{}; CHECK(oracle(tree, oracle_score, oracle_ua, err));
    CHECK(metrics.score == oracle_score && metrics.ua_score == oracle_ua);
  }
  for (auto pool : pools) for (auto mode : modes) {
    memory_budget source_memory{uint64_t{32} << 20}, working_memory{uint64_t{32} << 20};
    load_options source_options{.memory=&source_memory,.storage=pool,.genomes=mode}, working_options{.memory=&working_memory,.storage=pool,.genomes=mode};
    graph source{}; error err{}; CHECK(fixture(source, source_options, err)); working_tree tree{}; CHECK(tree.initialize(source, working_options, err));
    fitch_test::frozen frozen_source{source}; frozen_working frozen_tree{tree}; working_fitch_metrics metrics{};
    CHECK(!score_working_tree(tree, source_memory, {}, metrics, err));
    CHECK(!score_working_tree(tree, working_memory, {}, metrics, err));
    CHECK(frozen_source.unchanged(source) && frozen_tree.unchanged(tree));
    for (unsigned kind = 0; kind < 4; ++kind) {
      memory_budget memory{kind == 0 ? 0 : uint64_t{8} << 20}; fitch_options algorithm{};
      if (kind == 1) algorithm.tile_sites = 0;
      if (kind == 2) algorithm.max_active_sites = 3;
      if (kind == 3) algorithm.max_node_site_work = 23;
      CHECK(!score_working_tree(tree, memory, algorithm, metrics, err)); CHECK(err.code == errc::resource_limit);
      CHECK(!memory.current() && !memory.scratch_current());
      CHECK(frozen_source.unchanged(source) && frozen_tree.unchanged(tree));
    }
    uint64_t peak{};
    { memory_budget memory{uint64_t{8} << 20}; CHECK(score_working_tree(tree, memory, {}, metrics, err)); peak = memory.peak(); }
    for (bool short_one : booleans) {
      memory_budget memory{peak - uint64_t(short_one)};
      CHECK(score_working_tree(tree, memory, {}, metrics, err) != short_one);
      if (short_one) CHECK(err.code == errc::resource_limit);
      CHECK(!memory.current() && !memory.scratch_current());
      // A fresh valid retry after every failure returns the same exact result.
      memory_budget retry{peak}; CHECK(score_working_tree(tree, retry, {}, metrics, err)); CHECK(metrics.score == 6 && metrics.ua_score == 2);
      CHECK(frozen_source.unchanged(source) && frozen_tree.unchanged(tree));
    }
  }
  memory_budget scratch{uint64_t{1} << 20}; working_tree empty{}; working_fitch_metrics metrics{}; error err{};
  CHECK(!score_working_tree(empty, scratch, {}, metrics, err) && err.code == errc::invalid_graph && !scratch.current());
}

void zero_and_ancestral_sites() {
  for (auto pool : pools) for (auto mode : modes) {
    memory_budget source_memory{uint64_t{16} << 20}, working_memory{uint64_t{16} << 20}, scratch{uint64_t{1} << 20};
    load_options source_options{.memory=&source_memory,.storage=pool,.genomes=mode}, working_options{.memory=&working_memory,.storage=pool,.genomes=mode};
    graph source{}; error err{}; CHECK(simple(source, source_options, err, 0, true)); working_tree tree{};
    CHECK(tree.initialize(source, working_options, err)); uint64_t score{}, ua{}, sites{};
    CHECK(control(tree, pool, mode, {}, score, ua, sites, err)); CHECK(!score && !ua && sites == 1);
    fitch_test::frozen frozen_source{source}; frozen_working frozen_tree{tree}; working_fitch_metrics metrics{};
    const fitch_options limits{.tile_sites=__UINT64_MAX__,.max_active_sites=0,.max_node_site_work=0};
    CHECK(score_working_tree(tree, scratch, limits, metrics, err));
    CHECK(!metrics.score && !metrics.ua_score && !metrics.active_sites && metrics.dp_passes == 1 && !metrics.tiles &&
      !metrics.node_site_cells && !metrics.edge_site_cells && !metrics.leaf_lookups);
    CHECK(frozen_source.unchanged(source) && frozen_tree.unchanged(tree) && !scratch.current());
  }
}

void fixed_boundaries() {
  for (auto pool : pools) for (auto mode : modes) for (bool from_view : booleans) {
    memory_budget seed_memory{uint64_t{8} << 20}, source_memory{uint64_t{16} << 20}, working_memory{uint64_t{16} << 20};
    storage_pool seed_pool{}; genome_store seed{}; genome_handle boundary{}; error err{};
    CHECK(seed_pool.initialize(seed_memory, pool, err) && seed.initialize(seed_memory, seed_pool, mode, err));
    constexpr genome_entry entries[]{{1,1},{2,3}}; CHECK(seed.from_entries(entries, 2, boundary, err));
    load_options source_options{.memory=&source_memory,.storage=pool,.genomes=mode,.root_boundary={&seed,boundary}};
    load_options working_options{.memory=&working_memory,.storage=pool,.genomes=mode,.root_boundary={&seed,boundary}};
    graph source{};
    CHECK(source.initialize({.nodes=4,.edges=3,.mutations=3,.alleles=3,.strings=4,.samples=2}, source_options, err));
    source.strings[0] = source.strings[1] = 'A'; source.strings[2] = 'x'; source.strings[3] = 'y'; source.reference_sequence = {0,2};
    source.samples[0] = {2,1}; source.samples[1] = {3,1};
    for (uint64_t id = 2; id < 4; ++id) { source.nodes[id].samples_begin = id - 2; source.nodes[id].sample_count = 1; }
    source.edges[0] = {.parent=0,.child=1,.mutation_begin=0,.mutation_count=1};
    source.edges[1] = {.parent=1,.child=2,.mutation_begin=1,.mutation_count=2};
    source.edges[2] = {.parent=1,.child=3,.clade=1,.mutation_begin=3};
    source.mutations[0] = {.position=1,.parent=1,.alleles_begin=0,.allele_count=1}; source.alleles[0] = 2;
    source.mutations[1] = {.position=1,.parent=2,.alleles_begin=1,.allele_count=1}; source.alleles[1] = 1;
    source.mutations[2] = {.position=2,.parent=3,.alleles_begin=2,.allele_count=1}; source.alleles[2] = 0;
    CHECK(finalize_graph(source, source_options, err)); working_tree tree{};
    if (from_view) {
      memory_budget view_memory{uint64_t{8} << 20}; auto view_options = source_options; view_options.memory = &view_memory;
      tree_sampler sampler{}; sampled_tree_view view{}; sampling_metrics selected{};
      CHECK(sampler.initialize(source, source_options, err) && sampler.sample_view(1979, 12, view, view_options, selected, err));
      working_options.root_boundary = {}; // Null means inherit the sampled source UA.
      CHECK(tree.initialize(view, working_options, err));
    } else CHECK(tree.initialize(source, working_options, err));
    if (!tree.usable()) continue;
    uint64_t expected{}, expected_ua{}, control_score{}, control_ua{}, control_sites{};
    CHECK(oracle(tree, expected, expected_ua, err)); CHECK(control(tree, pool, mode, {}, control_score, control_ua, control_sites, err));
    CHECK(expected == 2 && expected_ua == 0 && control_score == expected && control_ua == expected_ua);
    fitch_test::frozen frozen_source{source}; frozen_working frozen_tree{tree};
    memory_budget scratch{uint64_t{1} << 20}; working_fitch_metrics metrics{};
    CHECK(score_working_tree(tree, scratch, {}, metrics, err));
    CHECK(metrics.score == expected && metrics.ua_score == expected_ua && metrics.active_sites == 2);
    CHECK(frozen_source.unchanged(source) && frozen_tree.unchanged(tree) && !scratch.current());
  }
}

}  // namespace

int main() {
  constexpr uint64_t move_counts[]{0, 4};
  for (auto source_pool : pools) for (auto working_pool : pools) for (auto mode : modes)
    for (bool reordered : booleans) for (bool view : booleans) for (uint64_t moves : move_counts)
      crossing(source_pool, working_pool, mode, reordered, view, moves);
  exhaustive_and_limits(); zero_and_ancestral_sites(); fixed_boundaries();
  if (!failures) printf("working Fitch score-only independent Sankoff/exhaustive/immutability tests passed\n");
  return failures ? 1 : 0;
}
