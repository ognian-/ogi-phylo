#include "topology_family.hpp"

#include <ogi/fnv1a.hpp>

namespace matsen::family {
namespace {

constexpr size_t none = __SIZE_MAX__;

template <class T>
bool append(buffer<T>& values, const T& value, topology_bound_meter& work, error& err) noexcept {
  if (values.size() == values.capacity() && !work.take(values.size())) return false;
  return values.push(value, err);
}

// State zero always contains the UA. Other states are ordered by the first
// named tip carrying them, so allele permutations have the same key.
struct pattern {
  uint64_t tips[4]{};
  uint64_t site{}, weight{1};
  unsigned states{1};
  bool required{};
};

bool concrete(unsigned mask) noexcept { return mask && mask <= 8 && !(mask & (mask - 1)); }

bool collect(topology_bound_input input, uint64_t full, buffer<pattern>& patterns, uint64_t& constant,
             topology_bound_meter& work, error& err) noexcept {
  for (size_t j = 0; j < input.sites; ++j) {
    if (!work.take()) return false;
    const auto& col = input.columns[j];
    if (!concrete(col.reference_mask) || col.size > input.leaves || (col.size && !col.deviations))
      return fail(err, errc::invalid_graph, j + 1, "invalid family column");
    pattern p{};
    p.site = j + 1;
    p.tips[0] = full;
    unsigned labels[4]{};
    for (size_t i = 0; i < col.size; ++i) {
      if (!work.take()) return false;
      const auto [tip, mask] = col.deviations[i];
      if (tip >= input.leaves || (i && tip <= col.deviations[i - 1].leaf) || !concrete(mask) ||
          mask == col.reference_mask)
        return fail(err, errc::invalid_graph, j + 1, "invalid family deviation");
      auto& state = labels[__builtin_ctz(unsigned(mask))];
      if (!state) state = p.states++;
      const auto bit = uint64_t{1} << tip;
      p.tips[0] ^= bit;
      p.tips[state] |= bit;
    }

    // At most one repeated state (including the UA) gives an invariant
    // score: assign it to every internal vertex and pay for the singletons.
    unsigned repeated = p.tips[0] != 0;
    for (unsigned i = 1; i < p.states; ++i) repeated += (p.tips[i] & (p.tips[i] - 1)) != 0;
    if (repeated < 2) {
      if (!checked_add(constant, p.states - 1, constant))
        return fail(err, errc::overflow, p.site, "family constant overflows");
      continue;
    }
    size_t i = 0;
    for (; i < patterns.size(); ++i) {
      if (!work.take()) return false;
      auto& q = patterns[i];
      if (p.tips[0] == q.tips[0] && p.tips[1] == q.tips[1] && p.tips[2] == q.tips[2] &&
          p.tips[3] == q.tips[3]) {
        ++q.weight;  // At most input.sites copies.
        break;
      }
    }
    if (i == patterns.size() && !append(patterns, p, work, err)) return false;
  }
  return true;
}

struct region {
  uint64_t mask{};
  size_t child{none}, sibling{none};
  bool attached{};
  unsigned cost[4]{};
};

// Construct the exact inclusion hierarchy from this round's premises.
bool hierarchy(unsigned leaves, uint64_t full, const buffer<forced_clade>& required, buffer<region>& tree,
               topology_bound_meter& work, error& err) noexcept {
  tree.clear();
  for (unsigned i = 0; i < leaves; ++i)
    if (!work.take() || !append(tree, region{uint64_t{1} << i}, work, err)) return false;
  if (leaves == 1) return true;
  const auto merge = [&](uint64_t mask) noexcept {
    region parent{mask};
    uint64_t covered{};
    for (size_t j = 0; j < tree.size(); ++j) {
      if (!work.take()) return false;
      auto& r = tree[j];
      if (r.attached || !(r.mask & mask)) continue;
      if ((r.mask & ~mask) || r.mask == mask)
        return fail(err, errc::invalid_graph, mask, "inconsistent forced family clades");
      covered |= r.mask;
      r.attached = true;
      r.sibling = parent.child;
      parent.child = j;
    }
    if (covered != mask) return fail(err, errc::invalid_graph, mask, "incomplete family hierarchy");
    return append(tree, parent, work, err);
  };
  for (unsigned size = 2; size < leaves; ++size)
    for (const auto& r : required) {
      if (!work.take()) return false;
      if (unsigned(__builtin_popcountll(r.mask)) == size && !merge(r.mask)) return false;
    }
  return merge(full);
}

// Minimize one character with an independent refinement at every junction.
// A palette connects its distinct states for |P|-1, and each child chooses
// its cheapest incident state in P. The incoming state must also be in P.
bool floor(const pattern& p, buffer<region>& tree, topology_bound_meter& work, uint64_t& result) noexcept {
  for (auto& r : tree) {
    if (!work.take()) return false;
    for (unsigned i = 0; i < p.states; ++i)
      r.cost[i] = r.child == none ? unsigned(!(r.mask & p.tips[i])) : 64;
    if (r.child == none) continue;
    // A constant assignment to all interiors always costs at most 63.
    for (unsigned palette = 1; palette < (1u << p.states); ++palette) {
      unsigned cost = unsigned(__builtin_popcount(palette)) - 1;
      for (size_t v = r.child; v != none; v = tree[v].sibling) {
        if (!work.take()) return false;
        unsigned best = 64;
        for (unsigned i = 0; i < p.states; ++i)
          if ((palette & (1u << i)) && tree[v].cost[i] < best) best = tree[v].cost[i];
        cost += best;  // At most 63 children, each cost <= 63.
      }
      for (unsigned i = 0; i < p.states; ++i)
        if ((palette & (1u << i)) && cost < r.cost[i]) r.cost[i] = cost;
    }
  }
  result = tree[tree.size() - 1].cost[0];
  return true;
}

// Vertices are binary patterns, so their number can exceed the tip count.
// A pair of crossing supports cannot both spend just one change. The graph
// is fixed across all rounds, while the active vertex set can only shrink.
struct cover {
  struct frame {
    size_t pivot{}, slot{};
    uint64_t pay{}, first{};
    bool second{};
  };
  topology_bound_meter& work;
  buffer<pattern*> binary;
  buffer<uint64_t> adj, active, stack, memo;
  buffer<frame> frames;
  size_t words{}, slots{};

  cover(memory_budget& m, topology_bound_meter& w) noexcept
      : work{w},
        binary{m, true},
        adj{m, true},
        active{m, true},
        stack{m, true},
        memo{m, true},
        frames{m, true} {}

  static uint64_t bit(size_t i) noexcept { return uint64_t{1} << (i % 64); }

  bool build(buffer<pattern>& patterns, memory_budget& memory, error& err) noexcept {
    for (auto& p : patterns) {
      if (!work.take()) return false;
      if (p.states == 2 && !append(binary, &p, work, err)) return false;
    }
    const size_t n = binary.size();
    if (!n) return true;
    words = (n - 1) / 64 + 1;
    if (n == none || n + 1 > none / words)
      return fail(err, errc::overflow, n, "family conflict graph overflows");
    if (!work.take(n * words) || !adj.resize(n * words, err) || !work.take(words) ||
        !active.resize(words, err))
      return false;
    bool edges = false;
    for (size_t i = 0; i < n; ++i) {
      const auto a = binary[i]->tips[1];
      for (size_t j = 0; j < i; ++j) {
        if (!work.take()) return false;
        const auto b = binary[j]->tips[1];
        if ((a & b) && (a & ~b) && (b & ~a)) {
          adj[i * words + j / 64] |= bit(j);
          adj[j * words + i / 64] |= bit(i);
          edges = true;
        }
      }
    }
    if (!edges) return true;
    // Each descent deletes the pivot. Bound the explicit stack by n+1.
    if (!work.take(n + 1) || !frames.resize(n + 1, err) || !work.take((n + 1) * words) ||
        !stack.resize((n + 1) * words, err))
      return false;
    // A bounded direct-mapped cache. Evictions only cause recomputation.
    // Compare every key word, and never cache the empty graph.
    const uint64_t available = (memory.limit() - memory.current()) / 2 / sizeof(uint64_t);
    const uint64_t budget = (work.limit - work.used) / 8;
    slots = size_t{1} << (n < 18 ? n : 18);
    while (slots &&
           (slots > available / (words + 1) || slots > budget / (words + 1) || slots > none / (words + 1)))
      slots /= 2;
    return work.take(slots * (words + 1)) && memo.resize(slots * (words + 1), err);
  }

  bool pivot(uint64_t* set, size_t& chosen) noexcept {
    size_t largest = 0;
    chosen = none;
    for (size_t w = 0; w < words; ++w) {
      for (auto bits = set[w]; bits; bits &= bits - 1) {
        if (!work.take(words)) return false;
        const size_t i = 64 * w + unsigned(__builtin_ctzll(bits));
        size_t degree = 0;
        for (size_t j = 0; j < words; ++j)
          degree += unsigned(__builtin_popcountll(adj[i * words + j] & set[j]));
        if (!degree) set[w] ^= bit(i);
        if (degree > largest) {
          largest = degree;
          chosen = i;
        }
      }
    }
    return true;
  }

  bool cached(const uint64_t* set, size_t& slot, uint64_t& value) const noexcept {
    if (!slots) return false;
    auto hash = ogi::fnv1a_init();
    for (size_t j = 0; j < words; ++j) hash = ogi::fnv1a_word_fold(hash, set[j]);
    slot = size_t(hash & (slots - 1)) * (words + 1);
    for (size_t j = 0; j < words; ++j)
      if (set[j] != memo[slot + j]) return false;
    value = memo[slot + words];
    return true;
  }

  // Solve the induced minimum weighted vertex cover with one optional
  // omission already paid. In each branch, the payment and its remaining
  // subproblem are disjoint, bounding every sum by the original site count.
  bool solve(size_t omit, uint64_t& value) noexcept {
    value = 0;
    if (frames.empty()) return true;
    if (!work.take(words)) return false;
    for (size_t w = 0; w < words; ++w) stack[w] = active[w];
    if (omit != none) stack[omit / 64] &= ~bit(omit);
    size_t depth = 0;
    bool returning = false;
    for (;;) {
      if (!work.take(words)) return false;
      auto* set = stack.data() + depth * words;
      auto& f = frames[depth];
      if (!returning) {
        if (!pivot(set, f.pivot)) return false;
        if (f.pivot == none)
          value = 0;
        else if (!cached(set, f.slot, value)) {
          f.pay = 0;
          f.second = false;
          // Excluding the pivot requires every one of its neighbors.
          for (size_t w = 0; w < words; ++w) {
            const auto neighbors = set[w] & adj[f.pivot * words + w];
            for (auto b = neighbors; b; b &= b - 1) {
              if (!work.take()) return false;
              f.pay += binary[64 * w + unsigned(__builtin_ctzll(b))]->weight;
            }
            set[words + w] = set[w] & ~neighbors;
          }
          set[words + f.pivot / 64] &= ~bit(f.pivot);
          ++depth;
          continue;
        }
      } else {
        const auto weight = binary[f.pivot]->weight;
        if (!f.second) {
          value += f.pay;
          // A paid pivot may be replaced by all its neighbors whenever
          // they cost no more. Otherwise check the pivot branch too.
          if (f.pay > weight) {
            f.first = value;
            f.second = true;
            for (size_t w = 0; w < words; ++w) set[words + w] = set[w];
            set[words + f.pivot / 64] &= ~bit(f.pivot);
            ++depth;
            returning = false;
            continue;
          }
        } else {
          value += weight;
          if (f.first < value) value = f.first;
        }
        if (slots) {
          for (size_t w = 0; w < words; ++w) memo[f.slot + w] = set[w];
          memo[f.slot + words] = value;
        }
      }
      if (!depth) return true;
      --depth;
      returning = true;
    }
  }
};

}  // namespace

bool force(topology_bound_input input, uint64_t upper, memory_budget& memory, topology_bound_meter& work,
           buffer<forced_clade>& out, error& err) noexcept {
  if (!work.take(0)) return false;
  if (!input.leaves || (input.sites && !input.columns))
    return fail(err, errc::invalid_graph, input.leaves, "invalid topology family basis");
  if (input.leaves > 63)
    return fail(err, errc::unsupported, input.leaves, "topology family masks support at most 63 leaves");
  const auto full = (uint64_t{1} << input.leaves) - 1;
  uint64_t constant{};
  buffer<pattern> patterns{memory, true};
  buffer<region> tree{memory, true};
  buffer<forced_clade> required{memory};
  cover graph{memory, work};
  if (!collect(input, full, patterns, constant, work, err) || !graph.build(patterns, memory, err))
    return false;
  for (uint64_t round = 1;; ++round) {
    if (!hierarchy(unsigned(input.leaves), full, required, tree, work, err)) return false;
    uint64_t base = constant;
    size_t index = 0;
    for (auto& p : patterns) {
      uint64_t fee{}, amount{};
      if (!floor(p, tree, work, fee)) return false;
      if (!checked_mul(p.weight, fee, amount) || !checked_add(base, amount, base))
        return fail(err, errc::overflow, p.site, "family palette floor overflows");
      if (p.states != 2) continue;
      if (fee == 1 && !p.required)
        graph.active[index / 64] |= cover::bit(index);
      else
        graph.active[index / 64] &= ~cover::bit(index);
      ++index;
    }
    uint64_t residual{}, bound{};
    if (!graph.solve(none, residual)) return false;
    if (!checked_add(base, residual, bound))
      return fail(err, errc::overflow, round, "family inclusion bound overflows");
    if (bound > upper)
      return fail(err, errc::invalid_graph, round, "family floor exceeds the supplied witness");
    const auto previous = required.size();
    // All tests in this round use the same old hierarchy and active mask.
    // Deleting one vertex cannot increase the residual cover, so a weight
    // within the existing slack cannot prove a strict exclusion.
    for (size_t i = 0; i < graph.binary.size(); ++i) {
      if (!work.take()) return false;
      auto& p = *graph.binary[i];
      if (!(graph.active[i / 64] & cover::bit(i)) || p.weight <= upper - bound) continue;
      uint64_t omission{};
      if (!graph.solve(i, residual)) return false;
      if (!checked_add(base, p.weight, omission) || !checked_add(omission, residual, omission))
        return fail(err, errc::overflow, p.site, "family omission bound overflows");
      if (omission > upper) {
        const forced_clade clade{p.tips[1], p.site, p.weight, omission, round};
        if (!append(required, clade, work, err)) return false;
        p.required = true;
      }
    }
    if (required.size() == previous) break;
  }
  out = static_cast<buffer<forced_clade>&&>(required);
  return true;
}

}  // namespace matsen::family
