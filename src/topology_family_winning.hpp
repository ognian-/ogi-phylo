#pragma once
#include "topology_family_mixed.hpp"

namespace matsen::larch3::family_commands::marked_splits::mixed {

// Two simultaneous Fitch messages. The first is a binary relaxation of
// the cheap site, including its stem; the other is a raw root mask, with
// at most three states, on the cut. In particular 1170 stays ternary.
struct gate {
  uint8_t label[63]{};
  unsigned accept{};
};

struct joint {
  engine& arithmetic;
  run& job{arithmetic.job};
  using code = __uint128_t;
  struct cell { number ways{}; unsigned low{}, high{}, score{}; };
  struct row {
    cell values[63]{};
    unsigned n{};
    void add(unsigned u, unsigned v, unsigned d, const number& x) noexcept {
      values[n++] = {x, u, v, d};
    }
  };
  struct memo {
    code key{};
    unsigned start{}, length{}, generation{};
  };
  static constexpr unsigned slots = 1u << 15, space = 1u << 18;
  buffer<memo> table{job.memory, true};
  buffer<cell> cells{job.memory, true};
  unsigned generation{}, used{}, load{};
  bool capped{};
  uint64_t start{};

  bool reset() noexcept {
    used = load = 0;
    capped = false;
    start = job.work.used;
    if (generation == UINT32_MAX)
      return fail(job.err, errc::resource_limit, generation, "joint generations");
    ++generation;
    return !table.empty() || (job.work.take(slots + space) && table.resize(slots, job.err) &&
                             cells.resize(space, job.err));
  }

  static code terminal(unsigned low, unsigned high) noexcept {
    return code(1) << (6 * (7 * (low-1) + high-1));
  }
  static unsigned fitch(unsigned a, unsigned b) noexcept { return (a&b) ? a&b : a|b; }
  using dense = number[3][7][3];
  static void pack(const dense& x, row& y) noexcept {
    for (unsigned i = 0; i < 3; ++i) for (unsigned j = 0; j < 7; ++j)
      for (unsigned k = 0; k < 3; ++k)
        if (x[i][j][k].n) y.add(i+1, j+1, k, x[i][j][k]);
  }
  bool join(dense& out, const memo& a, const memo& b, uint64_t ways) noexcept {
    if (!job.work.take(1 + a.length*(1 + b.length))) return false;
    for (unsigned i = 0; i < a.length; ++i) {
      const auto& x = cells[a.start+i];
      auto n = x.ways;
      if (!arithmetic.scale(n, ways)) return false;
      for (unsigned j = 0; j < b.length; ++j) {
        const auto& y = cells[b.start+j];
        const auto d = x.score+y.score+!(x.low&y.low);
        if (d > 2) continue;
        if (!arithmetic.add_product(out[fitch(x.low,y.low)-1][fitch(x.high,y.high)-1][d],
                                    n, y.ways)) return false;
      }
    }
    return true;
  }
  struct type { code key; unsigned n; };
  bool divide(dense& out, code key, const type* labels, unsigned remaining, code left,
              uint64_t ways) noexcept {
    if (!remaining) {
      if (left == key) return true;
      const auto* l = solve(left);
      if (!l) return false;
      const auto copy = *l;
      const auto* r = solve(key-left);
      return r && join(out, copy, *r, ways);
    }
    const auto& k = labels[remaining-1];
    if (!job.work.take(1+k.n)) return false;
    uint64_t mult = 1;
    for (unsigned i = 0; i <= k.n; ++i) {
      if (!divide(out, key, labels, remaining-1, left+k.key*i, ways*mult)) return false;
      mult = uint64_t(__uint128_t(mult)*(k.n-i)/(i+1));
    }
    return true;
  }
  // Multiset key with one six-bit lane per joint mask. Distinguished
  // terminal on the left removes reflection and fixes labelled weights.
  const memo* solve(code key) noexcept {
    uint64_t h = uint64_t(key>>64) * 0x9e3779b97f4a7c15ULL ^ uint64_t(key);
    h = (h ^ (h>>30))*0xbf58476d1ce4e5b9ULL;
    h = (h ^ (h>>27))*0x94d049bb133111ebULL;
    auto pos = (h ^ (h>>31)) & (slots-1);
    while (table[pos].generation == generation) {
      if (table[pos].key == key) return &table[pos];
      if (!job.work.take()) return nullptr;
      pos = (pos+1) & (slots-1);
    }
    if (load >= slots/2 || job.work.used-start >= 2'000'000'000) {
      capped = true;
      return nullptr;
    }
    if (!job.work.take(128)) return nullptr;
    type labels[21]{};
    unsigned length{};
    for (unsigned i = 0; i < 21; ++i) {
      const unsigned n = unsigned((key >> (6*i)) & 63);
      if (n) labels[length++] = {code(1) << (6*i), n};
    }
    row result{};
    if (length == 1) {
      const auto i = uint64_t(key) ? __builtin_ctzll(uint64_t(key)) : 64+__builtin_ctzll(uint64_t(key>>64));
      auto ways = engine::literal(1);
      for (unsigned j = 2; j <= labels[0].n; ++j)
        if (!arithmetic.scale(ways, 2*j-3)) return nullptr;
      // Use the lane bit, not the trailing bit of its multiplicity.
      const unsigned lane = unsigned(i / 6);
      result.add(lane/7+1, lane%7+1, 0, ways);
    } else {
      dense total{};
      --labels[length-1].n;
      if (!divide(total, key, labels, length, labels[length-1].key, 1)) return nullptr;
      pack(total, result);
    }
    if (used+result.n > space) {
      capped = true;
      return nullptr;
    }
    while (table[pos].generation == generation) {
      if (!job.work.take()) return nullptr;
      pos = (pos+1) & (slots-1);
    }
    ++load;
    auto& slot = table[pos];
    slot = {key, used, result.n, generation};
    for (unsigned i = 0; i < result.n; ++i) cells[used++] = result.values[i];
    return &slot;
  }

  bool attach(dense& out, const row* const* nested, size_t count, code key,
              unsigned paid, const number& weight) noexcept {
    if (count) {
      const auto& child = *nested[count-1];
      if (!job.work.take(1 + child.n)) return false;
      for (unsigned j = 0; j < child.n; ++j) {
        const auto& c = child.values[j];
        if (c.score+paid > 2) continue;
        number next{};
        if (!arithmetic.add_product(next, weight, c.ways) ||
            !attach(out, nested, count-1, key+terminal(c.low,c.high), c.score+paid, next)) return false;
      }
      return true;
    }
    const auto* x = solve(key);
    if (!x || !job.work.take(1 + x->length)) return false;
    for (unsigned i = 0; i < x->length; ++i) {
      const auto& c = cells[x->start+i];
      if (c.score+paid <= 2 &&
          !arithmetic.add_product(out[c.low-1][c.high-1][c.score+paid], weight, c.ways)) return false;
    }
    return true;
  }
  bool evaluate(const shape& tree, coloring low, uint64_t stem, const gate& g, number& result) noexcept {
    if (!job.work.take(64 + tree.count*128)) return false;
    row values[vertices]{};
    for (size_t i = 0; i < tree.count; ++i) {
      code key{};
      for (auto mask = tree.free[i]; mask; mask &= mask-1) {
        const auto port = mask & -mask;
        const auto label = g.label[__builtin_ctzll(port)];
        if (!label || label > 7)
          return fail(job.err, errc::invalid_graph, label, "missing joint mask");
        key += terminal(port & low.red ? 1 : port & low.blue ? 2 : 3, label);
      }
      const row* nested[vertices]{};
      size_t children{};
      for (size_t j = 0; j < i; ++j) if (tree.parent[j] == i) nested[children++] = values + j;
      dense total{};
      if (!attach(total, nested, children, key, 0, engine::literal(1))) return false;
      pack(total, values[i]);
    }
    const unsigned exterior = stem & low.red ? 1 : stem & low.blue ? 2 : 3;
    const auto& root = values[tree.count-1];
    for (unsigned i = 0; i < root.n; ++i) {
      const auto& c = root.values[i];
      if (c.score+!(c.low & exterior) > 2 || !((g.accept>>c.high)&1)) continue;
      if (!arithmetic.add_product(result, c.ways, engine::literal(1))) return false;
    }
    return true;
  }
};
}  // namespace matsen::larch3::family_commands::marked_splits::mixed
