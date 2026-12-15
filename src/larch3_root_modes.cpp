#include "larch3_root.hpp"

#include <ogi/sort.hpp>

namespace matsen::larch3::root_detail {
namespace {
using wide = __uint128_t;

// Each paid triple contributes one entry for each seed it contains.
// A quartet contributes its four triples. Repeated entries add, including
// when the same three marks appear under different fourth marks.
struct entry {
  uint64_t first{}, second{}, seed{}, gain{};
};
struct endpoint {
  uint64_t id{}, weight{};
  bool child{};
};

struct ranking {
  problem& p;
  expansion& x;
  plateau_detail::meter& work{p.work};
  buffer<entry> terms{p.memory, true};
  buffer<wide> direction{p.memory, true}, pairs{p.memory, true};
  buffer<endpoint> receivers{p.memory, true};

  template<class T, class Compare>
  bool sort(buffer<T>& values, Compare less) noexcept {
    if (values.size() < 2) return true;
    for (size_t n = values.size(); n; n >>= 1)
      if (!work.take(4 * values.size())) return false;
    ogi::heap_sort_in_place(values.begin(), values.end(), less);
    return work.take(0);
  }

  bool add(wide& value, wide delta) noexcept {
    if (~wide{} - value < delta) return p.stop("root mode arithmetic cap");
    value += delta;
    return true;
  }

  // Keep the exact integer direction until scaling is necessary. A common
  // positive divisor preserves weak order. Round positive components up so
  // that disconnected low-mass modes do not disappear through underflow.
  bool normalize(buffer<wide>& values) noexcept {
    wide high{};
    for (auto v : values) {
      if (!work.take()) return false;
      if (v > high) high = v;
    }
    constexpr wide scale = wide{1} << 40;
    if (high <= scale) return true;
    const auto divisor = 1 + (high - 1) / scale;
    for (auto& v : values) {
      if (!work.take()) return false;
      if (v) v = 1 + (v - 1) / divisor;
    }
    return true;
  }

  // M[i,{a,b}] sums the observed strict whole-tree gain on supports
  // containing i, a and b. Only i needs to be a seed. In particular a pair
  // is a pair of physical marks, not the two endpoint types of one edge.
  bool collect(bool spectral) noexcept {
    if (!work.take(x.seeds.size()) || !direction.resize(x.seeds.size(), p.err)) return false;
    for (size_t i = 0; i < x.seeds.size(); ++i)
      if (x.seeds[i] >= x.catalog.size() || (i && x.seeds[i - 1] >= x.seeds[i]))
        return p.invalid("invalid root mode seeds");
    for (const auto& q : p.offers) {
      if (!work.take()) return false;
      if (q.count < 3 || q.total == none || q.total >= p.stats.baseline) continue;
      if (q.count > 4 || p.stats.baseline == none)
        return p.invalid("invalid priced root support");
      ++x.stats.triples;
      const auto gain = p.stats.baseline - q.total;
      for (size_t i = 0; i < q.count; ++i) {
        if (!work.take()) return false;
        const auto id = q.marks[i];
        if (id >= x.catalog.size() || (i && q.marks[i - 1] >= id))
          return p.invalid("invalid mark in priced root support");
        size_t lo{}, hi = x.seeds.size();
        while (lo < hi) {
          if (!work.take()) return false;
          const auto mid = lo + (hi - lo) / 2;
          if (x.seeds[mid] < id) lo = mid + 1;
          else hi = mid;
        }
        if (lo == x.seeds.size() || x.seeds[lo] != id) continue;
        for (size_t j = 0; j < q.count; ++j) {
          if (i == j) continue;
          for (size_t k = j + 1; k < q.count; ++k) {
            if (i == k) continue;
            if (!work.take() || !add(direction[lo], gain)) return false;
            if (spectral && !terms.push({q.marks[j], q.marks[k], lo, gain}, p.err)) return false;
          }
        }
      }
    }
    return normalize(direction);
  }

  // Compress only the observed unordered pairs. No seed-by-seed Gram
  // matrix, full mark cross product or unpriced support table is built.
  bool spectral() noexcept {
    if (!sort(terms, [](const entry& a, const entry& b) {
          return a.first != b.first ? a.first < b.first : a.second < b.second;
        })) return false;
    size_t columns{};
    for (size_t i = 0; i < terms.size();) {
      const auto a = terms[i].first, b = terms[i].second;
      do {
        if (!work.take()) return false;
        terms[i++].first = columns;
      } while (i < terms.size() && terms[i].first == a && terms[i].second == b);
      ++columns;
    }
    if (!work.take(columns) || !pairs.resize(columns, p.err)) return false;
    // h starts at N(M 1). Each pass applies N(M N(M^T h)). Products
    // are at most 40 + 64 bits, and every accumulated sum is checked.
    for (unsigned iteration = 0; iteration < 6; ++iteration) {
      if (!work.take(columns)) return false;
      for (auto& v : pairs) v = 0;
      for (const auto& t : terms)
        if (!work.take(2) || !add(pairs[t.first], direction[t.seed] * t.gain)) return false;
      if (!normalize(pairs) || !work.take(direction.size())) return false;
      for (auto& v : direction) v = 0;
      for (const auto& t : terms)
        if (!work.take(2) || !add(direction[t.seed], pairs[t.first] * t.gain)) return false;
      if (!normalize(direction)) return false;
      ++x.stats.iterations;
    }
    return true;
  }

  static bool before(const endpoint& a, const endpoint& b) noexcept {
    return a.child != b.child ? a.child < b.child : a.id < b.id;
  }

  bool receive(endpoint key, uint64_t& score) noexcept {
    size_t lo{}, hi = receivers.size();
    while (lo < hi) {
      if (!work.take()) return false;
      const auto mid = lo + (hi - lo) / 2;
      if (before(receivers[mid], key)) lo = mid + 1;
      else hi = mid;
    }
    if (lo < receivers.size() && !before(key, receivers[lo]) &&
        !checked_add(score, receivers[lo].weight, score))
      return p.stop("root mode arithmetic cap");
    return true;
  }

  // The grammar catalogs each (global slot, child) once. A distinct menu
  // edge can therefore share at most one endpoint with any given seed.
  bool decode() noexcept {
    for (size_t i = 0; i < x.seeds.size(); ++i) {
      if (!work.take()) return false;
      if (!direction[i]) continue;
      const auto e = x.catalog[x.seeds[i]];
      const auto mass = uint64_t(direction[i]);
      if (!receivers.push({e.slot, mass, false}, p.err) ||
          !receivers.push({e.child, mass, true}, p.err)) return false;
    }
    if (receivers.empty()) return work.take(0);
    if (!sort(receivers, before)) return false;
    size_t kept{};
    for (const auto e : receivers) {
      if (!work.take()) return false;
      if (!kept || before(receivers[kept - 1], e)) receivers[kept++] = e;
      else {
        auto& sum = receivers[kept - 1].weight;
        if (!checked_add(sum, e.weight, sum)) return p.stop("root mode arithmetic cap");
      }
    }
    if (!receivers.resize(kept, p.err)) return false;
    bool signal{};
    for (auto& candidate : x.menu) {
      if (!work.take()) return false;
      const auto e = x.catalog[candidate.id];
      uint64_t score{};
      if (!receive({e.slot, 0, false}, score) || !receive({e.child, 0, true}, score)) return false;
      candidate.score = score;
      signal |= score != 0;
    }
    if (!signal) {
      if (!work.take(x.menu.size())) return false;
      for (auto& candidate : x.menu) candidate.score = candidate.direct;
    }
    return work.take(0);
  }

  // Project the cubic coefficients off all additive pair effects. A zero
  // entry means no recorded gain in this sample, never an exclusion claim.
  // Compute the row energies without enumerating the absent triples.
  using integer = __int128_t;
  struct moments { integer b{}, sum{}, squares{}, energy{}; };

  bool residual() noexcept {
    const auto n = x.seeds.size();
    if (n < 5 || n > 512 || terms.empty()) return work.take(0);
    // Keep the occurrence with the smallest mark as seed. Sorting by the
    // other pair then seed lets us square the SUM for repeated triples.
    size_t kept{};
    wide weight{};
    for (auto t : terms) {
      if (!work.take()) return false;
      if (x.seeds[t.seed] > t.first) continue;
      uint64_t* ids[]{&t.first, &t.second};
      for (auto* id : ids) {
        size_t lo{}, hi = n;
        while (lo < hi) {
          if (!work.take()) return false;
          const auto mid = lo + (hi - lo) / 2;
          if (x.seeds[mid] < *id) lo = mid + 1;
          else hi = mid;
        }
        if (lo == n || x.seeds[lo] != *id) return work.take(0);
        *id = lo;
      }
      weight += t.gain;
      if (weight > (wide{1} << 58) / (n*n*n)) return work.take(0);
      terms[kept++] = t;
    }
    if (!terms.resize(kept, p.err) || !sort(terms, [](const entry& a, const entry& b) {
          if (a.seed != b.seed) return a.seed < b.seed;
          return a.first != b.first ? a.first < b.first : a.second < b.second;
        })) return false;

    // W = sum of all nonnegative triple weights. |u| <= 9 n^2 W,
    // |sum| <= 9 n^3 W. Below, every signed partial energy fits in
    // 512 (n^3 W)^2 <= 2^125 by the preceding guard.
    buffer<integer> matrix{p.memory,true};
    buffer<moments> rows{p.memory,true};
    if (!work.take(n*n+n) || !matrix.resize(n*n, p.err) || !rows.resize(n, p.err)) return false;
    const auto pair = [&](size_t i, size_t j) -> integer& { return matrix[i*n+j]; };
    kept = 0;
    for (const auto t : terms) {
      if (!work.take(6)) return false;
      pair(t.seed, t.first) += t.gain;
      pair(t.seed, t.second) += t.gain;
      pair(t.first, t.second) += t.gain;
      if (kept && terms[kept-1].seed == t.seed && terms[kept-1].first == t.first &&
          terms[kept-1].second == t.second) terms[kept-1].gain += t.gain;
      else terms[kept++] = t;
    }
    const integer z = 3*n-6, c = z*(2*n-6), scale = c*(n-4);
    for (size_t i = 0; i < n; ++i) {
      if (!work.take(n)) return false;
      integer d{};
      for (size_t j = 0; j < n; ++j) d += i < j ? pair(i,j) : pair(j,i);
      rows[i].b = z*d - 6*integer(weight);
    }
    integer q{};
    for (size_t i = 0; i < n; ++i) {
      if (!work.take(7*n)) return false;
      for (size_t j = i+1; j < n; ++j) {
        const auto u = c*pair(i,j) - rows[i].b - rows[j].b;
        pair(i,j) = pair(j,i) = u;
        rows[i].sum += u;
        rows[j].sum += u;
        rows[i].squares += u*u;
        rows[j].squares += u*u;
        q += u*u;
      }
    }
    // Start with the squared fitted pair sums on ALL triples, then
    // correct only those triples with positive measured coefficients.
    for (size_t i = 0; i < n; ++i) {
      if (!work.take(3*n)) return false;
      auto& r = rows[i];
      r.energy = q + (integer(n)-6)*r.squares + r.sum*r.sum;
      for (size_t j = 0; j < n; ++j) r.energy += 2*pair(i,j)*rows[j].sum;
    }
    for (size_t j = 0; j < kept; ++j) {
      if (!work.take(8)) return false;
      const auto t = terms[j];
      const auto y = scale*t.gain;
      const auto fit = pair(t.seed,t.first) + pair(t.seed,t.second) + pair(t.first,t.second);
      const auto correction = y*(y-2*fit);
      rows[t.seed].energy += correction;
      rows[t.first].energy += correction;
      rows[t.second].energy += correction;
    }
    return fan_scores(rows);
  }

  // A role is one global slot or one child. Share a seed's mass equally
  // among its neighbors at each role, using a common exact denominator.
  bool fan_scores(const buffer<moments>& rows) noexcept {
    for (size_t i = 0; i < rows.size(); ++i) {
      if (!work.take()) return false;
      if (rows[i].energy < 0) return p.invalid("negative root residual energy");
      if (rows[i].energy > integer(none)) return work.take(0);
      const auto a = x.catalog[x.seeds[i]];
      const auto v = uint64_t(rows[i].energy);
      if (!receivers.push({a.slot,v,false}, p.err) || !receivers.push({a.child,v,true}, p.err))
        return false;
    }
    if (!sort(receivers, before)) return false;
    size_t kept{};
    for (const auto e : receivers) {
      if (!work.take()) return false;
      if (!kept || before(receivers[kept-1],e)) receivers[kept++] = e;
      else {
        auto& sum = receivers[kept-1].weight;
        if (!checked_add(sum,e.weight,sum)) return work.take(0);
      }
    }
    buffer<uint64_t> fan{p.memory,true}, scores{p.memory,true};
    if (!work.take(kept+x.menu.size()) || !fan.resize(kept,p.err) ||
        !scores.resize(x.menu.size(),p.err)) return false;
    uint64_t denominator = 1;
    bool signal{};
    for (unsigned pass = 0; pass < 2; ++pass) {
      for (size_t i = 0; i < x.menu.size(); ++i) {
        const auto edge = x.catalog[x.menu[i].id];
        const endpoint keys[]{{edge.slot,0,false}, {edge.child,0,true}};
        for (auto key : keys) {
          size_t lo{}, hi = kept;
          while (lo < hi) {
            if (!work.take()) return false;
            const auto mid = lo + (hi - lo)/2;
            if (before(receivers[mid],key)) lo = mid + 1;
            else hi = mid;
          }
          if (lo == kept || before(key,receivers[lo])) continue;
          if (!pass) ++fan[lo];
          else {
            const auto v = wide(receivers[lo].weight)*(denominator/fan[lo]) + scores[i];
            if (v > none) return work.take(0);
            scores[i] = uint64_t(v);
            signal |= v != 0;
          }
        }
      }
      if (!pass) for (auto f : fan) {
        if (!f) continue;
        auto a = f, b = denominator;
        while (b) {
          if (!work.take()) return false;
          const auto r = a%b;
          a = b;
          b = r;
        }
        if (f/a > (1ULL<<20)/denominator) return work.take(0);
        denominator *= f/a;
      }
    }
    if (!signal) return work.take(0);
    if (!work.take(x.menu.size())) return false;
    for (size_t i = 0; i < scores.size(); ++i) x.menu[i].score = scores[i];
    x.stats.residual_used = true;
    return work.take(0);
  }

  bool run() noexcept {
    x.stats.residual_used = false;
    x.stats.triples = x.stats.iterations = 0;
    for (auto& candidate : x.menu) {
      if (!work.take()) return false;
      if (candidate.id >= x.catalog.size()) return p.invalid("invalid root mode neighbor");
      candidate.score = candidate.direct;
    }
    if (p.cap.order == expansion_order::residual) return collect(true) && residual();
    const bool lifted = p.cap.order == expansion_order::spectral;
    if (!lifted && p.cap.order != expansion_order::contraction) return work.take(0);
    if (!collect(lifted)) return false;
    if (lifted && !terms.empty() && !spectral()) return false;
    return decode();
  }
};
} // namespace

bool rank_expansion(problem& p, expansion& x) noexcept {
  return ranking{p, x}.run();
}

} // namespace matsen::larch3::root_detail
