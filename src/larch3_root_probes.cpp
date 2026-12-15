#include "larch3_root.hpp"

#include <ogi/io/json_writer.hpp>
#include <ogi/sort.hpp>

namespace matsen::larch3::root_detail {
namespace {

bool choose_two(uint64_t n, uint64_t& pairs) noexcept {
  if (n < 2) { pairs = 0; return true; }
  return (n & 1) ? checked_mul(n, (n - 1) / 2, pairs) : checked_mul(n / 2, n - 1, pairs);
}

struct interaction {
  uint64_t enabled{}, displaced{};
};

// Difference of the two marginal savings from opening b, first with a
// available and then without. All four prices include the reference edge.
interaction effect(const probe& q, uint64_t baseline) noexcept {
  const auto with = q.ca - q.cab, without = baseline - q.cb;
  if (with > without) return {with - without, 0};
  return {0, without - with};
}

void include(probe_effect& out, interaction d) noexcept {
  if (out.enabled < d.enabled) out.enabled = d.enabled;
  if (out.displaced < d.displaced) out.displaced = d.displaced;
}

struct singleton {
  uint64_t cost{};
  unsigned priority{};
};

// Stream either a triangle or a rectangle, one diagonal at a time. This
// gives controls on different marks without allocating the Cartesian product.
struct stream {
  const buffer<uint64_t>& left;
  const buffer<uint64_t>& right;
  size_t shift{&left == &right ? 1u : 0u}, i{};

  bool next(uint64_t& a, uint64_t& b) noexcept {
    if (left.empty() || shift >= right.size()) return false;
    const auto u = left[i], v = right[(i + shift) % right.size()];
    a = u < v ? u : v;
    b = u < v ? v : u;
    ++i;
    if (i == left.size() || (&left == &right && i + shift == left.size())) {
      i = 0;
      ++shift;
    }
    return true;
  }
};

struct prices {
  problem& p;
  const uint64_t baseline{p.stats.baseline};
  buffer<singleton> singles{p.memory, true};
  buffer<probe> exceptions{p.memory, true};
  buffer<uint64_t> improved{p.memory, true}, flat{p.memory, true};

  template<class T, class Compare>
  bool sort(buffer<T>& values, Compare less) noexcept {
    if (values.size() < 2) return true;
    for (size_t n = values.size(); n; n >>= 1)
      if (!p.work.take(4 * values.size())) return false;
    ogi::heap_sort_in_place(values.begin(), values.end(), less);
    return p.work.take(0);
  }

  // The original chart may discard a row only in favor of a response
  // requiring a subset of its contacts. Minimize over subsets AND roots.
  // An absent exact-use row does not imply an infeasible availability set.
  bool collect() noexcept {
    const auto n = p.stats.marks;
    if (baseline == none || n > SIZE_MAX || !p.cap.degree || p.cap.degree > 2)
      return p.invalid("invalid original chart for contact probes");
    if (!p.work.take(n) || !singles.resize(n, p.err) ||
        !p.work.take(n) || !p.effects.resize(n, p.err)) return false;
    for (size_t i = 0; i < n; ++i) {
      if (!p.work.take()) return false;
      singles[i].cost = baseline;
      if (p.cap.degree == 2) p.effects[i].count = n - 1;
    }
    uint64_t best = none;
    for (const auto v : p.roots) {
      if (!p.work.take()) return false;
      if (v >= p.nodes.size()) return p.invalid("invalid contact probe root");
      const auto span = p.nodes[v].replies;
      if (!span.count || span.begin > p.rows.size() || span.count > p.rows.size() - span.begin)
        return p.invalid("missing original contact responses");
      for (size_t i = 0; i < span.count; ++i) {
        if (!p.work.take()) return false;
        const auto& row = p.rows[span.begin + i];
        const auto a = row.marks[0], b = row.marks[1];
        if (row.node != v || row.pivot_used || row.total == none || row.marks[2] != none ||
            (a != none && a >= n) || (b != none && (b >= n || b <= a || p.cap.degree < 2)))
          return p.invalid("invalid original contact response");
        if (a == none) {
          if (best > row.total) best = row.total;
          continue;
        }
        singles[a].priority = 1;
        if (b == none) {
          if (row.total < singles[a].cost) singles[a].cost = row.total;
        } else {
          singles[b].priority = 1;
          if (row.total < baseline && !exceptions.push({a, b, 0, 0, row.total}, p.err)) return false;
        }
      }
    }
    if (best != baseline) return p.invalid("contact probes disagree on unmarked baseline");
    // Previously measured gains influence control sampling only, never prices.
    for (const auto& q : p.offers) {
      if (!p.work.take()) return false;
      if (q.total >= baseline) continue;
      if (!q.count || q.count > 4) return p.invalid("invalid contact probe example");
      for (size_t j = 0; j < q.count; ++j) {
        if (q.marks[j] >= n) return p.invalid("unknown contact probe example");
        singles[q.marks[j]].priority = 2;
      }
    }
    for (size_t i = 0; i < n; ++i) {
      if (!p.work.take()) return false;
      if (singles[i].cost < baseline) {
        ++p.measured.singles;
        if (p.cap.degree == 2 && !improved.push(i, p.err)) return false;
      }
    }
    return true;
  }

  // Apart from pairs that beat BOTH singleton prices, C(ab)=min(C(a),C(b)).
  // Their interaction is the negative of the smaller singleton saving.
  bool collapse() noexcept {
    if (!sort(exceptions, [](const probe& x, const probe& y) {
          if (x.a != y.a) return x.a < y.a;
          if (x.b != y.b) return x.b < y.b;
          return x.cab < y.cab;
        })) return false;
    auto& summary = p.measured;
    if (!choose_two(improved.size(), summary.negative)) return p.stop("too many contact pairs");
    size_t kept{};
    for (auto q : exceptions) {
      if (!p.work.take()) return false;
      if (kept && exceptions[kept-1].a == q.a && exceptions[kept-1].b == q.b) continue;
      q.ca = singles[q.a].cost;
      q.cb = singles[q.b].cost;
      if (q.cab >= q.ca || q.cab >= q.cb) continue;
      exceptions[kept++] = q;
      if (q.ca < baseline && q.cb < baseline) --summary.negative;
      if (q.ca == baseline && q.cb == baseline) ++summary.joint_only;
      const auto d = effect(q, baseline);
      summary.positive += d.enabled != 0;
      summary.negative += d.displaced != 0;
      include(p.effects[q.a], d);
      include(p.effects[q.b], d);
    }
    summary.strict = kept;
    return exceptions.resize(kept, p.err);
  }

  bool exceptional(uint64_t a, uint64_t b, bool& found) noexcept {
    size_t lo{}, hi = exceptions.size();
    while (lo < hi) {
      if (!p.work.take()) return false;
      const auto mid = lo + (hi - lo) / 2;
      const auto& q = exceptions[mid];
      if (q.a < a || (q.a == a && q.b < b)) lo = mid + 1;
      else hi = mid;
    }
    found = lo < exceptions.size() && exceptions[lo].a == a && exceptions[lo].b == b;
    return true;
  }

  bool extrema() noexcept {
    if (!sort(improved, [&](uint64_t a, uint64_t b) {
          const auto ca = singles[a].cost, cb = singles[b].cost;
          return ca != cb ? ca < cb : a < b;
        })) return false;
    // The strongest ordinary substitute is the first nonexception in
    // decreasing gain order. Across all rows each exception can be skipped
    // at most twice. No quadratic scan of the implicit pair table is needed.
    for (auto a : improved) {
      for (auto b : improved) {
        if (!p.work.take()) return false;
        if (a == b) continue;
        bool skip{};
        if (!exceptional(a < b ? a : b, a < b ? b : a, skip)) return false;
        if (skip) continue;
        const auto ca = singles[a].cost, cb = singles[b].cost;
        include(p.effects[a], {0, baseline - (ca > cb ? ca : cb)});
        break;
      }
    }
    return true;
  }

  bool sample() noexcept {
    buffer<size_t> order{p.memory, true};
    if (!p.work.take(exceptions.size()) || !order.resize(exceptions.size(), p.err)) return false;
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    // Show flat-singleton rescues first, then strongest positive interactions.
    // Remaining strict pairs are ordered by price and canonical mark IDs.
    if (!sort(order, [&](size_t i, size_t j) {
          const auto& a = exceptions[i];
          const auto& b = exceptions[j];
          const bool aj = a.ca == baseline && a.cb == baseline;
          const bool bj = b.ca == baseline && b.cb == baseline;
          if (aj != bj) return aj;
          const auto x = effect(a, baseline).enabled, y = effect(b, baseline).enabled;
          if (x != y) return x > y;
          return a.cab != b.cab ? a.cab < b.cab : i < j;
        })) return false;
    for (auto i : order) {
      if (p.probes.size() == p.cap.probes) return true;
      if (!p.work.take() || !p.probes.push(exceptions[i], p.err)) return false;
    }
    if (p.probes.size() == p.cap.probes) return true;
    // Sample neutral examples from measured offers, then surviving root
    // responses, then all other marks, in canonical order within each tier.
    if (!flat.reserve(singles.size() - improved.size(), p.err)) return false;
    for (unsigned tier = 3; tier; --tier) {
      for (size_t i = 0; i < singles.size(); ++i) {
        if (!p.work.take()) return false;
        if (singles[i].cost == baseline && singles[i].priority == tier - 1 &&
            !flat.push(i, p.err)) return false;
      }
    }
    stream controls[]{{improved, improved}, {improved, flat}, {flat, flat}};
    bool progress = true;
    while (progress && p.probes.size() < p.cap.probes) {
      progress = false;
      for (auto& cursor : controls) {
        uint64_t a{}, b{};
        while (cursor.next(a, b)) {
          if (!p.work.take()) return false;
          bool skip{};
          if (!exceptional(a, b, skip)) return false;
          if (skip) continue;
          const auto ca = singles[a].cost, cb = singles[b].cost;
          if (!p.probes.push({a, b, ca, cb, ca < cb ? ca : cb}, p.err)) return false;
          progress = true;
          break;
        }
        if (p.probes.size() == p.cap.probes) break;
      }
    }
    return true;
  }

  bool run() noexcept {
    if (!collect()) return false;
    if (p.cap.degree < 2 || singles.size() < 2) return true;
    uint64_t total{};
    if (!choose_two(singles.size(), total)) return p.stop("too many contact pairs");
    if (!collapse() || !extrema() || !sample()) return false;
    const auto requested = total < p.cap.probes ? total : p.cap.probes;
    return p.probes.size() == requested || p.invalid("incomplete contact probe sample");
  }
};

} // namespace

bool probe_prices(problem& p) noexcept {
  const auto clear = [&] {
    p.measured = {};
    p.probes.clear();
    p.effects.clear();
  };
  clear();
  if (!p.cap.probes) return true;
  if (prices{p}.run() && p.work.take(0)) return true;
  clear();
  return false;
}

bool probe_trace(problem& p, ogi::io::json_writer& j) noexcept {
  uint64_t total{};
  if (!choose_two(p.stats.marks, total)) return p.stop("too many contact pairs");
  const auto available = p.cap.degree == 2 ? total : 0;
  const auto& s = p.measured;
  if (p.effects.size() != p.stats.marks || p.probes.size() > available ||
      s.positive > available || s.negative > available - s.positive)
    return p.invalid("inconsistent contact probe summary");
  const auto base = p.stats.baseline;
  uint64_t positive{}, negative{}, joint{}, strict{}, one{}, flat{};
  for (const auto& q : p.probes) {
    if (!p.work.take()) return false;
    const auto d = effect(q, base);
    positive += d.enabled != 0;
    negative += d.displaced != 0;
    joint += q.ca == base && q.cb == base && q.cab < base;
    strict += q.cab < q.ca && q.cab < q.cb;
    one += (q.ca == base) != (q.cb == base);
    flat += q.cab == base;
  }
  j.key("probes").object().field("scope", "original_chart").field("degree", p.cap.degree)
   .field("baseline", base).field("marks", p.stats.marks).field("limit", p.cap.probes)
   .field("available", available).field("unavailable", total - available)
   .field("singles", s.singles).field("strict", s.strict).field("joint_only", s.joint_only)
   .field("positive", s.positive).field("negative", s.negative)
   .field("neutral", available - s.positive - s.negative)
   .field("sampled", p.probes.size()).field("omitted", available - p.probes.size())
   .field("sample_strict", strict).field("sample_joint_only", joint)
   .field("sample_positive", positive).field("sample_negative", negative)
   .field("sample_neutral", p.probes.size() - positive - negative)
   .field("sample_one_singleton", one).field("sample_flat", flat).key("pairs").array();
  for (const auto& q : p.probes) {
    if (!p.work.take(6)) return false;
    j.array().number(q.a).number(q.b).number(q.ca).number(q.cb).number(q.cab).end();
  }
  // Sparse effects omit zero extrema. Count still covers every other
  // mark for a degree-two chart, including those omitted from the sample.
  j.end().key("effects").array();
  for (size_t i = 0; i < p.effects.size(); ++i) {
    if (!p.work.take()) return false;
    const auto e = p.effects[i];
    if (!e.enabled && !e.displaced) continue;
    if (!p.work.take(5)) return false;
    j.array().number(i).number(e.enabled).number(e.displaced).number(e.count).end();
  }
  j.end().end();
  return p.work.take(0);
}
} // namespace matsen::larch3::root_detail
