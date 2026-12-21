#include "topology_family_marked.hpp"

namespace matsen::larch3::family_commands {
namespace {

constexpr size_t order = 9;
constexpr size_t limit = 63;
constexpr uint64_t bit(size_t k) noexcept { return uint64_t{1} << k; }
constexpr size_t size(uint64_t x) noexcept { return size_t(__builtin_popcountll(x)); }
struct polynomial { natural c[order + 1]{}; };
struct event {
  size_t at{};
  uint64_t side{};
  size_t weight{};
  polynomial value{};
};
struct vertex {
  uint64_t mask{}, ports[limit]{};
  size_t degree{};
  natural outside{};
};
struct atom {
  uint64_t mask[3]{};
  size_t rank{}, second{SIZE_MAX}, entry{SIZE_MAX};
};
struct exception { natural ways{}; size_t site{}; };

struct trial {
  marked_panel& parent;
  size_t box, cls;
  symbolic_masks need, ban;
  cross_panel& panel{parent.panel};
  regional_cache& local{parent.local};
  run& job{local.job};
  topology_bound_meter& work{job.work};
  error& err{job.err};
  family_math math{job.memory, work, job.opts.max_limbs, 0, err};
  byte_sink sink{parent.sink};
  size_t width{panel.width};
  buffer<vertex> nodes{job.memory, true};
  buffer<event> events{job.memory, true};
  buffer<exception> exceptions{job.memory, true};
  buffer<uint64_t> forbidden{job.memory, true};
  atom leaves[limit]{};
  size_t count{}, largest{}, asked{}, blocked{}, omitted{};
  natural trees[limit + 1]{}, interiors{}, total{};
  uint64_t base{panel.score(cls - 1)};

  bool invalid(const char* label) noexcept { return fail(err, errc::invalid_graph, box, label); }
  bool scale(natural n, uint64_t k, natural& out) noexcept {
    natural term{};
    return math.literal(k, term) && math.mul(n, term, out);
  }
  template <class T>
  bool push(buffer<T>& v, T x) noexcept { return panel.push(v, x); }

  // Every chosen region is one indivisible port, as is each remaining
  // required cherry. Never identify ports merely by their observations.
  bool prepare(const size_t* entries, size_t length) noexcept {
    uint64_t occupied[3]{};
    const auto contains = [&](size_t i) noexcept { return occupied[i / 64] & bit(i % 64); };
    auto add = [&](size_t i, size_t second, size_t entry) noexcept {
      if (count >= limit) return invalid("more than 63 marked junction terminals");
      auto& a = leaves[count++];
      a.rank = i;
      a.second = second;
      a.entry = entry;
      if (entry != SIZE_MAX) {
        const auto& e = local.entries[entry];
        const auto& chart = local.charts[e.chart];
        uint64_t least = UINT64_MAX;
        if (!work.take(e.count + chart.tips)) return false;
        for (size_t j = e.begin; j < e.begin + e.count; ++j)
          if (local.rows[j].keep && local.rows[j].score < least) least = local.rows[j].score;
        if (!e.kept || least == UINT64_MAX || !checked_add(base, least, base) ||
            !scale(interiors, e.kept, interiors)) return false;
        for (size_t t = 0; t < chart.tips; ++t) {
          const auto r = chart.ranks[t];
          a.mask[r / 64] |= bit(r % 64);
        }
      } else {
        a.mask[i / 64] = bit(i % 64);
        if (second != SIZE_MAX) a.mask[second / 64] |= bit(second % 64);
      }
      for (size_t w = 0; w < width; ++w) {
        if ((a.mask[w] & occupied[w]) || (a.mask[w] & ~panel.cut[w])) return invalid("invalid marked port");
        occupied[w] |= a.mask[w];
      }
      return true;
    };
    if (!math.one(interiors) || !work.take(need.count * width + panel.input.leaves)) return false;
    for (size_t i = 0; i < length; ++i)
      if (!add(0, SIZE_MAX, entries[i])) return false;
    for (size_t i = 0; i < need.count; ++i) {
      size_t a[2]{}, n{};
      for (size_t w = 0; w < width && n <= 2; ++w)
        for (auto v = need.data[i * width + w]; v && n <= 2; v &= v - 1) {
          if (n < 2) a[n] = w * 64 + size_t(__builtin_ctzll(v));
          ++n;
        }
      if (n == 2 && !contains(a[0]) && !add(a[0], a[1], SIZE_MAX)) return false;
    }
    for (size_t i = 0; i < panel.input.leaves; ++i)
      if ((panel.cut[i / 64] & bit(i % 64)) && !contains(i) && !add(i, SIZE_MAX, SIZE_MAX))
        return false;
    if (count < 2) return invalid("no unresolved junction");
    for (unsigned list = 0; list < 2; ++list) {
      const auto input = list ? ban : need;
      for (size_t i = 0; i < input.count; ++i) {
        if (!work.take(width * count)) return false;
        uint64_t set{};
        for (size_t k = 0; k < count; ++k) {
          bool whole = true;
          for (size_t w = 0; w < width; ++w)
            whole &= !(leaves[k].mask[w] & ~input.data[i * width + w]);
          if (whole) set |= bit(k);
        }
        if (size(set) < 2) continue;
        if (list) {
          if (!push(forbidden, set)) return false;
        } else if (!push(nodes, vertex{set})) return false;
      }
    }
    if (nodes.empty()) return invalid("missing marked junction");
    if (!math.one(trees[1])) return false;
    for (size_t k = 2; k <= count; ++k)
      if (!scale(trees[k - 1], 2 * k - 3, trees[k])) return false;
    size_t branches{};
    for (auto& v : nodes) {
      auto free = v.mask;
      if (!work.take(count + nodes.size() * nodes.size())) return false;
      for (const auto& u : nodes) {
        if (v.mask == u.mask || (v.mask & u.mask) != u.mask) continue;
        bool direct = true;
        for (const auto& w : nodes)
          if (w.mask != u.mask && w.mask != v.mask && (v.mask & w.mask) == w.mask &&
              (w.mask & u.mask) == u.mask) direct = false;
        if (direct) {
          if (u.mask & ~free) return invalid("overlapping child slots");
          v.ports[v.degree++] = u.mask;
          free ^= u.mask;
        }
      }
      for (; free; free &= free - 1) v.ports[v.degree++] = free & -free;
      if (v.degree < 2) return invalid("unary skeleton");
      branches += v.degree - 1;
      if (v.degree > nodes[largest].degree) largest = size_t(&v - nodes.data());
    }
    if (branches != count - 1) return invalid("incomplete skeleton");
    auto& big = nodes[largest];
    if (!math.one(big.outside)) return false;
    for (auto& v : nodes)
      if (&v != &big && !math.mul(big.outside, trees[v.degree], big.outside)) return false;
    return math.mul(big.outside, trees[big.degree], total);
  }

  // If a nonconstant site costs one on the skeleton, a directed edge
  // separates its two colours. Wildcards may choose either side. An edge
  // inside a required child cannot split a different required child.
  bool locate(uint64_t side, bool& free) noexcept {
    if (size(side) < 2) { free = true; return true; }
    if (!work.take(forbidden.size() + nodes.size() + count)) return false;
    for (auto b : forbidden) if (b == side) return true;
    for (const auto& v : nodes) {
      if (v.mask == side) { free = true; return true; }
      if ((side & v.mask) != side) continue;
      uint64_t slots{};
      bool complete = true;
      for (size_t j = 0; j < v.degree; ++j) {
        if ((side & v.ports[j]) == v.ports[j]) slots |= bit(j);
        else if (side & v.ports[j]) complete = false;
      }
      if (!complete) continue;
      if (size(slots) < 2) continue;
      const auto other = (v.degree == 63 ? UINT64_MAX : bit(v.degree + 1) - 1) ^ slots;
      if (size(slots) > size(other)) slots = other;
      return push(events, event{size_t(&v - nodes.data()), slots, 1});
    }
    return true; // crosses an existing requirement
  }

  // Delete every ambiguous port and all but one representative of each
  // incident branch. On the induced unrooted tree a score <= 2 has one
  // colour on one or two pendant sides. Dropping bans here is conservative.
  bool rare(size_t site, const uint8_t* masks) noexcept {
    const auto& v = nodes[largest];
    if (!work.take(count + v.degree + 8)) return false;
    size_t freq[16]{};
    for (size_t j = 0; j < v.degree; ++j) ++freq[masks[__builtin_ctzll(v.ports[j])]];
    ++freq[masks[count]];
    size_t a{}, b{};
    for (unsigned j = 1; j <= 8; j *= 2) {
      if (freq[j] > a) { b = a; a = freq[j]; }
      else if (freq[j] > b) b = freq[j];
    }
    if (b < 5) return true;
    natural volume{};
    if (!math.mul(trees[a], trees[b], volume) || !scale(volume, 2 * (a + b) - 5, volume))
      return false;
    for (size_t j = a + b; j <= v.degree; ++j)
      if (!scale(volume, 2 * j - 3, volume)) return false;
    if (!math.mul(volume, v.outside, volume) || !push(exceptions, exception{volume, site})) return false;
    for (size_t i = exceptions.size() - 1; i; --i) {
      int cmp{};
      if (!math.compare(exceptions[i - 1].ways, volume, cmp)) return false;
      if (cmp <= 0) break;
      const auto temp = exceptions[i - 1];
      exceptions[i - 1] = exceptions[i];
      exceptions[i] = temp;
    }
    return true;
  }

  bool columns() noexcept {
    for (size_t s = 0; s < panel.input.sites; ++s) {
      const auto& col = panel.input.columns[s];
      if (!work.take(2 * count + col.size + panel.input.leaves)) return false;
      uint8_t observations[192]{}, masks[limit + 1]{};
      for (size_t k = 0; k < panel.input.leaves; ++k) observations[k] = col.reference_mask;
      for (size_t k = 0; k < col.size; ++k)
        observations[col.deviations[k].leaf] = col.deviations[k].mask;
      masks[count] = panel.state(cls - 1, s);
      if (!masks[count]) masks[count] = col.reference_mask;
      unsigned common = masks[count];
      for (size_t k = 0; k < count; ++k) {
        const auto& a = leaves[k];
        unsigned z = observations[a.rank];
        if (a.entry != SIZE_MAX) {
          z = 0;
          const auto& e = local.entries[a.entry];
          const auto& ch = local.charts[e.chart];
          if (!work.take(1 + e.count)) return false;
          // Constant columns are common to every row. On variable columns
          // only surviving root masks may contribute.
          size_t lo{}, hi = ch.variable;
          while (lo < hi) {
            const size_t j = lo + (hi - lo) / 2;
            if (local.columns[ch.columns + j] < s) lo = j + 1;
            else hi = j;
          }
          if (lo == ch.variable || local.columns[ch.columns + lo] != s)
            z = observations[ch.ranks[0]];
          else
            for (size_t j = e.begin; j < e.begin + e.count; ++j)
              if (local.rows[j].keep) z |= local.states[local.nodes[local.rows[j].node].states + lo];
        } else if (a.second != SIZE_MAX) {
          const auto other = observations[a.second];
          if (z & other) z &= other;
          else { z |= other; ++base; }
        }
        if (!z || z > 15) return invalid("empty marked port");
        masks[k] = uint8_t(z);
        common &= z;
      }
      if (common) continue;
      if (!work.take(15 * (count + 1))) return false;
      size_t least = 4;
      for (unsigned u = 1; u < 16; ++u) {
        if (size(u) >= least) continue;
        bool hits = true;
        for (size_t i = 0; i <= count; ++i) hits &= bool(masks[i] & u);
        if (hits) least = size(u);
      }
      base += least - 1;
      if (least != 2) continue;
      const auto start = events.size();
      bool free{};
      for (unsigned a = 1; !free && a <= 8; a *= 2) {
        if (!(a & masks[count])) continue;
        for (unsigned b = 1; !free && b <= 8; b *= 2) {
          if (a == b) continue;
          uint64_t side{}, wildcard{};
          bool legal = true;
          for (size_t j = 0; j < count; ++j) {
            if (!(masks[j] & (a | b))) { legal = false; break; }
            if (!(masks[j] & a)) side |= bit(j);
            else if (masks[j] & b) wildcard |= bit(j);
          }
          if (!legal) continue;
          if (size(wildcard) > 8) { free = true; ++omitted; break; }
          for (auto part = wildcard; !free; part = (part - 1) & wildcard) {
            if (!locate(side | part, free)) return false;
            if (!part) break;
          }
        }
      }
      if (free) {
        if (!events.resize(start, err)) return false;
      } else {
        ++asked;
        if (start == events.size()) ++blocked;
        if (!rare(s + 1, masks)) return false;
      }
    }
    return true;
  }

  // Multiplicity of the event that this oriented edge can pay for a
  // one-change site. Duplicate explanations only weaken the upper bound.
  bool collect() noexcept {
    size_t kept{};
    for (size_t i = 0; i < events.size(); ++i) {
      auto x = events[i];
      size_t j{};
      for (; j < kept; ++j) {
        if (!work.take()) return false;
        if (events[j].at == x.at && events[j].side == x.side) break;
      }
      if (j < kept) { ++events[j].weight; continue; }
      while (j && size(events[j - 1].side) > size(x.side)) {
        if (!work.take()) return false;
        events[j] = events[j - 1];
        --j;
      }
      events[j] = x;
      ++kept;
    }
    return events.resize(kept, err);
  }

  static uint64_t choose(size_t n, size_t k) noexcept {
    // Saturation decreases the divisor and is conservative there.
    uint64_t c = 1;
    for (size_t i = 1; i <= k; ++i) {
      const auto x = (__uint128_t(c) * (n + 1 - i)) / i;
      if (x > UINT64_MAX) return UINT64_MAX;
      c = uint64_t(x);
    }
    return c;
  }

  bool convolve(polynomial& dst, const polynomial& a, const polynomial& b) noexcept {
    if (!work.take((order + 2) * (order + 1) / 2)) return false;
    for (size_t i = 0; i <= order; ++i) {
      if (!a.c[i].count) continue;
      for (size_t j = 0; i + j <= order; ++j) {
        if (!b.c[j].count) continue;
        natural temp{};
        if (!math.mul(a.c[i], b.c[j], temp) ||
            !math.add(dst.c[i+j], temp, dst.c[i+j])) return false;
      }
    }
    return true;
  }

  // At a vertex of the forest of marked edges a maximal child of size q
  // consumes q-1 free slots. The true children are disjoint. Dropping this
  // last condition adds nonnegative terms and makes the convolution small.
  bool forest(size_t at, uint64_t side, size_t slots, polynomial& result) noexcept {
    polynomial dp[limit + 1]{};
    if (!math.one(dp[0].c[0]) || !work.take(events.size())) return false;
    size_t degree{};
    for (const auto& y : events) {
      if (at != y.at || (side & y.side) != y.side || side == y.side) continue;
      const auto loss = size(y.side) - 1;
      if (loss + 2 > slots) continue;
      size_t hi = slots - loss - 2;
      if (hi > degree) hi = degree;
      for (size_t i = hi + 1; i; --i)
        if (!convolve(dp[i - 1 + loss], dp[i - 1], y.value)) return false;
      if (degree < hi + loss) degree = hi + loss;
    }
    for (size_t i = 0; i <= degree; ++i)
      for (size_t r = 0; r <= order; ++r) {
        if (!dp[i].c[r].count) continue;
        natural temp{};
        if (!math.mul(trees[slots - i], dp[i].c[r], temp) ||
            !math.add(result.c[r], temp, result.c[r])) return false;
      }
    return true;
  }

  bool moments(polynomial& result) noexcept {
    if (!math.one(result.c[0])) return false;
    for (auto& x : events) {
      polynomial below{}, factor{};
      if (!forest(x.at, x.side, size(x.side), below)) return false;
      for (size_t j = 1; j <= x.weight && j <= order; ++j) {
        const auto n = choose(x.weight, j);
        if (n == UINT64_MAX) return invalid("too many marks per edge");
        if (!math.literal(n, factor.c[j])) return false;
      }
      if (!convolve(x.value, below, factor)) return false;
    }
    for (size_t j = 0; j < nodes.size(); ++j) {
      polynomial part{}, product{};
      if (!forest(j, UINT64_MAX, nodes[j].degree, part) ||
          !convolve(product, part, result)) return false;
      result = product;
    }
    int cmp{};
    return math.compare(result.c[0], total, cmp) && (!cmp || invalid("incorrect unmarked count"));
  }

  bool number(uint64_t n) noexcept { return sink.write("\t") && write_uint(sink, n); }
  bool digits(natural n) noexcept {
    buffer<char> text{job.memory, true};
    return math.decimal(n, text) && sink.write("\t") && sink.write({text.data(), text.size()});
  }

  bool evaluate(natural& upper) noexcept {
    polynomial marks{};
    if (!columns() || !collect() || !moments(marks)) return false;
    natural best = total, plain{}, exceptional{};
    size_t best_order{}, best_prefix{};
    for (size_t i = 0; i <= exceptions.size(); ++i) {
      if (i && !math.add(exceptional, exceptions[i-1].ways, exceptional)) return false;
      const auto estimate = base + asked + i;
      const auto threshold = estimate > parent.ceiling ? estimate - parent.ceiling : 0;
      for (size_t j = 1; j <= order && j <= threshold; ++j) {
        natural value{};
        int cmp{};
        if (!math.floor_divide(marks.c[j], choose(threshold, j), value) ||
            !math.add(value, exceptional, value) || !math.compare(value, best, cmp)) return false;
        if (cmp < 0) { best = value; best_order = j; best_prefix = i; }
      }
      if (!i) plain = best;
    }
    natural count_bound{};
    if (!math.mul(best, interiors, count_bound) ||
        !parent.output.import_count(math, count_bound, upper)) return false;
    if (!write_uint(sink, box) || !number(cls) || !number(count) || !number(nodes.size()) ||
        !number(base) || !number(asked) || !number(blocked) || !number(omitted) ||
        !number(events.size()) || !number(exceptions.size()) || !number(best_prefix) ||
        !number(best_order) || !digits(interiors) || !digits(total) || !digits(plain) ||
        !digits(count_bound)) return false;
    for (auto n : marks.c) if (!digits(n)) return false;
    if (!sink.write("\t")) return false;
    for (size_t i = 0; i < exceptions.size(); ++i)
      if ((i && !sink.write(",")) || !write_uint(sink, exceptions[i].site)) return false;
    return sink.write("\n");
  }
};

}  // namespace

bool marked_panel::header() noexcept {
  return sink.write("box\tclass\tports\tvertices\tbase\tquestions\tblocked\tomitted\tedges\trare"
                    "\tprefix\torder\tinteriors\tskeletons\tplain\tupper"
                    "\tm0\tm1\tm2\tm3\tm4\tm5\tm6\tm7\tm8\tm9\tsites\n");
}

bool marked_panel::apply(size_t box, size_t cls, symbolic_masks need, symbolic_masks ban,
                         const size_t* entries, size_t length, natural& bound) noexcept {
  trial test{*this, box, cls, need, ban};
  return test.prepare(entries, length) && test.evaluate(bound);
}

}  // namespace matsen::larch3::family_commands
