#include "topology_certify_bridge.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::larch3::topology_receipt_detail {
namespace {

constexpr double eps = 1e-7;

// Each occupied state pair is an edge of a bipartite graph. Within
// components the observations are linked by unit moves, between components
// by two moves. Subtracting both singleton floors gives E - V + components.
unsigned cycles(unsigned mask) noexcept {
  unsigned parent[]{0, 1, 2, 3, 4, 5, 6, 7};
  auto root = [&](unsigned i) noexcept {
    while (i != parent[i]) i = parent[i];
    return i;
  };
  unsigned rank{};
  for (; mask; mask &= mask - 1) {
    const unsigned e = __builtin_ctz(mask);
    const auto a = root(e / 4), b = root(4 + e % 4);
    if (a == b)
      ++rank;
    else
      parent[a] = b;
  }
  return rank;
}

// Strictly positive supporting normals of the three-site binary excess
// hull. Bits 1,2,4 are alternates in the three coordinates. Bit zero of
// the occupancy mask is always present (fixed reference). A negative code
// doubles one coordinate at debit three. Derived and checked independently
// by docs/atg/resume_bridge_verify.py with joint labeled-tree enumeration.
int facet(unsigned mask) noexcept {
  switch (mask) {
  case 255:
    return 4;
  case 127:
  case 191:
  case 223:
  case 239:
  case 247:
  case 251:
  case 253:
    return 3;
  case 63:
  case 95:
  case 105:
  case 107:
  case 109:
  case 119:
  case 121:
  case 151:
  case 175:
  case 187:
  case 189:
  case 207:
  case 219:
  case 221:
  case 231:
  case 233:
  case 243:
  case 245:
    return 2;
  case 125:
  case 215:
  case 235:
    return -1;
  case 123:
  case 183:
  case 237:
    return -2;
  case 111:
  case 159:
  case 249:
    return -3;
  }
  return 0;
}

struct panel {
  uint16_t cells{};
  uint8_t debit{}, size{};
};
struct bid {
  double deficit{};
  uint64_t sites[4]{}, doubled{}, ranks[7]{};
  unsigned width{}, tips{};
};
struct column {
  uint64_t site{};
  size_t offset{};
  unsigned states{};
  double price{};
};
struct split {
  size_t id{};
  unsigned alt{};
};
struct separator {
  topology_bound_input input;
  const double *prices;
  uint64_t cap, pass;
  memory_budget &memory;
  topology_bound_meter &work;
  wide_recipe &out;
  bridge_report &report;
  error &err;
  bool streaming;
  const hybrid_bank* prior;
  bool projections;
  const buffer<double>* live;

  // Separate winners per site. A seven-tip unit facet need not dominate
  // a smaller panel or a normal with a doubled coordinate in a later fit.
  size_t stride() const noexcept { return prior ? 10 : streaming ? 5 : 3; }
  double cutoff() const noexcept { return prior && !projections ? -.5 - eps : eps; }
  unsigned lane(const bid &b) const noexcept {
    const unsigned base = prior && b.deficit <= eps ? 5 : 0;
    if (!streaming || b.width != 3) return base + b.width - 2;
    return base + (b.doubled ? 3 : b.tips == 7 ? 4 : 1);
  }
  size_t anchor(size_t site, size_t contrast) const noexcept {
    return prior ? cols.size() + contrast : site;
  }
  bool improves(size_t anchor, unsigned family, double gap) const noexcept {
    if (gap <= cutoff()) return false;
    const auto offset = prior && gap <= eps ? 5 : 0;
    const auto& b = best[stride() * anchor + family + offset];
    return !b.width || gap > b.deficit + eps;
  }
  size_t rotate(size_t rank, size_t count) const noexcept {
    if (!streaming) return rank;
    // Shift both dimensions together so an untruncated sweep still
    // visits each unordered pair exactly once, even for large pass IDs.
    const auto offset = (pass * 1009) % count;
    return rank >= count - offset ? rank - (count - offset) : rank + offset;
  }

  size_t words{};
  buffer<panel> table{memory, true};
  buffer<column> cols{memory, true};
  buffer<split> splits{memory, true};
  buffer<uint64_t> masks{memory, true};
  buffer<bid> best{memory, true};
  buffer<size_t> neighbors{memory, true};
  buffer<size_t> degree{memory, true};
  buffer<size_t> buckets{memory, true}, next{memory, true};

  template <class T> bool push(buffer<T> &dst, const T &val) noexcept {
    return work.take() && (dst.size() < dst.capacity() || work.take(dst.size())) && dst.push(val, err);
  }

  bool scan() noexcept {
    const auto valid = [](unsigned m) noexcept { return m && m <= 8 && !(m & (m - 1)); };
    words = (input.leaves - 1) / 64 + 1;
    for (size_t s = 0; s < input.sites; ++s) {
      if (!work.take()) return false;
      const auto &c = input.columns[s];
      if (!valid(c.reference_mask) || c.size > input.leaves || (c.size && !c.deviations) ||
          !__builtin_isfinite(prices[s]) || (live && !__builtin_isfinite((*live)[s])))
        return fail(err, errc::malformed, s, "invalid bridge column or price");
      uint64_t count[4]{input.leaves - c.size + 1};
      unsigned index[9]{}, states = 1, repeated = count[0] >= 2;
      for (size_t j = 0; j < c.size; ++j) {
        if (!work.take()) return false;
        const auto [tip, m] = c.deviations[j];
        if (!valid(m) || m == c.reference_mask || tip >= input.leaves ||
            (j && c.deviations[j - 1].leaf >= tip))
          return fail(err, errc::malformed, s, "invalid bridge observation");
        if (!index[m]) index[m] = states++;
        if (++count[index[m]] == 2) ++repeated;
      }
      const auto lower = live && (*live)[s] < prices[s] ? (*live)[s] : prices[s];
      if (repeated < 2 || lower >= 4 - cutoff()) continue;
      const auto first = masks.size(), id = cols.size();
      if (words > (SIZE_MAX - first) / states) return fail(err, errc::overflow, s, "bridge bitmap overflows");
      const auto end = first + states * words;
      if (!push(cols, {s + 1, first, states, lower > 0 ? lower : 0}) || !work.take(end - first))
        return false;
      if (end > masks.capacity()) {
        const auto next = masks.capacity() <= SIZE_MAX / 2 ? 2 * masks.capacity() : end;
        if (!work.take(first) || !masks.reserve(next > end ? next : end, err)) return false;
      }
      if (!masks.resize(end, err)) return false;
      for (size_t w = 0; w < words; ++w) masks[first + w] = UINT64_MAX;
      if (input.leaves % 64) masks[first + words - 1] = (uint64_t{1} << (input.leaves % 64)) - 1;
      for (size_t j = 0; j < c.size; ++j) {
        if (!work.take()) return false;
        const auto [tip, m] = c.deviations[j];
        const auto bit = uint64_t{1} << (tip % 64);
        masks[first + tip / 64] &= ~bit;
        masks[first + index[m] * words + tip / 64] |= bit;
      }
      if (count[0] >= 2)
        for (unsigned v = 1; v < states; ++v)
          if (count[v] >= 2 && !push(splits, {id, v})) return false;
    }
    report.contrasts = splits.size();
    const auto extra = prior ? splits.size() : 0;
    if (extra > SIZE_MAX - cols.size() || cols.size() + extra > SIZE_MAX / stride())
      return fail(err, errc::overflow, cols.size(), "bridge bidder count overflows");
    const auto slots = stride() * (cols.size() + extra);
    return work.take(slots) && best.resize(slots, err);
  }

  // A named panel is a witness, not part of the linear inequality.
  // Index the actual fitted coefficients to avoid filling winner slots
  // with an old inequality witnessed by different tip representatives.
  bool index() noexcept {
    const auto n = prior->rows.size();
    if (!work.take(n) || !work.take(n) || !buckets.resize(n, err) || !next.resize(n, err)) return false;
    for (size_t i = 0; i < n; ++i) {
      const auto& row = prior->rows[i];
      if (!work.take()) return false;
      if (row.count < 2 || row.count > 4 || row.divisor != 1) continue;
      if (row.first > prior->coefficients.size() || row.count > prior->coefficients.size() - row.first)
        return fail(err, errc::malformed, i, "invalid bridge bank row");
      if (!work.take(row.count)) return false;
      uint64_t key{};
      bool usable = true;
      for (size_t j = 0; j < row.count; ++j) {
        const auto c = prior->coefficients[row.first + j];
        usable &= c.column < input.sites && (c.value == 1 || c.value == 2);
        key += (c.column + 1) * (c.column + 17) * uint64_t(c.value);
      }
      if (!usable) continue;
      next[i] = buckets[key % n];
      buckets[key % n] = i + 1;
    }
    return true;
  }

  bool known(const bid& b, unsigned debit, bool& found) noexcept {
    if (buckets.empty()) return true;
    uint64_t key{};
    for (size_t i = 0; i < b.width; ++i)
      key += b.sites[i] * (b.sites[i] + 16) * (1 + unsigned(b.sites[i] == b.doubled));
    for (auto k = buckets[key % buckets.size()]; k; k = next[k - 1]) {
      if (!work.take(1 + b.width * b.width)) return false;
      const auto& row = prior->rows[k - 1];
      if (row.count != b.width || row.rhs < debit) continue;
      unsigned match{};
      for (unsigned i = 0; i < b.width; ++i)
        for (size_t j = 0; j < row.count; ++j) {
          const auto c = prior->coefficients[row.first + j];
          if (c.column + 1 == b.sites[i] && c.value == 1 + (b.sites[i] == b.doubled)) match |= 1u << i;
        }
      if (match == (1u << b.width) - 1) {
        found = true;
        break;
      }
    }
    return true;
  }

  const uint64_t *bits(size_t id, unsigned state = 0) const noexcept {
    return masks.data() + cols[id].offset + state * words;
  }

  // At most eight profiles including UA. Memoize encountered submasks
  // only. For equal rank prefer fewer tips to reduce exact replay cost.
  bool price(unsigned mask) noexcept {
    auto &p = table[mask];
    if (p.cells) return true;
    if (!work.take(1 + __builtin_popcount(mask))) return false;
    const auto n = __builtin_popcount(mask);
    if (n <= 8) p = {uint16_t(mask), uint8_t(cycles(mask)), uint8_t(n)};
    for (unsigned x = mask - 1; x; x &= x - 1) {
      const auto child = mask ^ (x & -x);
      if (!price(child)) return false;
      const auto q = table[child];
      if (!p.cells || q.debit > p.debit || (q.debit == p.debit && q.size < p.size)) p = q;
    }
    return true;
  }

  // Sorted original sites define the price vector. Two anchors can point
  // to the same inequality via different ranks. One such witness suffices.
  bool offer(bid &b, const size_t *ids, unsigned debit, const size_t* keys = nullptr,
             bid* contact = nullptr) noexcept {
    if (!work.take(48)) return false;
    for (unsigned i = 0; i < b.width; ++i) {
      auto s = cols[ids[i]].site;
      unsigned j = i;
      while (j && b.sites[j - 1] > s) {
        b.sites[j] = b.sites[j - 1];
        --j;
      }
      b.sites[j] = s;
    }
    bool found{};
    if (prior && !known(b, debit, found)) return false;
    if (found) return true;
    for (uint64_t rank = 0; b.tips < 4; ++rank) {
      bool used = false;
      for (unsigned j = 0; j < b.tips; ++j) used |= b.ranks[j] == rank;
      if (!used) b.ranks[b.tips++] = rank;
    }
    for (unsigned i = 1; i < b.tips; ++i) {
      const auto rank = b.ranks[i];
      unsigned j = i;
      while (j && b.ranks[j - 1] > rank) {
        b.ranks[j] = b.ranks[j - 1];
        --j;
      }
      b.ranks[j] = rank;
    }
    if (contact) {
      report.finalists += !contact->width;
      *contact = b;
      return true;
    }
    for (unsigned i = 0; i < b.width; ++i) {
      const auto a = keys ? anchor(ids[i], keys[i]) : ids[i];
      auto &slot = best[stride() * a + lane(b)];
      if (!slot.width || b.deficit > slot.deficit + eps) slot = b;
    }
    return true;
  }

  bool pairs() noexcept {
    if (!work.take(65536) || !table.resize(65536, err)) return false;
    for (size_t rank = 0; rank < cols.size(); ++rank) {
      const auto extent = streaming ? cols.size() - 1 - rank : rank;
      const auto i = rotate(extent, cols.size());
      const auto &x = cols[i];
      for (size_t jj = 0; jj < extent; ++jj) {
        const auto j = rotate(jj, cols.size());
        const auto &y = cols[j];
        if (!work.take()) return false;
        const auto cost = x.price + y.price;
        const double max_debit = x.states == 2 && y.states == 2 ? 1 : 3;
        const auto threshold = cost + cutoff();
        if (threshold >= max_debit || (!prior && threshold + best[stride() * i].deficit >= max_debit &&
                                       threshold + best[stride() * j].deficit >= max_debit))
          continue;
        unsigned occupied = 1;
        uint64_t ranks[16]{};
        if (!work.take(x.states * y.states * words)) return false;
        for (unsigned a = 0; a < x.states; ++a)
          for (unsigned b = 0; b < y.states; ++b) {
            if (!(a | b)) continue;
            const auto u = bits(i, a), v = bits(j, b);
            for (size_t w = 0; w < words; ++w) {
              const auto both = u[w] & v[w];
              if (!both) continue;
              occupied |= 1u << (4 * a + b);
              ranks[4 * a + b] = 64 * w + __builtin_ctzll(both);
              break;
            }
          }
        if (!price(occupied)) return false;
        const auto p = table[occupied];
        if (!p.debit || (!improves(i, 0, p.debit - cost) && !improves(j, 0, p.debit - cost)))
          continue;
        bid b{p.debit - cost};
        b.width = 2;
        for (unsigned m = p.cells - 1; m; m &= m - 1)
          b.ranks[b.tips++] = ranks[__builtin_ctz(m)];
        const size_t ids[]{i, j};
        if (!offer(b, ids, p.debit)) return false;
      }
    }
    return true;
  }

  double cost(size_t i) const noexcept { return cols[splits[i].id].price; }
  const uint64_t *side(size_t i, bool alt) const noexcept {
    return bits(splits[i].id, alt ? splits[i].alt : 0);
  }

  bool adjacent(size_t i) noexcept {
    neighbors.clear();
    const auto x = side(i, false), a = side(i, true);
    for (size_t rank = 0; rank < splits.size(); ++rank) {
      const auto j = rotate(rank, splits.size());
      if (!work.take()) return false;
      if (splits[i].id == splits[j].id || cost(i) + cost(j) >= 4 - cutoff()) continue;
      const auto y = side(j, false), b = side(j, true);
      uint64_t r{}, s{}, t{};
      if (!work.take(words)) return false;
      for (size_t w = 0; w < words; ++w) {
        r |= a[w] & y[w];
        s |= x[w] & b[w];
        t |= a[w] & b[w];
      }
      if (r && s && t && !push(neighbors, j)) return false;
    }
    // In a dense conflict graph one early hub can consume a whole pass.
    // Stratify its rotated list instead. For each interval sample one
    // neighbor at a deterministic offset. Compaction never overwrites
    // an unread neighbor. The next price vector rotates the list again.
    constexpr size_t width = 192;
    if (projections && !live && neighbors.size() > width) {
      if (!work.take(width)) return false;
      size_t first{};
      const auto count = neighbors.size();
      for (size_t j = 0; j < width; ++j) {
        const auto n = count / width + (j < count % width);
        neighbors[j] = neighbors[first + (pass * 1009 + i * 31 + j * 97) % n];
        first += n;
      }
      report.truncated = true;
      if (!neighbors.resize(width, err)) return false;
    }
    return true;
  }

  // Keep the conflict graph implicit. Precompute degrees, then retain
  // ten directed edges per contrast before considering any completions.
  // Endpoints with few possible partners get four slots. Three slots
  // prefer nearly binding pairs in both price vectors. The remaining
  // slots rotate through other contrasts, favoring a second alternate.
  bool contacts(size_t i, size_t* selected, size_t& n) noexcept {
    if (neighbors.size() < 2) return true;
    ++report.anchors;
    if (neighbors.size() > stride()) report.truncated = true;
    const auto x = cols[splits[i].id].site - 1;
    for (; n < stride() && n < neighbors.size(); ++n) {
      if (!work.take(neighbors.size() * (n + 1))) return false;
      size_t pick = SIZE_MAX;
      double score{};
      const auto start = (pass * 1009 + i * 31 + n * 127) % neighbors.size();
      for (size_t t = 0; t < neighbors.size(); ++t) {
        const auto j = neighbors[(start + t) % neighbors.size()];
        size_t a{};
        while (a < n && selected[a] != j) ++a;
        if (a < n) continue;
        const auto y = cols[splits[j].id].site - 1;
        const auto priority = n < 4 ? double(degree[j]) :
            n < 7 ? __builtin_fabs(prices[x] + prices[y] - 1) +
                    __builtin_fabs((*live)[x] + (*live)[y] - 1) :
                    double(splits[j].alt == 1);
        if (pick == SIZE_MAX || priority < score) {
          pick = j;
          score = priority;
        }
      }
      selected[n] = pick;
      report.rare += n < 4;
      report.alternate += splits[i].alt > 1 || splits[pick].alt > 1;
    }
    return true;
  }

  // Subtract the part of a candidate deficit already explained by a
  // fractional packing of incompatible pairs on the same three sites.
  // The maximum consists of an edge, a half triangle or (for a doubled
  // coordinate) its two incident edges. No such pricing gives proof credit.
  double residual(const size_t* ids, unsigned mask, int f, const double* z) const noexcept {
    double x[3]{};
    double gap = f < 0 ? 3 : f;
    for (int j = 0; j < 3; ++j) {
      const auto v = z[cols[ids[j]].site - 1];
      x[j] = v > 0 ? v : 0;
      gap -= x[j] * (1 + (f == -j - 1));
    }
    if (gap <= eps) return 0;
    const auto edge = [&](unsigned a, unsigned b, unsigned c, unsigned j, unsigned k) {
      const auto d = 1 - x[j] - x[k];
      return (mask & a) && (mask & b) && (mask & c) && d > 0 ? d : 0.;
    };
    const double opposite[]{edge(0x0c, 0x30, 0xc0, 1, 2), edge(0x0a, 0x50, 0xa0, 0, 2),
                            edge(0x22, 0x44, 0x88, 0, 1)};
    const auto sum = opposite[0] + opposite[1] + opposite[2];
    double covered = f < 0 ? sum - opposite[-f - 1] : sum / 2;
    for (auto v : opposite) if (v > covered) covered = v;
    return gap > covered + eps ? gap - covered : 0;
  }

  bool triples(size_t i) noexcept {
    const auto x = side(i, false), a = side(i, true);
    const auto u = splits[i].id;
    size_t selected[10]{}, n{};
    if (live && !contacts(i, selected, n)) return false;
    for (size_t jj = live ? 0 : 1; jj < (live ? n : neighbors.size()); ++jj) {
      const auto j = live ? selected[jj] : neighbors[jj], v = splits[j].id;
      auto* contact = live ? &best[stride() * anchor(u, i) + jj] : nullptr;
      const auto y = side(j, false), b = side(j, true);
      const auto room = 4 - cost(i) - cost(j);
      const auto end = live ? neighbors.size() : jj;
      if (!work.take(end)) return false;
      for (size_t kk = 0; kk < end; ++kk) {
        const auto k = neighbors[kk], r = splits[k].id;
        const auto upper = room - cost(k);
        if (v == r || upper <= cutoff() ||
            (!streaming && upper <= best[stride() * u + 1].deficit + eps &&
             upper <= best[stride() * v + 1].deficit + eps && upper <= best[stride() * r + 1].deficit + eps))
          continue;
        const auto z = side(k, false), c = side(k, true);
        unsigned occupied = 1;
        if (!work.take(words)) return false;
        report.wedges += live != nullptr;
        for (size_t w = 0; w < words; ++w) {
          occupied |= unsigned((a[w] & y[w] & z[w]) != 0) << 1;
          occupied |= unsigned((x[w] & b[w] & z[w]) != 0) << 2;
          occupied |= unsigned((a[w] & b[w] & z[w]) != 0) << 3;
          occupied |= unsigned((x[w] & y[w] & c[w]) != 0) << 4;
          occupied |= unsigned((a[w] & y[w] & c[w]) != 0) << 5;
          occupied |= unsigned((x[w] & b[w] & c[w]) != 0) << 6;
          occupied |= unsigned((a[w] & b[w] & c[w]) != 0) << 7;
        }
        const int f = facet(occupied);
        if (!f) continue;
        const size_t keys[]{i, j, k}, ids[]{u, v, r};
        auto gap = upper - 4 + (f < 0 ? 3 - cost(keys[-f - 1]) : f);
        const unsigned slot = !streaming ? 1 : f < 0 ? 3 : occupied == 255 ? 4 : 1;
        if (contact) {
          ++report.facets;
          if (!work.take(12)) return false;
          const auto h = residual(ids, occupied, f, prices);
          const auto d = residual(ids, occupied, f, live->data());
          if (!(h || d)) continue;
          report.consensus += h && d;
          // Prefer simultaneous pressure on both assignments. Quantize
          // the score to coalesce permutations before coverage selection.
          const auto score = (h < d ? h : d) + (h + d) / 4;
          gap = double(uint64_t(score * 1e7 + .5)) * 1e-7;
          if (gap <= contact->deficit + eps) continue;
        } else if (!improves(anchor(u, i), slot, gap) && !improves(anchor(v, j), slot, gap) &&
                   !improves(anchor(r, k), slot, gap)) continue;
        bid candidate{gap};
        candidate.width = 3;
        if (f < 0) candidate.doubled = cols[ids[-f - 1]].site;
        if (!work.take(7 * words)) return false;
        for (unsigned m = occupied - 1; m; m &= m - 1) {
          const auto e = __builtin_ctz(m);
          const auto h = side(i, e & 1), g = side(j, e & 2), l = side(k, e & 4);
          for (size_t w = 0; w < words; ++w) {
            const auto t = h[w] & g[w] & l[w];
            if (t) {
              candidate.ranks[candidate.tips++] = 64 * w + __builtin_ctzll(t);
              break;
            }
          }
        }
        if (!offer(candidate, ids, f < 0 ? 3 : unsigned(f), keys, contact)) return false;
      }
    }
    return true;
  }

  // Three guard splits and a target. Four guard cells, each represented
  // in both target states, give eight distinct profiles including UA and
  // hence seven changes. Four singleton floors leave debit at least three.
  bool guards(size_t i) noexcept {
    if ((!prior && cost(i) < .75 - eps) || cost(i) >= 3 - cutoff() || neighbors.size() < 3) return true;
    size_t g[32]{}, n{};
    for (size_t j = 0; j < neighbors.size() && n < 32; ++j) {
      if (!work.take()) return false;
      const auto k = neighbors[(j + pass * 31) % neighbors.size()];
      if (cost(k) <= cost(i) + eps && cost(k) + cost(i) < 3 - cutoff()) g[n++] = k;
    }
    const auto a = side(i, false), b = side(i, true);
    for (size_t j = 0; j < n; ++j)
      for (size_t k = j + 1; k < n; ++k) {
        if (!work.take(n - k)) return false;
        for (size_t l = k + 1; l < n; ++l) {
          const size_t ids[]{splits[i].id, splits[g[j]].id, splits[g[k]].id, splits[g[l]].id};
          const auto gap = 3 - cost(i) - cost(g[j]) - cost(g[k]) - cost(g[l]);
          const size_t keys[]{i, g[j], g[k], g[l]};
          if (gap <= cutoff() || ids[1] == ids[2] || ids[1] == ids[3] || ids[2] == ids[3] ||
              (!improves(anchor(ids[0], i), 2, gap) && !improves(anchor(ids[1], g[j]), 2, gap) &&
               !improves(anchor(ids[2], g[k]), 2, gap) && !improves(anchor(ids[3], g[l]), 2, gap)))
            continue;
          bid candidate{gap};
          candidate.width = 4;
          if (!work.take(8 * words)) return false;
          for (unsigned cell = 0; cell < 8 && candidate.tips < 7; ++cell) {
            const auto x = side(g[j], cell & 1), y = side(g[k], cell & 2), z = side(g[l], cell & 4);
            uint64_t lo = UINT64_MAX, hi = UINT64_MAX;
            for (size_t w = 0; w < words; ++w) {
              const auto match = x[w] & y[w] & z[w];
              if (match & a[w]) lo = 64 * w + __builtin_ctzll(match & a[w]);
              if (match & b[w]) hi = 64 * w + __builtin_ctzll(match & b[w]);
            }
            if (!cell) {
              if (hi == UINT64_MAX) break;
              candidate.ranks[candidate.tips++] = hi;
            } else if (lo != UINT64_MAX && hi != UINT64_MAX) {
              candidate.ranks[candidate.tips++] = lo;
              candidate.ranks[candidate.tips++] = hi;
            }
          }
          if (candidate.tips == 7 && !offer(candidate, ids, 3, keys)) return false;
        }
      }
    return true;
  }

  static int compare(const bid &a, const bid &b) noexcept {
    if (a.deficit != b.deficit) return a.deficit > b.deficit ? -1 : 1;
    if (a.width != b.width) return a.width < b.width ? -1 : 1;
    for (unsigned i = 0; i < a.width; ++i)
      if (a.sites[i] != b.sites[i]) return a.sites[i] < b.sites[i] ? -1 : 1;
    return a.doubled < b.doubled ? -1 : int(a.doubled != b.doubled);
  }

  bool emit() noexcept {
    buffer<uint64_t> order{memory, true};
    if (!work.take(best.size())) return false;
    for (size_t i = 0; i < best.size(); ++i)
      if (best[i].width && !push(order, i)) return false;
    const auto less = [](void *raw, uint64_t i, uint64_t j, int &cmp) noexcept {
      auto &s = *static_cast<separator *>(raw);
      if (!s.work.take()) return false;
      cmp = compare(s.best[i], s.best[j]);
      if (!cmp) cmp = i < j ? -1 : int(i != j);
      return true;
    };
    const auto charge = [](void *raw, ogi::u64_sort_swap_kind) noexcept {
      return static_cast<topology_bound_meter *>(raw)->take();
    };
    if (!ogi::controlled_fallible_sort_u64(order.data(), order.size(), less, this, {&work, charge}))
      return false;
    const bid *previous = nullptr;
    if (projections) {
      // Reward coverage before spending more slots on another edge of
      // an already covered clique. Require at least one new site for a
      // pair and two for a triple, then relax the degree limit gradually.
      // Concentrated families can still fill spare slots at the end.
      buffer<size_t> seen{memory, true};
      if (!work.take(input.sites) || !seen.resize(input.sites, err)) return false;
      size_t distinct{};
      if (!work.take(order.size())) return false;
      for (auto k : order) {
        const auto& b = best[k];
        if (previous && !compare(*previous, b)) continue;
        previous = &b;
        order[distinct++] = k;
      }
      if (!order.resize(distinct, err)) return false;
      size_t placed{};
      for (size_t degree = 1; placed < cap && placed < distinct;) {
        if (!work.take(distinct)) return false;
        for (size_t j = placed; j < distinct && placed < cap; ++j) {
          const auto& b = best[order[j]];
          unsigned full{};
          for (unsigned s = 0; s < b.width; ++s) full += seen[b.sites[s] - 1] >= degree;
          if (full > 1) continue;
          for (unsigned s = 0; s < b.width; ++s) ++seen[b.sites[s] - 1];
          const auto tmp = order[placed];
          order[placed++] = order[j];
          order[j] = tmp;
        }
        degree = degree > distinct / 2 ? distinct : degree * 2;
      }
      previous = nullptr;
    }
    size_t quota[10]{};
    if (streaming && !projections) {
      size_t available[10]{}, distinct{};
      if (!work.take(order.size())) return false;
      for (auto i : order) {
        const auto &b = best[i];
        if (previous && !compare(*previous, b)) continue;
        previous = &b;
        ++available[lane(b)];
        ++distinct;
      }
      previous = nullptr;
      // Redistribute unused capacity immediately, preserving deficit
      // ordering within each lane. Pairs get two turns per cycle.
      constexpr unsigned schedule[]{0, 1, 3, 0, 4, 2};
      constexpr unsigned contrast[]{1, 3, 2, 4, 0, 6, 1, 8, 3, 2, 9, 4, 7, 1, 0, 5};
      size_t placed{};
      for (size_t j = 0; placed < cap && placed < distinct; ++j) {
        if (!work.take()) return false;
        const auto k = prior ? contrast[j % 16] : schedule[j % 6];
        if (quota[k] < available[k]) {
          ++quota[k];
          ++placed;
        }
      }
    }
    for (auto i : order) {
      if (out.primitives.size() >= cap) break;
      if (!work.take()) return false;
      const auto &b = best[i];
      if (previous && !compare(*previous, b)) continue;
      previous = &b;
      if (streaming && !projections) {
        if (!quota[lane(b)]) continue;
        --quota[lane(b)];
      }
      const auto first = out.labels.size();
      for (unsigned k = 0; k < b.tips; ++k)
        if (!push(out.labels, {0, b.ranks[k]})) return false;
      for (unsigned k = 0; k < b.width; ++k)
        if (!push(out.labels, {b.sites[k], 1u + unsigned(b.sites[k] == b.doubled)})) return false;
      if (!push(out.primitives, {hybrid_kind::shape, b.tips, first, b.tips + b.width})) return false;
      report.near += b.deficit <= eps;
      if (b.width == 2)
        ++report.pairs;
      else if (b.width == 3) {
        ++report.triples;
        if (b.doubled) ++report.weighted;
      } else
        ++report.four;
    }
    return true;
  }

  // Only a local work boundary may be soft. Candidates enter best[]
  // atomically in offer(), after all selected ranks have been recovered.
  // Never reuse interrupted memoization or a partial neighbor list.
  template <class F> bool slice(uint64_t budget, F body) noexcept {
    const auto limit = work.limit;
    work.limit = work.used + budget;
    const bool done = body();
    work.limit = limit;
    if (!done && work.stop == topology_bound_stop::work_limit && err.code == errc::none) {
      report.truncated = true;
      work.stop = topology_bound_stop::none;
      return work.take(0);
    }
    return done;
  }

  bool stream() noexcept {
    const auto remaining = work.limit - work.used;
    const auto reserve = best.size() < remaining / 3 / 192 ? best.size() * 192 : remaining / 3;
    const auto end = work.limit - reserve;
    const auto room = end - work.used;
    // Include the pair lookup table in the share before dividing search.
    const auto pairs_budget = room > 65536 ? 65536 + (room - 65536) / 3 : room / 3;
    if (live) {
      if (!work.take(splits.size()) || !degree.resize(splits.size(), err)) return false;
      for (size_t i = 0; i < splits.size(); ++i) {
        if (!work.take() || !adjacent(i)) return false;
        degree[i] = neighbors.size();
        report.edges += degree[i];
      }
    } else if (!slice(pairs_budget, [&]() noexcept { return pairs(); })) return false;
    if (live && work.used >= end) { report.truncated = true; return true; }
    const auto left = end - work.used;
    if (!projections && !slice(left / 8, [&]() noexcept {
          for (size_t rank = 0; rank < splits.size(); ++rank) {
            if (!work.take()) return false;
            const auto i = rotate(rank, splits.size());
            if ((!prior && cost(i) < .75 - eps) || cost(i) >= 3 - cutoff()) continue;
            if (!adjacent(i) || !guards(i)) return false;
          }
          return true;
        }))
      return false;
    if (!slice(end - work.used, [&]() noexcept {
          for (size_t rank = 0; rank < splits.size(); ++rank) {
            const auto i = rotate(rank, splits.size());
            if (!adjacent(i) || !triples(i)) return false;
          }
          return true;
        }))
      return false;
    return emit() && work.take(0);
  }

  bool run() noexcept {
    if (!scan()) return false;
    if (cols.size() < 2) return true;
    if (prior && !index()) return false;
    if (streaming) return stream();
    if (!pairs()) return false;
    for (size_t i = 0; i < splits.size(); ++i)
      if (!adjacent(i) || !triples(i) || !guards(i)) return false;
    return emit();
  }
};
} // namespace

bool discover_bridge(topology_bound_input input, const double *prices, size_t columns, uint64_t cap,
                     uint64_t pass, memory_budget &memory, topology_bound_meter &work, wide_recipe &out,
                     bridge_report &report, error &err, bool streaming, const hybrid_bank* prior,
                     bool projections, const buffer<double>* live) noexcept {
  out.primitives.clear();
  out.labels.clear();
  out.selection.clear();
  out.inputs.clear();
  out.cuts.clear();
  report = {};
  if (!input.columns || !input.sites || input.leaves == UINT64_MAX || !prices || columns < input.sites ||
      (projections && !prior) || (live && (!projections || live->size() < input.sites)))
    return fail(err, errc::malformed, columns, "invalid bridge separation request");
  if (input.leaves < 4 || !cap) return true;
  separator s{input, prices, cap, pass, memory, work, out, report, err, streaming || prior, prior, projections, live};
  if (s.run()) return true;
  report = {};
  out.primitives.clear();
  out.labels.clear();
  return false;
}
} // namespace matsen::larch3::topology_receipt_detail
