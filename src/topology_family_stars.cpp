#include "topology_family_stars.hpp"

namespace matsen::family {
namespace {

struct decision {
  size_t node, index;
};

struct star_replay {
  const family_grammar& g;
  topology_bound_input input;
  const buffer<forced_clade>& required;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;

  buffer<size_t> variables{memory, true}, order{memory, true}, selected{memory, true};
  buffer<decision> path{memory, true};
  buffer<uint8_t> states{memory, true};

  static bool concrete(uint8_t m) noexcept { return m && m < 16 && !(m & (m - 1)); }

  bool prepare() noexcept {
    const size_t n = g.nodes.size();
    if (g.tips < 2 || g.tips != input.leaves || n <= g.tips || g.words != 1 + (g.tips - 1) / 64 ||
        n > SIZE_MAX / g.words || g.masks.size() != n * g.words || (input.sites && !input.columns))
      return fail(err, errc::invalid_graph, 0, "invalid symbolic replay dimensions");
    if (!work.take(n) || !selected.resize(n, err) || !work.take(n) || !states.resize(n, err) ||
        !work.take(n - g.tips) || !order.reserve(n - g.tips, err) || !work.take(n - g.tips) ||
        !path.reserve(n - g.tips, err))
      return false;
    for (size_t s = 0; s < input.sites; ++s) {
      if (!work.take()) return false;
      const auto& c = input.columns[s];
      if (!concrete(c.reference_mask) || c.size > g.tips || (c.size && !c.deviations))
        return fail(err, errc::invalid_graph, s + 1, "invalid symbolic replay column");
      // Exactly constant columns cost zero, including the edge to the UA.
      if (!c.size) continue;
      if (!work.take(c.size)) return false;
      for (size_t i = 0; i < c.size; ++i) {
        const auto [v, m] = c.deviations[i];
        if (v >= g.tips || !concrete(m) || m == c.reference_mask || (i && c.deviations[i - 1].leaf >= v))
          return fail(err, errc::invalid_graph, s + 1, "invalid symbolic replay observation");
      }
      if ((variables.size() == variables.capacity() && !work.take(variables.size())) ||
          !variables.push(s, err))
        return false;
    }
    return true;
  }

  bool activate(size_t parent, size_t child) noexcept {
    if (child >= parent || selected[child] != SIZE_MAX)
      return fail(err, errc::invalid_graph, parent, "invalid or repeated symbolic replay child");
    selected[child] = child;
    return true;
  }

  // Discover reachable choices in descending topological order, retaining
  // just the prefix preceding the most recent increment. A different branch
  // may expose a different number of choices. Dead alternatives have no digit.
  bool select() noexcept {
    if (!work.take(selected.size())) return false;
    for (auto& i : selected) i = SIZE_MAX;
    const size_t root = g.nodes.size() - 1;
    selected[root] = root;
    order.clear();
    size_t cursor = 0;
    for (size_t v = g.nodes.size(); v-- > g.tips;) {
      if (!work.take()) return false;
      if (selected[v] == SIZE_MAX) continue;
      const auto& node = g.nodes[v];
      if (node.begin > g.children.size() || node.count > g.children.size() - node.begin || node.count < 2 ||
          node.op == grammar_op::leaf)
        return fail(err, errc::invalid_graph, v, "invalid symbolic replay production");
      if (!order.push(v, err)) return false;
      if (node.op == grammar_op::choice) {
        if (cursor == path.size() && !path.push({v, 0}, err)) return false;
        const auto d = path[cursor++];
        if (d.node != v || d.index >= node.count)
          return fail(err, errc::invalid_graph, v, "inconsistent symbolic replay decision");
        selected[v] = g.children[node.begin + d.index];
        if (!activate(v, selected[v])) return false;
      } else {
        if (!work.take(node.count)) return false;
        for (size_t i = 0; i < node.count; ++i)
          if (!activate(v, g.children[node.begin + i])) return false;
      }
    }
    if (cursor != path.size()) return fail(err, errc::invalid_graph, cursor, "unreachable replay decision");
    if (!work.take(g.tips)) return false;
    for (size_t i = 0; i < g.tips; ++i)
      if (selected[i] == SIZE_MAX) return fail(err, errc::invalid_graph, i, "missing symbolic replay tip");
    return true;
  }

  bool clades() noexcept {
    // A compulsory clade must be present in the unresolved hierarchy.
    // A union of some children of a hard multifurcation is insufficient.
    for (const auto& r : required) {
      bool found = false;
      for (const auto v : order) {
        if (!work.take(g.words)) return false;
        if (selected[v] != v) continue;
        const auto* mask = g.mask(v);
        if (mask[0] != r.mask || (g.words > 1 ? mask[1] : 0) != r.high) continue;
        size_t w = 2;
        while (w < g.words && !mask[w]) ++w;
        if (w >= g.words) {
          found = true;
          break;
        }
      }
      if (!found) return fail(err, errc::invalid_graph, r.site, "symbolic replay omitted a compulsory clade");
    }
    return true;
  }

  // Each child's minimum cost is already paid. Fixing a state at its
  // parent adds zero if the child allows that state, otherwise exactly one
  // (take an optimal child state and pay the edge). Thus a hard star pays
  // arity minus the largest vote count and passes up every maximizing state.
  bool score(uint64_t& total) noexcept {
    total = 0;
    for (const auto s : variables) {
      const auto& c = input.columns[s];
      if (!work.take(g.tips) || !work.take(c.size)) return false;
      for (size_t i = 0; i < g.tips; ++i) states[i] = c.reference_mask;
      for (size_t i = 0; i < c.size; ++i) states[c.deviations[i].leaf] = c.deviations[i].mask;
      uint64_t changes = 0;
      for (size_t j = order.size(); j; --j) {
        if (!work.take()) return false;
        const size_t v = order[j - 1];
        if (selected[v] != v) {
          states[v] = states[selected[v]];
          continue;
        }
        const auto& node = g.nodes[v];
        size_t votes[4]{}, best = 0;
        for (size_t i = 0; i < node.count; ++i) {
          if (!work.take(4)) return false;
          const uint8_t m = states[g.children[node.begin + i]];
          for (unsigned k = 0; k < 4; ++k)
            if ((m & (1u << k)) && ++votes[k] > best) best = votes[k];
        }
        uint8_t winners = 0;
        for (unsigned k = 0; k < 4; ++k)
          if (votes[k] == best) winners |= uint8_t(1u << k);
        states[v] = winners;
        changes += node.count - best;  // Bounded by the number of selected edges.
      }
      changes += !(states[g.nodes.size() - 1] & c.reference_mask);
      if (!checked_add(total, changes, total))
        return fail(err, errc::overflow, s + 1, "symbolic replay score overflow");
    }
    return true;
  }

  bool run(uint64_t expected, uint64_t& examined) noexcept {
    if (!prepare()) return false;
    do {
      uint64_t actual{};
      if (!select() || !clades() || !score(actual)) return false;
      ++examined;  // Each derivation consumes work, bounded by the meter.
      if (actual > expected)
        return fail(err, errc::unsupported, actual, "hard multifurcation exceeds the claimed score");
      if (actual < expected)
        return fail(err, errc::invalid_graph, actual, "symbolic replay beats the claimed optimum");
      while (!path.empty()) {
        if (!work.take()) return false;
        auto& last = path[path.size() - 1];
        if (++last.index < g.nodes[last.node].count) break;
        path.pop();
      }
    } while (!path.empty());
    return work.take(0);
  }
};

}  // namespace

bool replay_stars(const family_grammar& grammar, topology_bound_input input, uint64_t score,
                  const buffer<forced_clade>& required, memory_budget& memory, topology_bound_meter& work,
                  uint64_t& examined, error& err) noexcept {
  examined = 0;
  star_replay engine{grammar, input, required, memory, work, err};
  return engine.run(score, examined);
}

}  // namespace matsen::family
