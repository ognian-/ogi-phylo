#include "larch3_root.hpp"
#include "larch3_root_close.hpp"
#include "larch3_root_rank.hpp"

#include <ogi/sort.hpp>

namespace matsen::larch3::root_detail {
namespace {
using wide = __int128_t;

bool range(row_span r, size_t n) noexcept {
  return r.count && r.begin <= n && r.count <= n-r.begin;
}

// Use improvements over the unmarked price throughout the sparse pass.
// A pair can change the implicit result max(gain(a),gain(b)) only if
// its best root reply saves strictly more than both endpoints.
struct point {
  uint64_t id{}, gain{}, extra_votes{}, extra_gain{}, lift{}, complements{};
};
struct edge { uint64_t a{}, b{}, gain{}; };

struct conditional_panel {
  problem& p;
  rank_summary& s;
  size_t limit;
  bool interaction;
  plateau_detail::meter& work{p.work};
  buffer<point> singles{p.memory,true};
  buffer<edge> pairs{p.memory,true};

  template<class T, class Compare>
  bool sort(buffer<T>& values, Compare less) noexcept {
    if (values.size() < 2) return true;
    for (size_t n = values.size(); n; n >>= 1)
      if (!work.take(4*values.size())) return false;
    ogi::heap_sort_in_place(values.begin(),values.end(),less);
    return work.take(0);
  }

  void tally(uint64_t price) noexcept {
    ++s.root_replies;
    s.at_baseline += price <= s.baseline;
    s.at_incumbent += price <= s.incumbent;
    s.near_baseline += price <= s.baseline+1;
    s.near_incumbent += price <= s.incumbent+1;
    if (price < s.cheapest) {
      s.near_cheapest = 1 + (price+1 == s.cheapest ? s.at_cheapest : 0);
      s.at_cheapest = 1;
      s.cheapest = price;
    } else {
      s.at_cheapest += price == s.cheapest;
      s.near_cheapest += price <= s.cheapest+1;
    }
  }

  bool collect() noexcept {
    auto base = none;
    for (auto v : p.roots) {
      if (!work.take()) return false;
      if (v >= p.nodes.size()) return p.invalid("unknown rank probe root");
      const auto span = p.nodes[v].replies;
      if (!range(span,p.rows.size())) return p.invalid("incomplete rank probe chart");
      if (span.count > s.root_width) s.root_width = span.count;
      for (size_t id = span.begin; id < span.begin+span.count; ++id) {
        if (!work.take()) return false;
        const auto& r = p.rows[id];
        const auto a = r.marks[0], b = r.marks[1];
        if (r.node != v || r.total == none || r.pivot_used || r.marks[2] != none ||
            (a != none && a >= p.stats.marks) || (b != none && (b >= p.stats.marks || a >= b)))
          return p.invalid("invalid rank probe reply");
        tally(r.total);
        if (a == none) {
          if (r.total < base) base = r.total;
          continue;
        }
        if (r.total >= s.baseline) continue;
        const auto gain = s.baseline-r.total;
        if (b == none) {
          if (!singles.push({a,gain},p.err)) return false;
        } else if (!singles.push({a},p.err) || !singles.push({b},p.err) ||
                   !pairs.push({a,b,gain},p.err)) return false;
      }
    }
    if (base != s.baseline) return p.invalid("rank probe baseline disagrees with unmarked roots");
    s.root_gain = s.baseline-s.cheapest;
    return true;
  }

  point* find(uint64_t mark) noexcept {
    size_t lo{}, hi = singles.size();
    while (lo < hi) {
      if (!work.take()) return nullptr;
      const auto mid = (lo+hi)/2;
      if (singles[mid].id < mark) lo = mid+1;
      else hi = mid;
    }
    if (lo < singles.size() && singles[lo].id == mark) return &singles[lo];
    p.invalid("missing endpoint of a rank probe pair");
    return nullptr;
  }

  bool collapse() noexcept {
    if (!sort(singles, [](const point& a, const point& b) {
          return a.id == b.id ? a.gain > b.gain : a.id < b.id;
        }) || !sort(pairs, [](const edge& a, const edge& b) {
          if (a.a != b.a) return a.a < b.a;
          if (a.b != b.b) return a.b < b.b;
          return a.gain > b.gain;
        })) return false;
    size_t kept{};
    uint64_t missing{};
    for (auto a : singles) {
      if (!work.take()) return false;
      if (kept && singles[kept-1].id == a.id) continue;
      singles[kept++] = a;
      if (missing == a.id) ++missing;
      s.singles += a.gain > 0;
      if (a.gain > s.single_gain) s.single_gain = a.gain;
    }
    if (!singles.resize(kept,p.err)) return false;
    kept = 0;
    for (auto e : pairs) {
      if (!work.take()) return false;
      if (kept && pairs[kept-1].a == e.a && pairs[kept-1].b == e.b) continue;
      auto* a = find(e.a);
      if (!a) return false;
      auto* b = find(e.b);
      if (!b) return false;
      const auto prior = a->gain > b->gain ? a->gain : b->gain;
      if (e.gain <= prior) continue;
      // The better singleton already votes for the worse singleton.
      // Credit the strict pair price only once in each direction.
      if (!checked_add(a->extra_gain,e.gain-prior,a->extra_gain) ||
          !checked_add(b->extra_gain,e.gain-prior,b->extra_gain))
        return fail(p.err, errc::overflow, e.a, "rank probe pair gains overflow");
      a->extra_votes += b->gain <= a->gain;
      b->extra_votes += a->gain <= b->gain;
      // Positive mixed gains require a strict pair. Their per-endpoint
      // sums cannot exceed the corresponding checked extra_gain sums.
      if (e.gain-a->gain > b->gain) {
        const auto lift = e.gain-a->gain-b->gain;
        a->lift += lift;
        b->lift += lift;
        ++a->complements;
        ++b->complements;
      }
      s.joint_only += prior == 0;
      pairs[kept++] = e;
    }
    s.strict = kept;
    if (!pairs.resize(kept,p.err)) return false;
    // All omitted marks have zero singleton gain and no strict pair.
    // They receive every positive singleton vote, so keep the least ID.
    return missing >= p.stats.marks || singles.push({missing},p.err);
  }

  bool nominate() noexcept {
    if (!sort(singles, [](const point& a, const point& b) {
          return a.gain == b.gain ? a.id < b.id : a.gain > b.gain;
        })) return false;
    wide sum{}, prefix{}, best{};
    size_t first{};
    for (size_t i = 0; i < singles.size(); ++i) {
      if (!work.take()) return false;
      const auto& a = singles[i];
      if (!i || singles[i-1].gain != a.gain) { first = i; prefix = sum; }
      sum += a.gain;
      // Exactly the first 'first' marks have a better singleton score.
      const auto votes = first + a.extra_votes;
      const auto gain = prefix - wide{first}*a.gain + a.extra_gain;
      if (!votes) continue;
      if (interaction && a.lift != s.lift) {
        if (a.lift < s.lift) continue;
      } else if (votes < s.votes || (votes == s.votes &&
                 (gain < best || (gain == best && a.id >= s.hub)))) continue;
      s.hub = a.id;
      s.hub_cost = s.baseline-a.gain;
      s.votes = votes;
      s.lift = a.lift;
      s.complements = a.complements;
      best = gain;
    }
    if (best > none) return fail(p.err,errc::overflow,s.hub,"rank probe vote gain overflow");
    s.vote_gain = uint64_t(best);
    return true;
  }

  // A strict pair can raise an already shortlisted singleton. Updating
  // its entry rather than appending another keeps the top k IDs distinct.
  bool offer(uint64_t id, uint64_t gain) noexcept {
    if (!work.take(1+2*s.count)) return false;
    size_t j{};
    while (j < s.count && s.ids[j] != id) ++j;
    if (j < s.count && gain <= s.gains[j]) return true;
    const auto better = [&](size_t i) {
      return gain > s.gains[i] || (gain == s.gains[i] && id < s.ids[i]);
    };
    if (j == limit) {
      if (!better(j-1)) return true;
      --j;
    } else if (j == s.count) ++s.count;
    while (j && better(j-1)) {
      s.ids[j] = s.ids[j-1];
      s.gains[j] = s.gains[j-1];
      --j;
    }
    s.ids[j] = id;
    s.gains[j] = gain;
    return true;
  }

  bool run() noexcept {
    if (!collect() || !collapse() || !nominate()) return false;
    if (s.hub == none) return true;
    const auto prior = s.baseline-s.hub_cost;
    for (const auto& a : singles) {
      if (!work.take()) return false;
      if (a.gain <= prior) break;
      if (!offer(a.id,a.gain-prior)) return false;
    }
    for (const auto& e : pairs) {
      if (!work.take()) return false;
      if (s.hub == e.a && !offer(e.b,e.gain-prior)) return false;
      if (s.hub == e.b && !offer(e.a,e.gain-prior)) return false;
    }
    return s.count == (s.votes < limit ? s.votes : limit) ||
           p.invalid("rank probe voter count changed");
  }
};

bool matrix(problem& p, rank_summary& s, const expansion& x) noexcept {
  const size_t n = s.count;
  if (!p.work.take(24+n*n)) return false;
  uint64_t one[12]{}, two[12][12]{};
  for (size_t i = 0; i < n; ++i) {
    one[i] = none;
    for (size_t j = 0; j < n; ++j) two[i][j] = none;
  }
  auto hub = none;
  for (auto v : p.roots) {
    if (!p.work.take()) return false;
    const auto span = x.replies[v];
    if (!range(span,p.rows.size())) return p.invalid("invalid conditional rank replies");
    for (size_t id = span.begin; id < span.begin+span.count; ++id) {
      const auto& r = p.rows[id];
      if (!p.work.take(1+2*n)) return false;
      if (r.node != v || r.total == none || r.marks[2] != none ||
          (r.marks[1] != none && r.marks[0] >= r.marks[1]))
        return p.invalid("invalid conditional rank support");
      // The pivot h is free. Include rows that actually omit h too.
      uint64_t* cost = &hub;
      if (r.marks[0] != none) {
        size_t i{}, j{};
        while (i < n && s.ids[i] != r.marks[0]) ++i;
        if (i == n) return p.invalid("rank reply outside the voter panel");
        cost = &one[i];
        if (r.marks[1] != none) {
          while (j < n && s.ids[j] != r.marks[1]) ++j;
          if (j == n) return p.invalid("rank pair outside the voter panel");
          cost = i < j ? &two[i][j] : &two[j][i];
        }
      }
      if (r.total < *cost) *cost = r.total;
    }
  }
  if (hub != s.hub_cost) return p.invalid("rank probe changed the optional hub price");
  for (size_t i = 0; i < n; ++i) {
    if (one[i] >= hub || hub-one[i] != s.gains[i])
      return p.invalid("rank probe changed a singleton saving at the hub");
    s.matrix[i][i] = int64_t(s.gains[i]);
    for (size_t j = i+1; j < n; ++j) {
      auto price = one[i] < one[j] ? one[i] : one[j];
      if (two[i][j] < price) price = two[i][j];
      const auto value = wide{price} - one[i] - one[j] + hub;
      if (value < -wide{__INT64_MAX__} || value > __INT64_MAX__)
        return fail(p.err,errc::overflow,i,"rank matrix entry overflow");
      s.matrix[i][j] = s.matrix[j][i] = int64_t(value);
    }
  }
  return true;
}

bool condition(problem& p, rank_summary& s) noexcept {
  if (!s.count) return true;
  if (s.count == 1) {
    if (!p.work.take()) return false;
    s.matrix[0][0] = int64_t(s.gains[0]);
    s.matrix_work = 1;
    return true;
  }
  closure_scope rollback{p};
  expansion_stats local{};
  expansion x{p,local};
  x.degree = 2;
  x.stats.pivot = s.hub;
  auto start = p.work.spent;
  bool indexed = p.work.take(p.stats.marks) && x.enabled.resize(p.stats.marks,p.err);
  if (indexed) {
    x.enabled[s.hub] = 1;
    for (size_t i = 0; i < s.count; ++i) x.enabled[s.ids[i]] = 1;
    indexed = expansion_dependencies(p,x);
  }
  s.index_work = p.work.spent-start;
  s.active = local.active;
  s.reused = local.reused;
  if (!indexed) return false;
  start = p.work.spent;
  const bool priced = expanded_chart(p,x);
  s.chart_work = p.work.spent-start;
  s.products = local.products;
  s.rows = local.rows;
  s.width = local.width;
  if (!priced) return false;
  start = p.work.spent;
  const bool valid = matrix(p,s,x);
  s.matrix_work = p.work.spent-start;
  return valid;
}

// The first two increments are exact. A third is a pairwise forecast
// only, and the shortlist confers no authority to publish a tree.
bool forecast(problem& p, rank_summary& s) noexcept {
  if (!p.work.take(1+12*s.count)) return false;
  bool used[12]{};
  size_t index[3]{};
  for (size_t k = 0; k < 3; ++k) {
    size_t pick = s.count;
    wide best{};
    for (size_t i = 0; i < s.count; ++i) {
      if (used[i]) continue;
      wide gain = s.gains[i];
      for (size_t j = 0; j < k; ++j) gain -= s.matrix[i][index[j]];
      if (gain > best || (gain > 0 && gain == best && s.ids[i] < s.ids[pick])) {
        best = gain;
        pick = i;
      }
    }
    if (pick == s.count) break;
    if (best > none) return fail(p.err,errc::overflow,k,"rank probe forecast overflow");
    used[pick] = true;
    index[k] = pick;
    s.picks[k] = s.ids[pick];
    s.predicted[k] = uint64_t(best);
    ++s.chosen;
  }
  return true;
}

bool measure(problem& p, size_t panel, rank_summary& s, bool interaction) noexcept {
  if (panel < 2 || panel > 12 || p.cap.forced || p.cap.degree != 2 ||
      p.stats.baseline == none || p.source.total == none || p.stats.baseline > p.source.total)
    return p.invalid("rank probe requires an ordinary degree-two root chart");
  s.baseline = p.stats.baseline;
  s.incumbent = p.source.total;
  auto start = p.work.spent;
  const auto step = [&](bool ok, uint64_t& used) {
    used = p.work.spent-start;
    start = p.work.spent;
    return ok && p.work.take(0);
  };
  if (!step(rank_structure(p,s.cost),s.structure_work) ||
      !step(conditional_panel{p,s,panel,interaction}.run(),s.collect_work)) return false;
  if (s.count && s.gains[0] > __INT64_MAX__)
    return fail(p.err,errc::overflow,s.hub,"rank matrix diagonal overflow");
  if (!condition(p,s)) return false;
  start = p.work.spent;
  if (s.count && !step(forecast(p,s) && rank_spectrum(p,s),s.spectrum_work)) return false;
  return p.work.take(0);
}
} // namespace

bool rank_nominate(problem& p, size_t panel, rank_summary& s) noexcept {
  s = {};
  if (panel < 2 || panel > 12 || p.cap.forced || p.cap.degree != 2 ||
      p.stats.baseline == none || p.source.total == none || p.stats.baseline > p.source.total)
    return p.invalid("voter nomination requires a degree-two root chart");
  s.baseline = p.stats.baseline;
  s.incumbent = p.source.total;
  return conditional_panel{p,s,panel,true}.run() && p.work.take(0);
}

bool rank_probe(problem& p, size_t panel, rank_summary& s, bool interaction) noexcept {
  s = {};
  const auto start = p.work.spent;
  const bool ok = measure(p,panel,s,interaction);
  s.work = p.work.spent-start;
  if (!ok) return false;
  s.complete = true;
  s.stop = !s.count ? "no_hub" : s.count == 1 ? "degenerate" : "complete";
  return true;
}
} // namespace matsen::larch3::root_detail
