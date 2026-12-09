#include <larch3/topology_bound.hpp>

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;

void check(bool passed, const char* expression, int line) {
  if (passed) return;
  fprintf(stderr, "topology bound oracle at line %d: %s\n", line, expression);
  exit(1);
}

#define CHECK(expression) check(bool(expression), #expression, __LINE__)

constexpr uint8_t A = 1, C = 2, G = 4, T = 8;
constexpr size_t max_leaves = 6, max_sites = 12;
constexpr uint64_t no_score = 1000000;
constexpr uint64_t full_work = 10000000;
constexpr uint64_t full_memory = uint64_t{1} << 20;

struct observations {
  size_t leaves, sites;
  uint8_t reference[max_sites];
  uint8_t masks[max_leaves][max_sites];
};

struct oracle_tree {
  struct fork { unsigned left, right; };
  fork children[2 * max_leaves - 1]{};
  unsigned nodes{};
};

struct tree_visitor {
  void* context;
  void (*call)(void*, unsigned);
  void operator()(unsigned root) const { call(context, root); }
};

void binary_trees(unsigned leaves, oracle_tree& tree, tree_visitor callback);

template<class Callback>
void tree_callback(unsigned leaves, oracle_tree& tree, Callback& callback) {
  binary_trees(leaves, tree, {&callback, [](void* context, unsigned root) {
    (*static_cast<Callback*>(context))(root);
  }});
}

// Every bipartition chooses the least-ranked leaf on the left. The
// recursively enumerated roots cover all rooted binary trees. A multifurcation
// can be refined at the same score by copying its state to each inserted node.
void binary_trees(unsigned leaves, oracle_tree& tree, tree_visitor callback) {
  if ((leaves & (leaves - 1)) == 0) {
    callback(unsigned(__builtin_ctz(leaves)));
    return;
  }
  const auto first = leaves & (0u - leaves);
  for (auto left = (leaves - 1) & leaves; left; left = (left - 1) & leaves) {
    if (!(left & first)) continue;
    const auto right = leaves ^ left;
    // Type erase the callbacks before recursion. Their lifetimes are nested
    // within this call and no topology or node allocation escapes the stack.
    auto visit_left = [&](unsigned left_root) {
      auto visit_right = [&](unsigned right_root) {
        const auto root = tree.nodes++;
        tree.children[root] = {left_root, right_root};
        callback(root);
        --tree.nodes;
      };
      tree_callback(right, tree, visit_right);
    };
    tree_callback(left, tree, visit_left);
  }
}

uint64_t sankoff(const observations& data, const oracle_tree& tree, unsigned root) {
  uint64_t total = 0;
  for (size_t site = 0; site < data.sites; ++site) {
    uint64_t costs[2 * max_leaves - 1][4]{};
    for (size_t leaf = 0; leaf < data.leaves; ++leaf)
      for (unsigned state = 0; state < 4; ++state)
        costs[leaf][state] = (data.masks[leaf][site] & (1u << state)) ? 0 : no_score;
    for (size_t node = data.leaves; node < tree.nodes; ++node) {
      const auto [left, right] = tree.children[node];
      for (unsigned state = 0; state < 4; ++state) {
        uint64_t best_left = no_score, best_right = no_score;
        for (unsigned child_state = 0; child_state < 4; ++child_state) {
          const auto left_cost = costs[left][child_state] + (state != child_state);
          const auto right_cost = costs[right][child_state] + (state != child_state);
          if (left_cost < best_left) best_left = left_cost;
          if (right_cost < best_right) best_right = right_cost;
        }
        costs[node][state] = best_left + best_right;
      }
    }
    auto best = no_score;
    for (unsigned state = 0; state < 4; ++state) {
      const auto cost = costs[root][state] + !(data.reference[site] & (1u << state));
      if (cost < best) best = cost;
    }
    total += best;
  }
  return total;
}

uint64_t exhaustive(const observations& data) {
  oracle_tree tree{};
  tree.nodes = unsigned(data.leaves);
  auto best = no_score;
  size_t count = 0;
  auto evaluate = [&](unsigned root) {
    const auto total = sankoff(data, tree, root);
    if (total < best) best = total;
    ++count;
  };
  tree_callback((1u << data.leaves) - 1, tree, evaluate);
  const size_t binary_history_count[] = {0, 1, 1, 3, 15, 105, 945};
  CHECK(count == binary_history_count[data.leaves]);
  return best;
}

bool concrete(uint8_t mask) { return mask && !(mask & (mask - 1)); }

bool incompatible(const observations& data, size_t left, size_t right) {
  // Peel degree-one vertices from the observed bipartite graph. A nonempty
  // remainder is a cycle. Ambiguous cells cannot supply an obligatory edge.
  unsigned neighbors[8]{};
  for (size_t row = 0; row <= data.leaves; ++row) {
    const auto a = row == data.leaves ? data.reference[left] : data.masks[row][left];
    const auto b = row == data.leaves ? data.reference[right] : data.masks[row][right];
    if (!concrete(a) || !concrete(b)) continue;
    neighbors[__builtin_ctz(a)] |= unsigned(b) << 4;
    neighbors[4 + __builtin_ctz(b)] |= a;
  }
  bool removed;
  do {
    removed = false;
    for (unsigned vertex = 0; vertex < 8; ++vertex) {
      const auto edges = neighbors[vertex];
      if (!edges || (edges & (edges - 1))) continue;
      neighbors[__builtin_ctz(edges)] &= ~(1u << vertex);
      neighbors[vertex] = 0;
      removed = true;
    }
  } while (removed);
  for (const auto edges : neighbors)
    if (edges) return true;
  return false;
}

uint64_t coordinate_cover(const observations& data) {
  // Directly enumerate subsets of original columns. When a partition repeats,
  // an optimal cover takes all copies of the partition or all its neighbors.
  auto best = uint64_t(data.sites);
  for (unsigned selected = 0; selected < (1u << data.sites); ++selected) {
    const auto cost = uint64_t(__builtin_popcount(selected));
    if (cost >= best) continue;
    bool covered = true;
    for (size_t first = 0; first < data.sites; ++first)
      for (size_t second = first + 1; second < data.sites; ++second)
        if (!(selected & ((1u << first) | (1u << second))) && incompatible(data, first, second))
          covered = false;
    if (covered) best = cost;
  }
  return best;
}

uint64_t singleton_floor(const observations& data) {
  uint64_t score = 0;
  for (size_t site = 0; site < data.sites; ++site) {
    unsigned seen = data.reference[site];
    for (size_t leaf = 0; leaf < data.leaves; ++leaf)
      if (concrete(data.masks[leaf][site])) seen |= data.masks[leaf][site];
    score += unsigned(__builtin_popcount(seen)) - 1;
  }
  return score;
}

struct proof_input {
  topology_bound_deviation stored[max_sites][max_leaves]{};
  topology_bound_column columns[max_sites]{};

  explicit proof_input(const observations& data) {
    for (size_t site = 0; site < data.sites; ++site) {
      auto& column = columns[site];
      column.deviations = stored[site];
      column.reference_mask = data.reference[site];
      for (size_t leaf = 0; leaf < data.leaves; ++leaf)
        if (data.masks[leaf][site] != column.reference_mask)
          stored[site][column.size++] = {leaf, data.masks[leaf][site]};
    }
  }
};

topology_bound_report prove(const observations& data, uint64_t exact, uint64_t work = full_work,
                            uint64_t bytes = full_memory, uint64_t upper = no_score) {
  proof_input source{data};
  memory_budget memory{bytes};
  topology_bound_meter meter{work};
  topology_bound_report report{};
  report.upper_available = upper != no_score;
  if (report.upper_available) report.upper_bound = upper;
  error problem{};
  {
    topology_bound_certificate certificate{memory};
    if (!prove_topology_bound({source.columns, data.sites, data.leaves}, memory, meter, certificate,
                              report, problem)) {
      fprintf(stderr, "unexpected proof rejection: %s\n", problem.message);
      exit(1);
    }
    CHECK(meter.used <= work && report.work == meter.used);
    CHECK(report.peak_bytes == memory.peak() && report.peak_bytes <= bytes);
    bool counted[max_sites]{};
    for (size_t p = 0; p < certificate.pairs.size(); ++p) {
      const auto [left, right] = certificate.pairs[p];
      CHECK(left && left <= data.sites && right && right <= data.sites && left != right);
      const auto first = left - 1, second = right - 1;
      CHECK(!counted[first] && !counted[second] && incompatible(data, first, second));
      counted[first] = counted[second] = true;
    }
    CHECK(certificate.pairs.size() == report.pair_count);
    if (report.lower_available) {
      CHECK(report.lower_bound <= exact);
      CHECK(report.distinct_floor == singleton_floor(data));
      const auto extra = report.pair_count > report.cover_floor ? report.pair_count : report.cover_floor;
      CHECK(report.lower_bound == report.distinct_floor + extra);
    }
    if (report.globally_optimal) {
      CHECK(report.lower_available && report.upper_available);
      CHECK(report.lower_bound == report.upper_bound && report.upper_bound == exact);
    }
  }
  CHECK(memory.current() == 0);
  return report;
}

void fixed_ua() {
  // The missing A/A intersection occurs solely at the fixed reference UA.
  observations data{3, 2, {A, A}, {{A, C}, {C, A}, {C, C}}};
  CHECK(exhaustive(data) == 3);
  const auto first = prove(data, 3);
  CHECK(first.distinct_floor == 2 && first.pair_count == 1 && first.lower_bound == 3);
  CHECK(!first.upper_available && !first.globally_optimal);
  const auto met = prove(data, 3, full_work, full_memory, 3);
  CHECK(met.globally_optimal && met.stop == topology_bound_stop::optimum);
  data.reference[0] = C;
  data.reference[1] = C;
  CHECK(exhaustive(data) == 2);
  const auto changed = prove(data, 2);
  CHECK(changed.distinct_floor == 2 && changed.pair_count == 0 && changed.lower_bound == 2);

  data.reference[0] = data.reference[1] = A;
  data.masks[2][1] = A | C;
  CHECK(exhaustive(data) == 2);
  const auto ambiguous = prove(data, 2);
  CHECK(ambiguous.ambiguous_cells == 1 && ambiguous.distinct_floor == 2);
  CHECK(ambiguous.pair_count == 0 && ambiguous.lower_bound == 2);
}

void multistate_cycle() {
  // A chordless six-cycle across two three-state partitions. A detector
  // restricted to four intersections would miss this incompatibility.
  const observations data{6, 2, {A, A}, {{A, A}, {A, C}, {C, C}, {C, G}, {G, G}, {G, A}}};
  const auto exact = exhaustive(data);
  const auto result = prove(data, exact);
  CHECK(result.distinct_floor == 4 && result.pair_count == 1 && result.lower_bound == 5);
}

observations weighted_triangle() {
  // Three mutually incompatible binary partitions, with weights 4, 3, 2.
  // The A/C, G/T, C/G and T/A symbols of the first partition encode the same
  // leaf partition including the UA, even though their raw masks differ.
  return {4, 9, {A, G, C, T, A, G, C, A, G},
          {{C, T, G, A, A, G, C, A, G},
           {A, G, C, T, C, T, G, A, G},
           {A, G, C, T, A, G, C, C, T},
           {C, T, G, A, C, T, G, C, T}}};
}

void weighted_cover_and_caps() {
  const auto data = weighted_triangle();
  const auto exact = exhaustive(data);
  CHECK(exact == 14 && coordinate_cover(data) == 5);
  const auto complete = prove(data, exact);
  CHECK(complete.phase == topology_bound_phase::complete && complete.cover_complete);
  CHECK(complete.partition_count == 3 && complete.conflict_edges == 3);
  CHECK(complete.distinct_floor == 9 && complete.cover_floor == 5 && complete.lower_bound == 14);
  CHECK(complete.pair_count && complete.pair_count < complete.cover_floor);
  const auto witness = prove(data, exact, full_work, full_memory, exact);
  CHECK(witness.globally_optimal);

  bool interrupted_graph = false, interrupted_cover = false;
  for (uint64_t cap = 0; cap < complete.work; ++cap) {
    const auto partial = prove(data, exact, cap, full_memory, exact);
    CHECK(partial.cover_floor <= complete.cover_floor);
    if (partial.cover_upper_available) CHECK(partial.compatible_weight_upper >= 4);
    if (partial.stop != topology_bound_stop::work_limit) continue;
    if (partial.phase == topology_bound_phase::conflicts && !partial.conflicts_complete)
      interrupted_graph |= partial.conflict_tests != 0;
    if (partial.phase == topology_bound_phase::cover && !partial.cover_complete && !partial.globally_optimal)
      interrupted_cover |= partial.lower_available && partial.lower_bound < exact;
  }
  CHECK(interrupted_graph && interrupted_cover);

  bool memory_preserved_floor = false;
  for (uint64_t cap = 0; cap < complete.peak_bytes; ++cap) {
    const auto partial = prove(data, exact, full_work, cap, exact);
    if (partial.stop == topology_bound_stop::memory_limit && partial.lower_available &&
        !partial.cover_complete && !partial.globally_optimal)
      memory_preserved_floor = true;
  }
  CHECK(memory_preserved_floor);
}

void cancelled_proof() {
  const auto data = weighted_triangle();
  proof_input source{data};
  memory_budget memory{full_memory};
  topology_bound_certificate certificate{memory};
  ogi::stop_source cancellation{};
  CHECK(cancellation.request_stop());
  topology_bound_meter meter{full_work, 0, cancellation.get_token()};
  topology_bound_report report{};
  error problem{};
  CHECK(prove_topology_bound({source.columns, data.sites, data.leaves}, memory, meter,
                            certificate, report, problem));
  CHECK(report.stop == topology_bound_stop::cancelled && report.work == 0);
  CHECK(!report.lower_available && !report.globally_optimal && memory.current() == 0);
}

void varied_observations() {
  unsigned seed = 937;
  auto next = [&] { seed = seed * 1664525u + 1013904223u; return seed >> 16; };
  for (size_t ordinal = 0; ordinal < 64; ++ordinal) {
    observations data{3 + ordinal % 2, 1 + ordinal % 7, {}, {}};
    for (size_t site = 0; site < data.sites; ++site) {
      data.reference[site] = uint8_t(1u << (next() % 4));
      for (size_t row = 0; row < data.leaves; ++row) {
        auto mask = uint8_t(1u << (next() % 4));
        if (ordinal % 5 == 0 && next() % 3 == 0) mask |= uint8_t(1u << (next() % 4));
        data.masks[row][site] = mask;
      }
    }
    const auto exact = exhaustive(data);
    const auto complete = prove(data, exact);
    CHECK(complete.lower_available && complete.pairs_complete);
    if (!complete.ambiguous_cells) {
      CHECK(complete.cover_complete);
      CHECK(complete.cover_floor == coordinate_cover(data));
    }
  }
}

} // namespace

int main() {
  fixed_ua();
  multistate_cycle();
  weighted_cover_and_caps();
  cancelled_proof();
  varied_observations();
  puts("enumerated topology bounds, replayed pairs, weighted covers and resource stops passed");
}
