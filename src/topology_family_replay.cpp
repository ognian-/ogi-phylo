#include "topology_family_winners.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::family {
namespace {

constexpr unsigned tip_limit = 63;
constexpr unsigned node_limit = 2 * tip_limit - 1;

bool singleton(uint64_t x) noexcept { return x && !(x & (x - 1)); }

// Two literal state bits per observation, including the UA at rank n.
// Retain all original sites. Only identical columns share a calculation.
struct column {
  uint64_t low, high, weight;
  unsigned state(unsigned i) const noexcept { return unsigned(((low >> i) & 1) | (((high >> i) & 1) << 1)); }
};

bool compress(topology_bound_input input, buffer<column>& columns, topology_bound_meter& work,
              error& err) noexcept {
  if (input.sites && !input.columns)
    return fail(err, errc::invalid_graph, 0, "missing family replay observations");
  for (size_t s = 0; s < input.sites; ++s) {
    if (!work.take()) return false;
    const auto& c = input.columns[s];
    if (!singleton(c.reference_mask) || c.reference_mask > 8 || c.size > input.leaves ||
        (c.size && !c.deviations))
      return fail(err, errc::invalid_graph, s + 1, "invalid family replay column");
    const unsigned ref = __builtin_ctz(unsigned(c.reference_mask));
    column key{(ref & 1) ? __UINT64_MAX__ : 0, (ref & 2) ? __UINT64_MAX__ : 0, 1};
    for (size_t j = 0; j < c.size; ++j) {
      if (!work.take()) return false;
      const auto [tip, mask] = c.deviations[j];
      if (tip >= input.leaves || (j && tip <= c.deviations[j - 1].leaf) || !singleton(mask) || mask > 8 ||
          mask == c.reference_mask)
        return fail(err, errc::invalid_graph, s + 1, "invalid family replay observation");
      const unsigned changed = ref ^ __builtin_ctz(unsigned(mask));
      if (changed & 1) key.low ^= uint64_t{1} << tip;
      if (changed & 2) key.high ^= uint64_t{1} << tip;
    }
    size_t i = 0;
    for (; i < columns.size(); ++i) {
      if (!work.take()) return false;
      auto& p = columns[i];
      if (p.low == key.low && p.high == key.high) {
        ++p.weight;  // Bounded by input.sites.
        break;
      }
    }
    if (i == columns.size() && !columns.push(key, err)) return false;
  }
  return true;
}

// Region IDs start with the leaves. The remaining masks are in numeric order,
// so the first strict superset in a laminar hierarchy is the unique parent.
struct hierarchy {
  unsigned n, size;
  unsigned begin[node_limit + 1], children[node_limit];
  uint64_t count;
};

bool plan(unsigned n, uint64_t full, const buffer<forced_clade>& required, hierarchy& h,
          topology_bound_meter& work, error& err, bool count_refinements = true) noexcept {
  if (required.size() > n - 2) return fail(err, errc::invalid_graph, n, "too many compulsory family clades");
  uint64_t masks[node_limit]{};
  h.n = h.size = n;
  for (unsigned i = 0; i < n; ++i) masks[i] = uint64_t{1} << i;
  for (const auto& r : required) {
    if (!work.take(h.size)) return false;
    if (!r.mask || singleton(r.mask) || r.mask >= full)
      return fail(err, errc::invalid_graph, r.mask, "invalid compulsory family clade");
    unsigned j = h.size++;
    while (j > n && masks[j - 1] > r.mask) {
      masks[j] = masks[j - 1];
      --j;
    }
    if (j > n && masks[j - 1] == r.mask)
      return fail(err, errc::invalid_graph, r.mask, "repeated compulsory family clade");
    masks[j] = r.mask;
  }
  masks[h.size++] = full;
  unsigned parent[node_limit]{};
  for (unsigned i = 0; i + 1 < h.size; ++i) {
    if (!work.take(h.size)) return false;
    unsigned j = i < n ? n : i + 1;
    while (masks[i] & ~masks[j]) ++j;  // The final mask always contains i.
    parent[i] = j;
  }
  unsigned used = 0;
  h.count = 1;
  for (unsigned i = n; i < h.size; ++i) {
    if (!work.take(i)) return false;
    h.begin[i] = used;
    uint64_t covered = 0;
    for (unsigned j = 0; j < i; ++j) {
      if (parent[j] != i) continue;
      if (covered & masks[j]) return fail(err, errc::invalid_graph, i, "crossing compulsory family clades");
      covered |= masks[j];
      h.children[used++] = j;
    }
    const unsigned arity = used - h.begin[i];
    if (covered != masks[i] || arity < 2)
      return fail(err, errc::invalid_graph, i, "invalid family refinement partition");
    if (!count_refinements) continue;
    for (unsigned j = 1; j < arity; ++j)
      if (!checked_mul(h.count, 2 * j - 1, h.count))
        return fail(err, errc::resource_limit, i, "family replay exceeds 64-bit enumeration");
  }
  h.begin[h.size] = used;
  return true;
}

struct tree {
  struct branch {
    unsigned left, right;
  };
  branch split[node_limit];
  unsigned order[node_limit];
  uint64_t mask[node_limit];
};

// With j units in a region there are 2j-1 insertion edges, including the
// stem above its root. Deleting the last unit and suppressing its parent
// inverts this operation uniquely, even for unordered children. The mixed
// radix digits over all regions therefore enumerate distinct named trees.
void refine(const hierarchy& h, uint64_t rank, tree& t) noexcept {
  unsigned root[node_limit], edges[node_limit];
  for (unsigned i = 0; i < h.n; ++i) {
    root[i] = i;
    t.mask[i] = uint64_t{1} << i;
  }
  unsigned next = h.n;
  for (unsigned i = h.n; i < h.size; ++i) {
    const unsigned first = h.begin[i], arity = h.begin[i + 1] - first;
    edges[0] = root[h.children[first]];
    for (unsigned j = 1; j < arity; ++j) {
      const unsigned radix = 2 * j - 1, at = unsigned(rank % radix);
      rank /= radix;
      edges[radix] = edges[at];
      edges[radix + 1] = root[h.children[first + j]];
      edges[at] = next + j - 1;
    }
    root[i] = edges[0];
    for (unsigned j = 1; j < arity; ++j) t.split[next++] = {edges[2 * j - 1], edges[2 * j]};
  }
  // Insertion order need not be topological. Visit the n-1 internal
  // vertices parent first, then consume the order in reverse.
  t.order[0] = root[h.size - 1];
  unsigned end = 1;
  for (unsigned i = 0; i < end; ++i) {
    const auto [l, r] = t.split[t.order[i]];
    if (l >= h.n) t.order[end++] = l;
    if (r >= h.n) t.order[end++] = r;
  }
  while (end) {
    const unsigned v = t.order[--end];
    const auto [l, r] = t.split[v];
    t.mask[v] = t.mask[l] | t.mask[r];
  }
}

// Four conditional costs per vertex, including its incoming edge. For a
// fixed parent state x the unit Sankoff transition is min(f[x], 1+min f).
// Assigning x everywhere internally bounds each cost by the number of tips.
bool score(const tree& t, unsigned n, const buffer<column>& columns, uint64_t& total,
           topology_bound_meter& work, error& err) noexcept {
  unsigned cost[node_limit][4];
  total = 0;
  for (const auto& p : columns) {
    if (!work.take(2 * n - 1)) return false;
    for (unsigned i = 0; i < n; ++i) {
      const unsigned observed = p.state(i);
      for (unsigned x = 0; x < 4; ++x) cost[i][x] = unsigned(x != observed);
    }
    for (unsigned k = n - 1; k; --k) {
      const unsigned v = t.order[k - 1];
      const auto [l, r] = t.split[v];
      unsigned best = n;
      for (unsigned x = 0; x < 4; ++x) {
        cost[v][x] = cost[l][x] + cost[r][x];
        if (cost[v][x] < best) best = cost[v][x];
      }
      for (unsigned x = 0; x < 4; ++x)
        if (cost[v][x] > best + 1) cost[v][x] = best + 1;
    }
    uint64_t charge{};
    if (!checked_mul(p.weight, cost[t.order[0]][p.state(n)], charge) || !checked_add(total, charge, total))
      return fail(err, errc::overflow, 0, "family replay score overflows");
  }
  return true;
}

struct check_node {
  uint64_t ways;
  bool incoming, matches;
};

bool validate(const family_dag& dag, uint64_t full, uint64_t refinements, buffer<check_node>& state,
              memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  if (dag.nodes.empty() || dag.nodes[dag.nodes.size() - 1].mask != full)
    return fail(err, errc::invalid_graph, 0, "missing family DAG root");
  buffer<uint8_t> used{memory, true};
  if (!work.take(dag.nodes.size()) || !state.resize(dag.nodes.size(), err) ||
      !work.take(dag.choices.size()) || !used.resize(dag.choices.size(), err))
    return false;
  uint64_t tips = 0;
  size_t seen = 0;
  for (size_t i = 0; i < dag.nodes.size(); ++i) {
    if (!work.take()) return false;
    const auto [mask, begin, count] = dag.nodes[i];
    if (!mask || (mask & ~full) || singleton(mask) != (count == 0) || begin > used.size() ||
        count > used.size() - begin)
      return fail(err, errc::invalid_graph, i, "invalid family DAG node");
    if (!count) {
      if (tips & mask) return fail(err, errc::invalid_graph, i, "repeated family DAG tip");
      tips |= mask;
      state[i].ways = 1;
    }
    for (size_t k = begin; k < begin + count; ++k) {
      if (!work.take()) return false;
      const auto [l, r] = dag.choices[k];
      if (used[k] || l >= i || r >= i || (dag.nodes[l].mask & dag.nodes[r].mask) ||
          (dag.nodes[l].mask | dag.nodes[r].mask) != mask)
        return fail(err, errc::invalid_graph, k, "invalid family DAG split");
      used[k] = 1;
      ++seen;
      state[l].incoming = state[r].incoming = true;
      uint64_t product{};
      if (!checked_mul(state[l].ways, state[r].ways, product) ||
          !checked_add(state[i].ways, product, state[i].ways)) {
        if (!refinements)
          return fail(err, errc::resource_limit, i, "winner replay exceeds 64-bit enumeration");
        return fail(err, errc::invalid_graph, i, "excess family DAG derivations");
      }
      if (refinements && state[i].ways > refinements)
        return fail(err, errc::invalid_graph, i, "excess family DAG derivations");
    }
  }
  if (seen != used.size() || tips != full)
    return fail(err, errc::invalid_graph, 0, "unused family DAG pairs or missing tips");
  // All parents have larger indices, so a single source proves reachability.
  for (size_t i = 0; i + 1 < state.size(); ++i) {
    if (!work.take()) return false;
    if (!state[i].incoming) return fail(err, errc::invalid_graph, i, "unreachable family DAG node");
  }
  return true;
}

bool require_member(const tree& t, unsigned n, const family_dag& dag, buffer<check_node>& state,
                    topology_bound_meter& work, error& err) noexcept {
  for (size_t i = 0; i < dag.nodes.size(); ++i) {
    if (!work.take()) return false;
    const auto [mask, begin, count] = dag.nodes[i];
    state[i].matches = !count;
    if (!count) continue;
    if (!work.take(n - 1)) return false;
    unsigned v = n;
    while (v < 2 * n - 1 && t.mask[v] != mask) ++v;
    if (v == 2 * n - 1) continue;
    const auto [a, b] = t.split[v];
    for (size_t k = begin; k < begin + count; ++k) {
      if (!work.take()) return false;
      const auto [l, r] = dag.choices[k];
      // The validated pair partitions mask, so either orientation suffices.
      if (state[l].matches && state[r].matches &&
          (dag.nodes[l].mask == t.mask[a] || dag.nodes[l].mask == t.mask[b])) {
        state[i].matches = true;
        break;
      }
    }
  }
  if (!state[state.size() - 1].matches)
    return fail(err, errc::invalid_graph, 0, "optimal named topology missing from family DAG");
  return true;
}

// Enumerate the represented derivations independently of chart profiles.
// Each pair owns a consecutive interval of size ways(left) * ways(right).
// Decoding the offset in that interval gives one rank for each child.
bool unrank(const family_dag& dag, const buffer<check_node>& state, unsigned n, uint64_t rank, tree& t,
            topology_bound_meter& work, error& err) noexcept {
  struct visit {
    size_t node;
    uint64_t rank;
  };
  visit queue[tip_limit - 1];
  unsigned end = 1;
  queue[0] = {dag.nodes.size() - 1, rank};
  for (unsigned i = 0; i < n; ++i) t.mask[i] = uint64_t{1} << i;
  for (unsigned i = 0; i < end; ++i) {
    const auto& node = dag.nodes[queue[i].node];
    auto offset = queue[i].rank;
    size_t k = node.begin;
    for (; k < node.begin + node.count; ++k) {
      if (!work.take()) return false;
      const auto [l, r] = dag.choices[k];
      const auto width = state[l].ways * state[r].ways;  // Positive and checked by validate().
      if (offset >= width) {
        offset -= width;
        continue;
      }
      const auto child = [&](size_t id, uint64_t subrank, unsigned& v) noexcept {
        if (!dag.nodes[id].count) {
          v = unsigned(__builtin_ctzll(dag.nodes[id].mask));
          return true;
        }
        if (end == n - 1) return fail(err, errc::invalid_graph, id, "too many binary winner nodes");
        v = n + end;
        queue[end++] = {id, subrank};
        return true;
      };
      t.order[i] = n + i;
      auto& p = t.split[n + i];
      if (!child(l, offset / state[r].ways, p.left) || !child(r, offset % state[r].ways, p.right))
        return false;
      break;
    }
    if (k == node.begin + node.count)
      return fail(err, errc::invalid_graph, rank, "winner derivation rank is out of range");
  }
  if (end != n - 1) return fail(err, errc::invalid_graph, rank, "incomplete binary winner");
  while (end) {
    const unsigned v = n + --end;
    const auto [l, r] = t.split[v];
    t.mask[v] = t.mask[l] | t.mask[r];
    if ((t.mask[l] & t.mask[r]) || t.mask[v] != dag.nodes[queue[end].node].mask)
      return fail(err, errc::invalid_graph, rank, "winner descendant mask mismatch");
  }
  return true;
}

// A sorted list of internal descendant masks is a complete key for a
// rooted binary tree on fixed leaf ranks. Keep the root even when n = 2.
bool winner_key(const tree& t, unsigned n, const buffer<forced_clade>& required, uint64_t* key,
                topology_bound_meter& work, error& err) noexcept {
  for (unsigned i = 0; i < n - 1; ++i) {
    if (!work.take(i + 1)) return false;
    const auto mask = t.mask[n + i];
    unsigned j = i;
    while (j && key[j - 1] > mask) {
      key[j] = key[j - 1];
      --j;
    }
    key[j] = mask;
  }
  for (const auto& c : required) {
    if (!work.take(n - 1)) return false;
    unsigned i = 0;
    while (i < n - 1 && key[i] < c.mask) ++i;
    if (i == n - 1 || key[i] != c.mask)
      return fail(err, errc::invalid_graph, c.mask, "winner omits a compulsory clade");
  }
  return true;
}

bool unique_winners(const buffer<uint64_t>& keys, unsigned width, buffer<uint64_t>& ranks,
                    topology_bound_meter& work, error& err) noexcept {
  struct comparison {
    const uint64_t* keys;
    unsigned width;
    topology_bound_meter& work;
  } ctx{keys.data(), width, work};
  const auto compare = [](void* data, uint64_t a, uint64_t b, int& order) noexcept {
    const auto& c = *static_cast<comparison*>(data);
    for (unsigned i = 0; i < c.width; ++i) {
      if (!c.work.take()) return false;
      const auto x = c.keys[a * c.width + i], y = c.keys[b * c.width + i];
      order = x < y ? -1 : int(x != y);
      if (order) break;
    }
    return true;
  };
  const auto swap = [](void* meter, ogi::u64_sort_swap_kind) noexcept {
    return static_cast<topology_bound_meter*>(meter)->take();
  };
  if (!ogi::controlled_fallible_sort_u64(ranks.data(), ranks.size(), compare, &ctx, {&work, swap}))
    return false;
  for (size_t i = 1; i < ranks.size(); ++i) {
    int order{};
    if (!compare(&ctx, ranks[i - 1], ranks[i], order)) return false;
    if (!order) return fail(err, errc::invalid_graph, ranks[i], "duplicate named winner topology");
  }
  return true;
}

}  // namespace

bool replay_winners(topology_bound_input input, const buffer<forced_clade>& required, const family_dag& dag,
                    memory_budget& memory, topology_bound_meter& work, uint64_t& examined,
                    error& err) noexcept {
  examined = 0;
  if (input.leaves < 2 || input.leaves > tip_limit)
    return fail(err, errc::unsupported, input.leaves, "winner replay requires 2 to 63 named tips");
  const auto n = unsigned(input.leaves);
  const auto full = (uint64_t{1} << n) - 1;
  hierarchy h{};
  buffer<check_node> state{memory, true};
  buffer<column> columns{memory, true};
  // The number of all refinements can overflow even for a small output.
  // Validate the hierarchy without counting the unrepresented trees.
  if (!plan(n, full, required, h, work, err, false) || !validate(dag, full, 0, state, memory, work, err) ||
      !compress(input, columns, work, err))
    return false;
  const auto count = state[state.size() - 1].ways;
  if (count > (work.limit - work.used) / (2 * n - 1) / (columns.size() + 1))
    return fail(err, errc::resource_limit, count, "winner replay exceeds remaining work");
  if (count > SIZE_MAX / sizeof(uint64_t) / (n - 1))
    return fail(err, errc::resource_limit, count, "winner replay keys exceed address space");
  buffer<uint64_t> keys{memory, true}, ranks{memory, true};
  const size_t cells = size_t(count) * (n - 1);
  if (!work.take(cells) || !keys.resize(cells, err) || !work.take(count) || !ranks.resize(size_t(count), err))
    return false;
  tree t{};
  for (; examined < count; ++examined) {
    uint64_t value{};
    if (!work.take(2 * n - 1) || !unrank(dag, state, n, examined, t, work, err) ||
        !winner_key(t, n, required, keys.data() + examined * (n - 1), work, err) ||
        !score(t, n, columns, value, work, err))
      return false;
    if (value != dag.score)
      return fail(err, errc::invalid_graph, examined, "winner Sankoff score differs from DAG score");
    ranks[examined] = examined;
  }
  return unique_winners(keys, n - 1, ranks, work, err) && work.take(0);
}

// Reject an unaffordable exhaustive check before building an exponential
// chart. Each refinement alone costs at least one visit per tree node.
bool admit_replay(size_t leaves, const buffer<forced_clade>& required, topology_bound_meter& work,
                  error& err) noexcept {
  if (leaves < 2 || leaves > tip_limit)
    return fail(err, errc::unsupported, leaves, "family replay requires 2 to 63 named tips");
  hierarchy h{};
  if (!plan(unsigned(leaves), (uint64_t{1} << leaves) - 1, required, h, work, err)) return false;
  return h.count <= (work.limit - work.used) / (2 * leaves - 1) ||
         fail(err, errc::resource_limit, h.count, "exhaustive replay exceeds remaining work");
}

bool replay(topology_bound_input input, const buffer<forced_clade>& required, const family_dag& dag,
            memory_budget& memory, topology_bound_meter& work, uint64_t& examined, uint64_t& winners,
            error& err) noexcept {
  examined = winners = 0;
  if (input.leaves < 2 || input.leaves > tip_limit)
    return fail(err, errc::unsupported, input.leaves, "family replay requires 2 to 63 named tips");
  const auto full = (uint64_t{1} << input.leaves) - 1;
  hierarchy h{};
  buffer<check_node> state{memory, true};
  buffer<column> columns{memory, true};
  if (!plan(unsigned(input.leaves), full, required, h, work, err) ||
      !validate(dag, full, h.count, state, memory, work, err) || !compress(input, columns, work, err))
    return false;
  tree t{};
  uint64_t ties = 0;
  while (examined < h.count) {
    if (!work.take(2 * h.n - 1)) return false;
    refine(h, examined, t);
    uint64_t value{};
    if (!score(t, h.n, columns, value, work, err)) return false;
    ++examined;
    if (value < dag.score)
      return fail(err, errc::invalid_graph, examined, "family DAG score exceeds replay minimum");
    if (value == dag.score) {
      if (!require_member(t, h.n, dag, state, work, err)) return false;
      ++ties;
    }
  }
  // Every distinct winner is present. Equality with the independently
  // computed derivation count leaves no room for duplicates or extra trees.
  if (!ties || ties != state[state.size() - 1].ways)
    return fail(err, errc::invalid_graph, ties, "family DAG score or multiplicity disagrees with replay");
  if (!work.take(0)) return false;
  winners = ties;
  return true;
}

}  // namespace matsen::family
