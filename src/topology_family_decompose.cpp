#include "topology_family_decompose.hpp"

namespace matsen::family {
namespace {

using tips = __uint128_t;
constexpr unsigned max_active = 10;
constexpr size_t max_partitions = 128;
constexpr size_t missing = __SIZE_MAX__;

struct pattern {
  tips color[4]{};
  uint64_t site{}, copies{1};
  unsigned states{1};
};

struct cell {
  tips names{};
  size_t ordinary{missing}, block{missing}, partitions{};
  bool whole{}, feasible{}, free{}, unit{}, single_group{};
};

struct region {
  tips mask;
  size_t first{missing}, next{missing};
  unsigned cost[4]{};
  bool attached{};
};

struct compiler {
  memory_budget &memory;
  topology_bound_meter &work;
  direct_result &result;
  decomposition &proof;
  error &err;
  buffer<pattern> patterns{memory};
  buffer<cell> cells{memory};
  family_grammar &g{result.grammar};
  tips full{}, active{};
  size_t variable{}, names[max_active]{};

  template <class T> bool push(buffer<T> &values, const T &v) noexcept {
    return work.take() &&
           (values.size() < values.capacity() || work.take(values.size())) &&
           values.push(v, err);
  }

  bool collect(topology_bound_input input) noexcept {
    full = (tips{1} << input.leaves) - 1;
    const auto single = [](unsigned m) noexcept {
      return m && m <= 8 && !(m & (m - 1));
    };
    for (size_t j = 0; j < input.sites; ++j) {
      if (!work.take())
        return false;
      const auto &col = input.columns[j];
      if (!single(col.reference_mask) || col.size > input.leaves ||
          (col.size && !col.deviations))
        return fail(err, errc::invalid_graph, j + 1,
                    "invalid decomposition column");
      pattern p{};
      p.site = j + 1;
      p.color[0] = full;
      unsigned labels[4]{};
      for (size_t i = 0; i < col.size; ++i) {
        if (!work.take())
          return false;
        const auto [v, m] = col.deviations[i];
        if (v >= input.leaves || !single(m) || m == col.reference_mask ||
            (i && v <= col.deviations[i - 1].leaf))
          return fail(err, errc::invalid_graph, j + 1,
                      "invalid decomposition deviation");
        auto &label = labels[__builtin_ctz(unsigned(m))];
        if (!label)
          label = p.states++;
        p.color[0] ^= tips{1} << v;
        p.color[label] |= tips{1} << v;
      }
      if (!checked_add(proof.floor, p.states - 1, proof.floor))
        return fail(err, errc::overflow, p.site, "character floor overflow");
      // A singleton state needs just its terminal edge. With at most one
      // repeated state (counting the UA), all resolutions attain the floor.
      unsigned repeated = p.color[0] != 0;
      for (unsigned i = 1; i < p.states; ++i)
        repeated += (p.color[i] & (p.color[i] - 1)) != 0;
      if (repeated < 2)
        continue;
      ++variable;
      active |= full ^ p.color[0];
      size_t k{};
      for (; k < patterns.size(); ++k) {
        if (!work.take())
          return false;
        auto &q = patterns[k];
        if (!__builtin_memcmp(p.color, q.color, sizeof(p.color))) {
          ++q.copies;
          break;
        }
      }
      if (k == patterns.size() && !push(patterns, p))
        return false;
    }
    proof.active = size_t(__builtin_popcountll(uint64_t(active))) +
                   size_t(__builtin_popcountll(uint64_t(active >> 64)));
    return true;
  }

  // At least observed cells + components - 2 changes in the pair. Subtract
  // the two site floors to get exactly the cycle rank of the bipartite graph
  // on the states. Include the UA even when no named tip has its state pair.
  static unsigned surplus(const pattern &x, const pattern &y) noexcept {
    unsigned group[8]{0, 1, 2, 3, 4, 5, 6, 7}, extra{};
    for (unsigned i = 0; i < x.states; ++i)
      for (unsigned j = 0; j < y.states; ++j) {
        if ((i || j) && !(x.color[i] & y.color[j]))
          continue;
        const auto a = group[i], b = group[4 + j];
        if (a == b)
          ++extra;
        else
          for (auto &id : group)
            if (id == a)
              id = b;
      }
    return extra;
  }

  bool pack(uint64_t upper, buffer<forced_clade> &required) noexcept {
    proof.packed = proof.floor;
    // Spend each multistate copy once in input order. Reserve all binary
    // columns, so each binary omission can be charged independently.
    for (size_t i = 0; i < patterns.size(); ++i) {
      auto &p = patterns[i];
      if (!work.take())
        return false;
      if (p.states < 3)
        continue;
      for (size_t j = i + 1; p.copies && j < patterns.size(); ++j) {
        if (!work.take())
          return false;
        auto &q = patterns[j];
        if (q.states < 3 || !q.copies)
          continue;
        if (!work.take(16 * 9))
          return false;
        const auto extra = surplus(p, q);
        if (!extra)
          continue;
        const auto n = p.copies < q.copies ? p.copies : q.copies;
        if (n > (UINT64_MAX - proof.packed) / extra)
          return fail(err, errc::overflow, p.site, "pair floor overflow");
        if (!push(proof.pairs, pair_credit{p.site, q.site, n, extra}))
          return false;
        proof.packed += n * extra;
        p.copies -= n;
        q.copies -= n;
      }
    }
    if (proof.packed > upper)
      return fail(err, errc::invalid_graph, upper,
                  "pair floor exceeds feasible score");
    const auto prior = required.size();
    for (const auto &p : patterns) {
      if (!work.take())
        return false;
      if (p.states == 2 &&
          !force_marker(p, proof.packed + p.copies, upper, required))
        return false;
    }
    proof.grid_clades = required.size() - prior;
    return true;
  }

  bool force_marker(const pattern &p, uint64_t bound, uint64_t upper,
                    buffer<forced_clade> &required) noexcept {
    if (bound <= upper)
      return true;
    const auto lo = uint64_t(p.color[1]), hi = uint64_t(p.color[1] >> 64);
    for (const auto &r : required) {
      if (!work.take())
        return false;
      if (r.mask == lo && r.high == hi)
        return true;
    }
    return push(required, forced_clade{lo, p.site, p.copies, bound, 0, hi});
  }

  // Relax a site independently on a tentative laminar hierarchy. At a
  // junction the palette includes the incoming color. Connecting it costs
  // |P|-1, and each incident subtree may use its cheapest color in P.
  bool price(const pattern &p, buffer<region> &tree,
             unsigned &charge) noexcept {
    for (auto &r : tree) {
      if (!work.take(p.states))
        return false;
      for (unsigned j = 0; j < p.states; ++j)
        r.cost[j] = r.first == missing ? unsigned(!(r.mask & p.color[j])) : 128;
      if (r.first == missing)
        continue;
      for (unsigned palette = 1; palette < (1u << p.states); ++palette) {
        unsigned value = unsigned(__builtin_popcount(palette)) - 1;
        for (auto k = r.first; k != missing; k = tree[k].next) {
          if (!work.take())
            return false;
          unsigned best = 128;
          for (unsigned j = 0; j < p.states; ++j)
            if ((palette >> j & 1) && tree[k].cost[j] < best)
              best = tree[k].cost[j];
          value += best;
        }
        for (unsigned j = 0; j < p.states; ++j)
          if ((palette >> j & 1) && value < r.cost[j])
            r.cost[j] = value;
      }
    }
    charge = tree[tree.size() - 1].cost[0];
    return true;
  }

  // Tentatively select compatible binary markers, heaviest first. The
  // hierarchy is NOT a premise. If d of its markers are absent we pay
  // their copies, and lose at most d*(states-1) of each spare site's
  // relaxed charge: reinserting one split can copy the parent palette.
  bool relax(size_t leaves, uint64_t upper,
             buffer<forced_clade> &required) noexcept {
    buffer<size_t> order{memory, true}, kept{memory, true};
    for (size_t i = 0; i < patterns.size(); ++i) {
      if (!work.take())
        return false;
      if (patterns[i].states != 2)
        continue;
      if (!push(order, i))
        return false;
      size_t j = order.size() - 1;
      while (j && patterns[order[j - 1]].copies < patterns[i].copies) {
        if (!work.take())
          return false;
        order[j] = order[j - 1];
        --j;
      }
      order[j] = i;
    }
    proof.relaxed = proof.packed;
    for (const auto i : order) {
      const auto a = patterns[i].color[1];
      bool fits = true;
      for (const auto j : kept) {
        if (!work.take())
          return false;
        const auto b = patterns[j].color[1];
        if ((a & b) && (a & ~b) && (b & ~a)) {
          fits = false;
          break;
        }
      }
      if (fits && !push(kept, i))
        return false;
    }
    proof.markers = kept.size();
    if (!kept.size())
      return true;
    buffer<region> tree{memory, true};
    for (size_t i = 0; i < leaves; ++i)
      if (!push(tree, region{tips{1} << i}))
        return false;
    const auto add = [&](tips mask) noexcept {
      region parent{mask};
      for (size_t j = 0; j < tree.size(); ++j) {
        if (!work.take())
          return false;
        auto &r = tree[j];
        if (!r.attached && (r.mask & mask) == r.mask) {
          r.next = parent.first;
          r.attached = true;
          parent.first = j;
        }
      }
      return push(tree, parent);
    };
    for (unsigned n = 2; n < leaves; ++n)
      for (const auto i : kept) {
        if (!work.take())
          return false;
        const auto x = patterns[i].color[1];
        const auto k = __builtin_popcountll(uint64_t(x)) +
                       __builtin_popcountll(uint64_t(x >> 64));
        if (unsigned(k) == n && !add(x))
          return false;
      }
    if (!add(full))
      return false;
    // At most leaves-2 proper nontrivial clades. All totals are bounded
    // by leaves * sites, including the loss for a missing marker copy.
    uint64_t cost[127]{};
    cost[0] = proof.packed;
    // Selection was heaviest first. The cheapest d omissions are the
    // LAST d elements. For a required omission replace the costliest of
    // those d if the target is heavier.
    for (size_t d = 1; d <= kept.size(); ++d)
      cost[d] = cost[d - 1] + patterns[kept[kept.size() - d]].copies;
    for (const auto &p : patterns) {
      if (!work.take())
        return false;
      if (!p.copies)
        continue;
      unsigned value{};
      if (!price(p, tree, value))
        return false;
      for (size_t d = 0; d <= kept.size(); ++d) {
        if (!work.take())
          return false;
        const auto paid = (d + 1) * (p.states - 1);
        if (paid >= value)
          break;
        cost[d] += p.copies * (value - paid);
      }
    }
    proof.relaxed = cost[0];
    for (size_t d = 1; d <= kept.size(); ++d)
      if (cost[d] < proof.relaxed)
        proof.relaxed = cost[d];
    if (proof.relaxed > upper)
      return fail(err, errc::invalid_graph, upper,
                  "relaxed floor exceeds feasible score");
    for (const auto i : kept) {
      if (!work.take(kept.size()))
        return false;
      const auto &p = patterns[i];
      uint64_t best = UINT64_MAX;
      for (size_t d = 1; d <= kept.size(); ++d) {
        const auto last = patterns[kept[kept.size() - d]].copies;
        const auto charge = cost[d] + (p.copies > last ? p.copies - last : 0);
        if (charge < best)
          best = charge;
      }
      if (!force_marker(p, best, upper, required))
        return false;
    }
    return true;
  }

  // In an unrooted binary tree with the UA as a tip, two distinct color
  // subtrees meet iff they share an edge. A perfect tree therefore splits at
  // most one color at every edge. "whole" means no non-UA color crosses.
  bool prepare(unsigned all) noexcept {
    for (unsigned s = 0; s <= all; ++s)
      if (!push(cells, cell{}))
        return false;
    cells[0].partitions = 1;
    cells[0].free = true;
    for (unsigned s = 1; s <= all; ++s) {
      auto &c = cells[s];
      const unsigned tail = s & (s - 1);
      const auto rank = names[__builtin_ctz(s)];
      c.names = cells[tail].names | (tips{1} << rank);
      c.whole = c.free = true;
      for (const auto &p : patterns) {
        if (!work.take(p.states))
          return false;
        unsigned cuts = (c.names & p.color[0]) != 0;
        for (unsigned j = 1; j < p.states; ++j) {
          const auto a = p.color[j] & c.names;
          if (a && a != p.color[j]) {
            c.whole = false;
            ++cuts;
          }
        }
        if (cuts > 1) {
          c.free = false;
          break;
        }
      }
      if (!c.free)
        continue;
      if (!tail) {
        c.feasible = true;
        c.unit = c.whole;
        c.ordinary = c.block = rank;
      } else {
        for (unsigned t = s; t; t &= t - 1) {
          if (!work.take())
            return false;
          c.free &= cells[s ^ (t & -t)].free;
        }
        c.single_group = true;
        for (unsigned a = tail; a; a = (a - 1) & tail) {
          if (!work.take())
            return false;
          if (cells[a].whole)
            c.single_group = false;
          if (!cells[a].feasible || !cells[s ^ a].feasible)
            continue;
          c.feasible = true;
          if (c.whole && !cells[a].whole)
            c.unit = true;
        }
      }
      if (!c.whole)
        continue;
      // Canonical partitions. The first unit contains the least bit.
      for (unsigned rest = tail;; rest = (rest - 1) & tail) {
        if (!work.take())
          return false;
        if (cells[s ^ rest].unit)
          c.partitions += cells[rest].partitions;
        if (c.partitions > max_partitions || !rest)
          break;
      }
    }
    return true;
  }

  bool node(grammar_op op, tips mask, const size_t *ids, size_t count,
            size_t &id) noexcept {
    id = g.nodes.size();
    if (!push(g.nodes, grammar_node{op, g.children.size(), count}) ||
        !push(g.masks, uint64_t(mask)) ||
        (g.words == 2 && !push(g.masks, uint64_t(mask >> 64))))
      return false;
    for (size_t i = 0; i < count; ++i)
      if (!push(g.children, ids[i]))
        return false;
    if (op == grammar_op::refine) {
      ++result.free_regions;
      if (count > result.max_free)
        result.max_free = count;
    }
    if (op == grammar_op::join)
      ++result.joins;
    if (op != grammar_op::choice && count > result.max_arity)
      result.max_arity = count;
    return true;
  }

  bool merge(grammar_op op, tips mask, const size_t *ids, size_t count,
             size_t &id) noexcept {
    if (!count)
      return fail(err, errc::invalid_graph, 0, "empty perfect family");
    if (count == 1) {
      id = ids[0];
      return true;
    }
    if (op == grammar_op::refine && count == 2)
      op = grammar_op::join;
    return node(op, mask, ids, count, id);
  }

  // Build only live nodes. At the root of a unit a split must actually
  // separate a nonreference state, even if every ordinary split is legal.
  bool emit(unsigned s, bool unit, size_t &id) noexcept {
    auto &c = cells[s];
    auto &memo = unit && !c.single_group ? c.block : c.ordinary;
    if (memo == missing) {
      if (c.free && (!unit || c.single_group)) {
        size_t parts[max_active], n{};
        for (unsigned t = s; t; t &= t - 1)
          parts[n++] = names[__builtin_ctz(t)];
        if (!merge(grammar_op::refine, c.names, parts, n, memo))
          return false;
      } else {
        buffer<size_t> alternatives{memory, true};
        const unsigned tail = s & (s - 1);
        for (unsigned a = tail; a; a = (a - 1) & tail) {
          if (!work.take())
            return false;
          if (!cells[a].feasible || !cells[s ^ a].feasible ||
              (unit && cells[a].whole))
            continue;
          size_t pair[2], product;
          if (!emit(a, false, pair[0]) || !emit(s ^ a, false, pair[1]) ||
              !node(grammar_op::join, c.names, pair, 2, product) ||
              !push(alternatives, product))
            return false;
        }
        if (!merge(grammar_op::choice, c.names, alternatives.data(),
                   alternatives.size(), memo))
          return false;
      }
    }
    id = memo;
    return true;
  }

  // Descend from the root through whole splits. Where the daughters
  // separate a non-UA group, no passive tip can be inside: its path to
  // the UA would meet the path between the daughters. These stopping
  // subtrees are unique. All refinements above them are legal.
  bool partitions(unsigned s, size_t *parts, size_t n,
                  buffer<size_t> &roots) noexcept {
    if (!s) {
      size_t root{};
      return merge(grammar_op::refine, full, parts, n, root) &&
             push(roots, root);
    }
    const unsigned tail = s & (s - 1);
    for (unsigned rest = tail;; rest = (rest - 1) & tail) {
      if (!work.take())
        return false;
      const auto block = s ^ rest;
      if (cells[block].unit && cells[rest].partitions &&
          (!emit(block, true, parts[n]) ||
           !partitions(rest, parts, n + 1, roots)))
        return false;
      if (!rest)
        break;
    }
    return true;
  }

  bool compile(size_t leaves) noexcept {
    if (proof.relaxed != proof.floor || !proof.active ||
        proof.active > max_active)
      return true;
    size_t parts[127], n{}, m{};
    for (size_t i = 0; i < leaves; ++i) {
      if (!work.take())
        return false;
      if ((active >> i) & 1)
        names[m++] = i;
      else
        parts[n++] = i;
    }
    const unsigned all = (1u << m) - 1;
    if (!prepare(all))
      return false;
    if (!cells[all].feasible || cells[all].partitions > max_partitions)
      return true;
    g.tips = leaves;
    g.words = (leaves + 63) / 64;
    for (size_t i = 0; i < leaves; ++i) {
      size_t leaf{};
      if (!node(grammar_op::leaf, tips{1} << i, nullptr, 0, leaf))
        return false;
    }
    buffer<size_t> roots{memory, true};
    size_t root{};
    if (!partitions(all, parts, n, roots) ||
        !merge(grammar_op::choice, full, roots.data(), roots.size(), root))
      return false;
    if (root + 1 != g.nodes.size() || roots.size() != cells[all].partitions)
      return fail(err, errc::invalid_graph, root,
                  "incomplete perfect decomposition");
    proof.compiled = true;
    proof.partitions = roots.size();
    result.active_sites = variable;
    result.score = proof.floor;
    result.cells = cells.size();
    result.max_table = m;
    return true;
  }
};

} // namespace

bool decompose_family(topology_bound_input input, uint64_t upper,
                      const buffer<forced_clade> &initial,
                      buffer<forced_clade> &required, memory_budget &memory,
                      topology_bound_meter &work, direct_result &result,
                      decomposition &proof, error &err) noexcept {
  if (input.leaves < 2 || input.leaves > 127 ||
      (input.sites && !input.columns) || input.sites > UINT64_MAX / 127)
    return fail(err, errc::invalid_graph, input.leaves,
                "invalid decomposition input");
  compiler build{memory, work, result, proof, err};
  for (const auto &r : initial)
    if (!build.push(required, r))
      return false;
  return build.collect(input) && build.pack(upper, required) &&
         build.relax(input.leaves, upper, required) &&
         build.compile(input.leaves);
}

} // namespace matsen::family
