#pragma once

#include "topology_family_commands.hpp"

namespace matsen::larch3::family_commands::marked_splits {

// All-or-nothing limits on a complete polynomial. Crossing one of these
// local limits keeps the A15 result for this class. Resource interruptions
// from the parent job are fatal and must never look like a local fallback.
constexpr size_t max_degree = 64, max_sides = 128;
constexpr size_t max_scopes = 65'536, max_cells = 4'194'304;
struct split { uint64_t side{}; size_t weight{}; };
struct polynomial {
  natural c[max_degree + 1]{};
  size_t degree{};
};

struct exception { natural ways{}; size_t site{}; };

// For a prefix of h rare sites each tree with w marks needs at least
// max(0, estimate + h - ceiling - w) memberships. The sum of those
// requirements cannot exceed the sum of the exception volumes. Maximize
// cardinality by taking the highest mark count first. Even a free tree
// must meet the h=0 threshold, independently of any later prefix.
inline bool capacity(run& job, family_math& math, const polynomial& hist,
                     const exception* events, size_t count, uint64_t estimate,
                     uint64_t ceiling, natural& best, size_t& prefix) noexcept {
  if (hist.degree > max_degree || count > UINT64_MAX - estimate)
    return fail(job.err, errc::invalid_graph, count, "capacity threshold extent");
  if (!job.work.take(count + hist.degree + 1)) return false;
  for (size_t j = 1; j < count; ++j) {
    int cmp{};
    if (!math.compare(events[j-1].ways, events[j].ways, cmp)) return false;
    if (cmp > 0) return fail(job.err, errc::invalid_graph, j, "unsorted exception volumes");
  }
  const uint64_t floor = estimate > ceiling ? estimate - ceiling : 0;
  natural budget{};
  best = {};
  prefix = 0;
  for (size_t w = floor; w <= hist.degree; ++w)
    if (!math.add(best, hist.c[w], best)) return false;
  for (size_t h = 1; h <= count && best.count; ++h) {
    natural cost{}, unit{};
    int cmp{};
    if (!math.add(budget, events[h-1].ways, budget) || !math.literal(h, unit) ||
        !math.mul(best, unit, cost) || !math.compare(budget, cost, cmp)) return false;
    // At most h memberships per tree. The mean volume never decreases.
    if (cmp >= 0) break;
    natural available = budget, value{};
    const uint64_t demand = estimate + h > ceiling ? estimate + h - ceiling : 0;
    for (size_t j = hist.degree + 1; j > floor; --j) {
      if (!job.work.take()) return false;
      const auto w = j - 1;
      const auto n = hist.c[w];
      if (!n.count) continue;
      if (w < demand) {
        const auto price = demand - w;
        if (!math.literal(price, unit) || !math.mul(n, unit, cost) ||
            !math.compare(cost, available, cmp)) return false;
        if (cmp > 0) {
          natural remaining{};
          if (!math.floor_divide(available, price, remaining) ||
              !math.add(value, remaining, value)) return false;
          break;
        }
        if (!math.sub(available, cost, available)) return false;
      }
      if (!math.add(value, n, value)) return false;
    }
    if (!math.compare(value, best, cmp)) return false;
    if (cmp < 0) { best = value; prefix = h; }
  }
  return true;
}

inline size_t pop(uint64_t x) noexcept { return size_t(__builtin_popcountll(x)); }
inline bool before(split a, split b) noexcept {
  return pop(a.side) == pop(b.side) ? a.side < b.side : pop(a.side) < pop(b.side);
}

// 64 choose 32 and every partial product after division fit uint64_t.
inline uint64_t binomial(size_t n, size_t k) noexcept {
  uint64_t c = 1;
  for (size_t j = 1; j <= k; ++j) c = uint64_t((__uint128_t(c) * (n + 1 - j)) / j);
  return c;
}

inline bool multiply(run& job, family_math& math, const polynomial& a, const polynomial& b,
                     polynomial& out, bool& capped) noexcept {
  if (a.degree + b.degree > max_degree) { capped = true; return true; }
  out.degree = a.degree + b.degree;
  if (!job.work.take((a.degree + 1) * (b.degree + 1))) return false;
  for (size_t i = 0; i <= a.degree; ++i)
    for (size_t j = 0; j <= b.degree; ++j) {
      natural term{};
      if (!math.mul(a.c[i], b.c[j], term) ||
          !math.add(out.c[i + j], term, out.c[i + j])) return false;
    }
  return true;
}

// The moments must be exact for ONE population and include the final
// nonzero coefficient. No inversion of the A15 overestimates is valid.
inline bool invert(run& job, family_math& math, const polynomial& m, polynomial& hist) noexcept {
  if (m.degree > max_degree || !m.c[m.degree].count)
    return fail(job.err, errc::invalid_graph, m.degree, "incomplete marked distribution");
  hist.degree = m.degree;
  natural total{};
  for (size_t i = m.degree + 1; i; --i) {
    auto& count = hist.c[i - 1];
    count = m.c[i - 1];
    for (size_t j = i; j <= m.degree; ++j) {
      natural k{}, contribution{};
      if (!job.work.take(i) || !math.literal(binomial(j, i - 1), k) ||
          !math.mul(k, hist.c[j], contribution) || !math.sub(count, contribution, count)) return false;
    }
    if (!math.add(total, count, total)) return false;
  }
  int cmp{};
  return math.compare(total, m.c[0], cmp) &&
         (!cmp || fail(job.err, errc::invalid_graph, 0, "marked histogram mass"));
}

struct solver {
  run& job;
  family_math& math;
  const natural* trees; // F(k) = (2k-3)!!
  const split* sides;   // canonical increasing size, ties ordered by mask
  size_t length;
  bool capped{};
  size_t scopes{};

  using bits = __uint128_t;
  struct range { size_t begin{}, count{}; };
  struct memo {
    uint64_t lo{}, hi{};
    range data{};
  };
  struct cell { size_t code{}; natural ways{}; };
  buffer<cell> cells{job.memory, true};
  buffer<memo> table{job.memory, true};
  buffer<polynomial> bank{job.memory, true};
  bits conflicts[max_sides]{};
  static constexpr size_t stride = max_degree + 1;
  static constexpr size_t extent = 64 * stride;
  natural scratch[extent]{};
  size_t touched[extent]{};
  size_t used{};

  bool invalid(const char* label) noexcept {
    return fail(job.err, errc::invalid_graph, length, label);
  }

  static size_t first(bits x) noexcept {
    return uint64_t(x) ? size_t(__builtin_ctzll(uint64_t(x))) :
                         size_t(64 + __builtin_ctzll(uint64_t(x >> 64)));
  }
  static size_t width(bits x) noexcept { return pop(uint64_t(x)) + pop(uint64_t(x >> 64)); }

  bool lookup(bits active, size_t& pos) noexcept {
    uint64_t lo = uint64_t(active), hi = uint64_t(active >> 64);
    uint64_t h = (lo ^ (hi * 0x9e3779b97f4a7c15ULL));
    h = (h ^ (h >> 30)) * 0xbf58476d1ce4e5b9ULL;
    h = (h ^ (h >> 27)) * 0x94d049bb133111ebULL;
    pos = (h ^ (h >> 31)) % table.size();
    while (true) {
      if (!job.work.take()) return false;
      const auto& row = table[pos];
      if (!row.data.count || (row.lo == lo && row.hi == hi)) return true;
      pos = (pos + 1) % table.size();
    }
  }

  // At a fixed marked set X the maximal selected proper children are
  // disjoint. Partition their possible families by one pivot. Inclusion
  // rules out intersecting siblings, even when either contains the other.
  // Descendant marks are accounted for inside the pivot polynomial.
  bool disjoint(bits active, range& out) noexcept {
    if (!active) { out = {0, 1}; return true; }
    size_t pos{};
    if (!lookup(active, pos)) return false;
    if (table[pos].data.count) { out = table[pos].data; return true; }
    size_t pivot{}, best{};
    if (!job.work.take(width(active))) return false;
    for (auto v = active; v; v &= v - 1) {
      const auto k = first(v), w = width(active & conflicts[k]);
      if (w > best) { best = w; pivot = k; }
    }
    range skip{}, take{};
    if (!disjoint(active ^ (bits{1} << pivot), skip)) return false;
    if (capped) return true;
    if (!disjoint(active & ~conflicts[pivot], take)) return false;
    if (capped) return true;
    if (scopes >= max_scopes) { capped = true; return true; }

    const auto& q = bank[pivot];
    if (!job.work.take(skip.count + take.count * (q.degree + 1))) return false;
    for (size_t i = skip.begin; i < skip.begin + skip.count; ++i) {
      const auto& entry = cells[i];
      scratch[entry.code] = entry.ways;
      touched[used++] = entry.code;
    }
    const size_t loss = pop(sides[pivot].side) - 1;
    for (size_t i = take.begin; i < take.begin + take.count; ++i) {
      const auto& entry = cells[i];
      if (entry.code % stride + q.degree > max_degree) { capped = true; return true; }
      for (size_t j = 1; j <= q.degree; ++j) {
        const auto code = entry.code + loss * stride + j;
        if (code >= extent || !q.c[j].count) return invalid("invalid disjoint mark term");
        auto& dst = scratch[code];
        if (!dst.count) touched[used++] = code;
        natural temp{};
        if (!math.mul(entry.ways, q.c[j], temp) || !math.add(dst, temp, dst)) return false;
      }
    }
    if (used > max_cells - cells.size()) { capped = true; return true; }
    if (!job.work.take(used) || !lookup(active, pos)) return false;
    out = {cells.size(), used};
    for (size_t j = 0; j < used; ++j) {
      const auto code = touched[j];
      if (cells.size() == cells.capacity() && !job.work.take(cells.size())) return false;
      if (!cells.push({code, scratch[code]}, job.err)) return false;
      scratch[code] = {};
    }
    used = 0;
    table[pos] = {uint64_t(active), uint64_t(active >> 64), out};
    ++scopes;
    return true;
  }

  bool solve(size_t ports, polynomial& result) noexcept {
    if (ports < 3 || ports > 64) return invalid("invalid marked port count");
    if (length > max_sides) { capped = true; return true; }
    const uint64_t all = ports == 64 ? UINT64_MAX : (uint64_t{1} << ports) - 1;
    if (!job.work.take(length * length + length * stride)) return false;
    for (size_t i = 0; i < length; ++i) {
      const auto s = sides[i];
      if (pop(s.side) < 2 || pop(s.side) > ports / 2 || (s.side & ~all) || !s.weight ||
          (i && !before(sides[i - 1], s))) return invalid("invalid marked split");
      if (s.weight > max_degree) { capped = true; return true; }
      for (size_t j = 0; j < length; ++j) {
        if ((s.side ^ all) == sides[j].side) return invalid("two orientations of one split");
        if (s.side & sides[j].side) conflicts[i] |= bits{1} << j;
      }
    }
    if (!length) { result.c[0] = trees[ports - 1]; return true; }
    const size_t capacity = length < 15 ? size_t{2} << length : max_scopes * 2;
    if (!job.work.take(capacity + extent + 1) || !table.resize(capacity, job.err) ||
        !bank.resize(length, job.err)) return false;
    natural one{};
    if (!math.one(one) || !cells.push({0, one}, job.err)) return false;
    scopes = 1;
    for (size_t i = 0; i <= length; ++i) {
      const bool top = i == length;
      const uint64_t side = top ? all : sides[i].side;
      const auto slots = top ? ports - 1 : pop(side);
      bits active{};
      if (!job.work.take(i + stride)) return false;
      for (size_t j = 0; j < i; ++j)
        if ((side & sides[j].side) == sides[j].side) active |= bits{1} << j;
      range terms{};
      if (!disjoint(active, terms)) return false;
      if (capped) return true;
      polynomial below{};
      if (!job.work.take(terms.count)) return false;
      for (size_t j = terms.begin; j < terms.begin + terms.count; ++j) {
        const auto& term = cells[j];
        const size_t loss = term.code / stride, degree = term.code % stride;
        if (loss > slots - 2) return invalid("overfull disjoint mark forest");
        natural temp{};
        if (!math.mul(trees[slots - loss], term.ways, temp) ||
            !math.add(below.c[degree], temp, below.c[degree])) return false;
        if (degree > below.degree) below.degree = degree;
      }
      if (top) { result = below; return true; }
      polynomial selected{};
      selected.degree = sides[i].weight;
      for (size_t j = 1; j <= selected.degree; ++j)
        if (!job.work.take(j) || !math.literal(binomial(selected.degree, j), selected.c[j])) return false;
      if (!multiply(job, math, below, selected, bank[i], capped)) return false;
      if (capped) return true;
    }
    return invalid("missing unrooted mark forest");
  }
};

}  // namespace matsen::larch3::family_commands::marked_splits
