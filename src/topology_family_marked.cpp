#include "topology_family_marked.hpp"
#include "topology_family_marked_power.hpp"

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
using marked_splits::exception;
namespace mix = marked_splits::mixed;

struct trial {
  marked_panel& parent;
  size_t box, cls;
  symbolic_masks need, ban;
  unsigned gates;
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
  buffer<exception> projected{job.memory, true};
  buffer<mix::coloring> colors{job.memory, true};
  buffer<mix::rates> rates{job.memory, true};
  buffer<uint64_t> forbidden{job.memory, true};
  atom leaves[limit]{};
  size_t count{}, largest{}, asked{}, blocked{}, omitted{};
  natural trees[limit + 1]{}, interiors{}, total{};
  uint64_t base{panel.score(cls - 1)};
  marked_splits::polynomial excess{};

  bool invalid(const char* label) noexcept { return fail(err, errc::invalid_graph, box, label); }
  bool scale(natural n, uint64_t k, natural& out) noexcept {
    natural term{};
    return math.literal(k, term) && math.mul(n, term, out);
  }
  template <class T>
  bool push(buffer<T>& v, T x) noexcept { return panel.push(v, x); }

  // Keep the exact mass in each bucket of regional price above the
  // regional minimum. Folding larger excesses into 64 only weakens the
  // necessary threshold. The marks themselves are never folded.
  bool prices(size_t entry, uint64_t least) noexcept {
    const auto& e = local.entries[entry];
    constexpr size_t last = marked_splits::max_degree;
    if (!work.take(e.count + last)) return false;
    uint64_t ways[last + 1]{};
    for (size_t j = e.begin; j < e.begin + e.count; ++j) {
      const auto& row = local.rows[j];
      if (!row.keep) continue;
      const auto d = row.score - least;
      auto& count = ways[d > last ? last : d];
      if (!checked_add(count, row.trees, count)) return invalid("regional price mass overflow");
    }
    marked_splits::polynomial next{};
    for (size_t j = 0; j <= last; ++j) {
      if (!ways[j]) continue;
      if (!work.take(1 + excess.degree)) return false;
      for (size_t i = 0; i <= excess.degree; ++i) {
        if (!excess.c[i].count) continue;
        const auto k = i + j > last ? last : i + j;
        natural term{};
        if (!scale(excess.c[i], ways[j], term) ||
            !math.add(next.c[k], term, next.c[k])) return false;
        if (k > next.degree) next.degree = k;
      }
    }
    excess = next;
    return true;
  }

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
        if (job.opts.exact_marks && !prices(entry, least)) return false;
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
    excess.c[0] = interiors;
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

  bool insert_volume(buffer<exception>& out, size_t site, natural volume) noexcept {
    if (!push(out, exception{volume, site})) return false;
    for (size_t i = out.size() - 1; i; --i) {
      int cmp{};
      if (!math.compare(out[i - 1].ways, volume, cmp)) return false;
      if (cmp <= 0) break;
      const auto temp = out[i - 1];
      out[i - 1] = out[i];
      out[i] = temp;
    }
    return true;
  }

  // Lift a one- or two-change condition on a binary restriction of one
  // junction. Deleting the other labelled leaves has constant fiber size.
  bool volume(size_t degree, size_t a, size_t b, bool two, natural& out) noexcept {
    if (!math.mul(trees[a], trees[b], out)) return false;
    if (two && !scale(out, 2 * (a + b) - 5, out)) return false;
    for (size_t j = a + b; j <= degree; ++j)
      if (!scale(out, 2 * j - 3, out)) return false;
    return true;
  }

  // Two independent necessary tests. First take a single representative
  // of each incident branch. Then keep only directly attached terminals.
  // Their connecting paths for distinct junctions are edge-disjoint.
  bool project(size_t site, const uint8_t* masks) noexcept {
    if (!work.take(count + nodes.size())) return false;
    uint64_t red{}, blue{};
    unsigned first{};
    for (size_t i = 0; i <= count; ++i) {
      if (size(masks[i]) != 1) continue;
      if (!first) first = masks[i];
      // Only sites with a two-colour hitting set reach this test.
      if (first == masks[i]) red |= bit(i);
      else blue |= bit(i);
    }
    if (!blue) return true;
    const auto full = count == 63 ? UINT64_MAX : bit(count + 1) - 1;
    natural best = total, direct{};
    if (!math.one(direct)) return false;
    size_t forced{};
    for (const auto& v : nodes) {
      if (!work.take(v.degree + 1)) return false;
      size_t a{}, b{}, both{}, x{}, y{};
      for (size_t j = 0; j <= v.degree; ++j) {
        const auto branch = j == v.degree ? full ^ v.mask : v.ports[j];
        const bool r = branch & red, s = branch & blue;
        if (r && s) ++both;
        else if (r) ++a;
        else if (s) ++b;
        if (size(branch) == 1) { x += r; y += s; }
      }
      // At fixed m the product F(a)F(m-a) is least as close to balanced
      // as possible, since F(i+1)/F(i) = 2i-1 is increasing.
      const auto m = a + b + both;
      if (b > a) a = b;
      if (a < (m + 1) / 2) a = (m + 1) / 2;
      b = m - a;
      if (b >= 3) {
        natural term{};
        if (!volume(v.degree, a, b, true, term) || !work.take(nodes.size())) return false;
        for (const auto& u : nodes)
          if (&u != &v && !math.mul(term, trees[u.degree], term)) return false;
        int cmp{};
        if (!math.compare(term, best, cmp)) return false;
        if (cmp < 0) best = term;
      }
      natural factor = trees[v.degree];
      if (x && y) {
        if (++forced > 2) return insert_volume(projected, site, {});
        if (!volume(v.degree, x, y, false, factor)) return false;
      }
      if (!math.mul(direct, factor, direct)) return false;
    }
    int cmp{};
    if (forced == 2) {
      if (!math.compare(direct, best, cmp)) return false;
      if (cmp < 0) best = direct;
    }
    if (!math.compare(best, total, cmp)) return false;
    return !cmp || insert_volume(projected, site, best);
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
    return math.mul(volume, v.outside, volume) && insert_volume(exceptions, site, volume);
  }

  mix::gate filters[5]{};
  const size_t sites[5]{166, 735, 891, 1170, 1692};
  bool targeted() const noexcept {
    return job.opts.winning && (box == 3 || box == 4 || box == 6 || box == 7) && nodes.size() == 1;
  }
  // The queried raw mask must be fixed within each price bucket.
  // This specialization checks the stronger statement for all buckets.
  bool capture(size_t g, const uint8_t* masks) noexcept {
    auto& gate = filters[g];
    const unsigned accept[]{0xcccc, 2, 32, 514, 34};
    unsigned basis{};
    for (size_t j = 0; j < count; ++j) {
      basis |= masks[j];
      if (leaves[j].entry == SIZE_MAX) continue;
      uint64_t histogram[16]{};
      if (!local.histogram(leaves[j].entry, sites[g]-1, histogram)) return false;
      if (histogram[masks[j]] != local.entries[leaves[j].entry].kept)
        return invalid("variable winning profile");
    }
    if (size(basis) > 3) return invalid("winning gate requires four states");
    // The overlap and H subtractions include banned skeletons. Validate
    // their binary alphabet on this whole relaxation, not just survivors.
    if ((g == 2 || g == 4) && basis != 5) return invalid("winning placement alphabet");
    const auto pack = [basis](unsigned raw) noexcept {
      unsigned code{}, bit = 1;
      for (unsigned i = 1; i < 16; i *= 2) if (basis&i) {
        if (raw&i) code |= bit;
        bit *= 2;
      }
      return code;
    };
    for (size_t j = 0; j < count; ++j) gate.label[j] = uint8_t(pack(masks[j]));
    for (unsigned m = 1; m < 16; ++m)
      if (!(m & ~basis) && ((accept[g] >> m)&1)) gate.accept |= 1u << pack(m);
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
      if (targeted() && gates) for (unsigned g = gates == 1 ? 0 : 1; g < (gates == 1 ? 1u : 5u); ++g)
        if (s+1 == sites[g] && !capture(g, masks)) return false;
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
        if (job.opts.capacity && !project(s + 1, masks)) return false;
        if (job.opts.mixed && !quotients(s + 1, masks)) return false;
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

  // Memoize only a complete polynomial, keyed by port count and every
  // marked split with multiplicity. Regional masses and thresholds do not
  // enter this unrestricted count. The per-row arena dies after emission.
  size_t hits{}, scopes{}, cells{};
  bool capped{};

  bool junction(size_t v, marked_splits::polynomial& out) noexcept {
    using namespace marked_splits;
    split key[max_sides]{};
    size_t length{};
    const auto ports = nodes[v].degree + 1;
    if (!work.take(events.size() + max_sides)) return false;
    for (const auto& edge : events) {
      if (edge.at != v) continue;
      if (length == max_sides) { capped = true; return true; }
      const split x{edge.side, edge.weight};
      auto index = length++;
      while (index && before(x, key[index - 1])) {
        if (!work.take()) return false;
        key[index] = key[index - 1];
        --index;
      }
      key[index] = x;
    }
    for (const auto& item : parent.cache) {
      if (!work.take()) return false;
      if (item.ports != ports || item.length != length) continue;
      if (!work.take(length)) return false;
      bool same = true;
      for (size_t j = 0; j < length; ++j) {
        const auto& t = parent.keys[item.start + j];
        if (t.side != key[j].side || t.weight != key[j].weight) { same = false; break; }
      }
      if (!same) continue;
      ++hits;
      scopes += item.scopes;
      cells += item.cells;
      out.degree = item.moments.degree;
      for (size_t j = 0; j <= out.degree; ++j)
        if (!math.import_count(parent.output, item.moments.c[j], out.c[j])) return false;
      return true;
    }
    solver dp{job, math, trees, key, length};
    if (!dp.solve(ports, out)) return false;
    scopes += dp.scopes;
    cells += dp.cells.size();
    if (dp.capped) { capped = true; return true; }
    if (parent.cache.size() >= 1024) return true;
    marked_panel::saved item{ports, parent.keys.size(), length, dp.scopes, dp.cells.size()};
    item.moments.degree = out.degree;
    for (size_t j = 0; j <= out.degree; ++j)
      if (!parent.output.import_count(math, out.c[j], item.moments.c[j])) return false;
    for (size_t j = 0; j < length; ++j)
      if (!push(parent.keys, key[j])) return false;
    return push(parent.cache, item);
  }

  bool series(const marked_splits::polynomial& p) noexcept {
    if (!sink.write("\t")) return false;
    for (size_t j = 0; j <= p.degree; ++j) {
      buffer<char> text{job.memory, true};
      if (!math.decimal(p.c[j], text) || (j && !sink.write(",")) ||
          !sink.write({text.data(), text.size()})) return false;
    }
    return true;
  }

  bool capacities(const marked_splits::polynomial& hist, const buffer<exception>& list,
                  const marked_splits::polynomial& previous, marked_splits::polynomial& counts,
                  marked_splits::polynomial& prefixes, natural& weighted) noexcept {
    counts.degree = prefixes.degree = excess.degree;
    for (size_t d = 0; d <= excess.degree; ++d) {
      size_t prefix{};
      natural term{};
      int cmp{};
      if (!marked_splits::capacity(job, math, hist, list.data(), list.size(),
                                   base + asked + d, parent.ceiling, counts.c[d], prefix) ||
          !math.compare(counts.c[d], previous.c[d], cmp) ||
          !math.literal(prefix, prefixes.c[d]) ||
          !math.mul(excess.c[d], counts.c[d], term) ||
          !math.add(weighted, term, weighted)) return false;
      if (cmp > 0) return invalid("weaker exception capacity");
    }
    return true;
  }

  // All nonconstant two-color alphabet quotients, modulo exchange of
  // colors. More forced ports can only increase the projected score.
  bool quotients(size_t site, const uint8_t* masks) noexcept {
    if (!work.take(7 * (count + 1) + 49)) return false;
    mix::coloring choices[7]{};
    size_t n{};
    for (unsigned split = 1; split < 8; ++split) {
      uint64_t red{}, blue{};
      for (size_t i = 0; i <= count; ++i) {
        if (!(masks[i] & split)) red |= bit(i);
        if (!(masks[i] & (15 ^ split))) blue |= bit(i);
      }
      if (size(red) < 3 || size(blue) < 3) continue;
      if (red < blue) { const auto tmp = red; red = blue; blue = tmp; }
      choices[n++] = {red, blue, site};
    }
    for (size_t i = 0; i < n; ++i) {
      auto x = choices[i];
      bool redundant{};
      for (size_t j = 0; j < n; ++j) {
        auto y = choices[j];
        if (j >= i && x.red == y.red && x.blue == y.blue) continue;
        if ((!(x.red & ~y.red) && !(x.blue & ~y.blue)) ||
            (!(x.red & ~y.blue) && !(x.blue & ~y.red))) redundant = true;
      }
      if (!redundant && !push(colors, x)) return false;
    }
    return true;
  }

  // Orient every selected split away from the stem. A pair contributes
  // either two distinct compatible splits or two marks on one split.
  bool structures(buffer<mix::shape>& panel_shapes) noexcept {
    uint64_t required[mix::vertices]{}, sides[marked_splits::max_sides]{};
    if (!work.take(nodes.size() + events.size() * (count + 1))) return false;
    for (size_t i = 0; i < nodes.size(); ++i) required[i] = nodes[i].mask;
    mix::shape root{};
    if (!mix::refine(required, nodes.size(), 0, 0, root)) return invalid("mixed required hierarchy");
    if (!push(panel_shapes, root)) return false;
    for (size_t i = 0; i < events.size(); ++i) {
      const auto& edge = events[i];
      const auto& v = nodes[edge.at];
      uint64_t side{};
      for (size_t j = 0; j < v.degree; ++j)
        if (edge.side & bit(j)) side |= v.ports[j];
      if (edge.side & bit(v.degree)) side ^= v.mask;
      sides[i] = side;
      mix::shape one{};
      if (!mix::refine(required, nodes.size(), side, 0, one))
        return invalid("mixed split violates hierarchy");
      const auto times = __uint128_t(edge.weight) * (edge.weight-1) / 2;
      if (times > UINT64_MAX) return invalid("mixed mark multiplicity");
      one.single = edge.weight;
      one.pair = uint64_t(times);
      if (!push(panel_shapes, one)) return false;
      if (!work.take((i+1) * 64)) return false;
      for (size_t j = 0; j < i; ++j) {
        const auto other = sides[j];
        if (side == other) return invalid("duplicate mixed split");
        if ((side & other) && (side & other) != side && (side & other) != other) continue;
        mix::shape two{};
        if (!mix::refine(required, nodes.size(), side, other, two))
          return invalid("mixed pair violates hierarchy");
        const auto mass = __uint128_t(edge.weight) * events[j].weight;
        if (mass > UINT64_MAX) return invalid("mixed mark pair multiplicity");
        two.pair = uint64_t(mass);
        if (!push(panel_shapes, two)) return false;
      }
    }
    return true;
  }

  bool marginal(const buffer<mix::shape>& shapes, mix::coloring color,
                const marked_splits::polynomial& full, size_t start) noexcept {
    auto& engine = parent.engine;
    mix::cumulative sums[3]{};
    const auto a = size(color.red), b = size(color.blue);
    const auto minority = a < b ? a : b;
    const auto levels = minority >= 8 ? 3u : 1u;
    const auto length = levels == 1 ? 1 : shapes.size();
    if (!work.take(length * mix::last)) return false;
    for (size_t i = 0; i < length; ++i) {
      const auto& x = shapes[i];
      const mix::cumulative* curve{};
      if (!engine.evaluate(x, color, bit(count), curve)) return false;
      if (!i) { sums[0] = *curve; continue; }
      for (size_t t = 2; t <= mix::last; ++t) {
        const auto& v = curve->c[t-2];
        if ((x.single && !engine.add_product(sums[1].c[t-2], v, engine.literal(x.single))) ||
            (x.pair && !engine.add_product(sums[2].c[t-2], v, engine.literal(x.pair)))) return false;
      }
    }
    for (size_t t = 2; t <= mix::last && t < minority; ++t) {
      const bool fresh = rates.size() == start + t-2;
      if (fresh && !push(rates, mix::rates{color.site, t})) return false;
      auto& row = rates[start+t-2];
      for (size_t j = 0; j < levels; ++j) {
        natural value{};
        int cmp{};
        if (!engine.write(sums[j].c[t-2], math, value) ||
            !math.compare(value, full.c[j], cmp)) return false;
        if (cmp > 0) return invalid("mixed marginal exceeds its total");
        if (!math.compare(value, row.mass[j], cmp)) return false;
        if (cmp < 0 || (j ? !row.restricted : fresh)) row.mass[j] = value;
      }
      if (levels == 3) row.restricted = true;
    }
    return true;
  }

  struct selected {
    mix::coloring color{};
    natural third{}, raw{}, overlap{}, placement{}, rest{}, second{};
    size_t complete{}, positive{};
  };
  static constexpr size_t shortlist = 9;
  size_t included{};
  selected queries[shortlist]{};
  natural stages[4]{};
  marked_splits::polynomial budgets[3]{}, policies{}, selected_prefix{};

  bool higher(const buffer<mix::shape>& shapes, const marked_splits::polynomial& full) noexcept {
    // Third factorial moment. Expand a triple of distinct mark tokens by
    // whether it touches one, two or three distinct, compatible splits.
    mix::number totals[shortlist]{};
    auto count_shape = [&](const mix::shape& x, __uint128_t times) noexcept {
      if (!times) return true;
      if (times > UINT64_MAX) return invalid("third moment weight");
      for (size_t j = 0; j < included; ++j) {
        const mix::cumulative* curve{};
        if (!parent.engine.evaluate(x, queries[j].color, bit(count), curve) ||
            !parent.engine.add_product(totals[j], curve->c[0], mix::engine::literal(uint64_t(times))))
          return false;
      }
      return true;
    };
    uint64_t sides[marked_splits::max_sides]{};
    size_t i{};
    for (const auto& x : shapes) if (x.single) {
      auto a = __uint128_t(x.single);
      if (!count_shape(x, a*(a-1)*(a-2)/6)) return false;
      sides[i] = x.free[0];
      if (!work.take(64 * (i+1)*(i+1))) return false;
      for (size_t j = 0; j < i; ++j) {
        const auto b = events[j].weight;
        const uint64_t root[]{nodes[0].mask, sides[i]};
        mix::shape pair{};
        if (!mix::refine(root, 2, sides[j], 0, pair)) continue;
        if (!count_shape(pair, a*b*(a+b-2)/2)) return false;
        for (size_t k = 0; k < j; ++k) {
          mix::shape triple{};
          if (mix::refine(root, 2, sides[j], sides[k], triple) &&
              !count_shape(triple, a*b*events[k].weight)) return false;
        }
      }
      ++i;
    }
    for (size_t j = 0; j < included; ++j) {
      int cmp{};
      if (!parent.engine.write(totals[j], math, queries[j].third) ||
          !math.compare(queries[j].third, full.c[3], cmp)) return false;
      if (cmp > 0) return invalid("third moment exceeds its total");
    }
    return true;
  }

  // Form the required hierarchy with one named port immediately under
  // the root. A nontrivial selected clade containing the port conflicts.
  bool force(const mix::shape& x, uint64_t port, mix::shape& placed) noexcept {
    uint64_t sides[mix::vertices]{};
    for (size_t i = 0; i < x.count; ++i) {
      sides[i] |= x.free[i];
      if (i+1 < x.count) {
        if (sides[i] & port) return false;
        sides[x.parent[i]] |= sides[i];
      }
    }
    const auto other = nodes[0].mask ^ port;
    for (size_t i = 0; i < x.count; ++i) if (sides[i] == other) { placed = x; return true; }
    return mix::refine(sides, x.count, other, 0, placed);
  }

  // C at 166 or the checked four-event cover. E2 holds if the only A
  // port at 891 is placed immediately. Subtract the E1-E2 intersection
  // there. Under H, E4 is redundant by a separate rival comparison.
  bool condition(const buffer<mix::shape>& shapes, selected& q) noexcept {
    auto& engine = parent.engine;
    auto& joint = parent.pairing;
    mix::number raw{}, overlap{}, placement{};
    uint64_t r{}, h{};
    if (gates == 4) {
      for (size_t i = 0; i < count; ++i) {
        if (filters[2].label[i] == 1) r |= bit(i);
        else if (filters[2].label[i] != 2) return invalid("891 placement palette");
        if (leaves[i].mask[0] == 0x34108000000 && !leaves[i].mask[1] && !leaves[i].mask[2])
          h |= bit(i);
      }
      if (size(r) != 1 || size(h) != 1 || filters[4].label[__builtin_ctzll(h)] != 1 ||
          filters[4].accept != 10 || filters[2].accept != 8) return invalid("winning placement labels");
    }
    // An unfinished gate contributes no reduction.
    struct part {
      size_t index{};
      mix::number max{}, raw{}, overlap{}, placement{};
    };
    buffer<part> terms{job.memory, true};
    buffer<size_t> order{job.memory, true};
    mix::number rest{};
    for (size_t i = 0; i < shapes.size(); ++i) {
      const auto& x = shapes[i];
      if (!x.pair) continue;
      const mix::cumulative* values{};
      if (!engine.evaluate(x, q.color, bit(count), values)) return false;
      if (!values->c[0].n) continue;
      ++q.positive;
      auto amount = values->c[0];
      if (!engine.scale(amount, x.pair) || !work.take(384)) return false;
      // Homogeneous selected clades contract without creating another
      // terminal type. Keep every other term at its exact ungated mass.
      bool simple = q.color.site == 1665 || q.color.site == 1035 || q.color.site == 1482;
      uint64_t clades[mix::vertices]{};
      for (size_t k = 0; k+1 < x.count && simple; ++k) {
        const auto side = clades[k] | x.free[k];
        clades[x.parent[k]] |= side;
        if ((side & ~q.color.red) && (side & ~q.color.blue)) simple = false;
        for (auto bits = side; bits; bits &= bits-1)
          for (unsigned g = gates == 1 ? 0u : 1u; g < (gates == 1 ? 1u : 5u); ++g)
            if (filters[g].label[__builtin_ctzll(bits)] != filters[g].label[__builtin_ctzll(side)])
              simple = false;
      }
      if (!simple) {
        if (!engine.add_product(rest, amount, engine.literal(1))) return false;
      } else if (!push(terms, part{i,amount}) || !push(order, order.size())) return false;
    }
    q.complete = order.size();
    for (unsigned g = gates == 1 ? 0u : 1u; g < (gates == 1 ? 1u : 5u); ++g) {
      if (!joint.reset()) return false;
      for (size_t j = 0; j < q.complete; ++j) {
        auto& term = terms[order[j]];
        const auto& x = shapes[term.index];
        const auto weight = mix::engine::literal(x.pair);
        mix::number mass{};
        mix::shape placed{};
        if (g == 2) {
          if (force(x, r, placed)) {
            const mix::cumulative* values{};
            if (!engine.evaluate(placed, q.color, bit(count), values)) return false;
            mass = values->c[0];
          }
        } else if (!joint.evaluate(x, q.color, bit(count), filters[g], mass)) {
          if (!joint.capped) return false;
          q.complete = j;
          break;
        }
        if (!engine.add_product(term.raw, mass, weight)) return false;
        if (g == 1 && force(x, r, placed)) {
          mix::number hit{};
          if (!joint.evaluate(placed, q.color, bit(count), filters[g], hit)) {
            if (!joint.capped) return false;
            q.complete = j;
            break;
          }
          if (!engine.add_product(term.overlap, hit, weight)) return false;
        }
        if (g == 4 && force(x, h, placed)) {
          const mix::cumulative* values{};
          if (!engine.evaluate(placed, q.color, bit(count), values) ||
              !engine.add_product(term.placement, values->c[0], weight)) return false;
        }
      }
    }
    for (size_t j = 0; j < order.size(); ++j) {
      const auto& t = terms[order[j]];
      const auto one = engine.literal(1);
      if (j < q.complete) {
        if (!engine.add_product(raw, t.raw, one) || !engine.add_product(overlap, t.overlap, one) ||
            !engine.add_product(placement, t.placement, one)) return false;
      } else if (!engine.add_product(rest, t.max, one)) return false;
    }
    natural net{};
    int cmp{};
    if (!engine.write(raw, math, q.raw) || !engine.write(overlap, math, q.overlap) ||
        !engine.write(placement, math, q.placement) ||
        !engine.write(rest, math, q.rest) || !math.sub(q.raw, q.overlap, net) ||
        !math.sub(net, q.placement, net) || !math.add(net, q.rest, net) ||
        !math.compare(net, q.second, cmp)) return false;
    if (cmp < 0) q.second = net;
    return true;
  }

  bool winning(const buffer<mix::shape>& shapes, const marked_splits::polynomial& full,
               const marked_splits::polynomial& hist, const marked_splits::polynomial& previous) noexcept {
    buffer<exception> candidates{job.memory, true};
    for (const auto& t : rates)
      if (t.restricted && t.threshold == 2 && !insert_volume(candidates, t.site, t.mass[2])) return false;
    for (const auto& t : candidates) {
      if (included >= shortlist) break;
      for (const auto color : colors) if (color.site == t.site) {
        auto& q = queries[included++];
        q.color = color;
        q.second = t.ways;
        break;
      }
    }
    if (!higher(shapes, full)) return false;
    if (gates) for (size_t j = 0; j < included; ++j) if (!condition(shapes, queries[j])) return false;
    for (auto& b : budgets) b.degree = excess.degree;
    policies.degree = selected_prefix.degree = excess.degree;
    for (size_t d = 0; d <= excess.degree; ++d) {
      const auto estimate = base+asked+d;
      natural best = previous.c[d];
      size_t order{}, prefix{};
      for (size_t r = 2; r <= 6; ++r) {
        buffer<exception> list{job.memory, true};
        for (size_t j = 0; j < included; ++j) {
          const auto& q = queries[j];
          natural value = r == 2 ? q.second : q.third;
          if (r >= 4) {
            natural term{};
            if (!scale(q.second, r == 4 ? 1 : r == 5 ? 4 : 16, term) ||
                !math.add(value, term, value)) return false;
          }
          if (!insert_volume(list, q.color.site, value)) return false;
        }
        auto candidate = r <= 3 ? previous.c[d] : best;
        size_t used{}, length{};
        int cmp{};
        if (!mix::weighted_capacity(job, math, hist, list.data(), list.size(), estimate, parent.ceiling,
                                    r, candidate, used, length) ||
            !math.compare(candidate, best, cmp)) return false;
        if (cmp < 0) { best = candidate; order = used; prefix = length; }
        if (r <= 3) budgets[r-2].c[d] = candidate;
      }
      budgets[2].c[d] = best;
      if (!math.literal(order, policies.c[d]) || !math.literal(prefix, selected_prefix.c[d])) return false;
      for (size_t i = 0; i < 3; ++i) {
        natural amount{};
        if (!math.mul(budgets[i].c[d], excess.c[d], amount) || !math.add(stages[i], amount, stages[i]))
          return false;
      }
    }
    return true;
  }

  bool winning_ledger(natural a18) noexcept {
    if (!digits(a18) || !number(gates) || !sink.write("\t")) return false;
    if (!included) return sink.write("-\t-\t-\t-\t-\t-");
    for (size_t j = 0; j < included; ++j) {
      const auto& q = queries[j];
      if ((j && !sink.write(",")) || !write_uint(sink, q.color.site)) return false;
      if (!sink.write("/") || !write_uint(sink, q.positive) || !sink.write("/") || !write_uint(sink, q.complete)) return false;
      const natural amounts[]{q.third, q.raw, q.overlap, q.placement, q.rest, q.second};
      for (auto x : amounts) {
        buffer<char> text{job.memory, true};
        if (!math.decimal(x, text) || !sink.write("/") || !sink.write({text.data(), text.size()})) return false;
      }
    }
    return series(budgets[0]) && series(budgets[1]) && series(budgets[2]) &&
           series(policies) && series(selected_prefix);
  }

  // A20. One compatible selection supplies both orders. The same
  // homogeneous restriction is used for the winning-event comparison.
  struct measure {
    size_t positive{}, complete{};
    mix::number all{};
    natural raw{}, selected{}, cover{}, overlap{}, placement{}, conditioned{};
  };
  struct request {
    mix::coloring color{};
    measure amount[2]{};
  } power[shortlist]{};
  size_t requests{}, selections{};
  marked_splits::polynomial fourth_counts[5]{}, fourth_policy{}, fourth_prefix{};
  natural fourth_result{};
  struct unit {
    mix::shape tree{};
    uint64_t scale[2]{};
    unsigned active{};
  };

  bool fourth_domain() const noexcept {
    // At A19 these ten boxes carry most remaining mass in both filters.
    return job.opts.fourth && nodes.size()+4 <= mix::vertices &&
           (targeted() || box == 10 || box == 12 || box == 13 || box == 14 ||
            box == 125 || box == 126);
  }

  bool fourth_terms(const marked_splits::polynomial& full, buffer<unit>& units) noexcept {
    mix::clique_walk walker{job};
    walker.fixed = nodes.size();
    for (size_t j = 0; j < nodes.size(); ++j) walker.clades[j] = nodes[j].mask;
    for (const auto& edge : events) {
      const auto& v = nodes[edge.at];
      uint64_t side{};
      if (!work.take(v.degree + 5*count + requests)) return false;
      for (size_t j = 0; j < v.degree; ++j)
        if (edge.side & bit(j)) side |= v.ports[j];
      if (edge.side & bit(v.degree)) side ^= v.mask;
      if (!side) return invalid("empty fourth moment split");
      unsigned eligible{};
      if (gates && targeted()) {
        // Test the entire clade, including nested selected descendants.
        // No additional terminal type can be needed after contraction.
        bool simple = true;
        for (auto bits = side; bits; bits &= bits-1)
          for (unsigned g = gates == 1 ? 0u : 1u; g < (gates == 1 ? 1u : 5u); ++g)
            if (filters[g].label[__builtin_ctzll(bits)] != filters[g].label[__builtin_ctzll(side)])
              simple = false;
        for (size_t j = 0; simple && j < requests; ++j) {
          const auto& c = power[j].color;
          if ((c.site == 1665 || c.site == 1035 || c.site == 1482) &&
              (!(side & ~c.red) || !(side & ~c.blue))) eligible |= 1u << j;
        }
      }
      if (!walker.add(side, edge.weight, eligible)) return false;
    }
    auto& engine = parent.engine;
    auto visit = [&](const mix::shape& x, const mix::powers& weights, unsigned active) noexcept {
      ++selections;
      if (!work.take(3*requests)) return false;
      for (size_t j = 0; j < requests; ++j) {
        auto& next = power[j];
        const mix::cumulative* values{};
        if (!engine.evaluate(x, next.color, bit(count), values)) return false;
        if (!values->c[0].n) { active &= ~(1u << j); continue; }
        for (size_t i = 0; i < 2; ++i) {
          const auto mult = weights.c[i+3];
          if (!mult) continue;
          auto& q = next.amount[i];
          ++q.positive;
          if (!engine.add_product(q.all, values->c[0], engine.literal(mult))) return false;
        }
      }
      return !active || push(units, unit{x, {weights.c[3],weights.c[4]}, active});
    };
    if (!walker.run_all(visit)) return false;
    for (size_t j = 0; j < requests; ++j) {
      for (size_t i = 0; i < 2; ++i) {
        auto& q = power[j].amount[i];
        int cmp{};
        if (!engine.write(q.all, math, q.raw) || !math.compare(q.raw, full.c[i+3], cmp)) return false;
        if (cmp > 0) return invalid("restricted fourth moment exceeds total");
        q.conditioned = q.raw;
      }
      if (included) {
        int cmp{};
        if (!math.compare(power[j].amount[0].raw, queries[j].third, cmp)) return false;
        if (cmp || queries[j].color.site != power[j].color.site) return invalid("changed cubic volume");
      }
    }
    return true;
  }

  // The gates and placement proofs are the same as in condition().
  // Commit only terms fully processed by all gates. Unfinished terms
  // retain their raw cubic and quartic amounts on the same restricted site.
  bool fourth_gate(const buffer<unit>& units, size_t j) noexcept {
    auto& engine = parent.engine;
    auto& joint = parent.pairing;
    const auto color = power[j].color;
    struct contribution {
      size_t id{};
      mix::number raw{}, cover{}, overlap{}, placement{};
    };
    buffer<contribution> terms{job.memory, true};
    if (!work.take(units.size() + count)) return false;
    for (size_t i = 0; i < units.size(); ++i)
      if ((units[i].active & (1u<<j)) && !push(terms, contribution{i})) return false;
    if (terms.empty()) return true;
    uint64_t r{}, h{};
    if (gates == 4) {
      for (size_t k = 0; k < count; ++k) {
        if (filters[2].label[k] == 1) r |= bit(k);
        if (leaves[k].mask[0] == 0x34108000000 && !leaves[k].mask[1] && !leaves[k].mask[2])
          h |= bit(k);
      }
      if (size(r) != 1 || size(h) != 1) return invalid("missing fourth moment placement");
    }
    size_t done = terms.size();
    for (unsigned g = gates == 1 ? 0u : 1u; g < (gates == 1 ? 1u : 5u); ++g) {
      if (!joint.reset()) return false;
      for (size_t k = 0; k < done; ++k) {
        auto& t = terms[k];
        const auto& x = units[t.id].tree;
        if (!work.take(32)) return false;
        const mix::cumulative* values{};
        if (!t.raw.n) {
          if (!engine.evaluate(x, color, bit(count), values)) return false;
          t.raw = values->c[0];
        }
        mix::shape placed{};
        if (g == 2) {
          if (force(x, r, placed)) {
            if (!engine.evaluate(placed, color, bit(count), values) ||
                !engine.add_product(t.cover, values->c[0], engine.literal(1))) return false;
          }
        } else if (!joint.evaluate(x, color, bit(count), filters[g], t.cover)) {
          if (!joint.capped) return false;
          done = k;
          break;
        }
        if (g == 1 && force(x, r, placed)) {
          if (!joint.evaluate(placed, color, bit(count), filters[g], t.overlap)) {
            if (!joint.capped) return false;
            done = k;
            break;
          }
        }
        if (g == 4 && force(x, h, placed)) {
          if (!engine.evaluate(placed, color, bit(count), values)) return false;
          t.placement = values->c[0];
        }
      }
    }
    for (size_t i = 0; i < 2; ++i) {
      auto& q = power[j].amount[i];
      mix::number partial{}, cover{}, overlap{}, placement{};
      for (size_t k = 0; k < done; ++k) {
        const auto& t = terms[k];
        const auto m = units[t.id].scale[i];
        if (!m) continue;
        ++q.complete;
        const auto times = engine.literal(m);
        if (!engine.add_product(partial, t.raw, times) || !engine.add_product(cover, t.cover, times) ||
            !engine.add_product(overlap, t.overlap, times) ||
            !engine.add_product(placement, t.placement, times)) return false;
      }
      int cmp{};
      natural corrected{}, saving{};
      if (!engine.write(partial, math, q.selected) || !engine.write(cover, math, q.cover) ||
          !engine.write(overlap, math, q.overlap) || !engine.write(placement, math, q.placement) ||
          !math.sub(q.cover, q.overlap, corrected) || !math.sub(corrected, q.placement, corrected) ||
          !math.compare(corrected, q.selected, cmp)) return false;
      if (cmp < 0 && (!math.sub(q.selected, corrected, saving) ||
                      !math.sub(q.raw, saving, q.conditioned))) return false;
    }
    return true;
  }

  bool fourth(const marked_splits::polynomial& full, const marked_splits::polynomial& hist,
              const marked_splits::polynomial& previous) noexcept {
    buffer<exception> candidates{job.memory, true};
    for (const auto& t : rates)
      if (t.restricted && t.threshold == 2 && !insert_volume(candidates, t.site, t.mass[2])) return false;
    for (const auto& t : candidates) {
      if (requests >= shortlist) break;
      for (const auto& c : colors) if (c.site == t.site) { power[requests++].color = c; break; }
    }
    if (!requests) return true;
    if (included && included != requests) return invalid("changed fourth moment shortlist");
    buffer<unit> units{job.memory, true};
    if (!fourth_terms(full, units)) return false;
    for (size_t j = 0; j < requests; ++j) if (!fourth_gate(units, j)) return false;
    for (auto& p : fourth_counts) p.degree = excess.degree;
    fourth_policy.degree = fourth_prefix.degree = excess.degree;
    for (size_t d = 0; d <= excess.degree; ++d) {
      auto best = previous.c[d];
      size_t policy{}, prefix{};
      for (size_t rule = 0; rule < 8; ++rule) {
        const auto order = rule < 2 ? 3 : rule < 4 ? 7 : rule+4;
        buffer<exception> list{job.memory, true};
        for (size_t j = 0; j < requests; ++j) {
          const auto& a = power[j].amount[0];
          const auto& b = power[j].amount[1];
          natural value = rule == 0 ? a.raw : rule == 1 ? a.conditioned :
                          rule == 2 ? b.raw : b.conditioned;
          if (rule >= 4) {
            if (!scale(b.conditioned, uint64_t(1) << (4*(rule-4)), value) ||
                !math.add(a.conditioned, value, value)) return false;
          }
          if (!insert_volume(list, power[j].color.site, value)) return false;
        }
        auto candidate = previous.c[d];
        size_t used{}, length{};
        int cmp{};
        if (!mix::weighted_capacity(job, math, hist, list.data(), list.size(), base+asked+d,
                                    parent.ceiling, order, candidate, used, length) ||
            !math.compare(candidate, best, cmp)) return false;
        if (rule < 4) fourth_counts[rule].c[d] = candidate;
        if (cmp < 0) { best = candidate; policy = rule+1; prefix = length; }
      }
      fourth_counts[4].c[d] = best;
      natural amount{};
      if (!math.literal(policy, fourth_policy.c[d]) || !math.literal(prefix, fourth_prefix.c[d]) ||
          !math.mul(excess.c[d], best, amount) || !math.add(fourth_result, amount, fourth_result)) return false;
    }
    return true;
  }

  bool fourth_ledger(natural a19) noexcept {
    if (!digits(a19) || !number(selections) || !sink.write("\t")) return false;
    if (!requests) return sink.write("-\t-\t-\t-\t-\t-\t-\t-");
    for (size_t i = 0; i < requests; ++i) {
      const auto& q = power[i];
      if ((i && !sink.write(",")) || !write_uint(sink, q.color.site)) return false;
      for (const auto& m : q.amount) {
        if (!sink.write("/") || !write_uint(sink, m.positive) || !sink.write("/") ||
            !write_uint(sink, m.complete)) return false;
        const natural amounts[]{m.raw, m.selected, m.cover, m.overlap, m.placement, m.conditioned};
        for (const auto& value : amounts) {
          buffer<char> text{job.memory, true};
          if (!math.decimal(value, text) || !sink.write("/") || !sink.write({text.data(), text.size()})) return false;
        }
      }
    }
    for (const auto& p : fourth_counts) if (!series(p)) return false;
    return series(fourth_policy) && series(fourth_prefix);
  }

  bool mixed_bounds(const marked_splits::polynomial& full, const marked_splits::polynomial& hist,
                    const marked_splits::polynomial& previous, natural (&weighted)[4],
                    marked_splits::polynomial& counts, marked_splits::polynomial& prefix,
                    marked_splits::polynomial& allocation, marked_splits::polynomial& orders,
                    marked_splits::polynomial& lengths) noexcept {
    buffer<mix::shape> shapes{job.memory, true};
    if (!parent.engine.init() || !structures(shapes)) return false;
    size_t start{}, site{};
    for (auto color : colors) {
      if (site != color.site) { start = rates.size(); site = color.site; }
      if (!marginal(shapes, color, full, start)) return false;
    }
    buffer<exception> list{job.memory, true};
    counts.degree = prefix.degree = allocation.degree = orders.degree = lengths.degree = excess.degree;
    buffer<exception> first{job.memory, true}, second{job.memory, true};
    for (const auto& row : rates) {
      if (!row.restricted) continue;
      if (!insert_volume(first, row.site, row.mass[1]) ||
          !insert_volume(second, row.site, row.mass[2])) return false;
    }
    for (size_t d = 0; d <= excess.degree; ++d) {
      const auto estimate = base + asked + d;
      const auto k = estimate > parent.ceiling ? estimate - parent.ceiling : 0;
      auto best = previous.c[d];
      for (size_t degree = 0; degree <= 2; ++degree) {
        list.clear();
        for (const auto& row : rates) {
          auto amount = row.mass[0];
          for (size_t j = 1; row.restricted && j <= degree && j <= k; ++j) {
            natural v{};
            int cmp{};
            if (!math.floor_divide(row.mass[j], choose(k, j), v) ||
                !math.compare(v, amount, cmp)) return false;
            if (cmp < 0) amount = v;
          }
          if (!insert_volume(list, row.site, amount)) return false;
        }
        size_t used{};
        natural ways{}, term{};
        int cmp{};
        if (!marked_splits::capacity(job, math, hist, list.data(), list.size(), estimate, parent.ceiling,
                                     ways, used) || !math.compare(ways, best, cmp)) return false;
        if (cmp > 0) return invalid("weaker mixed capacity");
        best = ways;
        if (!math.mul(best, excess.c[d], term) ||
            !math.add(weighted[degree], term, weighted[degree])) return false;
        if (degree == 2 && !math.literal(used, prefix.c[d])) return false;
      }
      counts.c[d] = best;
      size_t order{}, length{};
      natural term{};
      if (!mix::weighted_capacity(job, math, hist, first.data(), first.size(), estimate, parent.ceiling,
                                  1, best, order, length) ||
          !mix::weighted_capacity(job, math, hist, second.data(), second.size(), estimate, parent.ceiling,
                                  2, best, order, length) ||
          !math.literal(order, orders.c[d]) || !math.literal(length, lengths.c[d]) ||
          !math.mul(best, excess.c[d], term) ||
          !math.add(weighted[3], term, weighted[3])) return false;
      allocation.c[d] = best;
    }
    if (targeted() && !winning(shapes, full, hist, allocation)) return false;
    return !fourth_domain() || fourth(full, hist, included ? budgets[2] : allocation);
  }

  bool mixed_ledger() noexcept {
    if (!sink.write("\t")) return false;
    bool first = true;
    for (const auto& row : rates) {
      if ((!first && !sink.write(",")) || !write_uint(sink, row.site) || !sink.write("/") ||
          !write_uint(sink, row.threshold)) return false;
      first = false;
      for (size_t i = 0; i <= (row.restricted ? 2u : 0u); ++i) {
        buffer<char> text{job.memory, true};
        if (!math.decimal(row.mass[i], text) || !sink.write("/") ||
            !sink.write({text.data(), text.size()})) return false;
      }
    }
    return true;
  }

  bool projections() noexcept {
    if (!sink.write("\t")) return false;
    for (size_t i = 0; i < projected.size(); ++i) {
      buffer<char> text{job.memory, true};
      if ((i && !sink.write(",")) || !write_uint(sink, projected[i].site) || !sink.write("=") ||
          !math.decimal(projected[i].ways, text) || !sink.write({text.data(), text.size()})) return false;
    }
    return true;
  }

  bool exact_count(const polynomial& relaxed, natural a15, natural& bound) noexcept {
    sink = parent.exact_sink;
    marked_splits::polynomial full{}, hist{};
    if (!math.one(full.c[0])) return false;
    for (size_t i = 0; i < nodes.size(); ++i) {
      marked_splits::polynomial part{}, product{};
      if (!junction(i, part)) return false;
      if (capped) break;
      if (!marked_splits::multiply(job, math, full, part, product, capped)) return false;
      if (capped) break;
      full = product;
    }
    if (!write_uint(sink, box) || !number(cls) || !number(hits) || !number(scopes) ||
        !number(cells)) return false;
    if (capped) {
      // No truncation or partial inversion. Keep the prior result intact.
      return parent.output.import_count(math, a15, bound) &&
             sink.write("\ta15\t-\t-\t-") && digits(a15) && digits(a15) && digits(a15) &&
             sink.write("\t-\t-\t-\t-") &&
             (!job.opts.capacity || (digits(a15) && digits(a15) && sink.write("\t-\t-\t-\t-\t-"))) &&
             (!job.opts.mixed || (digits(a15) && digits(a15) && digits(a15) && sink.write("\t-\t-\t-") &&
                                 digits(a15) && sink.write("\t-\t-\t-"))) &&
             (!job.opts.winning || winning_ledger(a15)) &&
             (!job.opts.fourth || fourth_ledger(a15)) && sink.write("\n");
    }
    for (size_t j = 0; j <= order; ++j) {
      int cmp{};
      if (!math.compare(full.c[j], relaxed.c[j], cmp)) return false;
      if (cmp > 0 || (j <= 1 && cmp)) return invalid("inconsistent exact marked coefficient");
    }
    if (!marked_splits::invert(job, math, full, hist)) return false;
    natural nine = total, exceptional{}, mass{};
    marked_splits::polynomial suffix{}, best{};
    best.degree = excess.degree;
    for (size_t i = hist.degree + 1; i; --i) {
      if (!math.add(mass, hist.c[i-1], mass)) return false;
      suffix.c[i-1] = mass;
    }
    for (size_t i = 0; i <= excess.degree; ++i) best.c[i] = total;
    size_t prefix{}, r9{};
    for (size_t i = 0; i <= exceptions.size(); ++i) {
      if (i && !math.add(exceptional, exceptions[i-1].ways, exceptional)) return false;
      const auto estimate = base + asked + i;
      const auto threshold = estimate > parent.ceiling ? estimate - parent.ceiling : 0;
      int cmp{};
      for (size_t j = 1; j <= order && j <= threshold; ++j) {
        natural value{};
        if (!math.floor_divide(full.c[j], choose(threshold, j), value) ||
            !math.add(value, exceptional, value) || !math.compare(value, nine, cmp)) return false;
        if (cmp < 0) { nine = value; r9 = i; }
      }
      // The same relaxed masks and rare volumes cover each price bucket.
      // A disjoint bucket can choose its own optimal exception prefix.
      for (size_t d = 0; d <= excess.degree; ++d) {
        const auto k = estimate + d > parent.ceiling ? estimate + d - parent.ceiling : 0;
        natural tail = exceptional;
        if (k <= hist.degree && !math.add(tail, suffix.c[k], tail)) return false;
        if (!math.compare(tail, best.c[d], cmp)) return false;
        if (cmp < 0) { best.c[d] = tail; if (!d) prefix = i; }
      }
    }
    natural x{}, y{}, weighted{}, sum{};
    int cmp{}, prior{}, improved{}, check{};
    for (size_t d = 0; d <= excess.degree; ++d) {
      natural term{};
      if (!math.add(sum, excess.c[d], sum) || !math.mul(excess.c[d], best.c[d], term) ||
          !math.add(weighted, term, weighted)) return false;
    }
    if (!math.mul(nine, interiors, x) || !math.mul(best.c[0], interiors, y) ||
        !math.compare(y, x, cmp) || !math.compare(x, a15, prior) ||
        !math.compare(weighted, y, improved) || !math.compare(sum, interiors, check)) return false;
    if (cmp > 0 || prior > 0 || improved > 0 || check) return invalid("inconsistent exact mark tail");
    natural budget{}, result{};
    marked_splits::polynomial limits{}, prefixes{}, joint{}, selected{};
    if (job.opts.capacity) {
      if (!capacities(hist, exceptions, best, limits, prefixes, budget) ||
          !capacities(hist, projected, limits, joint, selected, result)) return false;
    } else result = weighted;
    const auto baseline = result;
    natural proof[4]{};
    marked_splits::polynomial mixed{}, chosen{}, allocation{}, orders{}, lengths{};
    const bool supported = nodes.size()+2 <= mix::vertices && events.size() <= marked_splits::max_sides;
    if (job.opts.mixed && supported) {
      if (!mixed_bounds(full, hist, joint, proof, mixed, chosen, allocation, orders, lengths)) return false;
      result = proof[3];
    }
    const auto a18 = result;
    if (included) result = stages[2];
    const auto a19 = result;
    if (requests) result = fourth_result;
    return parent.output.import_count(math, result, bound) && sink.write("\texact") &&
           number(full.degree) && number(r9) && number(prefix) && digits(x) && digits(y) &&
           digits(result) && series(excess) && series(best) && series(full) && series(hist) &&
           (!job.opts.capacity || (digits(weighted) && digits(budget) && series(limits) &&
                                   series(prefixes) && series(joint) && series(selected) && projections())) &&
           (!job.opts.mixed || (digits(baseline) && (supported ?
                (digits(proof[0]) && digits(proof[1]) && series(mixed) && series(chosen) && mixed_ledger() &&
                 digits(proof[2]) && series(allocation) && series(orders) && series(lengths)) :
                (digits(baseline) && digits(baseline) && sink.write("\t-\t-\t-") &&
                 digits(baseline) && sink.write("\t-\t-\t-"))))) &&
           (!job.opts.winning || winning_ledger(a18)) &&
           (!job.opts.fourth || fourth_ledger(a19)) && sink.write("\n");
  }

  bool evaluate(natural& upper, natural* exact) noexcept {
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
    if (!sink.write("\n")) return false;
    if (!job.opts.exact_marks) return true;
    return exact ? exact_count(marks, count_bound, *exact) : invalid("missing exact marks result");
  }
};

}  // namespace

bool marked_panel::header() noexcept {
  if (local.job.opts.exact_marks &&
      (!exact_sink.write("box\tclass\thits\tscopes\tcells\tstatus\tdegree\tprefix9\tprefix"
                        "\tdegree9_upper\ttail_upper\tupper\texcess\texcess_bounds"
                        "\tmoments\thistogram") ||
       (local.job.opts.capacity &&
        !exact_sink.write("\ta16_upper\tcapacity_upper\tcapacity_counts\tcapacity_prefix"
                          "\tprojected_counts\tprojected_prefix\tprojections")) ||
       (local.job.opts.mixed &&
        !exact_sink.write("\ta17_upper\tbinary_upper\tfirst_upper\tmixed_counts\tmixed_prefix\tmixed_events"
                          "\tmixed_upper\tallocation_counts\tallocation_order\tallocation_prefix")) ||
       (local.job.opts.winning &&
        !exact_sink.write("\ta18_upper\tgates\twinning_events\tconditional_counts\tthird_counts"
                          "\twinning_counts\twinning_policy\twinning_prefix")) ||
       (local.job.opts.fourth &&
        !exact_sink.write("\ta19_upper\tselections\tfourth_events\tcubic_counts\tgated_cubic_counts"
                          "\tfourth_counts\tgated_fourth_counts\tcombined_counts\tcombined_policy\tcombined_prefix")) ||
       !exact_sink.write("\n"))) return false;
  return sink.write("box\tclass\tports\tvertices\tbase\tquestions\tblocked\tomitted\tedges\trare"
                    "\tprefix\torder\tinteriors\tskeletons\tplain\tupper"
                    "\tm0\tm1\tm2\tm3\tm4\tm5\tm6\tm7\tm8\tm9\tsites\n");
}

bool marked_panel::apply(size_t box, size_t cls, symbolic_masks need, symbolic_masks ban,
                         const size_t* entries, size_t length, natural& bound, natural* exact, unsigned gate) noexcept {
  trial test{*this, box, cls, need, ban, gate};
  return test.prepare(entries, length) && test.evaluate(bound, exact);
}

}  // namespace matsen::larch3::family_commands
