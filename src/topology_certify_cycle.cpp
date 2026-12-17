#include "topology_certify_cycle.hpp"
#include "topology_certify_block_count.hpp"

namespace matsen {
namespace {

struct side {
  uint64_t sites[topology_block_sites_max]{};
  size_t count{};
  topology_counted_block projected;
  explicit side(memory_budget& memory) noexcept : projected{memory} {}

  bool project(topology_bound_input input, const topology_weighted_bank& bank, uint64_t index,
               memory_budget& memory, topology_bound_meter& work, uint64_t& rhs, error& err) noexcept {
    if (index >= bank.rows.size())
      return fail(err, errc::malformed, index, "unknown cycle projection");
    const auto& row = bank.rows[index];
    if (row.kind != topology_weight_kind::projection || !row.count || row.count > topology_block_sites_max ||
        row.first > bank.coordinates.size() || row.count > bank.coordinates.size() - row.first ||
        !row.excess.numerator || row.excess.denominator != 1)
      return fail(err, errc::malformed, index, "cycle requires an integral projection");
    if (!checked_add(rhs, row.excess.numerator, rhs))
      return fail(err, errc::overflow, index, "cycle excess overflows");
    count = row.count;
    for (size_t i = 0; i < count; ++i) {
      if (!work.take()) return false;
      const auto& cell = bank.coordinates[row.first + i];
      if (!cell.site || cell.site > input.sites || (i && sites[i - 1] >= cell.site) ||
          cell.factor.numerator != 1 || cell.factor.denominator != 1)
        return fail(err, errc::malformed, index, "cycle requires ordered unit coordinates");
      sites[i] = cell.site;
    }
    // This projection includes the fixed reference and rejects ambiguous
    // alleles. No conditional or unpriced block may serve as a premise.
    return project_topology_components(input, sites, count, memory, work, projected, err);
  }
};

struct vertex {
  size_t seen{}, parent{}, size{1};
};

// Before equal observed genotypes are identified, the intersection graph
// of the two families of connected regions on the tree is a forest.
// Retaining observed edges and identifying equal labels therefore produces
// at most one independent cycle per identification. This holds even when
// the two site sets overlap.
bool check_cycles(const topology_counted_block& left, const topology_counted_block& right,
                  uint64_t bonus, memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  const auto n = left.names_to_row.size();
  if (!bonus || bonus >= n || n != right.names_to_row.size())
    return fail(err, errc::malformed, bonus, "invalid cycle debit");
  buffer<size_t> heads{memory, true}, next{memory, true};
  buffer<vertex> forest{memory, true};
  if (!work.take(left.rows.size()) || !heads.resize(left.rows.size(), err) ||
      !work.take(n) || !next.resize(n, err) ||
      !work.take(right.rows.size()) || !forest.resize(right.rows.size(), err))
    return false;
  for (size_t t = 0; t < n; ++t) {
    if (!work.take()) return false;
    auto& head = heads[left.names_to_row[t]];
    next[t] = head;
    head = t + 1;
  }
  // Contract the first edge at each left vertex. Process each of its
  // other *distinct* right neighbors once, even for named duplicates or UA.
  uint64_t cycles{};
  for (size_t i = 0; i < heads.size(); ++i) {
    if (!work.take()) return false;
    size_t root = SIZE_MAX;
    for (auto k = heads[i]; k; k = next[k - 1]) {
      if (!work.take()) return false;
      auto j = size_t(right.names_to_row[k - 1]);
      if (forest[j].seen == i + 1) continue;
      forest[j].seen = i + 1;
      while (forest[j].parent) {
        if (!work.take()) return false;
        j = forest[j].parent - 1;
      }
      if (root == SIZE_MAX) {
        root = j;
      } else if (root == j) {
        ++cycles;
      } else {
        if (forest[root].size < forest[j].size) {
          const auto old = root;
          root = j;
          j = old;
        }
        forest[j].parent = root + 1;
        forest[root].size += forest[j].size;
      }
    }
  }
  return bonus <= cycles || fail(err, errc::malformed, bonus, "cycle debit exceeds bipartite nullity");
}

} // namespace

bool append_hybrid_cycle(topology_bound_input input, const topology_weighted_bank& bank,
                         hybrid_label owners, uint64_t bonus, memory_budget& memory,
                         topology_bound_meter& work, buffer<hybrid_coefficient>& out,
                         uint64_t& rhs, error& err) noexcept {
  if (owners.block >= owners.tip || !bonus)
    return fail(err, errc::malformed, bonus, "invalid cycle projection pair");
  side a{memory}, b{memory};
  rhs = bonus;
  if (!a.project(input, bank, owners.block, memory, work, rhs, err) ||
      !b.project(input, bank, owners.tip, memory, work, rhs, err) ||
      !check_cycles(a.projected, b.projected, bonus, memory, work, err))
    return false;

  // In each projection contract equal-state regions and merge repeated
  // observed words. A spanning tree of the resulting multigraph drops one
  // positive edge per merge. Thus that many units remain above the verified
  // unconditional projected floor. Pay for both projections, including
  // twice the excess at every shared site.
  size_t i{}, j{};
  while (i < a.count || j < b.count) {
    if (!work.take() || (out.size() == out.capacity() && !work.take(out.size()))) return false;
    const bool left = j == b.count || (i < a.count && a.sites[i] <= b.sites[j]);
    const bool right = i == a.count || (j < b.count && b.sites[j] <= a.sites[i]);
    const auto site = left ? a.sites[i] : b.sites[j];
    if (!out.push({size_t(site - 1), left && right ? 2 : 1}, err)) return false;
    i += left;
    j += right;
  }
  return true;
}

} // namespace matsen
