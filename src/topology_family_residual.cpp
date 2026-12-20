#include "topology_family_residual.hpp"

namespace matsen::family {
namespace {

using bits = __uint128_t;
size_t first(bits x) noexcept { return size_t(__builtin_ctzg(x)); }
unsigned pop(bits x) noexcept {
  return unsigned(__builtin_popcountll(uint64_t(x)) + __builtin_popcountll(uint64_t(x >> 64)));
}

struct event {
  const uint64_t* mask{};
  size_t units{};
  bits adjacent{};
  natural weight{};
};

// Keep both signs until evaluating against the double factorials.
struct term {
  natural plus{}, minus{};
};
using polynomial = buffer<term>;

struct solver {
  const symbolic_result& tree;
  symbolic_masks forbidden;
  family_math& math;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  buffer<natural> trees{memory, true};
  event events[128]{};
  size_t length{};

  bool add_product(natural& sum, natural a, natural b) noexcept {
    natural z{};
    return !a.count || !b.count || (math.mul(a, b, z) && math.add(sum, z, sum));
  }

  bool multiply(const polynomial& a, const polynomial& b, polynomial& out) noexcept {
    const auto n = a.size() + b.size() - 1;
    if (!work.take(n) || !out.resize(n, err)) return false;
    for (size_t i = 0; i < a.size(); ++i) {
      if (!work.take(b.size())) return false;
      for (size_t j = 0; j < b.size(); ++j) {
        auto& dst = out[i + j];
        if (!add_product(dst.plus, a[i].plus, b[j].plus) ||
            !add_product(dst.plus, a[i].minus, b[j].minus) ||
            !add_product(dst.minus, a[i].minus, b[j].plus) ||
            !add_product(dst.minus, a[i].plus, b[j].minus)) return false;
      }
    }
    return true;
  }

  // Weighted independent sets of the intersection graph. Selecting a
  // block of k units contracts k-1 slots. Connected components multiply.
  // Every recursive call drops at least one of at most 128 events.
  bool independent(bits set, polynomial& out) noexcept {
    if (!work.take()) return false;
    if (!set) return out.resize(1, err) && math.one(out[0].plus);
    size_t pivot = first(set);
    unsigned best{};
    bits component{}, frontier = bits{1} << pivot;
    while (frontier) {
      if (!work.take()) return false;
      const auto i = first(frontier);
      component |= bits{1} << i;
      const auto adjacent = set & events[i].adjacent;
      frontier = (frontier | adjacent) & ~component;
      const auto degree = pop(adjacent);
      if (degree > best) {
        best = degree;
        pivot = i;
      }
    }
    polynomial a{memory, true}, b{memory, true};
    if (component != set)
      return independent(component, a) && independent(set ^ component, b) && multiply(a, b, out);

    const auto& chosen = events[pivot];
    if (!independent(set ^ (bits{1} << pivot), out) ||
        !independent(set & ~chosen.adjacent, b)) return false;
    const auto shift = chosen.units - 1;
    const auto n = b.size() + shift;
    if (!work.take(n) || (n > out.size() && !out.resize(n, err))) return false;
    for (size_t j = 0; j < b.size(); ++j) {
      auto& dst = out[j + shift];
      if (!add_product(dst.minus, chosen.weight, b[j].plus) ||
          !add_product(dst.plus, chosen.weight, b[j].minus)) return false;
    }
    return true;
  }

  // Inclusion-exclusion grouped by maximal selected forbidden clades.
  // They must be disjoint. Within a selected block the alternating sum
  // over all smaller clades is exactly its previously computed weight.
  bool evaluate(bits inside, size_t units, natural& count) noexcept {
    if (!inside) {
      count = trees[units];
      return true;
    }
    polynomial sums{memory, true};
    if (!independent(inside, sums) || !work.take(sums.size())) return false;
    if (sums.size() > units)
      return fail(err, errc::invalid_graph, units, "invalid contraction polynomial");
    term total{};
    for (size_t i = 0; i < sums.size(); ++i) {
      if (!add_product(total.plus, sums[i].plus, trees[units - i]) ||
          !add_product(total.minus, sums[i].minus, trees[units - i])) return false;
    }
    return math.sub(total.plus, total.minus, count);
  }

  bool insert(const uint64_t* mask, size_t units) noexcept {
    for (size_t i = 0; i < length; ++i) {
      if (!work.take(tree.words)) return false;
      if (!__builtin_memcmp(events[i].mask, mask, tree.words * sizeof(uint64_t))) return true;
    }
    if (length == 128)
      return fail(err, errc::resource_limit, units, "over 128 forbidden clades in one junction");
    if (!work.take(length)) return false;
    size_t k = length++;
    while (k && events[k - 1].units > units) {
      events[k] = events[k - 1];
      --k;
    }
    events[k] = {mask, units};
    return true;
  }

  bool region(size_t id, natural& count) noexcept {
    length = 0;
    const auto [begin, units] = tree.regions[id];
    const auto* parent = tree.masks.data() + id * tree.words;
    for (size_t i = 0; i < forbidden.count; ++i) {
      const auto* key = forbidden.data + i * tree.words;
      if (!work.take(tree.words)) return false;
      uint64_t outside{}, missing{};
      for (size_t w = 0; w < tree.words; ++w) {
        outside |= key[w] & ~parent[w];
        missing |= parent[w] & ~key[w];
      }
      if (outside) continue;
      if (!missing) {
        count = {};
        return true;
      }
      // Only a union of several whole children is a new clade here.
      // Events nested in one child are handled there. Crossing bans
      // cannot occur in this hierarchy and impose no restriction.
      size_t included{};
      bool crosses{};
      for (size_t j = 0; j < units && !crosses; ++j) {
        if (!work.take()) return false;
        const auto v = tree.children[begin + j];
        if (v < tree.tips) {
          included += (key[v / 64] >> (v % 64)) & 1;
        } else {
          const auto* child = tree.masks.data() + (v - tree.tips) * tree.words;
          if (!work.take(tree.words)) return false;
          uint64_t both{}, extra{};
          for (size_t w = 0; w < tree.words; ++w) {
            both |= key[w] & child[w];
            extra |= child[w] & ~key[w];
          }
          crosses = both && extra;
          included += both != 0;
        }
      }
      if (!crosses && included >= 2 && !insert(key, included)) return false;
    }

    bits all{};
    for (size_t i = 0; i < length; ++i) {
      auto& e = events[i];
      bits inside{};
      const auto bit = bits{1} << i;
      e.adjacent = bit;
      for (size_t j = 0; j < i; ++j) {
        if (!work.take(tree.words)) return false;
        uint64_t both{}, outside{};
        for (size_t w = 0; w < tree.words; ++w) {
          both |= e.mask[w] & events[j].mask[w];
          outside |= events[j].mask[w] & ~e.mask[w];
        }
        if (!outside) inside |= bits{1} << j;
        if (both) {
          e.adjacent |= bits{1} << j;
          events[j].adjacent |= bit;
        }
      }
      if (!evaluate(inside, e.units, e.weight)) return false;
      all |= bit;
    }
    return evaluate(all, units, count);
  }

  bool run(natural& count) noexcept {
    if (tree.families != 1 || tree.tips < 2 || tree.regions.empty() ||
        tree.words != (tree.tips - 1) / 64 + 1 ||
        (forbidden.count && (!forbidden.data ||
                             forbidden.count > SIZE_MAX / sizeof(uint64_t) / tree.words)))
      return fail(err, errc::invalid_graph, 0, "invalid residual hierarchy");
    for (size_t i = 0; i < forbidden.count; ++i) {
      if (!work.take(tree.words)) return false;
      const auto* key = forbidden.data + i * tree.words;
      size_t size{};
      for (size_t w = 0; w < tree.words; ++w) size += __builtin_popcountll(key[w]);
      if (size < 2 || size >= tree.tips ||
          (tree.tips % 64 && (key[tree.words - 1] >> (tree.tips % 64))))
        return fail(err, errc::invalid_graph, i, "expected proper forbidden clade");
    }
    size_t maximum{};
    if (!work.take(tree.regions.size())) return false;
    for (auto r : tree.regions)
      if (r.count > maximum) maximum = r.count;
    if (!work.take(maximum + 1) || !trees.resize(maximum + 1, err) || !math.one(trees[1]) ||
        !math.one(count)) return false;
    for (size_t i = 2; i <= maximum; ++i) {
      natural factor{};
      if (!math.literal(2 * i - 3, factor) || !math.mul(trees[i - 1], factor, trees[i])) return false;
    }
    for (size_t i = 0; i < tree.regions.size(); ++i) {
      natural here{};
      if (!region(i, here) || !math.mul(count, here, count)) return false;
    }
    return work.take(0);
  }
};

}  // namespace

bool residual_count(const symbolic_result& tree, symbolic_masks forbidden, family_math& math,
                    memory_budget& memory, topology_bound_meter& work, natural& count, error& err) noexcept {
  solver s{tree, forbidden, math, memory, work, err};
  return s.run(count);
}

}  // namespace matsen::family
