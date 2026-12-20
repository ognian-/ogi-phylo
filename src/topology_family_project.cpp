#include "topology_family_project.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::family {
namespace {

struct candidate {
  release_cost cost{};
  bool locked{}, removed{};
};

struct ranking {
  const buffer<uint64_t>& masks;
  size_t words;
  topology_bound_meter& work;
  bool compare(size_t row, const uint64_t* other, int& cmp) noexcept {
    for (size_t w = words; w-- > 0;) {
      if (!work.take()) return false;
      const auto a = masks[row * words + w], b = other[w];
      cmp = a < b ? -1 : int(a != b);
      if (cmp) break;
    }
    return true;
  }
};

}  // namespace

bool release_clades(const graph& g, const buffer<uint64_t>& nodes, size_t words, buffer<uint64_t>& masks,
                    const buffer<uint64_t>& locks, size_t count, bool random_only, family_math& math,
                    memory_budget& memory, topology_bound_meter& work, release_report& out, error& err) noexcept {
  const size_t n = nodes.size();
  if (!words || masks.size() % words || locks.size() % words || masks.size() / words != n ||
      !count || count > n || locks.size() / words > n - count)
    return fail(err, errc::invalid_graph, count, "insufficient unprotected internal clades for release");
  buffer<uint64_t> order{memory, true};
  buffer<candidate> rows{memory, true};
  buffer<uint8_t> changes{memory, true};
  if (!work.take(n) || !order.resize(n, err) || !work.take(n) || !rows.resize(n, err) ||
      !work.take(g.reference_sequence.size) || !changes.resize(g.reference_sequence.size, err)) return false;
  for (uint64_t i = 0; i < g.mutations.size(); ++i) {
    if (!work.take()) return false;
    const auto site = g.mutations[i].position;
    if (site <= 0 || uint64_t(site) > changes.size())
      return fail(err, errc::invalid_graph, i, "release mutation outside reference");
    if (changes[site - 1] < 2) ++changes[site - 1];
  }
  for (size_t i = 0; i < n; ++i) {
    if (!work.take()) return false;
    order[i] = i;
    const auto& edge = g.edges[g.incoming[g.nodes[nodes[i]].incoming_begin]];
    rows[i].cost.mutations = edge.mutation_count;
    for (size_t j = 0; j < edge.mutation_count; ++j) {
      if (!work.take()) return false;
      const auto site = g.mutations[edge.mutation_begin + j].position;
      rows[i].cost.recurrent += changes[site - 1] > 1;
    }
  }

  // Canonicalize before shuffling so node IDs and sibling order cannot
  // change the proposal. Resolve every protected mask on this exact tree.
  ranking rank{masks, words, work};
  const auto compare = [](void* data, uint64_t a, uint64_t b, int& cmp) noexcept {
    auto& r = *static_cast<ranking*>(data);
    return r.compare(a, r.masks.data() + b * r.words, cmp);
  };
  const auto swap = [](void* data, ogi::u64_sort_swap_kind) noexcept {
    return static_cast<ranking*>(data)->work.take();
  };
  if (!ogi::controlled_fallible_sort_u64(order.data(), n, compare, &rank, {&rank, swap})) return false;
  for (size_t i = 0; i < locks.size(); i += words) {
    size_t lo{}, hi = n;
    const auto* key = locks.data() + i;
    int cmp{};
    while (lo < hi) {
      const auto mid = lo + (hi - lo) / 2;
      if (!rank.compare(order[mid], key, cmp)) return false;
      if (cmp < 0) lo = mid + 1;
      else hi = mid;
    }
    if (lo < n && !rank.compare(order[lo], key, cmp)) return false;
    if (lo == n || cmp)
      return fail(err, errc::invalid_graph, i / words, "protected clade absent from contracted source");
    if (rows[order[lo]].locked)
      return fail(err, errc::invalid_graph, i / words, "repeated protected clade");
    rows[order[lo]].locked = true;
  }

  // Both policies and both lock settings consume the same Fisher-Yates
  // permutation. In the tournament compare the two halves pairwise. Prefer
  // fewer changes, then more recurrent sites. Exact ties keep their draw.
  for (size_t i = n; i > 1; --i) {
    size_t j{};
    if (!math.pick_index(i, j)) return false;
    ogi::swap(order[i - 1], order[j]);
  }
  if (!random_only) {
    const size_t half = n - n / 2;
    for (size_t i = 0; i < n / 2; ++i) {
      if (!work.take()) return false;
      const auto a = rows[order[i]].cost, b = rows[order[i + half]].cost;
      if (b.mutations < a.mutations || (b.mutations == a.mutations && b.recurrent > a.recurrent))
        ogi::swap(order[i], order[i + half]);
    }
  }
  if (!out.masks.reserve(count * words, err) || !out.costs.reserve(count, err)) return false;
  for (const auto i : order) {
    if (!work.take()) return false;
    if (rows[i].locked) continue;
    rows[i].removed = true;
    if (!work.take(words) || !out.costs.push(rows[i].cost, err)) return false;
    for (size_t w = 0; w < words; ++w)
      if (!out.masks.push(masks[i * words + w], err)) return false;
    if (out.costs.size() == count) break;
  }
  size_t kept{};
  for (size_t i = 0; i < n; ++i) {
    if (!work.take()) return false;
    if (rows[i].removed) continue;
    if (!work.take(words)) return false;
    for (size_t w = 0; w < words; ++w) masks[kept++] = masks[i * words + w];
  }
  return masks.resize(kept, err);
}

}  // namespace matsen::family
