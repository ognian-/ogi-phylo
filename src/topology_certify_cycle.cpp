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

struct core_vertex {
  size_t degree{}, adjacent{}, parent{}, size{1}, seen{};
};

// The union-find counts cycles on DISTINCT genotype pairs. Retaining a
// vertex of degree >= 2 after leaf peeling is a conservative test of cycle
// membership. It can also retain bridges between cycles, which is safe
// because all such center labels are withheld from the second arm.
bool core_rank(const topology_counted_block& center, const topology_counted_block& arm,
               buffer<uint8_t>& reserved, bool first, uint64_t& rank, memory_budget& memory,
               topology_bound_meter& work, error& err,
               buffer<uint8_t>* opposite = nullptr) noexcept {
  const size_t n = center.names_to_row.size(), m = center.rows.size();
  if (!n || n != arm.names_to_row.size() || !m || !arm.rows.size() || reserved.size() != m)
    return fail(err, errc::malformed, n, "invalid projection arm");
  if (arm.rows.size() > SIZE_MAX - m)
    return fail(err, errc::overflow, n, "center graph overflows");
  const auto count = m + arm.rows.size();
  buffer<core_vertex> vertices{memory, true};
  buffer<size_t> heads{memory, true}, next{memory, true}, queue{memory, true};
  if (!work.take(count) || !vertices.resize(count, err) ||
      !work.take(m) || !heads.resize(m, err) ||
      !work.take(n) || !next.resize(n, err)) return false;
  for (size_t t = 0; t < n; ++t) {
    if (!work.take()) return false;
    auto& head = heads[center.names_to_row[t]];
    next[t] = head;
    head = t + 1;
  }
  rank = 0;
  for (size_t i = 0; i < m; ++i) {
    if (!work.take()) return false;
    if (!first && reserved[i]) continue;
    size_t root = i;
    for (auto k = heads[i]; k; k = next[k - 1]) {
      if (!work.take()) return false;
      auto j = m + size_t(arm.names_to_row[k - 1]);
      if (vertices[j].seen == i + 1) continue;
      vertices[j].seen = i + 1;
      ++vertices[i].degree;
      ++vertices[j].degree;
      vertices[i].adjacent ^= j;
      vertices[j].adjacent ^= i;
      while (vertices[j].parent) {
        if (!work.take()) return false;
        j = vertices[j].parent - 1;
      }
      if (root == j) {
        ++rank;
        continue;
      }
      if (vertices[root].size < vertices[j].size) {
        const auto old = root;
        root = j;
        j = old;
      }
      vertices[j].parent = root + 1;
      vertices[root].size += vertices[j].size;
    }
  }
  if (!first || !rank) return true;
  if (!work.take(count) || !queue.resize(count, err)) return false;
  size_t end{};
  for (size_t i = 0; i < count; ++i) {
    if (!work.take()) return false;
    if (vertices[i].degree == 1) queue[end++] = i;
  }
  for (size_t q = 0; q < end; ++q) {
    if (!work.take()) return false;
    const auto i = queue[q];
    if (!vertices[i].degree) continue;
    // Degrees only decrease, so each vertex enters the queue once. The
    // XOR of its remaining neighbors is the sole neighbor at degree one.
    auto j = vertices[i].adjacent;
    vertices[i].degree = 0;
    vertices[j].adjacent ^= i;
    if (--vertices[j].degree == 1) queue[end++] = j;
  }
  for (size_t i = 0; i < m; ++i) {
    if (!work.take()) return false;
    reserved[i] = vertices[i].degree != 0;
  }
  if (opposite) {
    if (!work.take(arm.rows.size())) return false;
    for (size_t i = 0; i < arm.rows.size(); ++i)
      (*opposite)[i] = vertices[m + i].degree != 0;
  }
  return true;
}

struct equality {
  size_t epoch{}, parent{}, size{};
};

// In a tight pair every distinct observed edge must lift to one edge
// between connected regions. Within a fixed center label, equal labels
// on either arm therefore force the same copy of the center. Compute
// those equality classes simultaneously, using one epoch per center.
bool check_fibers(const topology_counted_block& center, const topology_counted_block& b,
                  const topology_counted_block& c, uint64_t rank_sum, memory_budget& memory,
                  topology_bound_meter& work, error& err) noexcept {
  const size_t n = center.names_to_row.size(), m = center.rows.size();
  const auto left = b.rows.size(), right = c.rows.size();
  if (right > SIZE_MAX - left)
    return fail(err, errc::overflow, right, "fiber graph overflows");
  buffer<uint8_t> in_b{memory, true}, in_c{memory, true}, b_core{memory, true}, c_core{memory, true};
  if (!work.take(m) || !in_b.resize(m, err) || !work.take(m) || !in_c.resize(m, err) ||
      !work.take(left) || !b_core.resize(left, err) || !work.take(right) || !c_core.resize(right, err))
    return false;
  uint64_t p{}, q{};
  if (!core_rank(center, b, in_b, true, p, memory, work, err, &b_core) ||
      !core_rank(center, c, in_c, true, q, memory, work, err, &c_core))
    return false;
  if (!p || !q || (p != 1 && q != 1) || p >= rank_sum || q != rank_sum - p)
    return fail(err, errc::malformed, rank_sum, "invalid fiber cycle ranks");

  buffer<size_t> heads{memory, true}, next{memory, true};
  buffer<equality> classes{memory, true};
  if (!work.take(m) || !heads.resize(m, err) || !work.take(n) || !next.resize(n, err) ||
      !work.take(left + right) || !classes.resize(left + right, err)) return false;
  for (size_t t = 0; t < n; ++t) {
    if (!work.take()) return false;
    auto& head = heads[center.names_to_row[t]];
    next[t] = head;
    head = t + 1;
  }
  for (size_t x = 0; x < m; ++x) {
    if (!work.take()) return false;
    if (!in_b[x] || !in_c[x]) continue;
    auto find_root = [&](size_t& u) noexcept {
      if (classes[u].epoch != x + 1) classes[u] = {x + 1, u, 1};
      while (classes[u].parent != u) {
        if (!work.take()) return false;
        u = classes[u].parent;
      }
      return true;
    };
    for (auto k = heads[x]; k; k = next[k - 1]) {
      if (!work.take(4)) return false;
      auto i = size_t(b.names_to_row[k - 1]);
      auto j = left + size_t(c.names_to_row[k - 1]);
      if (!find_root(i) || !find_root(j)) return false;
      if (i == j) continue;
      if (classes[i].size < classes[j].size) {
        const auto old = i;
        i = j;
        j = old;
      }
      classes[j].parent = i;
      classes[i].size += classes[j].size;
    }
    // A copy split can resolve a cycle only if it can separate two
    // incident edges in the core. One component on either side suffices
    // to rule out x. A surviving possibility means no proof by this test.
    size_t anchor_b = SIZE_MAX, anchor_c = SIZE_MAX;
    bool split_b{}, split_c{};
    for (auto k = heads[x]; k; k = next[k - 1]) {
      if (!work.take(4)) return false;
      const auto i = size_t(b.names_to_row[k - 1]);
      const auto j = size_t(c.names_to_row[k - 1]);
      auto root = i;
      if (!find_root(root)) return false;
      if (b_core[i]) {
        if (anchor_b != SIZE_MAX && anchor_b != root) split_b = true;
        anchor_b = root;
      }
      if (c_core[j]) {
        if (anchor_c != SIZE_MAX && anchor_c != root) split_c = true;
        anchor_c = root;
      }
    }
    if (split_b && split_c)
      return fail(err, errc::malformed, rank_sum, "possible coherent center split");
  }
  return true;
}

bool append_three_sites(const side* const* parts, topology_bound_meter& work,
                        buffer<hybrid_coefficient>& out, error& err, bool weighted = false) noexcept {
  // Preserve the sum of all three capacity vectors, including repeated
  // sites. Each premise is already sorted and internally duplicate-free.
  size_t at[3]{};
  while (at[0] < parts[0]->count || at[1] < parts[1]->count || at[2] < parts[2]->count) {
    if (!work.take(6) || (out.size() == out.capacity() && !work.take(out.size()))) return false;
    uint64_t site = UINT64_MAX;
    for (unsigned j = 0; j < 3; ++j)
      if (at[j] < parts[j]->count && parts[j]->sites[at[j]] < site) site = parts[j]->sites[at[j]];
    int64_t factor{};
    for (unsigned j = 0; j < 3; ++j)
      if (at[j] < parts[j]->count && parts[j]->sites[at[j]] == site) {
        ++at[j];
        factor += weighted ? (j ? 2 : 3) : 1;
      }
    if (!out.push({size_t(site - 1), factor}, err)) return false;
  }
  return true;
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

  return append_three_sites(parts, work, out, err);
}

bool append_hybrid_center(topology_bound_input input, const topology_weighted_bank& bank,
                          hybrid_label ab, hybrid_label ac, uint64_t bonus, memory_budget& memory,
                          topology_bound_meter& work, buffer<hybrid_coefficient>& out,
                          uint64_t& rhs, error& err) noexcept {
  if (bonus < 2 || ab.block != ac.block || ab.tip >= ac.tip ||
      ab.block == ab.tip || ac.block == ac.tip)
    return fail(err, errc::malformed, bonus, "invalid projection center list");
  side a{memory}, b{memory}, c{memory};
  rhs = bonus;
  if (!a.project(input, bank, ab.block, memory, work, rhs, err) ||
      !b.project(input, bank, ab.tip, memory, work, rhs, err) ||
      !c.project(input, bank, ac.tip, memory, work, rhs, err)) return false;
  const side* parts[]{&a, &b, &c};
  buffer<uint8_t> reserved{memory, true};
  const auto count = a.projected.rows.size();
  if (!work.take(count) || !reserved.resize(count, err)) return false;

  // Each cycle rank forces repeated labels among the vertices used by
  // its cycles. Removing the first arm's entire center core from the
  // second arm makes these repetition charges disjoint. Try both orders.
  for (size_t j = 1; j <= 2; ++j) {
    uint64_t first{}, second{};
    if (!core_rank(a.projected, parts[j]->projected, reserved, true, first, memory, work, err))
      return false;
    if (!first) break;
    if (!core_rank(a.projected, parts[3-j]->projected, reserved, false, second, memory, work, err))
      return false;
    if (second && (first >= bonus || second >= bonus - first))
      return append_three_sites(parts, work, out, err);
  }
  return fail(err, errc::malformed, bonus, "insufficient disjoint cycle debit");
}

bool append_hybrid_fiber(topology_bound_input input, const topology_weighted_bank& bank,
                         hybrid_label ab, hybrid_label ac, uint64_t rank_sum, memory_budget& memory,
                         topology_bound_meter& work, buffer<hybrid_coefficient>& out,
                         uint64_t& rhs, error& err) noexcept {
  if (rank_sum < 2 || ab.block != ac.block || ab.tip >= ac.tip ||
      ab.block == ab.tip || ac.block == ac.tip)
    return fail(err, errc::malformed, rank_sum, "invalid fiber projection list");
  side a{memory}, b{memory}, c{memory};
  uint64_t center{}, partners{};
  if (!a.project(input, bank, ab.block, memory, work, center, err) ||
      !b.project(input, bank, ab.tip, memory, work, partners, err) ||
      !c.project(input, bank, ac.tip, memory, work, partners, err) ||
      !check_fibers(a.projected, b.projected, c.projected, rank_sum, memory, work, err))
    return false;

  // If both arms have rank one, the only way to spend strictly less
  // than two is (1,0,0). For ranks (1,r), r >= 2, the only way to
  // spend less than 2(1+r) with weights (3,2,2) is (1,0,r-1).
  // Both would require a single coherent center split, ruled out above.
  const bool weighted = rank_sum > 2;
  uint64_t lhs{}, other{}, price{};
  if (!checked_mul(center, weighted ? 3 : 1, lhs) ||
      !checked_add(partners, rank_sum, other) ||
      !checked_mul(other, weighted ? 2 : 1, price) || !checked_add(lhs, price, rhs))
    return fail(err, errc::overflow, rank_sum, "fiber debit overflows");
  const side* parts[]{&a, &b, &c};
  return append_three_sites(parts, work, out, err, weighted);
}

} // namespace matsen
