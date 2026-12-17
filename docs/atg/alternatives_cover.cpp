// Advisory terminal-attachment chart. Native weighted proof replay is
// independent.
#include "active_parity.cpp"
#include <array>

namespace {
constexpr int cap = 8;
constexpr uint64_t lowbits = 0x5555555555555555ULL;
uint64_t diff(uint64_t a, uint64_t b) {
  const auto x = a ^ b;
  return (x | (x >> 1)) & lowbits;
}
struct panel : solver {
  std::array<std::vector<uint64_t>, cap> terms;
  unsigned separation[cap][cap], chart[1 << cap];
  int available;
  unsigned max_arity;
  uint64_t placed[cap];
  unsigned groups[cap], size;
  bool capped;

  unsigned attachment(unsigned best) {
    // All component vertices have one attachment in this piece. Any
    // path between two such words has at most best edges if improving.
    for (unsigned i = 0; i < size; ++i)
      for (unsigned j = 0; j < i; ++j)
        if (separation[groups[i]][groups[j]] > best)
          return best;
    if (size > max_arity) {
      capped = true;
      return 1;
    }
    std::sort(groups, groups + size, [&](auto a, auto b) {
      return terms[a].size() < terms[b].size();
    });
    return choose(0, best);
  }

  unsigned choose(unsigned depth, unsigned best) {
    if (!best)
      return 0;
    if (depth == size) {
      unsigned length = 0;
      for (unsigned i = 1; i < size; ++i) {
        uint64_t novel = lowbits;
        for (unsigned j = 0; j < i; ++j)
          novel &= diff(placed[i], placed[j]);
        length += std::popcount(novel);
      }
      // Exact minimum changes on three or four concrete attachment words.
      // Each informative four-way site has one preferred bipartition.
      unsigned extra = 0;
      for (unsigned i = 3; i < size; ++i)
        for (unsigned j = 2; j < i; ++j)
          for (unsigned k = 1; k < j; ++k)
            for (unsigned h = 0; h < k; ++h) {
              const auto a = placed[h], b = placed[k], c = placed[j],
                         d = placed[i];
              unsigned ab =
                  std::popcount(~diff(a, b) & ~diff(c, d) & diff(a, c));
              unsigned ac =
                  std::popcount(~diff(a, c) & ~diff(b, d) & diff(a, b));
              unsigned ad =
                  std::popcount(~diff(a, d) & ~diff(b, c) & diff(a, b));
              extra = std::max(extra, ab + ac + ad - std::max({ab, ac, ad}));
            }
      // At least one hidden vertex since observed components are distinct.
      auto h = length + extra >= size ? length + extra - size + 1 : 1;
      return std::min(best, h);
    }
    for (auto word : terms[groups[depth]]) {
      if (available == 0) {
        capped = true;
        return 1;
      }
      --available;
      bool viable = true;
      for (unsigned j = 0; j < depth; ++j)
        if (unsigned(distance(placed[j], word)) > best) {
          viable = false;
          break;
        }
      if (!viable)
        continue;
      placed[depth] = word;
      best = choose(depth + 1, best);
      if (best <= 1)
        return best;
    }
    return best;
  }

  unsigned run(unsigned n, unsigned m, unsigned k, int visits, unsigned arity) {
    for (unsigned i = 0; i < m; ++i) {
      terms[i].clear();
      std::fill(separation[i], separation[i] + m, 33);
    }
    for (unsigned i = 0; i < n; ++i)
      terms[label[i]].push_back(word[i]);
    for (unsigned i = 0; i < m; ++i)
      for (unsigned j = 0; j < i; ++j) {
        unsigned d = 33;
        for (auto a : terms[i])
          for (auto b : terms[j])
            d = std::min(d, unsigned(distance(a, b)));
        separation[i][j] = separation[j][i] = d;
      }
    capped = false;
    available = visits;
    max_arity = arity;
    const unsigned full = (1u << m) - 1;
    for (unsigned s = 1; s <= full; ++s) {
      size = 0;
      for (unsigned t = s; t; t &= t - 1)
        groups[size++] = std::countr_zero(t);
      if (size == 1) {
        chart[s] = 0;
        continue;
      }
      if (size == 2) {
        chart[s] = separation[groups[0]][groups[1]] - 1;
        continue;
      }
      unsigned best = k + 1;
      // Split at a terminal articulation. Its component can supply
      // different attachment words to the two incident subtrees.
      for (unsigned t = s; t; t &= t - 1) {
        const auto pivot = t & -t, rest = s ^ pivot;
        for (unsigned a = (rest - 1) & rest; a; a = (a - 1) & rest) {
          if (a > (rest ^ a))
            continue;
          best = std::min(best, chart[pivot | a] + chart[s ^ a]);
        }
      }
      chart[s] = attachment(best);
    }
    return chart[full];
  }
};
} // namespace
extern "C" int projected_chart(int tips, int columns, const uint8_t *states,
                               int rows, const int *sites, const int *budgets,
                               int *out, int visits, int arity) {
  if (tips < 2 || tips > limit || columns < 2 || rows < 0 || !sites ||
      !budgets || !out || !states || visits < 1 || arity < 3 || arity > cap)
    return 0;
  panel s;
  for (size_t j = 0; j < size_t(tips) * columns; ++j)
    if (states[j] > 3)
      return 0;
  for (int i = 0; i < rows; ++i) {
    auto *r = out + size_t(i) * 5;
    const int *q = sites + size_t(i) * 33;
    const int w = q[0], k = budgets[i];
    if (w < 2 || w > 32 || k < 0 || k > 10)
      return 0;
    std::fill(s.word, s.word + tips, 0);
    for (int j = 0; j < w; ++j) {
      int id = q[j + 1];
      if (id < 0 || id >= columns || (j && id <= q[j]))
        return 0;
      auto *column = states + size_t(id) * tips;
      for (int t = 0; t < tips; ++t)
        s.word[t] |= uint64_t(column[t]) << (2 * j);
    }
    std::sort(s.word, s.word + tips);
    auto n = int(std::unique(s.word, s.word + tips) - s.word);
    for (int j = 0; j < n; ++j) {
      s.owner[j] = j;
      s.label[j] = -1;
    }
    for (int j = 1; j < n; ++j)
      for (int h = 0; h < j; ++h)
        if (s.distance(s.word[j], s.word[h]) == 1)
          s.owner[s.representative(j)] = s.representative(h);
    int m = 0;
    for (int j = 0; j < n; ++j) {
      auto a = s.representative(j);
      if (s.label[a] < 0)
        s.label[a] = m++;
      s.label[j] = s.label[a];
    }
    r[0] = n;
    r[1] = m;
    r[2] = r[3] = r[4] = 0;
    if (m >= 3 && m <= cap) {
      r[2] = s.run(n, m, k, visits, arity);
      r[3] = s.capped;
      r[4] = visits - s.available;
    }
  }
  return 1;
}
