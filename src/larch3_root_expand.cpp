#include "larch3_root.hpp"

#include <ogi/sort.hpp>

namespace matsen::larch3::root_detail {
namespace {

template<class T, class Less>
bool order_rows(problem& p, buffer<T>& rows, Less less) noexcept {
  if (rows.size() < 2) return true;
  for (size_t n = rows.size(); n; n >>= 1)
    if (!p.work.take(4 * rows.size())) return false;
  ogi::heap_sort_in_place(rows.begin(), rows.end(), less);
  return p.work.take(0);
}

struct measurement {
  uint64_t marks[4]{none, none, none, none}, total{};
};

bool same(const measurement& a, const measurement& b) noexcept {
  for (size_t i = 0; i < 4; ++i)
    if (a.marks[i] != b.marks[i]) return false;
  return true;
}

struct tally {
  uint64_t frequency{}, singleton_gain{}, degree{};
};

bool seeds(problem& p, expansion& x) noexcept {
  const auto base = p.stats.baseline;
  if (base == none || p.stats.marks > SIZE_MAX) return p.invalid("invalid expansion baseline or catalog");
  buffer<measurement> prices{p.memory, true};
  auto record = [&](const uint64_t* marks, size_t count, uint64_t total) {
    if (!p.work.take()) return false;
    if (total >= base) return true; // Includes rejected recipes with no measured total.
    if (!count || count > 4) return p.invalid("invalid measured expansion support");
    measurement row;
    row.total = total;
    for (size_t i = 0; i < count; ++i) {
      if (marks[i] >= p.stats.marks || (i && marks[i] <= marks[i-1]))
        return p.invalid("invalid measured expansion mark");
      row.marks[i] = marks[i];
    }
    return prices.push(row, p.err);
  };
  for (const auto& q : p.offers)
    if (!record(q.marks, q.count, q.total)) return false;
  if (p.stats.exact_row != none) {
    if (p.stats.exact_row >= p.rows.size()) return p.invalid("invalid exact expansion trace");
    const auto& row = p.rows[p.stats.exact_row];
    size_t count{};
    for (auto id : row.marks) count += id != none;
    if (!record(row.marks, count, row.total)) return false;
  }
  if (prices.empty()) return true;

  // A better exact fallback can use the same support as an offer. Give
  // each distinct support one vote and keep its cheapest measured price.
  if (!order_rows(p, prices, [](const measurement& a, const measurement& b) {
        for (size_t i = 0; i < 4; ++i)
          if (a.marks[i] != b.marks[i]) return a.marks[i] < b.marks[i];
        return a.total < b.total;
      })) return false;
  buffer<tally> counts{p.memory, true};
  if (!p.work.take(p.stats.marks) || !counts.resize(p.stats.marks, p.err)) return false;
  size_t kept{};
  for (const auto& r : prices) {
    if (!p.work.take()) return false;
    if (kept && same(r, prices[kept-1])) continue;
    for (auto id : r.marks)
      if (id != none) ++counts[id].frequency;
    if (r.marks[1] == none) counts[r.marks[0]].singleton_gain = base - r.total;
    prices[kept++] = r;
  }

  for (size_t i = 0; i < kept; ++i) {
    if (!p.work.take()) return false;
    const auto& r = prices[i];
    if (r.marks[1] == none || r.marks[2] != none) continue;
    auto& a = counts[r.marks[0]];
    auto& b = counts[r.marks[1]];
    const auto gain = base - r.total;
    // A positive mixed saving beats the sum of singleton savings.
    // Missing singletons have zero gain. Subtract to avoid overflow.
    if (gain > a.singleton_gain && gain - a.singleton_gain > b.singleton_gain) {
      ++x.stats.positive_pairs;
      ++a.degree;
      ++b.degree;
    }
  }
  uint64_t best{};
  for (size_t id = 0; id < counts.size(); ++id) {
    if (!p.work.take()) return false;
    const auto& t = counts[id];
    if (!t.frequency) continue;
    if (!x.seeds.push(id, p.err)) return false;
    const auto value = x.stats.positive_pairs ? t.degree : t.frequency;
    if (value > best) {
      best = value;
      x.stats.pivot = id;
    }
  }
  x.stats.seeds = x.seeds.size();
  return true;
}

// SplitMix64 keyed by the original contact ID, independent of traversal order.
uint64_t random_score(uint64_t seed, uint64_t id) noexcept {
  auto z = seed + id + 0x9e3779b97f4a7c15ULL;
  z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
  z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
  return z ^ (z >> 31);
}

bool neighbors(problem& p, expansion& x) noexcept {
  buffer<uint64_t> slots{p.memory, true}, children{p.memory, true};
  if (!p.work.take(p.slots.size()) || !slots.resize(p.slots.size(), p.err) ||
      !p.work.take(p.nodes.size()) || !children.resize(p.nodes.size(), p.err) ||
      !p.work.take(p.stats.marks) || !x.enabled.resize(p.stats.marks, p.err) ||
      !p.work.take(p.stats.marks) || !x.catalog.resize(p.stats.marks, p.err)) return false;
  for (auto& entry : x.catalog) {
    if (!p.work.take()) return false;
    entry.slot = none;
  }
  for (auto id : x.seeds) {
    if (!p.work.take()) return false;
    x.enabled[id] = 1;
  }
  for (size_t s = 0; s < p.slots.size(); ++s) {
    if (!p.work.take()) return false;
    const auto span = p.slots[s];
    if (span.begin > p.alternatives.size() || span.count > p.alternatives.size() - span.begin)
      return p.invalid("invalid expansion slot range");
    for (size_t i = 0; i < span.count; ++i) {
      if (!p.work.take()) return false;
      const auto a = p.alternatives[span.begin + i];
      if (a.child >= p.nodes.size() || (i && a.child <= p.alternatives[span.begin + i - 1].child))
        return p.invalid("invalid expansion child order");
      if (a.mark == none) continue;
      if (a.mark >= p.stats.marks || x.catalog[a.mark].slot != none)
        return p.invalid("invalid or duplicate expansion contact");
      x.catalog[a.mark] = {s, a.child};
      if (x.enabled[a.mark]) {
        ++slots[s];
        ++children[a.child];
      }
    }
  }
  // The slot includes its owning partition. Its alternatives are unique
  // by child, so an unseen contact cannot match a seed on both endpoints.
  for (size_t id = 0; id < x.catalog.size(); ++id) {
    if (!p.work.take()) return false;
    const auto a = x.catalog[id];
    if (a.slot == none) return p.invalid("incomplete expansion catalog");
    if (x.enabled[id]) continue;
    const auto direct = slots[a.slot] + children[a.child];
    if (!direct) continue;
    const auto score = p.cap.order == expansion_order::random ? random_score(p.cap.seed, id) : direct;
    if (!x.menu.push({id, direct, score}, p.err)) return false;
  }
  x.stats.neighbors = x.menu.size();
  return true;
}

bool select(problem& p, expansion& x) noexcept {
  if (!p.work.take(0) || !seeds(p, x)) return false;
  if (x.seeds.empty()) return true;
  if (!neighbors(p, x)) return false;
  if (!x.menu.empty() && p.cap.additions &&
      (p.cap.order == expansion_order::contraction || p.cap.order == expansion_order::spectral ||
       p.cap.order == expansion_order::residual || p.cap.order == expansion_order::temporal)) {
    const auto start = p.work.spent;
    const bool ranked = p.cap.order == expansion_order::temporal ? history_rank(p, x) : rank_expansion(p, x);
    x.stats.mode_work = p.work.spent - start;
    if (!ranked) return false;
  }
  if (!order_rows(p, x.menu, [](const neighbor& a, const neighbor& b) {
        if (a.score != b.score) return a.score > b.score;
        if (a.direct != b.direct) return a.direct > b.direct;
        return a.id < b.id;
      })) return false;
  for (const auto& item : x.menu) {
    if (x.stats.added == p.cap.additions) break;
    if (!p.work.take()) return false;
    x.enabled[item.id] = 1;
    ++x.stats.added;
  }
  return p.work.take(0);
}
} // namespace

bool select_expansion(problem& p, expansion& x) noexcept {
  const auto clear = [&] {
    x.catalog.clear();
    x.enabled.clear();
    x.seeds.clear();
    x.menu.clear();
    x.stats.pivot = none;
    x.stats.seeds = x.stats.neighbors = x.stats.added = x.stats.positive_pairs = 0;
    x.stats.triples = x.stats.iterations = 0;
    x.stats.residual_used = false;
  };
  clear();
  x.stats.mode_work = 0;
  if (select(p, x)) return true;
  clear();
  return false;
}
} // namespace matsen::larch3::root_detail
