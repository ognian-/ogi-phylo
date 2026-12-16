#include "topology_certify_shape_prices.hpp"

namespace matsen {
namespace {

constexpr unsigned max_tips = 7;
constexpr size_t trees[]{0, 1, 1, 3, 15, 105, 945, 10395};

// Each proper subset has a contiguous range for all its rooted trees.
// In increasing mask order every child range is available before use.
struct layout {
  struct range {
    size_t first{}, count{};
  };
  range subsets[1u << max_tips]{};

  constexpr layout() noexcept {
    size_t first{};
    for (unsigned m = 1; m < (1u << max_tips); ++m) {
      const auto count = trees[__builtin_popcount(m)];
      subsets[m] = {first, count};
      first += count;
    }
  }
};
constexpr layout order{};
static_assert(order.subsets[127].first == 9478);

// Sixteen independent four-bit lanes. Each site pays at most seven
// changes, including the reference join, so cost arithmetic cannot carry
// into the next lane. Empty lanes outside the requested width are ignored.
struct partial {
  uint64_t states{}, cost{};
};

partial join(partial a, partial b) noexcept {
  const auto both = a.states & b.states;
  const auto empty = 0x1111111111111111ULL & ~(both | (both >> 1) | (both >> 2) | (both >> 3));
  return {both | ((a.states | b.states) & (15 * empty)), a.cost + b.cost + empty};
}

bool concrete(uint8_t mask) noexcept {
  return mask && mask < 16 && !(mask & (mask - 1));
}

struct projection {
  const uint64_t* tips;
  size_t n;
  partial* nodes;
  topology_bound_meter& work;
  error& err;
  partial reference{};
  uint64_t floor{};

  bool prepare(const topology_bound_column& column, uint64_t leaves, uint64_t site, unsigned shift) noexcept {
    if (!concrete(column.reference_mask) || column.size > leaves || (column.size && !column.deviations))
      return fail(err, errc::invalid_graph, site, "invalid projected column");
    if (!work.take(n + 1)) return false;
    reference.states |= uint64_t{column.reference_mask} << shift;
    unsigned seen = column.reference_mask;
    // Both lists are sorted. Search only the remaining suffix in long
    // columns, without another scan over the full unprojected population.
    size_t pos{};
    for (size_t t = 0; t < n; ++t) {
      size_t end = column.size;
      while (pos < end) {
        if (!work.take()) return false;
        const auto mid = pos + (end - pos) / 2;
        if (column.deviations[mid].leaf < tips[t])
          pos = mid + 1;
        else
          end = mid;
      }
      auto mask = column.reference_mask;
      if (pos < column.size && column.deviations[pos].leaf == tips[t]) {
        mask = column.deviations[pos++].mask;
        if (!concrete(mask) || mask == column.reference_mask)
          return fail(err, errc::invalid_graph, site, "invalid projected deviation");
      }
      seen |= mask;
      nodes[order.subsets[1u << t].first].states |= uint64_t{mask} << shift;
    }
    // Full-tree excess dominates projected excess. In the graph of
    // state transitions of a full labeling, contract a forest rooted
    // in the retained states. This removes at least one transition per
    // omitted observed state while fixing every retained tip and UA.
    // Restricting that labeling to the selected tree can only save more.
    floor |= uint64_t(__builtin_popcount(seen) - 1) << shift;
    return true;
  }

  bool evaluate(unsigned all, size_t width, uint8_t* prices) noexcept {
    const auto stride = order.subsets[all].count;
    for (unsigned m = 1; m <= all; ++m) {
      // The left child always contains the lowest rank. Every unordered
      // root split then occurs once, by increasing nonempty right subset.
      const auto rest = m & (m - 1);
      if (!rest) continue;
      const auto dst = order.subsets[m];
      size_t index{};
      for (unsigned r = 0; r != rest;) {
        r = (r - rest) & rest;
        const auto left = order.subsets[m ^ r], right = order.subsets[r];
        const auto size = left.count * right.count;
        if (size > dst.count - index)
          return fail(err, errc::invalid_graph, m, "projected tree range overflow");
        if (!work.take(1 + size * (m == all ? width + 2 : 1))) return false;
        for (size_t a = 0; a < left.count; ++a) {
          for (size_t b = 0; b < right.count; ++b, ++index) {
            const auto v = join(nodes[left.first + a], nodes[right.first + b]);
            if (m != all) {
              nodes[dst.first + index] = v;
              continue;
            }
            const auto excess = join(v, reference).cost - floor;
            for (size_t i = 0; i < width; ++i)
              prices[i * stride + index] = uint8_t((excess >> (4 * i)) & 15);
          }
        }
      }
      if (index != dst.count) return fail(err, errc::invalid_graph, m, "incomplete projected tree range");
    }
    return true;
  }
};

} // namespace

size_t shape_count(size_t n) noexcept {
  return n >= 4 && n <= max_tips ? trees[n] : 0;
}

bool shape_site_prices(topology_bound_input input, const uint64_t* tips, size_t n,
                       const uint64_t* sites, size_t count, memory_budget& memory, topology_bound_meter& work,
                       buffer<uint8_t>& prices, error& err) noexcept {
  prices = buffer<uint8_t>{memory, true};
  err = {};
  if (!work.take(0)) return false;
  if (!input.columns || !tips || !sites || !shape_count(n) || !count || count > 64)
    return fail(err, errc::malformed, n, "invalid shape projection extent");
  if (!work.take(n + count)) return false;
  for (size_t i = 0; i < n; ++i)
    if (tips[i] >= input.leaves || (i && tips[i] <= tips[i - 1]))
      return fail(err, errc::malformed, i, "shape ranks must be increasing and in range");
  for (size_t i = 0; i < count; ++i)
    if (!sites[i] || sites[i] > input.sites || (i && sites[i] <= sites[i - 1]))
      return fail(err, errc::malformed, i, "shape sites must be increasing and in range");

  const auto all = (1u << n) - 1;
  const auto root = order.subsets[all];
  buffer<partial> nodes{memory, true};
  buffer<uint8_t> result{memory, true};
  if (!work.take(root.first + root.count * count) || !nodes.resize(root.first, err) ||
      !result.resize(root.count * count, err))
    return false;
  for (size_t start = 0; start < count; start += 16) {
    projection batch{tips, n, nodes.data(), work, err};
    const auto width = count - start < 16 ? count - start : 16;
    if (!work.take(n)) return false;
    for (size_t t = 0; t < n; ++t) nodes[order.subsets[1u << t].first] = {};
    for (size_t i = 0; i < width; ++i) {
      const auto s = sites[start + i];
      if (!batch.prepare(input.columns[s - 1], input.leaves, s, unsigned(i * 4))) return false;
    }
    if (!batch.evaluate(all, width, result.data() + start * root.count)) return false;
  }
  if (!work.take(0)) return false;
  prices = static_cast<buffer<uint8_t>&&>(result);
  return true;
}

} // namespace matsen
