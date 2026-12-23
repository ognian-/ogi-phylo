#pragma once

#include "topology_family_math.hpp"

namespace matsen::family::packets {

// Input is a deterministic named split grammar, never a physical DAG with
// multiple copies of a production. One independent bit per metered split.
// An overlapping offer is a *query* on these bits, not an extra derivation.
struct rule {
  size_t parent, left, right;
  uint64_t bit;
};
struct term {
  uint64_t required;
  natural count;
};
struct range {
  size_t begin{}, end{};
};
struct product {
  size_t left, right, next;
  uint64_t bit;
};
struct state {
  size_t head{SIZE_MAX};
  uint64_t price{};
  range bins{};
  bool live{};
};

// Sparse OR convolution on the live rows of a fixed-score winning chart.
// Each state owns a contiguous range in terms. Old hash entries (indices
// before the current row) become empty slots without clearing the table.
class histogram {
  topology_bound_meter& work;
  family_math& math;
  error& err;
  buffer<size_t> slots;
  size_t begin{};

  size_t home(uint64_t key) const noexcept {
    key = (key ^ (key >> 30)) * 0xbf58476d1ce4e5b9ULL;
    key = (key ^ (key >> 27)) * 0x94d049bb133111ebULL;
    return (key ^ (key >> 31)) & (slots.size() - 1);
  }
  bool grow() noexcept {
    if (slots.size() > SIZE_MAX / 2)
      return fail(err, errc::overflow, begin, "permission table size overflow");
    const size_t n = slots.empty() ? 8 : slots.size() * 2;
    slots.clear();
    if (!work.take(n) || !slots.resize(n, err)) return false;
    for (size_t i = begin; i < terms.size(); ++i) {
      size_t j = home(terms[i].required);
      while (slots[j]) {
        if (!work.take()) return false;
        j = (j + 1) & (n - 1);
      }
      slots[j] = i + 1;
    }
    return true;
  }
  bool collect(term x) noexcept {
    if (!work.take()) return false;
    if (terms.size() - begin >= slots.size() / 2 && !grow()) return false;
    size_t j = home(x.required);
    while (slots[j] > begin) {
      if (!work.take()) return false;
      auto& y = terms[slots[j] - 1];
      if (y.required == x.required) return math.add(x.count, y.count, y.count);
      j = (j + 1) & (slots.size() - 1);
    }
    if (!terms.push(x, err)) return false;
    slots[j] = terms.size();
    return true;
  }

 public:
  buffer<term> terms;
  range result{};
  uint64_t products{}, live{}, arcs{};

  histogram(memory_budget& m, topology_bound_meter& w, family_math& a, error& e) noexcept
      : work{w}, math{a}, err{e}, slots{m,true}, terms{m,true} {}

  // The caller has marked exactly the minimum-cost roots live. Construction
  // guarantees two earlier children on disjoint clades and unambiguous sums.
  bool propagate(buffer<state>& rows, const buffer<product>& links, range roots) noexcept {
    if (!terms.empty() || roots.begin >= roots.end || roots.end != rows.size())
      return fail(err, errc::invalid_graph, roots.begin, "invalid winning roots");
    if (!work.take(rows.size())) return false;
    for (size_t i = rows.size(); i--;) {
      const auto& row = rows[i];
      if (!row.live) continue;
      ++live;
      for (size_t k = row.head; k != SIZE_MAX; k = links[k].next) {
        if (!work.take()) return false;
        if (k >= links.size() || links[k].left >= i || links[k].right >= i ||
            (links[k].next != SIZE_MAX && links[k].next >= k))
          return fail(err, errc::invalid_graph, k, "invalid winning backpointer");
        ++arcs;
        rows[links[k].left].live = rows[links[k].right].live = true;
      }
    }
    natural one{};
    if (!math.one(one) || !work.take(rows.size())) return false;
    for (size_t i = 0; i < rows.size(); ++i) {
      auto& row = rows[i];
      if (!row.live) continue;
      begin = terms.size();
      if (row.head == SIZE_MAX && !terms.push({0,one}, err)) return false;
      for (size_t k = row.head; k != SIZE_MAX; k = links[k].next) {
        const auto& edge = links[k];
        const auto l = rows[edge.left].bins, r = rows[edge.right].bins;
        for (size_t a = l.begin; a < l.end; ++a)
          for (size_t b = r.begin; b < r.end; ++b) {
            // collect may relocate the entire term array.
            const auto x = terms[a], y = terms[b];
            natural n{};
            if (!math.mul(x.count, y.count, n) ||
                !collect({x.required | y.required | edge.bit,n})) return false;
            ++products;
          }
      }
      row.bins = {begin,terms.size()};
    }
    begin = terms.size();
    for (size_t i = roots.begin; i < roots.end; ++i) {
      const auto r = rows[i].bins;
      for (size_t k = r.begin; k < r.end; ++k)
        if (!collect(terms[k])) return false;
    }
    result = {begin,terms.size()};
    return result.end > result.begin || fail(err, errc::invalid_graph, begin, "empty winning family");
  }

  // Zero means no tree at the pooled optimum. The restricted grammar
  // might have a more expensive optimum, which requires a new chart.
  bool query(uint64_t allowed, natural& n) noexcept {
    if (result.end == result.begin || !work.take(result.end-result.begin)) return false;
    n = {};
    for (size_t i = result.begin; i < result.end; ++i)
      if (!(terms[i].required & ~allowed) && !math.add(n,terms[i].count,n)) return false;
    return true;
  }

  // Append the full sparse histogram of a constituent offer without
  // repricing. Compress the allowed bits in their original order, so
  // masks agree exactly with a separate run on this offer. Empty means
  // the caller must reprice before making any best-price assertion.
  bool project(uint64_t allowed, buffer<term>& output) noexcept {
    if (&output == &terms || result.begin == result.end ||
        !work.take(result.end-result.begin+1)) return false;
    for (size_t i = result.begin; i < result.end; ++i) {
      const auto x = terms[i];
      if (x.required & ~allowed) continue;
      uint64_t bits = allowed, key{};
      for (uint64_t bit = 1; bits; bit <<= 1) {
        if (!work.take()) return false;
        if (x.required & (bits & -bits)) key |= bit;
        bits &= bits-1;
      }
      if (!work.take() || !output.push({key,x.count},err)) return false;
    }
    return true;
  }
};

// One-shot builder for named, possibly incomplete menus. Scores use
// four-bit Fitch masks, including the fixed reference at the unary root.
// Every clade/profile keeps all its cheapest products. More expensive
// products for the same profile can never occur in a global menu winner.
class chart {
  topology_bound_meter& work;
  error& err;
  buffer<range> spans;
  buffer<state> rows;
  buffer<product> links;
  buffer<uint64_t> profiles, scratch;
  size_t width{};

  uint64_t join(const uint64_t* x, const uint64_t* y) noexcept {
    uint64_t cost{};
    for (size_t i = 0; i < width; ++i) {
      const uint64_t u = x[i] & y[i];
      const uint64_t empty = ~(u | (u >> 1) | (u >> 2) | (u >> 3)) & 0x1111111111111111ULL;
      scratch[i] = u | ((x[i] | y[i]) & (15 * empty));
      cost += __builtin_popcountll(empty);
    }
    return cost;
  }
  const uint64_t* profile(size_t j) const noexcept { return profiles.data() + j * width; }
  bool append(const uint64_t* masks) noexcept {
    if (!work.take(width) || !rows.push({},err)) return false;
    for (size_t i = 0; i < width; ++i)
      if (!profiles.push(masks[i],err)) return false;
    return true;
  }
  bool combine(size_t start, size_t a, size_t b, uint64_t tag) noexcept {
    if (!work.take(width)) return false;
    ++pairs;
    const auto price = rows[a].price + rows[b].price + join(profile(a),profile(b));
    size_t j = start;
    for (; j < rows.size(); ++j) {
      if (!work.take(width)) return false;
      if (!__builtin_memcmp(profile(j),scratch.data(),width*sizeof(uint64_t))) break;
    }
    if (j == rows.size() && !append(scratch.data())) return false;
    auto& row = rows[j];
    if (row.head != SIZE_MAX && price > row.price) return true;
    if (price < row.price) row.head = SIZE_MAX;
    if (!links.push({a,b,row.head,tag},err)) return false;
    row.head = links.size() - 1;
    row.price = price;
    return true;
  }
  // Masks are little-endian arrays of 64-bit words. Tip masks first in
  // rank order, then distinct increasing nonsingletons ending in all tips.
  bool validate(size_t tips, const buffer<uint64_t>& masks, const buffer<rule>& grammar) noexcept {
    const auto words = (tips+63)/64;
    const auto n = masks.size()/words;
    if (n <= tips || masks.size()%words) return false;
    for (size_t j = 0; j < n; ++j) {
      if (!work.take(words)) return false;
      size_t bits{};
      int cmp{};
      for (size_t i = 0; i < words; ++i) {
        const uint64_t x = masks[j*words+i];
        if (j < tips && x != (i == j/64 ? uint64_t{1} << (j%64) : 0)) return false;
        if (i+1 == words && tips%64 && x >> (tips%64)) return false;
        bits += __builtin_popcountll(x);
        if (j > tips) {
          const auto y = masks[(j-1)*words+i];
          if (x != y) cmp = x > y ? 1 : -1;
        }
      }
      if ((j >= tips && bits < 2) || (j > tips && cmp <= 0) || (j+1 == n && bits != tips))
        return false;
    }
    uint64_t seen{};
    rule prev{};
    for (const auto& r : grammar) {
      if (!work.take(words) || r.parent < tips || r.parent >= n || r.left >= r.right ||
          r.right >= r.parent || (r.bit & (r.bit-1)) || (r.bit & seen) ||
          r.parent < prev.parent || (r.parent == prev.parent &&
            (r.left < prev.left || (r.left == prev.left && r.right <= prev.right)))) return false;
      for (size_t i = 0; i < words; ++i) {
        const auto a = masks[r.left*words+i], b = masks[r.right*words+i];
        if ((a & b) || (a | b) != masks[r.parent*words+i]) return false;
      }
      prev = r;
      seen |= r.bit;
    }
    return true;
  }

 public:
  histogram counts;
  uint64_t score{UINT64_MAX}, pairs{}, build_work{};
  chart(memory_budget& m, topology_bound_meter& w, family_math& a, error& e) noexcept
      : work{w}, err{e}, spans{m,true}, rows{m,true}, links{m,true}, profiles{m,true},
        scratch{m,true}, counts{m,w,a,e} {}

  // labels: reference then tips, 16 observations per word, low nibble
  // first. Unused high nibbles must all equal 1 (zero cost at all joins).
  bool solve(size_t tips, size_t sites, const buffer<uint64_t>& labels,
             const buffer<uint64_t>& masks, const buffer<rule>& grammar) noexcept {
    const auto start = work.used;
    if (width || tips < 2 || tips > 1'000'000 || !sites || sites > 100'000'000 ||
        !validate(tips,masks,grammar))
      return fail(err,errc::invalid_graph,0,"invalid or duplicate named split");
    width = (sites+15)/16;
    if (labels.size()/width != tips+1 || labels.size()%width || !work.take(labels.size()))
      return fail(err,errc::invalid_graph,0,"invalid observation dimensions");
    const uint64_t ones = 0x1111111111111111ULL;
    for (size_t j = 0; j < labels.size(); ++j) {
      const auto x = labels[j];
      if (((x | (x>>1) | (x>>2) | (x>>3)) & ones) != ones ||
          (sites%16 && j%width == width-1 && ((x ^ ones) >> (4*(sites%16)))))
        return fail(err,errc::invalid_graph,j,"invalid observation mask or padding");
    }
    const auto n = masks.size()/((tips+63)/64);
    if (!work.take(n+width) || !scratch.resize(width,err) || !spans.resize(n,err)) return false;
    for (size_t j = 0; j < tips; ++j) {
      if (!append(labels.data()+(j+1)*width)) return false;
      spans[j] = {j,j+1};
    }
    size_t k{};
    for (size_t j = tips; j < n; ++j) {
      const auto first = rows.size();
      while (k < grammar.size() && grammar[k].parent == j) {
        const auto r = grammar[k++];
        const auto l = spans[r.left], h = spans[r.right];
        if (h.begin == h.end) continue;
        for (size_t a = l.begin; a < l.end; ++a)
          for (size_t b = h.begin; b < h.end; ++b)
            if (!combine(first,a,b,r.bit)) return false;
      }
      spans[j] = {first,rows.size()};
    }
    const auto roots = spans[n-1];
    if (roots.begin == roots.end) return fail(err,errc::invalid_graph,n,"no complete derivation");
    for (size_t j = roots.begin; j < roots.end; ++j) {
      if (!work.take(width)) return false;
      rows[j].price += join(labels.data(),profile(j));
      if (rows[j].price < score) score = rows[j].price;
    }
    for (size_t j = roots.begin; j < roots.end; ++j) rows[j].live = rows[j].price == score;
    build_work = work.used - start;
    return counts.propagate(rows,links,roots);
  }
};

}  // namespace matsen::family::packets
