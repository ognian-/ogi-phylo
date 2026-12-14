#include "topology_certify_shells.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::topology_certify_detail {
namespace {

bool concrete(uint8_t mask) noexcept {
  return mask && mask <= 8 && !(mask & (mask - 1));
}

// An excess of at least one is forced iff the two state partitions
// contain a cycle. Parallel copies of an observed state pair are one edge.
bool require_cycle(const topology_bound_column& left, const topology_bound_column& right,
                   size_t site, topology_bound_meter& work, error& err) noexcept {
  unsigned parent[]{0, 1, 2, 3, 4, 5, 6, 7};
  bool present[4][4]{};
  const auto closes = [&](uint8_t a, uint8_t b) noexcept {
    auto u = unsigned(__builtin_ctz(a)), v = unsigned(__builtin_ctz(b));
    if (present[u][v]) return false;
    present[u][v] = true;
    v += 4;
    while (parent[u] != u) u = parent[u];
    while (parent[v] != v) v = parent[v];
    parent[u] = v;
    return u == v;
  };
  closes(left.reference_mask, right.reference_mask); // fixed UA
  size_t i = 0, j = 0;
  while (i < left.size || j < right.size) {
    if (!work.take()) return false;
    const auto a = i < left.size ? left.deviations[i].leaf : UINT64_MAX;
    const auto b = j < right.size ? right.deviations[j].leaf : UINT64_MAX;
    const auto x = a <= b ? left.deviations[i++].mask : left.reference_mask;
    const auto y = b <= a ? right.deviations[j++].mask : right.reference_mask;
    if (closes(x, y)) return true;
  }
  return fail(err, errc::invalid_graph, site, "complementary shell pair lacks a cycle");
}

bool verify_groups(topology_bound_input input, const topology_shell_group* groups, size_t count,
                   uint8_t* excluded, topology_shell_report& report,
                   topology_bound_meter& work, error& err) noexcept {
  for (size_t i = 0; i < count; ++i) {
    if (!work.take(3)) return false;
    const auto [a, b, c] = groups[i];
    if (!a || a >= b || b > input.sites || (c && (b >= c || c > input.sites)) ||
        excluded[a - 1] != 1 || excluded[b - 1] != 1 || (c && excluded[c - 1] != 1))
      return fail(err, errc::invalid_graph, i, "invalid, overlapping or non-complementary shell group");
    const auto cycle = [&](uint64_t x, uint64_t y) noexcept {
      return require_cycle(input.columns[x - 1], input.columns[y - 1], x, work, err);
    };
    if (!cycle(a, b)) return false;
    excluded[a - 1] = excluded[b - 1] = 2;
    if (c) {
      // Each of the three integer pair sums is >= 1. Adding and
      // rounding within this disjoint triangle buys two changes.
      if (!cycle(a, c) || !cycle(b, c)) return false;
      excluded[c - 1] = 2;
      ++report.triangles;
    } else {
      ++report.pairs;
    }
  }
  // At most three states beyond the reference and one group debit per
  // original. The packed coordinate limit leaves room for both.
  report.complement_lower = report.singleton_floor + report.pairs + 2 * report.triangles;
  return true;
}

bool charge_swap(void* raw, ogi::u64_sort_swap_kind) noexcept {
  return static_cast<topology_bound_meter*>(raw)->take();
}

struct span {
  size_t begin{}, count{};
};

struct projection {
  buffer<span> rows, postings;
  buffer<uint64_t> tokens, distinct;
  topology_bound_meter& work;

  projection(memory_budget& memory, topology_bound_meter& meter) noexcept
      : rows{memory, true}, postings{memory, true}, tokens{memory, true},
        distinct{memory, true}, work{meter} {}

  bool compare(size_t a, size_t b, int& cmp) const noexcept {
    if (!work.take()) return false;
    const auto x = rows[a], y = rows[b];
    for (size_t i = 0; i < x.count && i < y.count; ++i) {
      if (!work.take()) return false;
      const auto p = tokens[x.begin + i], q = tokens[y.begin + i];
      if (p != q) {
        cmp = p < q ? -1 : 1;
        return true;
      }
    }
    cmp = x.count == y.count ? 0 : (x.count < y.count ? -1 : 1);
    return true;
  }

  bool read(topology_bound_input input, const uint8_t* excluded,
            topology_shell_report& report, error& err) noexcept {
    // The final rank has an empty sparse row, whether or not a named
    // sample already represents this projection of the reference.
    const size_t names = size_t(input.leaves) + 1;
    if (!work.take(names) || !rows.resize(names, err) ||
        !work.take(input.sites) || !postings.resize(input.sites, err)) return false;
    size_t entries = 0;
    for (size_t site = 0; site < input.sites; ++site) {
      if (!work.take()) return false;
      const auto& column = input.columns[site];
      if (!concrete(column.reference_mask) || (column.size && !column.deviations) ||
          column.size > input.leaves)
        return fail(err, errc::invalid_graph, site + 1, "invalid shell column");
      unsigned alleles = 0;
      for (size_t i = 0; i < column.size; ++i) {
        if (!work.take()) return false;
        const auto [rank, mask] = column.deviations[i];
        if (rank >= input.leaves || (i && rank <= column.deviations[i - 1].leaf) ||
            !concrete(mask) || mask == column.reference_mask)
          return fail(err, errc::invalid_graph, site + 1, "invalid sparse shell observation");
        if (!excluded[site]) ++rows[rank].count;
        alleles |= mask;
      }
      if (excluded[site]) {
        report.singleton_floor += __builtin_popcount(alleles);
      } else {
        postings[site].begin = entries;
        if (column.size > SIZE_MAX - entries)
          return fail(err, errc::overflow, site + 1, "shell projection extent overflow");
        entries += column.size;
      }
    }
    if (!work.take(entries) || !tokens.resize(entries, err)) return false;
    size_t at = 0;
    for (auto& row : rows) {
      if (!work.take()) return false;
      row.begin = at;
      at += row.count;
      row.count = 0;
    }
    for (size_t site = 0; site < input.sites; ++site) {
      if (!work.take()) return false;
      if (excluded[site]) continue;
      const auto& column = input.columns[site];
      for (size_t i = 0; i < column.size; ++i) {
        if (!work.take()) return false;
        const auto [rank, mask] = column.deviations[i];
        auto& row = rows[rank];
        tokens[row.begin + row.count++] = (uint64_t(site) << 4) | mask;
      }
    }
    // Lexicographic original (site, allele) order fixes component ties
    // independently of the order of samples, including duplicates.
    const auto by_row = [](void* raw, uint64_t a, uint64_t b, int& cmp) noexcept {
      if (!static_cast<projection*>(raw)->compare(a, b, cmp)) return false;
      if (!cmp) cmp = a == b ? 0 : (a < b ? -1 : 1);
      return true;
    };
    if (!work.take(names) || !distinct.resize(names, err)) return false;
    for (size_t i = 0; i < names; ++i) distinct[i] = i;
    if (!ogi::controlled_fallible_sort_u64(distinct.data(), names, by_row, this,
                                          {&work, charge_swap})) return false;
    size_t used = 1;
    for (size_t i = 1; i < names; ++i) {
      int cmp{};
      if (!compare(distinct[used - 1], distinct[i], cmp)) return false;
      if (cmp) distinct[used++] = distinct[i];
    }
    report.distinct = used;
    return distinct.resize(used, err);
  }

  // Distances are streamed, with only earlier postings for each retained
  // coordinate. Two deviations at a common site save one unit, or two
  // for equal alleles. Charge all visits, including distant pairs.
  template<class Visit>
  bool pairs(memory_budget& memory, error& err, Visit visit) noexcept {
    const size_t n = distinct.size();
    buffer<uint64_t> previous{memory, true}, distances{memory, true};
    if (!work.take(tokens.size()) || !previous.resize(tokens.size(), err) ||
        !work.take(n) || !distances.resize(n, err) || !work.take(postings.size())) return false;
    for (auto& list : postings) list.count = 0;
    for (size_t i = 0; i < n; ++i) {
      const auto row = rows[distinct[i]];
      if (!work.take(i)) return false;
      for (size_t j = 0; j < i; ++j) distances[j] = row.count + rows[distinct[j]].count;
      for (size_t k = 0; k < row.count; ++k) {
        const auto token = tokens[row.begin + k];
        auto& list = postings[token >> 4];
        if (!work.take(1 + list.count)) return false;
        for (size_t t = 0; t < list.count; ++t) {
          const auto prior = previous[list.begin + t];
          distances[prior >> 4] -= 1 + ((prior & 15) == (token & 15));
        }
        // Distinct projected rows can only shorten the original lists.
        previous[list.begin + list.count++] = (uint64_t(i) << 4) | (token & 15);
      }
      if (!work.take(i)) return false;
      for (size_t j = 0; j < i; ++j)
        if (!visit(i, j, distances[j])) return false;
    }
    return true;
  }
};

// At layer r (one-based), all distances <= 2r-1 force a merge.
// Roots carry a linked list of their members so smaller-to-larger
// merges give constant-time label queries in the quadratic scan.
struct component {
  size_t root{}, tail{}, next{}, size{}, seen{};
};

struct shells {
  topology_bound_meter& work;
  size_t n, limit;
  buffer<component> nodes;
  buffer<uint64_t> contacts;

  shells(memory_budget& memory, topology_bound_meter& meter, size_t rows, size_t radius) noexcept
      : work{meter}, n{rows}, limit{radius}, nodes{memory, true}, contacts{memory, true} {}

  bool setup(error& err) noexcept {
    uint64_t extent{}, keys{};
    if (!checked_mul(n, limit, extent) || extent > SIZE_MAX || !checked_mul(extent, n, keys))
      return fail(err, errc::overflow, 0, "shell layer or contact key overflow");
    if (!work.take(extent) || !nodes.resize(extent, err)) return false;
    for (size_t i = 0; i < extent; ++i) {
      if (!work.take()) return false;
      nodes[i] = {i % n, i % n, SIZE_MAX, 1, 0};
    }
    return true;
  }

  bool join(size_t i, size_t j, uint64_t distance, error& err) noexcept {
    if (distance > 2 * limit) return true;
    const size_t first = distance / 2;
    if (!(distance & 1)) {
      // Store at most one contact per earlier component per new row.
      // Later merges can only identify endpoints, never split them.
      auto* layer = nodes.data() + (first - 1) * n;
      auto& b = layer[layer[j].root];
      if (b.root != layer[i].root && b.seen != i + 1) {
        b.seen = i + 1;
        const auto copied = contacts.size() == contacts.capacity() ? contacts.size() : 0;
        if (!work.take(1 + copied) || !contacts.push(((first - 1) * n + i) * n + j, err)) return false;
      }
    }
    for (size_t r = first; r < limit; ++r) {
      auto* layer = nodes.data() + r * n;
      auto a = layer[i].root, b = layer[j].root;
      if (a == b) break; // All outer layers already connect this pair.
      if (layer[a].size < layer[b].size) {
        const auto tmp = b;
        b = a;
        a = tmp;
      }
      if (!work.take(1 + layer[b].size)) return false;
      for (size_t k = b; k != SIZE_MAX; k = layer[k].next) layer[k].root = a;
      layer[layer[a].tail].next = b;
      layer[a].tail = layer[b].tail;
      layer[a].size += layer[b].size;
    }
    return true;
  }

  bool resolve(error& err) noexcept {
    size_t used = 0;
    for (const auto key : contacts) {
      if (!work.take()) return false;
      const auto r = key / n / n;
      const auto a = nodes[r * n + (key / n) % n].root, b = nodes[r * n + key % n].root;
      if (a != b) contacts[used++] = (r * n + (a < b ? a : b)) * n + (a < b ? b : a);
    }
    const auto by_key = [](void* raw, uint64_t a, uint64_t b, int& cmp) noexcept {
      cmp = a == b ? 0 : (a < b ? -1 : 1);
      return static_cast<topology_bound_meter*>(raw)->take();
    };
    if (used && !ogi::controlled_fallible_sort_u64(contacts.data(), used, by_key, &work,
                                                   {&work, charge_swap})) return false;
    size_t unique = 0;
    for (size_t i = 0; i < used; ++i) {
      if (!work.take()) return false;
      if (!unique || contacts[i] != contacts[unique - 1]) contacts[unique++] = contacts[i];
    }
    return contacts.resize(unique, err);
  }
};

struct vertex {
  size_t begin{}, count{}, degree{};
  unsigned picks{};
};

// A tournament over component IDs gives deterministic minimum (degree,
// ID) selection in bounded storage for both fixed and updated degrees.
struct graph {
  topology_bound_meter& work;
  size_t n;
  buffer<vertex> vertices;
  buffer<size_t> neighbors, tree;

  graph(memory_budget& memory, topology_bound_meter& meter, size_t count) noexcept
      : work{meter}, n{count}, vertices{memory, true}, neighbors{memory, true}, tree{memory, true} {}

  void update(size_t i) noexcept {
    const auto a = tree[2 * i], b = tree[2 * i + 1];
    if (b == n || (a != n && (vertices[a].degree < vertices[b].degree ||
        (vertices[a].degree == vertices[b].degree && a < b)))) tree[i] = a;
    else tree[i] = b;
  }

  bool refresh(size_t id) noexcept {
    for (size_t i = (n + id) / 2; i; i /= 2) {
      if (!work.take()) return false;
      update(i);
    }
    return true;
  }

  bool remove(size_t id, bool dynamic) noexcept {
    if (tree[n + id] == n) return true;
    tree[n + id] = n;
    if (!refresh(id)) return false;
    if (dynamic) {
      const auto& v = vertices[id];
      for (size_t k = 0; k < v.count; ++k) {
        if (!work.take()) return false;
        const auto adjacent = neighbors[v.begin + k];
        if (tree[n + adjacent] == n) continue;
        --vertices[adjacent].degree;
        if (!refresh(adjacent)) return false;
      }
    }
    return true;
  }

  bool greedy(const component* layer, bool dynamic, size_t& picked) noexcept {
    for (size_t i = 0; i < n; ++i) {
      if (!work.take()) return false;
      vertices[i].degree = vertices[i].count;
      tree[n + i] = layer[i].root == i ? i : n;
    }
    for (size_t i = n - 1; i; --i) {
      if (!work.take()) return false;
      update(i);
    }
    while (tree[1] != n) {
      if (!work.take()) return false;
      const auto id = tree[1];
      auto& v = vertices[id];
      v.picks |= dynamic ? 2 : 1;
      ++picked;
      if (!remove(id, dynamic)) return false;
      for (size_t k = 0; k < v.count; ++k) {
        if (!work.take() || !remove(neighbors[v.begin + k], dynamic)) return false;
      }
    }
    return true;
  }

  bool pack(shells& packing, topology_shell_report& report, bool labels, error& err) noexcept {
    size_t start = 0;
    for (size_t r = 0; r < packing.limit; ++r) {
      if (!work.take()) return false;
      auto* layer = packing.nodes.data() + r * n;
      if (layer[layer[0].root].size == n) break; // No proper component remains.
      vertices.clear();
      if (!work.take(3 * n) || !vertices.resize(n, err) || !tree.resize(2 * n, err)) return false;
      auto end = start;
      const auto& edges = packing.contacts;
      while (end < edges.size() && edges[end] / n / n == r) {
        if (!work.take()) return false;
        const auto key = edges[end++];
        ++vertices[key / n % n].count;
        ++vertices[key % n].count;
      }
      size_t entries = 0;
      for (auto& v : vertices) {
        if (!work.take()) return false;
        v.begin = entries;
        entries += v.count;
        v.count = 0;
      }
      neighbors.clear();
      if (!work.take(entries) || !neighbors.resize(entries, err)) return false;
      for (; start < end; ++start) {
        if (!work.take()) return false;
        const auto a = edges[start] / n % n, b = edges[start] % n;
        auto& x = vertices[a];
        auto& y = vertices[b];
        neighbors[x.begin + x.count++] = b;
        neighbors[y.begin + y.count++] = a;
      }
      size_t fixed{}, updated{};
      if (!greedy(layer, false, fixed) || !greedy(layer, true, updated)) return false;
      ++report.radii;
      report.shells += updated > fixed ? updated : fixed; // bounded by n * limit
      if (labels) {
        const unsigned choice = updated > fixed ? 2 : 1;
        for (size_t i = 0; i < n; ++i) {
          if (!work.take()) return false;
          const auto root = layer[i].root;
          layer[i].root = (vertices[root].picks & choice) ? root + 1 : 0;
        }
      }
    }
    return true;
  }
};

// Proposal-only burden. A one-coordinate deletion can collapse a unit
// pair, violate a positive-to-zero boundary at 2r, or make two different
// positive labels touch at 2r+1. Rebuild the entire proof after a move.
bool measure(projection& data, const shells& packing, size_t radii,
             memory_budget& memory, buffer<uint64_t>& exposure, error& err) noexcept {
  buffer<uint64_t> counts{memory, true};
  if (!data.work.take(data.postings.size()) || !counts.resize(data.postings.size(), err)) return false;
  const auto charge = [&](size_t i, size_t j, uint64_t distance) noexcept {
    if (distance > 2 * radii + 1) return true;
    if (distance > 1) {
      const auto* layer = packing.nodes.data() + (distance / 2 - 1) * packing.n;
      const auto a = layer[i].root, b = layer[j].root;
      if (a == b || ((distance & 1) && (!a || !b))) return true;
    }
    auto x = data.rows[data.distinct[i]], y = data.rows[data.distinct[j]];
    const auto end_x = x.begin + x.count, end_y = y.begin + y.count;
    while (x.begin < end_x || y.begin < end_y) {
      if (!data.work.take()) return false;
      const auto a = x.begin < end_x ? data.tokens[x.begin] : UINT64_MAX;
      const auto b = y.begin < end_y ? data.tokens[y.begin] : UINT64_MAX;
      if (a != b) ++counts[(a < b ? a : b) >> 4];
      x.begin += (a >> 4) <= (b >> 4);
      y.begin += (b >> 4) <= (a >> 4);
    }
    return true;
  };
  if (!data.pairs(memory, err, charge)) return false;
  exposure = static_cast<buffer<uint64_t>&&>(counts);
  return true;
}

} // namespace

bool prove_topology_shells(topology_bound_input input, const uint64_t* complement, size_t count,
                          const topology_shell_group* groups, size_t group_count, uint64_t radius_limit,
                          memory_budget& memory, topology_bound_meter& work, topology_shell_report& report,
                          error& err, buffer<uint64_t>* exposure) noexcept {
  report = {};
  if (exposure) exposure->clear();
  if (!input.leaves || input.leaves >= SIZE_MAX || input.leaves >= UINT64_MAX / 16 ||
      input.sites > UINT64_MAX / 16 || (input.sites && !input.columns) || !radius_limit ||
      count > input.sites || (count && !complement) || group_count > count / 2 ||
      (group_count && !groups))
    return fail(err, errc::invalid_graph, 0, "invalid shell proof extent");
  buffer<uint8_t> excluded{memory, true};
  if (!work.take(input.sites) || !excluded.resize(input.sites, err)) return false;
  for (size_t i = 0; i < count; ++i) {
    if (!work.take()) return false;
    const auto site = complement[i];
    if (!site || site > input.sites || (i && site <= complement[i - 1]))
      return fail(err, errc::invalid_graph, site, "shell complement must be strictly increasing");
    excluded[site - 1] = 1;
  }
  topology_shell_report candidate{};
  projection data{memory, work};
  if (!data.read(input, excluded.data(), candidate, err) ||
      !verify_groups(input, groups, group_count, excluded.data(), candidate, work, err)) return false;
  // Beyond this radius even the largest possible distance forces a merge.
  const size_t last = (input.sites - count) / 2;
  const auto limit = candidate.distinct <= 1 ? 0 : (radius_limit < last ? size_t(radius_limit) : last);
  shells packing{memory, work, data.distinct.size(), limit};
  if (limit) {
    const auto join = [&](size_t i, size_t j, uint64_t distance) noexcept {
      return packing.join(i, j, distance, err);
    };
    graph contacts{memory, work, packing.n};
    if (!packing.setup(err) || !data.pairs(memory, err, join) || !packing.resolve(err) ||
        !contacts.pack(packing, candidate, exposure != nullptr, err)) return false;
  }
  if (!checked_add(candidate.distinct - 1, candidate.shells, candidate.retained_lower) ||
      !checked_add(candidate.retained_lower, candidate.complement_lower, candidate.lower))
    return fail(err, errc::overflow, 0, "shell lower bound overflow");
  if (exposure && !measure(data, packing, candidate.radii, memory, *exposure, err)) return false;
  candidate.complete = true;
  report = candidate;
  return true;
}

} // namespace matsen::topology_certify_detail
