#include "topology_family.hpp"

namespace matsen::family {
namespace {
// Preorder makes every subtree contiguous. A fork has rank 255, every
// other token is a leaf. Inserting a new fork before a token and a tip
// after its subtree enumerates each possible edge, including the UA stem.
constexpr uint8_t fork_token = 255;
constexpr size_t max_tips = 63;
struct tree {
  uint8_t token[2 * max_tips - 1]{};
  size_t size{};
  void extend(const tree& prior, size_t position, uint8_t tip) noexcept {
    size_t i = 0;
    for (; i < position; ++i) token[i] = prior.token[i];
    token[position] = fork_token;
    size_t todo = 1;
    while (todo) {
      auto t = prior.token[i];
      token[i + 1] = t;
      todo = t == fork_token ? todo + 1 : todo - 1;
      ++i;
    }
    token[i + 1] = tip;
    for (; i < prior.size; ++i) token[i + 2] = prior.token[i];
    size = prior.size + 2;
  }
};

bool price(const tree& t, topology_bound_input input, const buffer<size_t>& variable, uint64_t base,
           topology_bound_meter& work, uint64_t& total) noexcept {
  total = base;
  for (auto j : variable) {
    const auto& col = input.columns[j];
    if (!work.take(t.size + input.leaves + col.size)) return false;
    uint8_t row[max_tips], stack[max_tips];
    for (size_t i = 0; i < input.leaves; ++i) row[i] = col.reference_mask;
    for (size_t i = 0; i < col.size; ++i) row[col.deviations[i].leaf] = col.deviations[i].mask;
    size_t h = 0;
    for (size_t i = t.size; i; --i) {
      auto v = t.token[i - 1];
      if (v == fork_token) {
        const auto a = stack[--h];
        auto& b = stack[h - 1];
        total += (a & b) == 0;
        b = (a & b) ? (a & b) : (a | b);
      } else {
        stack[h++] = row[v];
      }
    }
    total += (stack[0] & col.reference_mask) == 0;
  }
  return true;
}
}  // namespace

bool insertion_upper(topology_bound_input input, memory_budget& memory, topology_bound_meter& work,
                     uint64_t& upper, error& err) noexcept {
  if (input.leaves < 2 || input.leaves > max_tips)
    return fail(err, errc::unsupported, input.leaves, "optimal-topologies needs 2 to 63 named tips");
  if ((input.sites && !input.columns) || input.sites > UINT64_MAX / max_tips)
    return fail(err, errc::invalid_graph, input.sites, "invalid family insertion basis");
  const auto concrete = [](unsigned mask) noexcept { return mask && mask <= 8 && !(mask & (mask - 1)); };
  buffer<size_t> variable{memory, true};
  uint64_t base = 0;
  for (size_t j = 0; j < input.sites; ++j) {
    const auto& col = input.columns[j];
    if (!concrete(col.reference_mask) || col.size > input.leaves || (col.size && !col.deviations))
      return fail(err, errc::invalid_graph, j + 1, "invalid family insertion column");
    if (!work.take(col.size + 1)) return false;
    // With at most one repeated state (including the fixed UA) a site has
    // the same price on every partial tree at a given insertion depth. Use
    // its full-data charge throughout so the final score is exact.
    unsigned seen = col.reference_mask, repeated = col.size < input.leaves ? seen : 0;
    for (size_t i = 0; i < col.size; ++i) {
      const auto [tip, x] = col.deviations[i];
      if (tip >= input.leaves || (i && tip <= col.deviations[i - 1].leaf) || !concrete(x) ||
          x == col.reference_mask)
        return fail(err, errc::invalid_graph, j + 1, "invalid family insertion observation");
      repeated |= seen & x;
      seen |= x;
    }
    if (__builtin_popcount(repeated) < 2)
      base += __builtin_popcount(seen) - 1;
    else if (!variable.push(j, err))
      return false;
  }
  tree current{};
  current.size = 1;
  for (uint8_t tip = 1; tip < input.leaves; ++tip) {
    tree best{};
    upper = UINT64_MAX;
    for (size_t i = 0; i < current.size; ++i) {
      if (!work.take(current.size)) return false;
      tree candidate{};
      candidate.extend(current, i, tip);
      uint64_t score{};
      if (!price(candidate, input, variable, base, work, score)) return false;
      if (score < upper) {
        upper = score;
        best = candidate;
      }
    }
    current = best;
  }
  return true;
}
}  // namespace matsen::family
