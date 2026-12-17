// Enumerate exactly two increases from a d10 site-excess anchor.
// The transposed matrix is nonnegative. Gap >= 0 is the slack at the anchor.
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>
namespace {
struct Demand {
  int row, amount;
};
} // namespace
extern "C" int layer(int m, int n, const uint8_t *data, const int32_t *slack,
                     const int32_t *anchor, int cap, int budget,
                     int32_t *answer, uint64_t *stats, int32_t *activeout) {
  if (m < 0 || m > 3000000 || n <= 0 || n > 1024 || cap <= 0 || budget < 1)
    return -1;
  std::vector<const uint8_t *> cols(n);
  std::vector<int> positive;
  for (int i = 0; i < n; ++i) {
    cols[i] = data + size_t(i) * m;
    if (anchor[i])
      positive.push_back(i);
  }
  // Individual decrement tests need only a subset. Starting with sparse tight
  // rows means almost all pairs fail after the first two or three checks.
  std::vector<std::vector<Demand>> need(n);
  for (int i : positive) {
    for (int r = 0; r < m && int(need[i].size()) < budget; ++r) {
      int v = cols[i][r] - slack[r];
      if (v > 0)
        need[i].push_back({r, v});
    }
  }
  std::vector<int> active;
  std::vector<uint8_t> in(m);
  int found = 0;
  std::vector<int> viable;
  for (int l = 0; l < n; ++l)
    for (int r = l; r < n; ++r) {
      ++stats[0];
      const auto *a = cols[l], *b = cols[r];
      viable.clear();
      for (int i : positive) {
        if (i == l || i == r)
          continue;
        bool ok = true;
        for (auto [j, k] : need[i])
          if (a[j] + b[j] < k) {
            ok = false;
            break;
          }
        if (ok)
          viable.push_back(i);
      }
      stats[1] += viable.size();
      for (int i : viable)
        for (int j : viable) {
          if (i > j || (i == j && anchor[i] < 2))
            continue;
          for (int k : viable) {
            if (j > k || anchor[k] < 1 + (j == k) + (i == k))
              continue;
            ++stats[2];
            const auto *x = cols[i], *y = cols[j], *z = cols[k];
            auto miss = [&](int p) {
              return x[p] + y[p] + z[p] > slack[p] + a[p] + b[p];
            };
            bool ok = true;
            for (size_t h = 0; h < active.size(); ++h) {
              if (miss(active[h])) {
                std::swap(active[h], active[h / 2]);
                ok = false;
                break;
              }
            }
            if (!ok)
              continue;
            ++stats[3];
            for (int t = 0; t < m; ++t)
              if (miss(t)) {
                if (in[t])
                  return -2;
                in[t] = 1;
                activeout[active.size()] = t;
                active.push_back(t);
                ok = false;
                break;
              }
            if (!ok)
              continue;
            if (found >= cap)
              return -3;
            int32_t *w = answer + size_t(5) * found++;
            w[0] = l;
            w[1] = r;
            w[2] = i;
            w[3] = j;
            w[4] = k;
          }
        }
    }
  stats[4] = active.size();
  return found;
}

#include <bit>
#include <cstdio>

namespace {
constexpr int N = 1024;
struct ThirdDemand {
  int row, amount, first;
};
using Mask = std::array<uint64_t, N / 64>;
} // namespace

// Stage three fixes the first two increases, then simultaneously tests every
// completion of that pair. The masks never remove a site unless even its
// single decrement would already fail after paying all three increases.
extern "C" int third(int m, int n, const uint8_t *data, const int32_t *slack,
                     const int32_t *anchor, int cap, int budget,
                     int32_t *answer, uint64_t *stats, int32_t *activeout) {
  if (m < 0 || m > 3000000 || n <= 0 || n > N || cap <= 0 || budget < 1)
    return -1;
  std::vector<const uint8_t *> cols(n);
  std::vector<int> positive;
  for (int i = 0; i < n; ++i) {
    cols[i] = data + size_t(i) * m;
    if (anchor[i])
      positive.push_back(i);
  }
  int words = (n + 63) / 64;
  std::vector<std::vector<ThirdDemand>> need(n);
  std::vector<Mask> sets;
  for (int i : positive) {
    for (int r = 0; r < m && int(need[i].size()) < budget; ++r) {
      int v = cols[i][r] - slack[r];
      if (v <= 0)
        continue;
      if (sets.size() + v > 2000000)
        return -4;
      auto start = int(sets.size());
      sets.resize(start + v);
      for (int j = 0; j < n; ++j)
        for (int t = 0; t < std::min(v, int(cols[j][r])); ++t)
          sets[start + t][j / 64] |= uint64_t{1} << (j % 64);
      need[i].push_back({r, v, start});
    }
  }
  std::vector<int> active;
  std::vector<uint8_t> in(m);
  int found = 0;
  std::array<std::vector<int>, N> viable;
  for (int l = 0; l < n; ++l) {
    if (n > 128 && l % 64 == 0) {
      std::fprintf(stderr,
                   "first=%d found=%d prefixes=%llu scanned=%llu active=%zu\n",
                   l, found, (unsigned long long)stats[2],
                   (unsigned long long)stats[3], active.size());
    }
    for (int r = l; r < n; ++r) {
      const auto *a = cols[l], *b = cols[r];
      for (int c = r; c < n; ++c)
        viable[c].clear();
      for (int i : positive) {
        if (i == l || i == r)
          continue;
        Mask candidate;
        for (int w = r / 64; w < words; ++w)
          candidate[w] = ~uint64_t{0};
        candidate[r / 64] &= ~uint64_t{0} << (r % 64);
        candidate[words - 1] &= ~uint64_t{0} >> ((64 - n % 64) % 64);
        if (i >= r)
          candidate[i / 64] &= ~(uint64_t{1} << (i % 64));
        for (auto [j, k, first] : need[i]) {
          int d = k - a[j] - b[j];
          if (d <= 0)
            continue;
          auto &valid = sets[first + d - 1];
          uint64_t any = 0;
          for (int w = r / 64; w < words; ++w)
            any |= (candidate[w] &= valid[w]);
          if (!any)
            break;
        }
        for (int w = r / 64; w < words; ++w)
          for (auto bits = candidate[w]; bits; bits &= bits - 1)
            viable[w * 64 + std::countr_zero(bits)].push_back(i);
      }
      for (int s = r; s < n; ++s) {
        const auto *c = cols[s];
        ++stats[0];
        const auto &v = viable[s];
        stats[1] += v.size();
        if (v.empty())
          continue;
        auto pass = [&](auto missing) {
          for (size_t h = 0; h < active.size(); ++h)
            if (missing(active[h])) {
              std::swap(active[h], active[h / 2]);
              return false;
            }
          return true;
        };
        for (int ai = 0; ai < int(v.size()); ++ai) {
          const int i = v[ai];
          const auto *x = cols[i];
          auto base = [&](int p) {
            return slack[p] + a[p] + b[p] + c[p] - x[p];
          };
          if (v.size() > 8 && !pass([&](int p) { return base(p) < 0; }))
            continue;
          for (int aj = ai; aj < int(v.size()); ++aj) {
            const int j = v[aj];
            if (i == j && anchor[j] < 2)
              continue;
            const auto *y = cols[j];
            if (v.size() > 6 &&
                !pass([&](int p) { return base(p) - y[p] < 0; }))
              continue;
            for (int ak = aj; ak < int(v.size()); ++ak) {
              const int k = v[ak];
              if (anchor[k] < 1 + (j == k) + (i == k))
                continue;
              const auto *z = cols[k];
              if (v.size() > 8 &&
                  !pass([&](int p) { return base(p) - y[p] - z[p] < 0; }))
                continue;
              for (int aw = ak; aw < int(v.size()); ++aw) {
                const int o = v[aw];
                if (anchor[o] < 1 + (i == o) + (j == o) + (k == o))
                  continue;
                ++stats[2];
                const auto *q = cols[o];
                auto miss = [&](int p) {
                  return base(p) - y[p] - z[p] - q[p] < 0;
                };
                if (!pass(miss))
                  continue;
                ++stats[3];
                bool ok = true;
                for (int p = 0; p < m; ++p)
                  if (miss(p)) {
                    if (in[p])
                      return -2;
                    in[p] = 1;
                    activeout[active.size()] = p;
                    active.push_back(p);
                    ok = false;
                    break;
                  }
                if (!ok)
                  continue;
                if (found >= cap)
                  return -3;
                int32_t *w = answer + size_t(7) * found++;
                w[0] = l;
                w[1] = r;
                w[2] = s;
                w[3] = i;
                w[4] = j;
                w[5] = k;
                w[6] = o;
              }
            }
          }
        }
      }
    }
  }
  stats[4] = active.size();
  return found;
}

// Restricted fourth layer. Increases are chosen only on the supplied
// coordinates. All decrement columns and multiplicities remain available.
extern "C" int fourth(int m, int n, const uint8_t *data, const int32_t *slack,
                      const int32_t *anchor, int cap, int budget,
                      int32_t *answer, uint64_t *stats, int32_t *activeout,
                      int count, const int32_t *domain) {
  if (m < 0 || m > 3000000 || n <= 0 || n > N || cap <= 0 || budget < 1 ||
      count < 1 || count > n)
    return -1;
  std::vector<const uint8_t *> cols(n);
  std::vector<int> positive;
  for (int i = 0; i < n; ++i) {
    cols[i] = data + size_t(i) * m;
    if (anchor[i])
      positive.push_back(i);
  }
  for (int i = 0; i < count; ++i)
    if (domain[i] < 0 || domain[i] >= n || (i && domain[i] <= domain[i - 1]))
      return -1;
  std::vector<std::vector<Demand>> need(n);
  for (int i : positive) {
    for (int r = 0; r < m && int(need[i].size()) < budget; ++r) {
      int v = cols[i][r] - slack[r];
      if (v > 0)
        need[i].push_back({r, v});
    }
  }
  std::vector<int> active;
  std::vector<uint8_t> in(m);
  int found = 0;
  std::vector<int> viable;
  for (int a = 0; a < count; ++a) {
    if (count > 16 && a % 8 == 0)
      std::fprintf(
          stderr,
          "position=%d found=%d prefixes=%llu scanned=%llu active=%zu\n", a,
          found, (unsigned long long)stats[2], (unsigned long long)stats[3],
          active.size());
    for (int b = a; b < count; ++b)
      for (int c = b; c < count; ++c)
        for (int d = c; d < count; ++d) {
          ++stats[0];
          std::array<int, 9> move{domain[a], domain[b], domain[c], domain[d]};
          auto available = [&](int p) {
            return slack[p] + cols[move[0]][p] + cols[move[1]][p] +
                   cols[move[2]][p] + cols[move[3]][p];
          };
          viable.clear();
          for (int i : positive) {
            if (i == move[0] || i == move[1] || i == move[2] || i == move[3])
              continue;
            bool ok = true;
            for (auto [r, unused] : need[i])
              if (available(r) < cols[i][r]) {
                ok = false;
                break;
              }
            if (ok)
              viable.push_back(i);
          }
          stats[1] += viable.size();
          auto visit = [&](auto &self, int idx, int start, int used) -> bool {
            auto miss = [&](int p) {
              int left = available(p);
              for (int h = 4; h < idx; ++h)
                left -= cols[move[h]][p];
              return left < 0;
            };
            for (size_t h = 0; h < active.size(); ++h) {
              if (miss(active[h])) {
                std::swap(active[h], active[h / 2]);
                return true;
              }
            }
            if (idx == 9) {
              ++stats[3];
              for (int t = 0; t < m; ++t)
                if (miss(t)) {
                  if (in[t])
                    return false;
                  in[t] = 1;
                  activeout[active.size()] = t;
                  active.push_back(t);
                  return true;
                }
              if (found >= cap)
                return false;
              std::copy(move.begin(), move.end(), answer + size_t(9) * found++);
              return true;
            }
            for (int j = start; j < int(viable.size()); ++j) {
              int k = viable[j];
              auto multiplicity = j == start ? used + 1 : 1;
              if (multiplicity > anchor[k])
                continue;
              move[idx] = k;
              ++stats[2];
              if (!self(self, idx + 1, j, multiplicity))
                return false;
            }
            return true;
          };
          if (!visit(visit, 4, 0, 0))
            return -3;
        }
  }
  stats[4] = active.size();
  return found;
}
