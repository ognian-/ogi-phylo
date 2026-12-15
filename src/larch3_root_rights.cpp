#include "larch3_root.hpp"

namespace matsen::larch3::root_detail {
namespace {

// Co-lexicographic indices of sorted panel positions, never catalog IDs.
// At most C(128,2) and C(128,3) cells, with no repeated coordinate.
constexpr size_t pairs(size_t n) noexcept { return n < 2 ? 0 : n * (n - 1) / 2; }
constexpr size_t triples(size_t n) noexcept { return n < 3 ? 0 : pairs(n) * (n - 2) / 3; }
constexpr size_t pair_id(size_t i, size_t j) noexcept { return pairs(j) + i; }
constexpr size_t triple_id(size_t i, size_t j, size_t k) noexcept {
  return triples(k) + pair_id(i, j);
}

uint64_t cheaper(uint64_t a, uint64_t b) noexcept { return a < b ? a : b; }

struct retention_prices {
  problem& p;
  const uint64_t base{p.stats.baseline};
  const size_t n{p.rights.size()};
  buffer<uint64_t> pair_cost{p.memory, true}, triple_gain{p.memory, true};

  bool position(uint64_t mark, size_t& pos) noexcept {
    size_t lo{}, hi = n;
    while (lo < hi) {
      if (!p.work.take()) return false;
      const auto mid = lo + (hi - lo) / 2;
      if (p.rights[mid].mark < mark) lo = mid + 1;
      else hi = mid;
    }
    if (lo == n || p.rights[lo].mark != mark) return p.invalid("forced response outside panel");
    pos = lo;
    return true;
  }

  // Optional prices can ignore exact pairs and triples that fail to
  // beat the unmarked optimum. Exact singleton ties still need a witness
  // requiring that mark, so keep even a more expensive forced response.
  bool collect() noexcept {
    if (!p.cap.forced || p.cap.force_degree < 2 || p.cap.force_degree > 3 ||
        n > 128 || base == none)
      return p.invalid("invalid forced pricing dimensions");
    for (size_t i = 0; i < n; ++i) {
      if (!p.work.take()) return false;
      const auto id = p.rights[i].mark;
      if (id >= p.stats.marks || (i && p.rights[i - 1].mark >= id))
        return p.invalid("unordered forced panel");
    }
    if (!p.work.take(2 * pairs(n)) || !pair_cost.resize(pairs(n), p.err)) return false;
    for (auto& cost : pair_cost) cost = base;
    uint64_t unmarked = none;
    for (auto v : p.roots) {
      if (!p.work.take()) return false;
      if (v >= p.nodes.size()) return p.invalid("unknown forced root");
      const auto span = p.nodes[v].replies;
      if (!span.count || span.begin > p.rows.size() || span.count > p.rows.size() - span.begin)
        return p.invalid("incomplete forced root responses");
      for (size_t id = span.begin; id < span.begin + span.count; ++id) {
        if (!p.work.take()) return false;
        const auto& row = p.rows[id];
        if (row.node != v || row.pivot_used || row.total == none)
          return p.invalid("invalid forced root response");
        size_t pos[3]{}, count{};
        for (size_t k = 0; k < 3; ++k) {
          const auto mark = row.marks[k];
          if (mark == none) continue;
          if (k != count || k >= p.cap.force_degree || (k && mark <= row.marks[k - 1]))
            return p.invalid("invalid forced support");
          if (!position(mark, pos[k])) return false;
          ++count;
        }
        if (!count) {
          unmarked = cheaper(unmarked, row.total);
        } else if (count == 1) {
          auto& r = p.rights[pos[0]];
          if (row.total < r.cost || (row.total == r.cost && id < r.row)) {
            r.cost = row.total;
            r.row = id;
          }
        } else if (count == 2) {
          auto& value = pair_cost[pair_id(pos[0], pos[1])];
          value = cheaper(value, row.total);
        } else if (row.total < base) {
          if (triple_gain.empty() &&
              (!p.work.take(triples(n)) || !triple_gain.resize(triples(n), p.err))) return false;
          auto& value = triple_gain[triple_id(pos[0], pos[1], pos[2])];
          if (base - row.total > value) value = base - row.total;
        }
      }
    }
    return unmarked == base || p.invalid("inconsistent forced baseline");
  }

  bool pair(right& a, const right& b, uint64_t both) noexcept {
    if (a.cost != base || both == b.single) return true;
    const auto gain = b.single - both;
    if (!checked_add(a.pair_sum, gain, a.pair_sum))
      return fail(p.err, errc::overflow, a.mark, "retained pair saving overflow");
    ++a.pair_count;
    if (gain > a.pair_best || (gain == a.pair_best && b.mark < a.partner)) {
      a.pair_best = gain;
      a.partner = b.mark;
    }
    return true;
  }

  bool optional_pairs() noexcept {
    for (auto& r : p.rights) {
      if (!p.work.take()) return false;
      r.single = cheaper(r.cost, base);
    }
    if (!p.relations.reserve(pairs(n), p.err)) return false;
    for (size_t i = 0; i < n; ++i) {
      auto& a = p.rights[i];
      for (size_t j = i + 1; j < n; ++j) {
        if (!p.work.take(3)) return false;
        auto& b = p.rights[j];
        auto& both = pair_cost[pair_id(i, j)];
        both = cheaper(both, cheaper(a.single, b.single));
        if (!p.relations.push({a.mark, b.mark, a.single, b.single, both}, p.err) ||
            !pair(a, b, both) || !pair(b, a, both)) return false;
      }
    }
    return true;
  }

  bool hidden(right& a, const right& b, const right& c, uint64_t ab, uint64_t ac,
              uint64_t gain) noexcept {
    if (a.cost != base || ab != b.single || ac != c.single) return true;
    if (!checked_add(a.triple_sum, gain, a.triple_sum))
      return fail(p.err, errc::overflow, a.mark, "retained triple saving overflow");
    ++a.triple_count;
    if (gain > a.triple_best || (gain == a.triple_best &&
        (b.mark < a.partner || (b.mark == a.partner && c.mark < a.other)))) {
      a.triple_best = gain;
      a.partner = b.mark;
      a.other = c.mark;
    }
    return true;
  }

  bool hidden_triples() noexcept {
    if (triple_gain.empty()) return true;
    for (size_t k = 2; k < n; ++k) {
      auto& c = p.rights[k];
      for (size_t j = 1; j < k; ++j) {
        auto& b = p.rights[j];
        const auto bc = pair_cost[pair_id(j, k)];
        for (size_t i = 0; i < j; ++i) {
          if (!p.work.take()) return false;
          const auto saving = triple_gain[triple_id(i, j, k)];
          if (!saving) continue;
          auto& a = p.rights[i];
          const auto ab = pair_cost[pair_id(i, j)], ac = pair_cost[pair_id(i, k)];
          // If a cannot help b or c separately, C(b,c) <= C(a,b), C(a,c).
          // Thus a hidden saving requires beating every proper subset and
          // has this same magnitude for each qualifying orientation.
          const auto best_pair = cheaper(ab, cheaper(ac, bc));
          const auto exact = base - saving;
          if (best_pair <= exact) continue;
          const auto gain = best_pair - exact;
          if (!p.work.take(3) ||
              !hidden(a, b, c, ab, ac, gain) ||
              !hidden(b, a, c, ab, bc, gain) ||
              !hidden(c, a, b, ac, bc, gain)) return false;
        }
      }
    }
    return true;
  }

  bool run() noexcept {
    return collect() && optional_pairs() && hidden_triples() && p.work.take(0);
  }
};
} // namespace

bool price_rights(problem& p) noexcept {
  const auto reset = [&] {
    p.relations.clear();
    for (auto& r : p.rights) {
      r.row = r.cost = r.partner = r.other = none;
      r.single = r.pair_sum = r.pair_best = r.pair_count = 0;
      r.triple_sum = r.triple_best = r.triple_count = 0;
    }
  };
  if (p.rights.size() > 128) return p.invalid("oversized forced panel");
  reset();
  if (p.work.take(2 * p.rights.size()) && retention_prices{p}.run()) return true;
  reset();
  return false;
}
} // namespace matsen::larch3::root_detail
