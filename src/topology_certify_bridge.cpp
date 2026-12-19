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
  uint64_t sites[6]{}, doubled{}, ranks[7]{};
  unsigned width{};
  uint16_t tips{}, debit{};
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
  bridge_menu menu;
  hybrid_bank* scratch;

  // Separate winners per site. A seven-tip unit facet need not dominate
  // a smaller panel or a normal with a doubled coordinate in a later fit.
  bool stars() const noexcept { return menu == bridge_menu::stars; }
  bool repeated() const noexcept { return menu == bridge_menu::repeated; }
  bool short_menu() const noexcept { return menu == bridge_menu::contrasts || menu == bridge_menu::weighted; }
  bool dual() const noexcept { return short_menu() || menu == bridge_menu::extensions; }
  size_t stride() const noexcept { return dual() ? 15 : prior ? 10 : streaming ? 5 : 3; }
  double cutoff() const noexcept {
    if (scratch) return eps;
    if (repeated()) return -16.;
    return stars() ? eps : dual() ? -1 - eps : prior && !projections ? -.5 - eps : eps;
  }
  unsigned tier(double gap) const noexcept {
    return dual() && gap < -eps ? 10 : prior && gap <= eps ? 5 : 0;
  }
  unsigned lane(const bid &b) const noexcept {
    if (stars() && b.width > 4) return b.width;
    const unsigned base = tier(b.deficit);
    if (!streaming || b.width != 3) return base + b.width - 2;
    return base + (b.doubled ? 3 : b.tips == 7 ? 4 : 1);
  }
  size_t anchor(size_t site, size_t contrast) const noexcept {
    return prior ? cols.size() + contrast : site;
  }
  bool improves(size_t anchor, unsigned family, double gap) const noexcept {
    if (gap <= cutoff()) return false;
    const auto offset = tier(gap);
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
      auto lower = live && (*live)[s] < prices[s] ? (*live)[s] : prices[s];
      // The largest triple debit is four. Larger individual prices
      // cannot give a positive violation, but can change after a refit.
      if ((scratch || this->repeated()) && lower > 4) lower = 4;
      if (repeated < 2 || (!scratch && lower >= (stars() ? 1 : 4) - cutoff())) continue;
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
      if (row.count < 2 || row.count > (stars() ? 6u : 4u) || row.divisor != 1) continue;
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
    b.debit = uint16_t(debit);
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
    ++report.candidates;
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
    if (repeated()) {
      // One winner per anchor loses alternatives which depend on
      // different private tips. Keep the bounded pool until sorting.
      if (best.size() == 16'384) { report.truncated = true; return true; }
      return push(best, b);
    }
    if (stars() && b.width >= 4) {
      // Keep the first rotated panel for this anchor in addition to
      // each member's best score. One dense cluster can otherwise
      // nominate a single overlapping panel for all its members.
      auto& first = best[stride() * anchor(ids[0], keys[0]) + b.width + 3];
      if (!first.width) first = b;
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
  // Favor violations supported by sparse columns. The score is advice
  // only. Quantization makes repeated permutations share a sorting key.
  double sparse_score(double gap, const size_t* ids, unsigned n) const noexcept {
    double mass = 1;
    for (unsigned j = 0; j < n; ++j) mass += input.columns[cols[ids[j]].site - 1].size;
    return double(uint64_t(gap / mass * 1e10 + .5)) * 1e-10;
  }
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
    const size_t width = scratch ? 160 : (dual() || stars()) ? 64 : 192;
    if ((dual() || stars() || (projections && !live)) && neighbors.size() > width) {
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
        if (stars()) {
          // A wedge may rely on a zero-priced bridge between arms.
          // Keep at least one fractional member to diversify the fit.
          if (gap <= eps || (cost(i) <= eps && cost(j) <= eps && cost(k) <= eps)) continue;
          if (!work.take(3)) return false;
          gap = sparse_score(gap, ids, 3);
        }
        if (repeated()) {
          // Avoid admitting a permutation twice through summation noise.
          gap = double(int64_t(gap * 1e8 + (gap < 0 ? -.5 : .5))) * 1e-8;
        } else if (contact) {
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
    // Keep distinct sites in a bounded neighborhood. The first half
    // rotates through alternatives, the rest favor cheap guards. This
    // also lets a cheap target connect three higher-priced guard splits.
    if (dual()) {
      constexpr size_t limit = 14;
      for (size_t j = 0; j < neighbors.size(); ++j) {
        if (!work.take(2 * limit)) return false;
        const auto k = neighbors[(j + pass * 31 + i * 17) % neighbors.size()];
        if (cost(k) + cost(i) >= 3 - cutoff()) continue;
        size_t a{};
        while (a < n && splits[g[a]].id != splits[k].id) ++a;
        if (a != n) continue;
        if (n < limit) g[n++] = k;
        else {
          size_t worst = limit / 2;
          for (a = worst + 1; a < limit; ++a)
            if (cost(g[a]) > cost(g[worst])) worst = a;
          if (cost(k) < cost(g[worst])) g[worst] = k;
        }
      }
    } else for (size_t j = 0; j < neighbors.size() && n < 32; ++j) {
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

  // On the named panel every alternate occurs at a common tip and one
  // private tip. Any two such binary splits conflict (UA witnesses 00),
  // so at most one incurs zero excess. Thus k sites give debit k-1.
  // Other states must not appear at the named tips. Test the reference
  // bitmaps explicitly, even for sites with several alternate states.
  bool witness(const size_t* keys, unsigned n, bid& b) noexcept {
    uint64_t rank[7]{};
    for (size_t w = 0; w < words; ++w) {
      if (!work.take(1 + 3 * n)) return false;
      uint64_t prefix[6]{}, refs = UINT64_MAX, common = UINT64_MAX;
      for (unsigned j = 0; j < n; ++j) {
        prefix[j] = refs;
        refs &= side(keys[j], false)[w];
        common &= side(keys[j], true)[w];
      }
      if (common && !rank[n]) rank[n] = w * 64 + __builtin_ctzll(common) + 1;
      refs = UINT64_MAX;
      for (unsigned j = n; j--;) {
        const auto mask = refs & prefix[j] & side(keys[j], true)[w];
        if (mask && !rank[j]) rank[j] = w * 64 + __builtin_ctzll(mask) + 1;
        refs &= side(keys[j], false)[w];
      }
    }
    for (unsigned j = 0; j <= n; ++j)
      if (!rank[j]) return true;
    b.width = n;
    for (unsigned j = 0; j <= n; ++j) b.ranks[b.tips++] = rank[j] - 1;
    return true;
  }

  // Fractional covers can be supported by several cycles of binding
  // pairs around one tip. Peeling the pendant arms leaves small groups
  // in which to exchange members between otherwise similar panels.
  // Enumerate five-site subsets of their 2-core and let them compete
  // at the ordinary sparse score, even if none wins an anchor outright.
  bool core_stars() noexcept {
    const auto first = best.size();
    for (size_t t = 0; t < input.leaves; ++t) {
      if (!work.take(splits.size() + 1)) return false;
      const auto tip = rotate(t, input.leaves);
      size_t arms[64]{}, n{};
      for (size_t i = 0; i < splits.size(); ++i) {
        if (cost(i) <= eps || !(side(i, true)[tip / 64] & (uint64_t{1} << (tip % 64)))) continue;
        if (n == 64) { report.truncated = true; break; }
        arms[n++] = i;
      }
      if (n < 5) continue;
      // Exactly one alternate per site can own this tip. Scan order
      // therefore gives sorted, distinct site numbers for each pair.
      uint64_t edges[64]{};
      if (!work.take(n * n)) return false;
      for (size_t j = 1; j < n; ++j)
        for (size_t i = 0; i < j; ++i) {
          if (__builtin_fabs(cost(arms[i]) + cost(arms[j]) - 1) > eps) continue;
          bid pair{};
          pair.width = 2;
          pair.sites[0] = cols[splits[arms[i]].id].site;
          pair.sites[1] = cols[splits[arms[j]].id].site;
          bool found{};
          if (!known(pair, 1, found)) return false;
          if (found) {
            edges[i] |= uint64_t{1} << j;
            edges[j] |= uint64_t{1} << i;
          }
        }
      auto live = UINT64_MAX >> (64 - n);
      for (;;) {
        auto keep = live;
        if (!work.take(n)) return false;
        for (auto mask = live; mask; mask &= mask - 1) {
          const auto i = __builtin_ctzll(mask);
          if (__builtin_popcountll(edges[i] & live) < 2) keep &= ~(uint64_t{1} << i);
        }
        if (keep == live) break;
        live = keep;
      }
      const auto size = __builtin_popcountll(live);
      if (size > 10) { report.truncated = true; continue; }
      if (size < 5) continue;
      for (auto mask = live; mask; mask = (mask - 1) & live) {
        if (!work.take()) return false;
        if (__builtin_popcountll(mask) != 5) continue;
        size_t keys[5]{}, ids[5]{}, k{};
        double gap = 4;
        if (!work.take(10)) return false;
        for (auto x = mask; x; x &= x - 1) {
          keys[k] = arms[__builtin_ctzll(x)];
          ids[k] = splits[keys[k]].id;
          gap -= cost(keys[k++]);
        }
        if (gap <= eps) continue;
        bid b{}, candidate{};
        if (!witness(keys, 5, b)) return false;
        if (!b.width) continue;
        b.deficit = sparse_score(gap, ids, 5);
        if (b.deficit <= eps) continue;
        if (!offer(b, ids, 4, keys, &candidate)) return false;
        if (!candidate.width) continue;
        bool seen{};
        for (size_t j = first; j < best.size() && !seen; ++j) {
          if (!work.take(5)) return false;
          seen = !compare(best[j], candidate);
        }
        if (seen) continue;
        if (!push(best, candidate)) return false;
        if (best.size() - first == 128) { report.truncated = true; return true; }
      }
    }
    return true;
  }

  // Grow several panels around each contrast. Favor a large shared
  // alternate population relative to the symmetric difference, with
  // cheaper sites first on ties. The anchor need not have the same
  // number of alternates as its neighbors.
  bool extend_star(size_t i) noexcept {
    if (cost(i) <= eps || neighbors.size() < 3) return true;
    struct edge { size_t key; double similarity; };
    edge order[64]{};
    size_t count{};
    const auto a = side(i, true);
    for (auto k : neighbors) {
      if (cost(k) <= eps) continue;
      const auto b = side(k, true);
      if (!work.take(2 * words + count + 1)) return false;
      uint64_t shared{}, diff{};
      for (size_t w = 0; w < words; ++w) {
        shared += __builtin_popcountll(a[w] & b[w]);
        diff += __builtin_popcountll(a[w] ^ b[w]);
      }
      const auto score = double(shared) / (1. + double(diff));
      size_t j = count++;
      while (j && (score > order[j - 1].similarity ||
                   (score == order[j - 1].similarity && cost(k) < cost(order[j - 1].key)))) {
        order[j] = order[j - 1];
        --j;
      }
      order[j] = {k, score};
    }
    for (size_t seed = 0; seed < count && seed < 4; ++seed) {
      const auto offset = seed ? seed - 1 : (pass * 1009 + i * 31) % count;
      size_t keys[6]{i}, ids[6]{splits[i].id};
      unsigned n = 1;
      double gap = -cost(i);
      for (size_t j = 0; j < count && n < 6; ++j) {
        if (!work.take(n)) return false;
        const auto k = order[(offset + j) % count].key;
        size_t t{};
        while (t < n && ids[t] != splits[k].id) ++t;
        if (t != n) continue;
        keys[n] = k;
        ids[n] = splits[k].id;
        bid b{};
        if (!witness(keys, n + 1, b)) return false;
        if (!b.width) continue;
        ++n;
        gap += 1 - cost(k);
        if (n < 4 || gap <= eps) continue;
        if (!work.take(n)) return false;
        b.deficit = sparse_score(gap, ids, n);
        if (b.deficit <= eps) continue;
        if (!offer(b, ids, n - 1, keys)) return false;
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
    size_t quota[15]{};
    if (streaming && !projections) {
      size_t available[15]{}, distinct{};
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
      // Disjoint quotas for strict, tight and mildly slack projections.
      // A dense set of positive pair deficits must not suppress all
      // weighted triples or the guard sweep's near-tight alternatives.
      constexpr unsigned short_rows[]{0, 1, 3, 0, 4, 5, 6, 8, 1, 0, 9, 10, 11, 13, 14, 5};
      constexpr unsigned weighted_rows[]{0, 1, 0, 3, 5, 0, 4, 0, 6, 0, 8, 1,
                                         5, 3, 0, 10, 5, 10, 11, 13, 14, 9};
      constexpr unsigned long_rows[]{2, 2, 7, 12};
      constexpr unsigned star_rows[]{1, 2, 5, 6, 3, 1, 2, 5, 4};
      size_t placed{};
      for (size_t j = 0; placed < cap && placed < distinct; ++j) {
        if (!work.take()) return false;
        const auto k = stars() ? star_rows[j % 9] :
                       menu == bridge_menu::weighted ? weighted_rows[j % 22] :
                       menu == bridge_menu::contrasts ? short_rows[j % 16] :
                       menu == bridge_menu::extensions ? long_rows[j % 4] :
                       prior ? contrast[j % 16] : schedule[j % 6];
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
      if (scratch) {
        if (!work.take(b.width)) return false;
        double gap = b.debit;
        for (unsigned j = 0; j < b.width; ++j)
          gap -= prices[b.sites[j] - 1] * (1 + unsigned(b.sites[j] == b.doubled));
        report.near += gap <= eps;
      } else {
        report.near += b.deficit <= eps;
      }
      if (b.width == 2)
        ++report.pairs;
      else if (b.width == 3) {
        ++report.triples;
        if (b.doubled) ++report.weighted;
      } else if (b.width == 4)
        ++report.four;
      else if (b.width == 5)
        ++report.five;
      else
        ++report.six;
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

  // Alternate separation with cheap price updates on the block floors
  // and the accumulated pairs and triples. A winner can be important
  // only after several competing panels have changed its site's price.
  // The scratch problem has no occurrence variables. Neither its prices
  // nor its masses enter the final LP or the certificate.
  bool feedback() noexcept {
    constexpr size_t limit = 65'536;
    const auto n = input.sites, first = scratch->rows.size();
    if (scratch->sites != n || scratch->columns != n)
      return fail(err, errc::malformed, n, "invalid projection scratch layout");
    buffer<bid> pool{memory, true};
    buffer<size_t> seen{memory, true};
    buffer<double> x{memory, true}, y{memory, true}, gradient{memory, true}, extrapolated{memory, true};
    buffer<double> site_step{memory, true}, row_step{memory, true};
    if (!work.take(2 * limit) || !seen.resize(2 * limit, err) ||
        !work.take(n) || !x.resize(n, err) || !work.take(n) || !site_step.resize(n, err) ||
        !work.take(n) || !gradient.resize(n, err) || !work.take(n) || !extrapolated.resize(n, err)) return false;
    for (size_t j = 0; j < n; ++j) x[j] = prices[j] > 4 ? 4 : prices[j] > 0 ? prices[j] : 0;
    for (unsigned turn = 0; turn < 10; ++turn, ++pass) {
      if (!work.take(best.size())) return false;
      for (auto& b : best) b = {};
      const auto left = work.limit - work.used;
      // A slice may interrupt a recursive pair-table calculation.
      // Restart the table even when its old storage still fits.
      table.clear();
      if (!slice(left / 6, [&]() noexcept { return pairs(); })) return false;
      if (turn && !slice(left / 3, [&]() noexcept {
            for (size_t rank = 0; rank < splits.size(); ++rank) {
              const auto i = rotate(rank, splits.size());
              if (!adjacent(i) || !triples(i)) return false;
            }
            return true;
          })) return false;

      // Different anchors, tip representatives and iterations can give
      // the same inequality. Match its full weighted vector and debit.
      if (!work.take(best.size())) return false;
      for (const auto& b : best) {
        if (!b.width) continue;
        if (pool.size() == limit) { report.truncated = true; break; }
        const auto key = ((b.sites[0] * 1000003 + b.sites[1]) * 1000033 + b.sites[2]) * 1000037 + b.doubled;
        auto pos = key % seen.size();
        while (seen[pos]) {
          if (!work.take()) return false;
          const auto& a = pool[seen[pos] - 1];
          if (a.sites[0] == b.sites[0] && a.sites[1] == b.sites[1] && a.sites[2] == b.sites[2] &&
              a.doubled == b.doubled && a.debit == b.debit) break;
          pos = (pos + 1) % seen.size();
        }
        if (seen[pos]) continue;
        if (!push(pool, b) || !push(scratch->rows, {scratch->coefficients.size(), b.width, b.debit, 1}))
          return false;
        seen[pos] = pool.size();
        for (unsigned j = 0; j < b.width; ++j)
          if (!push(scratch->coefficients, {b.sites[j] - 1, 1 + (b.sites[j] == b.doubled)})) return false;
      }

      // Diagonally preconditioned primal-dual hybrid gradient for
      // min sum(x), Ax >= h, x >= 0. Scale steps by column and row
      // sums. With nonnegative coefficients the product factor .9
      // keeps the scaled operator norm below one.
      const auto count = scratch->rows.size();
      if (!work.take(count) || !y.resize(count, err) || !work.take(count) || !row_step.resize(count, err) ||
          !work.take(n) || !work.take(n)) return false;
      for (auto& value : site_step) value = 0;
      size_t offset{};
      for (size_t i = 0; i < count; ++i) {
        const auto& row = scratch->rows[i];
        if (!row.count || row.first != offset || row.first > scratch->coefficients.size() ||
            row.count > scratch->coefficients.size() - row.first || row.divisor != 1)
          return fail(err, errc::malformed, i, "invalid projection scratch row");
        offset += row.count;
        if (!work.take(row.count)) return false;
        double sum{};
        for (size_t j = row.first; j < row.first + row.count; ++j) {
          const auto [column, value] = scratch->coefficients[j];
          if (column >= n || value <= 0)
            return fail(err, errc::malformed, i, "invalid projection scratch coefficient");
          site_step[column] += value;
          sum += value;
        }
        row_step[i] = .45 / sum;
      }
      for (auto& value : site_step) value = 2 / (value > 0 ? value : 1);
      bool done = turn == 9 || pool.size() == limit;
      const auto cost = 2 * scratch->coefficients.size() + 2 * count + 2 * n;
      for (unsigned iteration = 0; iteration < (done ? 600u : 180u); ++iteration) {
        if ((work.limit - work.used) / 2 < cost) { report.truncated = done = true; break; }
        if (!work.take(cost)) return false;
        for (auto& g : gradient) g = -1;
        for (size_t i = 0; i < count; ++i) {
          const auto& row = scratch->rows[i];
          for (size_t j = row.first; j < row.first + row.count; ++j) {
            const auto [column, value] = scratch->coefficients[j];
            gradient[column] += value * y[i];
          }
        }
        for (size_t j = 0; j < n; ++j) {
          auto next_price = x[j] + site_step[j] * gradient[j];
          if (next_price < 0) next_price = 0;
          extrapolated[j] = 2 * next_price - x[j];
          x[j] = next_price;
        }
        for (size_t i = 0; i < count; ++i) {
          const auto& row = scratch->rows[i];
          double gap = row.rhs;
          for (size_t j = row.first; j < row.first + row.count; ++j) {
            const auto [column, value] = scratch->coefficients[j];
            gap -= value * extrapolated[column];
          }
          y[i] += row_step[i] * gap;
          if (y[i] < 0) y[i] = 0;
        }
      }
      if (done) break;
      if (!work.take(cols.size())) return false;
      for (auto& c : cols) c.price = x[c.site - 1];
    }
    best.clear();
    if (!work.take(pool.size())) return false;
    for (size_t i = 0; i < pool.size(); ++i) {
      if (y[first + i] <= .02) continue;
      auto b = pool[i];
      b.deficit = y[first + i];
      if (!push(best, b)) return false;
    }
    return emit() && work.take(0);
  }

  bool stream() noexcept {
    const auto remaining = work.limit - work.used;
    const auto slots = repeated() ? size_t{16'384} : best.size();
    const auto reserve = slots < remaining / 3 / 192 ? slots * 192 : remaining / 3;
    const auto end = work.limit - reserve;
    const auto room = end - work.used;
    if (repeated()) {
      best.clear();
      if (!slice(room, [&]() noexcept {
        for (size_t rank = 0; rank < splits.size() && !report.truncated; ++rank) {
          const auto i = rotate(rank, splits.size());
          if (!adjacent(i) || !triples(i)) return false;
        }
        return true;
      })) return false;
      return emit() && work.take(0);
    }
    if (stars()) {
      if (!slice(room / 8, [&]() noexcept { return core_stars(); })) return false;
      if (!slice(end - work.used, [&]() noexcept {
        for (size_t rank = 0; rank < splits.size(); ++rank) {
          const auto i = rotate(rank, splits.size());
          if (!adjacent(i) || !extend_star(i) || !triples(i)) return false;
        }
        return true;
      })) return false;
      return emit() && work.take(0);
    }
    // Include the pair lookup table in the share before dividing search.
    const auto pairs_budget = room > 65536 ? 65536 + (room - 65536) / 3 : room / 3;
    if (live) {
      if (!work.take(splits.size()) || !degree.resize(splits.size(), err)) return false;
      for (size_t i = 0; i < splits.size(); ++i) {
        if (!work.take() || !adjacent(i)) return false;
        degree[i] = neighbors.size();
        report.edges += degree[i];
      }
    } else if (menu != bridge_menu::extensions &&
               !slice(pairs_budget, [&]() noexcept { return pairs(); })) return false;
    if (live && work.used >= end) { report.truncated = true; return true; }
    const auto left = end - work.used;
    if (!projections && !short_menu() &&
        !slice(menu == bridge_menu::extensions ? left : left / 8, [&]() noexcept {
          for (size_t rank = 0; rank < splits.size(); ++rank) {
            if (!work.take()) return false;
            const auto i = rotate(rank, splits.size());
            if ((!prior && cost(i) < .75 - eps) || cost(i) >= 3 - cutoff()) continue;
            if (!adjacent(i) || !guards(i)) return false;
          }
          return true;
        }))
      return false;
    if (menu != bridge_menu::extensions && !slice(end - work.used, [&]() noexcept {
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
    if (scratch) return feedback();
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
                     bool projections, const buffer<double>* live, bridge_menu menu, hybrid_bank* scratch) noexcept {
  out.primitives.clear();
  out.labels.clear();
  out.selection.clear();
  out.inputs.clear();
  out.cuts.clear();
  report = {};
  if (!input.columns || !input.sites || input.leaves == UINT64_MAX || !prices || columns < input.sites ||
      (projections && !prior) || (live && (!projections || live->size() < input.sites)) ||
      (menu != bridge_menu::standard && (!prior || projections)) ||
      (scratch && (menu != bridge_menu::weighted || scratch == prior)))
    return fail(err, errc::malformed, columns, "invalid bridge separation request");
  if (input.leaves < 4 || !cap) return true;
  separator s{input, prices, cap, pass, memory, work, out, report, err,
              streaming || prior, prior, projections, live, menu, scratch};
  if (s.run()) return true;
  report = {};
  out.primitives.clear();
  out.labels.clear();
  return false;
}
} // namespace matsen::larch3::topology_receipt_detail
