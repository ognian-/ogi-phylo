// Distance four. A bit represents a possible fourth increase, in domain order.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {
constexpr int N = 256;
struct Mask {
  std::array<uint64_t, N / 64> w{};
  void add(int i) { w[i / 64] |= uint64_t{1} << (i % 64); }
  void discard(int i) { w[i / 64] &= ~(uint64_t{1} << (i % 64)); }
  Mask operator&(const Mask &x) const {
    Mask y;
    for (int i = 0; i < N / 64; ++i)
      y.w[i] = w[i] & x.w[i];
    return y;
  }
  void merge(const Mask &x) {
    for (int i = 0; i < N / 64; ++i)
      w[i] |= x.w[i];
  }
  bool empty() const { return !(w[0] | w[1] | w[2] | w[3]); }
};
struct Demand {
  int row, amount;
};
struct Option {
  int col;
  Mask mask;
};
} // namespace
extern "C" int fourth(int m, int n, const uint8_t *data, const int32_t *slack,
                      const int32_t *anchor, int cap, int budget,
                      int32_t *answer, uint64_t *stats, int32_t *activeout,
                      int count, const int32_t *domain) {
  if (m < 0 || m > 300000 || n < 1 || n > 1024 || count < 1 || count > N ||
      cap < 1 || budget < 1)
    return -1;
  std::vector<const uint8_t *> col(n);
  std::vector<int> positive, idx(n, -1);
  for (int j = 0; j < n; ++j) {
    col[j] = data + size_t(j) * m;
    if (anchor[j])
      positive.push_back(j);
  }
  for (int j = 0; j < count; ++j) {
    if (domain[j] < 0 || domain[j] >= n || (j && domain[j] <= domain[j - 1]))
      return -1;
    idx[domain[j]] = j;
  }
  std::vector<std::vector<Demand>> need(n);
  for (int i : positive)
    for (int r = 0; r < m && int(need[i].size()) < budget; ++r)
      if (int v = int(col[i][r]) - slack[r]; v > 0)
        need[i].push_back({r, v});
  std::vector<Mask> sets;
  std::vector<int> base(m), mx(m);
  for (int r = 0; r < m; ++r) {
    int v = 0;
    for (int j = 0; j < count; ++j)
      v = std::max(v, int(col[domain[j]][r]));
    base[r] = int(sets.size());
    mx[r] = v;
    if (sets.size() + v > 4000000)
      return -2;
    sets.resize(sets.size() + v);
    for (int j = 0; j < count; ++j)
      for (int q = 0; q < col[domain[j]][r]; ++q)
        sets[base[r] + q].add(j);
  }
  std::array<Mask, N> tails{};
  for (int j = 0; j < count; ++j)
    for (int q = j; q < count; ++q)
      tails[j].add(q);
  std::vector<Option> options;
  options.reserve(positive.size());
  std::vector<int> act;
  std::vector<uint8_t> in(m);
  std::array<int, 9> move{};
  int found = 0;
  for (int a = 0; a < count; ++a) {
    if (count > 50 && !(a % 8))
      std::fprintf(stderr,
                   "first=%d branches=%llu scanned=%llu found=%d active=%zu\n",
                   a, (unsigned long long)stats[2],
                   (unsigned long long)stats[3], found, act.size());
    move[0] = domain[a];
    auto A = col[domain[a]];
    for (int b = a; b < count; ++b) {
      move[1] = domain[b];
      auto B = col[domain[b]];
      for (int c = b; c < count; ++c) {
        move[2] = domain[c];
        auto C = col[domain[c]];
        stats[0] += count - c;
        options.clear();
        // Five units must fit even before combining losses across sites.
        std::array<Mask, 6> reach{};
        reach[0] = tails[c];
        for (int i : positive) {
          if (i == move[0] || i == move[1] || i == move[2])
            continue;
          Mask mask = tails[c];
          if (idx[i] >= 0)
            mask.discard(idx[i]);
          for (const auto &[r, v] : need[i]) {
            int k = v - A[r] - B[r] - C[r];
            if (k <= 0)
              continue;
            if (k > mx[r]) {
              mask = {};
              break;
            }
            mask = mask & sets[base[r] + k - 1];
            if (mask.empty())
              break;
          }
          if (mask.empty())
            continue;
          options.push_back({i, mask});
          for (int u = 5; u > 0; --u)
            reach[u].merge(reach[std::max(0, u - anchor[i])] & mask);
        }
        if (reach[5].empty())
          continue;
        int num = 0;
        for (auto &opt : options) {
          opt.mask = opt.mask & reach[5];
          if (!opt.mask.empty())
            options[num++] = opt;
        }
        stats[1] += num;
        auto visit = [&](auto &self, int pos, int start, int remaining,
                         Mask allowed) -> bool {
          for (int h = start; h < num; ++h) {
            auto next = allowed & options[h].mask;
            if (next.empty())
              continue;
            int x = options[h].col;
            int left = (h == start ? remaining : anchor[x]) - 1;
            move[pos] = x;
            ++stats[2];
            auto deficit = [&](int r) {
              int d = -slack[r] - A[r] - B[r] - C[r];
              for (int j = 4; j <= pos; ++j)
                d += col[move[j]][r];
              return d;
            };
            auto test = [&](int r) {
              int d = deficit(r);
              if (d <= 0)
                return true;
              if (d > mx[r])
                return false;
              next = next & sets[base[r] + d - 1];
              return !next.empty();
            };
            bool ok = true;
            // Small shared list. Only complete proposals must satisfy every
            // row.
            if (pos >= 5) {
              const int last = std::min(int(act.size()), pos == 8 ? m : 32);
              for (int j = 0; j < last; ++j)
                if (!test(act[j])) {
                  std::swap(act[j], act[j / 2]);
                  ok = false;
                  break;
                }
            }
            if (!ok)
              continue;
            if (pos < 8) {
              int p = h + (left == 0);
              if (p < num && !self(self, pos + 1, p,
                                   left ? left : anchor[options[p].col], next))
                return false;
              continue;
            }
            ++stats[3];
            for (int r = 0; r < m; ++r) {
              if (in[r])
                continue;
              if (test(r))
                continue;
              in[r] = 1;
              activeout[act.size()] = r;
              act.push_back(r);
              ok = false;
              break;
            }
            if (!ok)
              continue;
            for (int j = 0; j < N / 64; ++j)
              for (auto bits = next.w[j]; bits; bits &= bits - 1) {
                if (found >= cap)
                  return false;
                move[3] = domain[j * 64 + std::countr_zero(bits)];
                std::copy(move.begin(), move.end(),
                          answer + size_t(9) * found++);
              }
          }
          return true;
        };
        if (!visit(visit, 4, 0, anchor[options[0].col], reach[5]))
          return -3;
      }
    }
  }
  stats[4] = act.size();
  return found;
}
