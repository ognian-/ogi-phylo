#pragma once
#include "fixture.hpp"

// Independent test mathematics: enumerate complete literal grammar parses,
// then explicit four-state Sankoff at every original raw site. No chart/Fitch
// kernel, compressed-pattern arithmetic or stored internal label is used.
namespace propagated_response_original {
inline constexpr size_t max_columns = 320, max_slots = 64;
inline constexpr size_t max_signatures = 128, max_formal_configs = 512;

struct signature {
  size_t columns{};
  uint64_t baseline{};
  uint8_t masks[max_columns]{};
};

inline bool same_masks(const signature& a, const signature& b) {
  if (a.columns != b.columns) return false;
  for (size_t s = 0; s < a.columns; ++s)
    if (a.masks[s] != b.masks[s]) return false;
  return true;
}

struct dictionary {
  signature rows[max_signatures]{};
  size_t count{};

  void insert(const signature& value) {
    PR_CHECK(value.columns <= max_columns);
    for (size_t s = 0; s < value.columns; ++s)
      PR_CHECK(value.masks[s] && value.masks[s] < 16);
    for (size_t r = 0; r < count; ++r) {
      if (!same_masks(rows[r], value)) continue;
      if (value.baseline < rows[r].baseline)
        rows[r].baseline = value.baseline;
      return;
    }
    PR_CHECK(count < max_signatures);
    rows[count++] = value;
  }
};

// Original fixture-node indices identify leaf observations only. Internal
// slots carry leaf=-1; they need not identify a Source or witness node.
// Unary/n-ary shape is literal, never silently resolved or contracted.
struct rooted_tree {
  size_t root{}, slots{};
  bool active[max_slots]{};
  int64_t leaf[max_slots]{};
  size_t child_count[max_slots]{}, children[max_slots][max_slots]{};

  rooted_tree() {
    for (size_t n = 0; n < max_slots; ++n) leaf[n] = -1;
  }
};

namespace detail {
inline constexpr size_t fixture_slots = native_chart_test::max_nodes;
inline constexpr size_t fixture_edges = native_chart_test::max_edges;

inline void validate_fixture(const fixture& f) {
  PR_CHECK(f.reference && f.node_count && f.node_count <= fixture_slots);
  PR_CHECK(f.edge_count <= fixture_edges && f.sites() <= max_columns);
  for (size_t s = 0; s < f.sites(); ++s)
    (void)native_chart_test::base(f.reference[s]);
  for (size_t e = 0; e < f.edge_count; ++e)
    PR_CHECK(f.edges[e].parent < f.node_count &&
             f.edges[e].child < f.node_count);
  for (size_t n = 0; n < f.node_count; ++n) {
    if (!f.leaf(n)) continue;
    PR_CHECK(f.names[n] && f.names[n][0]);
    PR_CHECK(strlen(f.sequence(n)) == f.sites());
    for (size_t s = 0; s < f.sites(); ++s)
      (void)native_chart_test::base(f.sequence(n)[s]);
    for (size_t previous = 0; previous < n; ++previous)
      if (f.leaf(previous))
        PR_CHECK(strcmp(f.names[previous], f.names[n]) != 0);
  }
}

struct tree_walk {
  const rooted_tree& tree;
  uint8_t state[max_slots]{};
  size_t incoming[max_slots]{}, order[max_slots]{}, count{};

  explicit tree_walk(const rooted_tree& value) : tree{value} {}

  void visit(size_t n) {
    PR_CHECK(n < tree.slots && tree.active[n] && state[n] == 0);
    state[n] = 1;
    PR_CHECK(tree.child_count[n] <= max_slots);
    for (size_t k = 0; k < tree.child_count[n]; ++k) {
      const size_t child = tree.children[n][k];
      PR_CHECK(child < tree.slots && tree.active[child]);
      PR_CHECK(++incoming[child] == 1);
      visit(child);
    }
    state[n] = 2;
    PR_CHECK(count < max_slots);
    order[count++] = n;
  }

  void run() {
    PR_CHECK(tree.slots && tree.slots <= max_slots &&
             tree.root < tree.slots && tree.active[tree.root]);
    visit(tree.root);
    PR_CHECK(incoming[tree.root] == 0);
    for (size_t n = 0; n < tree.slots; ++n) {
      if (!tree.active[n]) {
        PR_CHECK(state[n] == 0 && incoming[n] == 0);
        continue;
      }
      PR_CHECK(state[n] == 2 && (n == tree.root || incoming[n] == 1));
    }
  }
};
} // namespace detail

inline signature score_tree(const fixture& f, const rooted_tree& tree) {
  detail::validate_fixture(f);
  detail::tree_walk walk{tree};
  walk.run();
  bool observed[detail::fixture_slots]{};
  for (size_t n = 0; n < tree.slots; ++n) {
    if (!tree.active[n]) continue;
    if (tree.child_count[n]) {
      PR_CHECK(tree.leaf[n] == -1);
    } else {
      PR_CHECK(tree.leaf[n] >= 0 && uint64_t(tree.leaf[n]) < f.node_count);
      const size_t original = size_t(tree.leaf[n]);
      PR_CHECK(f.leaf(original) && !observed[original]);
      observed[original] = true;
    }
  }
  // Feasible per-site score <=tree edges (<max_slots); safely forbid other
  // singleton leaf states even when the requested proper tree is one leaf.
  constexpr uint64_t infinity = max_slots + 1;
  signature result{};
  result.columns = f.sites();
  for (size_t s = 0; s < result.columns; ++s) {
    uint64_t conditional[max_slots][4]{};
    for (size_t i = 0; i < walk.count; ++i) {
      const size_t n = walk.order[i];
      if (!tree.child_count[n]) {
        const auto observed_state =
            native_chart_test::base(f.sequence(size_t(tree.leaf[n]))[s]);
        for (size_t state = 0; state < 4; ++state)
          conditional[n][state] = state == observed_state ? 0 : infinity;
        continue;
      }
      for (size_t state = 0; state < 4; ++state) {
        uint64_t sum{};
        for (size_t k = 0; k < tree.child_count[n]; ++k) {
          const size_t child = tree.children[n][k];
          uint64_t best = UINT64_MAX;
          for (size_t child_state = 0; child_state < 4; ++child_state) {
            const uint64_t candidate =
                conditional[child][child_state] + (state != child_state);
            if (candidate < best) best = candidate;
          }
          PR_CHECK(best != UINT64_MAX && sum <= UINT64_MAX - best);
          sum += best;
        }
        conditional[n][state] = sum;
      }
    }
    uint64_t best = UINT64_MAX;
    for (size_t state = 0; state < 4; ++state)
      if (conditional[tree.root][state] < best)
        best = conditional[tree.root][state];
    PR_CHECK(best < infinity && result.baseline <= UINT64_MAX - best);
    result.baseline += best;
    for (size_t state = 0; state < 4; ++state)
      if (conditional[tree.root][state] == best)
        result.masks[s] |= uint8_t(1u << state);
    PR_CHECK(result.masks[s] && result.masks[s] < 16);
  }
  return result;
}

namespace detail {
// Physical choices remain distinct until complete parses have been scored.
struct literal_parse {
  uint64_t nodes{}, edges{};
};

struct grammar_walk {
  const fixture& f;
  uint8_t state[fixture_slots]{};
  size_t order[fixture_slots]{}, count{};

  explicit grammar_walk(const fixture& value) : f{value} {}

  void visit(size_t n) {
    PR_CHECK(n < f.node_count && n != 0);
    if (state[n] == 2) return;
    PR_CHECK(state[n] == 0);
    state[n] = 1;
    for (size_t e = 0; e < f.edge_count; ++e)
      if (f.edges[e].parent == n) visit(f.edges[e].child);
    state[n] = 2;
    PR_CHECK(count < fixture_slots);
    order[count++] = n;
  }
};

inline rooted_tree make_tree(const fixture& f, size_t root,
                             const literal_parse& parse) {
  rooted_tree tree{};
  tree.root = root;
  tree.slots = f.node_count;
  for (size_t n = 0; n < f.node_count; ++n) {
    if (!(parse.nodes & (uint64_t{1} << n))) continue;
    tree.active[n] = true;
    if (f.leaf(n)) tree.leaf[n] = int64_t(n);
  }
  for (size_t e = 0; e < f.edge_count; ++e) {
    if (!(parse.edges & (uint64_t{1} << e))) continue;
    const auto edge = f.edges[e];
    PR_CHECK(tree.active[edge.parent] && tree.active[edge.child] &&
             tree.child_count[edge.parent] < max_slots);
    tree.children[edge.parent][tree.child_count[edge.parent]++] = edge.child;
  }
  return tree;
}
} // namespace detail

inline dictionary literal_dictionary(const fixture& f, size_t proper_root) {
  detail::validate_fixture(f);
  PR_CHECK(proper_root && proper_root < f.node_count);
  detail::grammar_walk walk{f};
  walk.visit(proper_root);

  // <=512 formal parses/node is checked BEFORE constructing that node's
  // Cartesian product; neither equal topologies nor masks reduce this count.
  detail::literal_parse bank[detail::fixture_slots][max_formal_configs]{};
  size_t counts[detail::fixture_slots]{};
  uint64_t clades[detail::fixture_slots]{};
  for (size_t position = 0; position < walk.count; ++position) {
    const size_t n = walk.order[position];
    if (f.leaf(n)) {
      counts[n] = 1;
      bank[n][0].nodes = uint64_t{1} << n;
      clades[n] = uint64_t{1} << n;
      continue;
    }
    size_t groups[detail::fixture_edges]{}, group_count{};
    for (size_t e = 0; e < f.edge_count; ++e) {
      if (f.edges[e].parent != n) continue;
      const size_t group = f.edges[e].clade;
      bool known{};
      for (size_t g = 0; g < group_count; ++g) known |= groups[g] == group;
      if (!known) groups[group_count++] = group;
    }
    PR_CHECK(group_count && group_count <= detail::fixture_edges);
    detail::literal_parse current[max_formal_configs]{};
    size_t current_count = 1;
    current[0].nodes = uint64_t{1} << n;
    uint64_t covered{};
    for (size_t g = 0; g < group_count; ++g) {
      size_t alternatives{};
      uint64_t expected{};
      for (size_t e = 0; e < f.edge_count; ++e) {
        const auto edge = f.edges[e];
        if (edge.parent != n || edge.clade != groups[g]) continue;
        PR_CHECK(counts[edge.child] && clades[edge.child]);
        if (!expected) expected = clades[edge.child];
        PR_CHECK(clades[edge.child] == expected);
        PR_CHECK(alternatives <= max_formal_configs - counts[edge.child]);
        alternatives += counts[edge.child];
      }
      PR_CHECK(expected && !(covered & expected) && alternatives);
      covered |= expected;
      PR_CHECK(current_count <= max_formal_configs / alternatives);
      const size_t wanted = current_count * alternatives;
      detail::literal_parse next[max_formal_configs]{};
      size_t next_count{};
      for (size_t before = 0; before < current_count; ++before) {
        for (size_t e = 0; e < f.edge_count; ++e) {
          const auto edge = f.edges[e];
          if (edge.parent != n || edge.clade != groups[g]) continue;
          for (size_t choice = 0; choice < counts[edge.child]; ++choice) {
            const auto child = bank[edge.child][choice];
            PR_CHECK(!(current[before].nodes & child.nodes) &&
                     !(current[before].edges & child.edges));
            PR_CHECK(next_count < wanted && wanted <= max_formal_configs);
            next[next_count++] = {
                current[before].nodes | child.nodes,
                current[before].edges | child.edges | (uint64_t{1} << e)};
          }
        }
      }
      PR_CHECK(next_count == wanted);
      current_count = next_count;
      for (size_t p = 0; p < current_count; ++p) current[p] = next[p];
    }
    clades[n] = covered;
    counts[n] = current_count;
    for (size_t p = 0; p < current_count; ++p) bank[n][p] = current[p];
  }

  dictionary result{};
  PR_CHECK(counts[proper_root] && counts[proper_root] <= max_formal_configs);
  for (size_t p = 0; p < counts[proper_root]; ++p)
    result.insert(score_tree(f, detail::make_tree(f, proper_root,
                                                bank[proper_root][p])));
  return result;
}
} // namespace propagated_response_original
