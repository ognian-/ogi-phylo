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

bool append_hybrid_triple(topology_bound_input input, const topology_weighted_bank& bank,
                          hybrid_label ab, hybrid_label ac, uint64_t bonus, memory_budget& memory,
                          topology_bound_meter& work, buffer<hybrid_coefficient>& out,
                          uint64_t& rhs, error& err) noexcept {
  if (!bonus || ab.block != ac.block || ab.block >= ab.tip || ab.tip >= ac.tip)
    return fail(err, errc::malformed, bonus, "invalid triple projection list");
  side a{memory}, b{memory}, c{memory};
  rhs = bonus;
  if (!a.project(input, bank, ab.block, memory, work, rhs, err) ||
      !b.project(input, bank, ab.tip, memory, work, rhs, err) ||
      !c.project(input, bank, ac.tip, memory, work, rhs, err)) return false;
  const side* parts[]{&a, &b, &c};
  const auto n = a.projected.names_to_row.size();
  size_t width{};
  for (const auto* p : parts) {
    const auto& obs = p->projected;
    if (obs.names_to_row.size() != n || bonus >= n || obs.rows.empty())
      return fail(err, errc::malformed, bonus, "invalid triple observations");
    if (obs.rows.size() > SIZE_MAX - width)
      return fail(err, errc::overflow, width, "triple incidence width overflows");
    width += obs.rows.size();
  }

  // Before identifying equal genotypes, each occupied tuple of connected
  // regions adds a fresh column in root-to-leaf order. At its highest
  // vertex some region begins and can occur only below this vertex.
  // Choose one tuple per observed label triple. The resulting rows remain
  // independent. Each identification of region columns drops rank by
  // at most one. Each such merge saves a positive edge in its projection
  // above the checked floor, exactly as for two supports.
  const auto words = (width - 1) / 64 + 1;
  uint64_t cells{};
  if (!checked_mul(n, words, cells) || cells > SIZE_MAX)
    return fail(err, errc::overflow, n, "triple incidence matrix overflows");
  buffer<uint64_t> matrix{memory, true}, order{memory, true};
  if (!work.take(cells) || !matrix.resize(size_t(cells), err) ||
      !work.take(n) || !order.resize(n, err)) return false;
  for (size_t t = 0; t < n; ++t) {
    if (!work.take(4)) return false;
    order[t] = t;
    size_t base{};
    for (const auto* p : parts) {
      const auto& obs = p->projected;
      const auto bit = base + size_t(obs.names_to_row[t]);
      matrix[t * words + bit / 64] |= uint64_t{1} << (bit % 64);
      base += obs.rows.size();
    }
  }
  if (!check_hybrid_nullity(matrix, order, width, bonus, memory, work, err)) return false;

  // Preserve the sum of all three capacity vectors, including repeated
  // sites. Each premise is already sorted and internally duplicate-free.
  size_t at[3]{};
  while (at[0] < a.count || at[1] < b.count || at[2] < c.count) {
    if (!work.take(6) || (out.size() == out.capacity() && !work.take(out.size()))) return false;
    uint64_t site = UINT64_MAX;
    for (unsigned j = 0; j < 3; ++j)
      if (at[j] < parts[j]->count && parts[j]->sites[at[j]] < site) site = parts[j]->sites[at[j]];
    int64_t factor{};
    for (unsigned j = 0; j < 3; ++j)
      if (at[j] < parts[j]->count && parts[j]->sites[at[j]] == site) {
        ++at[j];
        ++factor;
      }
    if (!out.push({size_t(site - 1), factor}, err)) return false;
  }
  return true;
}

} // namespace matsen
