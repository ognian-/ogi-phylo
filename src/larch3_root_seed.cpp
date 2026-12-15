#include "larch3_root.hpp"

#include <ogi/sort.hpp>

namespace matsen::larch3::root_detail {
namespace {
struct contact {
  uint64_t slot{none}, global{none}, local{none}, root{none};
  bool picked{};
};

struct support {
  uint64_t a{}, b{}, baseline{}, total{}, margin{};
  unsigned tier{};
  bool global{};
};

bool earlier(const support& a, const support& b) noexcept {
  if (a.tier != b.tier) return a.tier < b.tier;
  // A conditional improvement on a cheap competing root can participate
  // in a higher-order win even when it loses to the global baseline.
  if (a.baseline != b.baseline) return a.baseline < b.baseline;
  if (a.margin != b.margin) return a.margin > b.margin;
  if (a.total != b.total) return a.total < b.total;
  return a.a != b.a ? a.a < b.a : a.b < b.b;
}

struct pilot {
  problem& p;
  buffer<contact> marks{p.memory,true};
  buffer<uint8_t> occupied{p.memory,true};
  buffer<support> choices{p.memory,true};
  buffer<uint64_t> selected{p.memory,true};

  bool catalog() noexcept {
    if (!p.work.take(p.stats.marks) || !marks.resize(p.stats.marks,p.err) ||
        !p.work.take(p.slots.size()) || !occupied.resize(p.slots.size(),p.err)) return false;
    size_t count{};
    for (size_t s = 0; s < p.slots.size(); ++s) {
      const auto span = p.slots[s];
      if (!p.work.take(1 + span.count)) return false;
      for (size_t i = 0; i < span.count; ++i) {
        const auto m = p.alternatives[span.begin+i].mark;
        if (m == none) continue;
        if (m >= marks.size() || marks[m].slot != none) return p.invalid("invalid pilot mark");
        marks[m].slot = s;
        ++count;
      }
    }
    return count == marks.size() || p.invalid("incomplete pilot catalog");
  }

  // At a fixed root minimize over subsets of each support of size <= 2.
  // Optional prices cannot distinguish a neutral singleton from an uphill
  // one. Only the subsequent exact-use chart can authorize either.
  bool collect(uint64_t v) noexcept {
    const auto span = p.nodes[v].replies;
    if (!p.work.take(1 + 2 * span.count)) return false;
    uint64_t base = none;
    for (size_t j = 0; j < span.count; ++j) {
      const auto& r = p.rows[span.begin+j];
      const auto a = r.marks[0], b = r.marks[1];
      if (r.total == none || r.pivot_used || r.marks[2] != none ||
          (a != none && a >= marks.size()) || (b != none && (a >= b || b >= marks.size())))
        return p.invalid("invalid pilot support");
      if (a == none) {
        if (base > r.total) base = r.total;
      } else if (b == none) {
        auto& m = marks[a];
        if (m.global > r.total) m.global = r.total;
        if (m.root != v || m.local > r.total) m.local = r.total;
        m.root = v;
      }
    }
    if (base == none) return p.invalid("missing pilot root baseline");
    const auto price = [&](uint64_t id) {
      const auto& m = marks[id];
      return m.root == v && m.local < base ? m.local : base;
    };
    for (size_t j = 0; j < span.count; ++j) {
      const auto& r = p.rows[span.begin+j];
      const auto a = r.marks[0], b = r.marks[1];
      if (a == none || r.total >= base) continue;
      auto smaller = base;
      if (b != none) {
        const auto ca = price(a), cb = price(b);
        smaller = ca < cb ? ca : cb;
        if (r.total >= smaller) continue;
      }
      if (!choices.push({a,b,base,r.total,smaller-r.total},p.err)) return false;
    }
    return true;
  }

  template<class Compare>
  bool sort(Compare less) noexcept {
    if (choices.size() < 2) return true;
    for (size_t n = choices.size(); n; n >>= 1)
      if (!p.work.take(4 * choices.size())) return false;
    ogi::heap_sort_in_place(choices.begin(),choices.end(),less);
    return p.work.take(0);
  }

  bool rank(uint64_t& pairs) noexcept {
    const auto base = p.stats.baseline;
    for (auto& s : choices) {
      if (!p.work.take()) return false;
      const auto a = marks[s.a].global, b = s.b == none ? none : marks[s.b].global;
      s.global = s.total < base && (s.b == none || (s.total < a && s.total < b));
      const bool flat = a >= base || (s.b != none && b >= base);
      // First cover strict all-root pairs with a potentially uphill end.
      // Then take local alternatives on successive roots. Already winning
      // singles and their combinations are fallback partners.
      s.tier = flat ? (s.global ? 0u : 1u) : 2u;
      if (s.global) {
        s.baseline = base;
        auto smaller = base;
        if (s.b != none) {
          if (a < smaller) smaller = a;
          if (b < smaller) smaller = b;
        }
        s.margin = smaller - s.total;
      }
    }
    if (!sort([](const support& a, const support& b) {
          if (a.a != b.a) return a.a < b.a;
          if (a.b != b.b) return a.b < b.b;
          // A local improvement at another root can have a larger
          // conditional margin yet miss the all-root strict threshold.
          if (a.global != b.global) return a.global;
          return earlier(a,b);
        })) return false;
    size_t n{};
    for (const auto& s : choices) {
      if (!p.work.take()) return false;
      if (n && choices[n-1].a == s.a && choices[n-1].b == s.b) continue;
      choices[n++] = s;
      pairs += s.b != none && s.global;
    }
    return choices.resize(n,p.err) && sort(earlier);
  }

  // Keep whole supports. At equal tier and root cost prefer new physical
  // slots. A hub already in the panel can serve many different partners.
  bool select() noexcept {
    const auto k = p.cap.panel;
    for (size_t begin = 0; begin < choices.size() && selected.size() < k;) {
      size_t end = begin + 1;
      while (end < choices.size() && choices[end].tier == choices[begin].tier &&
             choices[end].baseline == choices[begin].baseline) {
        if (!p.work.take()) return false;
        ++end;
      }
      for (unsigned pass = 0; pass < 2; ++pass) {
        for (size_t i = begin; i < end && selected.size() < k; ++i) {
          if (!p.work.take(5)) return false;
          const uint64_t ids[]{choices[i].a, choices[i].b};
          unsigned needed{};
          bool repeat{};
          for (auto m : ids) if (m != none && !marks[m].picked) {
            ++needed;
            repeat |= occupied[marks[m].slot] != 0;
          }
          if ((!pass && repeat) || needed > k - selected.size()) continue;
          for (auto m : ids) if (m != none && !marks[m].picked) {
            if (!selected.push(m,p.err)) return false;
            marks[m].picked = true;
            occupied[marks[m].slot] = 1;
          }
        }
      }
      begin = end;
    }
    return p.work.take(0);
  }
};

void exchange_grammar(problem& a, problem& b) noexcept {
  ogi::swap(a.slots,b.slots);
  ogi::swap(a.alternatives,b.alternatives);
  ogi::swap(a.order,b.order);
  ogi::swap(a.roots,b.roots);
}
} // namespace

bool support_panel(problem& p, buffer<uint64_t>& out) noexcept {
  if (!p.cap.panel || p.cap.panel > 128) return p.invalid("invalid pilot panel size");
  auto cap = p.cap;
  cap.forced = false;
  cap.degree = 2;
  result stats{};
  stats.marks = p.stats.marks;
  problem q{p.source,p.leaves,cap,stats,p.memory,p.work};
  // Only the nodes acquire reply spans. Copy them so even an interrupted
  // pilot can never leave a stale reference into its temporary row store.
  if (!p.work.take(p.nodes.size()) || !q.nodes.resize(p.nodes.size(),p.err)) return false;
  for (size_t i = 0; i < p.nodes.size(); ++i) q.nodes[i] = p.nodes[i];
  pilot scan{q};
  exchange_grammar(p,q);
  bool ok = chart(q) && scan.catalog();
  if (ok) {
    for (auto root : q.roots)
      if (!scan.collect(root)) { ok = false; break; }
  }
  exchange_grammar(p,q);
  p.stats.seed_products = stats.products;
  p.stats.seed_rows = stats.rows;
  p.stats.seed_width = stats.width;
  uint64_t pairs{};
  if (!ok || !scan.rank(pairs) || !scan.select()) return false;
  p.stats.seed_pairs = pairs;
  ogi::swap(out,scan.selected);
  return true;
}
} // namespace matsen::larch3::root_detail
