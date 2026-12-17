#include "topology_certify_paths.hpp"
#include "topology_certify_block_count.hpp"

namespace matsen {
namespace {

// A tight unit projection forces the path between equal terminal words
// to be constant. Otherwise, after contracting zero edges, identify the
// equal words and delete a positive cycle edge to beat the verified floor.
// Store a spanning star per equality class. Different projections can
// certify successive segments of one constant-letter path.
struct edge {
  size_t left, right;
};
struct support {
  size_t first, end;
  uint64_t mask;
};

struct partition {
  size_t* parent;
  topology_bound_meter& work;

  bool reset(size_t n) noexcept {
    if (!work.take(n))
      return false;
    for (size_t i = 0; i < n; ++i)
      parent[i] = i;
    return true;
  }
  bool root(size_t& i) noexcept {
    while (parent[i] != i) {
      if (!work.take())
        return false;
      parent[i] = parent[parent[i]];
      i = parent[i];
    }
    return true;
  }
  bool join(size_t i, size_t j) noexcept {
    if (!root(i) || !root(j))
      return false;
    parent[j] = i;
    return true;
  }
};

struct packing {
  topology_bound_input input;
  const topology_weighted_bank& bank;
  const size_t n;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  buffer<size_t> offsets{memory, true}, lookup{memory, true}, parent{memory, true}, avoid{memory, true};
  buffer<uint8_t> states{memory, true}, used{memory, true};
  buffer<uint64_t> word{memory, true}, coefficients{memory, true};
  buffer<edge> links{memory, true};
  buffer<support> supports{memory, true};
  size_t charged{};
  uint64_t rhs{}, bonus{};

  bool prepare(uint64_t site, size_t paths) noexcept {
    if (!site || site > input.sites || paths > n / 2 || n > (SIZE_MAX - 1) / 2)
      return fail(err, errc::malformed, site, "invalid path target or extent");
    const auto& col = input.columns[site - 1];
    if (!work.take(col.size))
      return false;
    unsigned letters = col.reference_mask;
    for (size_t j = 0; j < col.size; ++j)
      letters |= col.deviations[j].mask;
    const auto floor = size_t(__builtin_popcount(letters) - 1);
    if (paths <= floor)
      return fail(err, errc::malformed, site, "path packing adds no excess");
    bonus = rhs = paths - floor;
    if (!work.take(input.sites) || !offsets.resize(input.sites, err) || !work.take(input.sites) ||
        !coefficients.resize(input.sites, err) || !work.take(n) || !word.resize(n, err) ||
        !work.take(2 * n + 1) || !lookup.resize(2 * n + 1, err) || !work.take(n) || !used.resize(n, err) ||
        !work.take(n) || !avoid.resize(n, err))
      return false;
    coefficients[site - 1] = 1;
    return column(site, charged);
  }

  // Decode only the touched columns. Caller validated every deviation in
  // row_builder::prepare. Zero is UA and leaf rank r is terminal 1+r.
  bool column(size_t site, size_t& start) noexcept {
    auto& offset = offsets[site - 1];
    if (!offset) {
      if (states.size() > SIZE_MAX - n)
        return fail(err, errc::overflow, site, "path extent overflows");
      const auto& c = input.columns[site - 1];
      offset = states.size() + 1;
      const auto required = states.size() + n;
      if (required > states.capacity()) {
        const auto capacity = states.size() <= SIZE_MAX / 2 && states.size() ? 2 * states.size() : required;
        if (!work.take(states.size()) || !states.reserve(capacity, err))
          return false;
      }
      if (!work.take(n) || !states.resize(required, err) || !work.take(c.size))
        return false;
      const auto ref = __builtin_ctz(unsigned(c.reference_mask));
      for (size_t j = 0; j < c.size; ++j) {
        const auto [rank, mask] = c.deviations[j];
        states[offset + rank] = uint8_t(ref ^ __builtin_ctz(unsigned(mask)));
      }
    }
    start = offset - 1;
    return true;
  }

  bool add(const hybrid_label label, uint64_t mask) noexcept {
    const auto id = label.tip;
    const topology_weight_coordinate singleton{id};
    const auto* cells = &singleton;
    size_t width = 1;
    uint64_t price = bonus;
    const uint64_t marked = __builtin_popcountll(mask);
    if (marked && marked < price)
      price = marked;
    if (!label.block) {
      if (id >= bank.rows.size())
        return fail(err, errc::malformed, id, "unknown path projection");
      const auto& row = bank.rows[id];
      if (row.kind != topology_weight_kind::projection || row.excess.denominator != 1 || row.count < 2 ||
          row.count > topology_block_sites_max || row.first > bank.coordinates.size() ||
          row.count > bank.coordinates.size() - row.first)
        return fail(err, errc::malformed, id, "invalid path projection");
      cells = bank.coordinates.data() + row.first;
      width = row.count;
      uint64_t cost{};
      if (!checked_mul(row.excess.numerator, price, cost) || !checked_add(rhs, cost, rhs))
        return fail(err, errc::overflow, id, "path right side overflows");
    }

    size_t start[topology_block_sites_max]{};
    for (size_t k = 0; k < width; ++k) {
      const auto& c = cells[k];
      if (!c.site || c.site > input.sites || (k && c.site <= cells[k - 1].site) || !c.factor.denominator ||
          c.factor.numerator != c.factor.denominator)
        return fail(err, errc::malformed, id, "path packing requires unit projections");
      auto& coefficient = coefficients[c.site - 1];
      if (!checked_add(coefficient, price, coefficient) || coefficient > INT64_MAX)
        return fail(err, errc::overflow, id, "path coefficient overflows");
      if (!column(c.site, start[k]) || !work.take(n))
        return false;
      for (size_t i = 0; i < n; ++i)
        word[i] = (k ? word[i] << 2 : 0) | states[start[k] + i];
    }

    if (!work.take(lookup.size()))
      return false;
    for (auto& v : lookup)
      v = 0;
    const auto first = links.size();
    for (size_t i = 0; i < n; ++i) {
      if (!work.take())
        return false;
      auto h = size_t((word[i] ^ (word[i] >> 32)) % lookup.size());
      while (lookup[h] && word[lookup[h] - 1] != word[i]) {
        if (!work.take())
          return false;
        if (++h == lookup.size())
          h = 0;
      }
      if (!lookup[h]) {
        lookup[h] = i + 1;
        continue;
      }
      for (size_t k = 0; k < width; ++k) {
        if (!work.take() || (links.size() == links.capacity() && !work.take(links.size())) ||
            !links.push({start[k] + i, start[k] + lookup[h] - 1}, err))
          return false;
      }
    }
    return supports.push({first, links.size(), mask}, err);
  }

  bool close(uint64_t pair) noexcept {
    partition labels{parent.data(), work};
    if (!labels.reset(parent.size()))
      return false;
    for (const auto& s : supports) {
      if (!work.take())
        return false;
      if (pair && !(pair & s.mask))
        continue;
      if (!work.take(s.end - s.first))
        return false;
      for (size_t i = s.first; i < s.end; ++i)
        if (!labels.join(links[i].left, links[i].right))
          return false;
    }
    if (!work.take(parent.size()))
      return false;
    for (auto& p : parent)
      if (!labels.root(p))
        return false;
    return true;
  }

  // Each segment that is constant at a different letter from path a--b
  // avoids that path. The separating column may change between segments.
  bool avoiding(hybrid_label path) noexcept {
    const size_t a = path.block - 2, b = path.tip;
    partition parts{avoid.data(), work};
    if (!parts.reset(n))
      return false;
    for (size_t s = 0; s < states.size(); s += n) {
      if (!work.take())
        return false;
      if (parent[s + a] != parent[s + b])
        continue;
      if (!work.take(n))
        return false;
      for (size_t t = 0; t < n; ++t)
        if (states[s + t] != states[s + a] && !parts.join(t, parent[s + t] - s))
          return false;
    }
    if (!work.take(n))
      return false;
    for (auto& p : avoid)
      if (!parts.root(p))
        return false;
    return true;
  }
  bool separated(hybrid_label other) const noexcept { return avoid[other.block - 2] == avoid[other.tip]; }

  bool verify(const hybrid_label* paths, size_t d, bool masked) noexcept {
    for (size_t i = 0; i < d; ++i) {
      if (!work.take())
        return false;
      const auto a = paths[i].block - 2, b = paths[i].tip;
      if (a >= n || b >= n || used[a] || used[b] || states[charged + a] == states[charged + b])
        return fail(err, errc::malformed, i, "invalid path endpoints");
      used[a] = used[b] = 1;
    }
    if (!work.take(states.size()) || !parent.resize(states.size(), err))
      return false;
    if (masked) {
      // A slack premise deletes only its marked paths. A surviving pair
      // must be separable using just premises marking at least one of them.
      for (size_t i = 0; i < d; ++i)
        for (size_t j = 0; j < i; ++j) {
          if (!close((uint64_t{1} << i) | (uint64_t{1} << j)) || !avoiding(paths[i]))
            return false;
          if (separated(paths[j]))
            continue;
          if (!avoiding(paths[j]))
            return false;
          if (!separated(paths[i]))
            return fail(err, errc::malformed, i, "unproved masked path separation");
        }
      return true;
    }

    // With all premises required, share one closure across all pairs.
    buffer<uint8_t> seen{memory, true};
    if (d > SIZE_MAX / d)
      return fail(err, errc::overflow, d, "path pair extent overflows");
    if (!close(0) || !work.take(d * d) || !seen.resize(d * d, err))
      return false;
    for (size_t i = 0; i < d; ++i) {
      if (!avoiding(paths[i]) || !work.take(d))
        return false;
      for (size_t j = 0; j < i; ++j)
        if (!seen[j * d + i] && !separated(paths[j]))
          return fail(err, errc::malformed, i, "unproved path separation");
      for (size_t j = i + 1; j < d; ++j)
        seen[i * d + j] = separated(paths[j]);
    }
    return true;
  }
};

} // namespace

bool append_hybrid_paths(topology_bound_input input, const topology_weighted_bank& bank,
                         const hybrid_label* labels, size_t count, uint64_t site, memory_budget& memory,
                         topology_bound_meter& work, buffer<hybrid_coefficient>& out, uint64_t& rhs,
                         error& err) noexcept {
  size_t m{};
  while (m < count && labels[m].block < 2) {
    if (!work.take())
      return false;
    if (m && (labels[m].block < labels[m - 1].block ||
              (labels[m].block == labels[m - 1].block && labels[m].tip <= labels[m - 1].tip)))
      return fail(err, errc::malformed, m, "unordered path supports");
    ++m;
  }
  size_t end = m;
  while (end < count && labels[end].block >= 2) {
    if (!work.take())
      return false;
    ++end;
  }
  const auto d = end - m;
  const bool masked = end < count;
  if (!m || !d || (masked && (count - end != m || d > 64)))
    return fail(err, errc::malformed, count, "missing path supports, pairs or masks");
  packing p{input, bank, size_t(input.leaves) + 1, memory, work, err};
  if (!p.prepare(site, d) || !work.take(m) || !p.supports.reserve(m, err))
    return false;
  for (size_t j = 0; j < m; ++j) {
    const auto mask = masked ? labels[end + j].tip : 0;
    if (masked && (labels[end + j].block || !mask || (d < 64 && mask >> d)))
      return fail(err, errc::malformed, j, "invalid path dependency mask");
    if (!p.add(labels[j], mask))
      return false;
  }
  if (!p.verify(labels + m, d, masked) || !work.take(input.sites))
    return false;
  // x_site + sum(price_S * (sum_{i in S} x_i - debit_S)) >= d - floor_site.
  // Nonzero slacks are integral. The total price covers deleted paths,
  // capped at the entire bonus because site excess is nonnegative.
  rhs = p.rhs;
  for (size_t j = 0; j < input.sites; ++j) {
    if (p.coefficients[j] && ((out.size() == out.capacity() && !work.take(out.size())) ||
                              !out.push({j, int64_t(p.coefficients[j])}, err)))
      return false;
  }
  return true;
}

} // namespace matsen
