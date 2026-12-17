// Fast advisory projection prices. The verifier reconstructs each paid row
// from source observations, with its own exact budgets and connector solver.
#include "foundry_parity_contact.cpp"

namespace {
constexpr int bound = 64;
struct batch : network {
  int gap[bound][bound], radius[bound], overlap[bound], order[bound];
  int used[bound], paid[bound];
  int shells(int m) {
    int best = 0;
    for (int i = 0; i < m; ++i) {
      order[i] = i;
      overlap[i] = 0;
      for (int j = 0; j < m; ++j)
        overlap[i] += i != j && gap[i][j] <= radius[i] + radius[j];
    }
    for (int mode = 0; mode < 4; ++mode) {
      std::sort(order, order + m, [&](int i, int j) {
        if (mode >= 2 && overlap[i] != overlap[j])
          return overlap[i] < overlap[j];
        if (radius[i] != radius[j])
          return (mode & 1) ? radius[i] < radius[j] : radius[i] > radius[j];
        return (mode & 1) ? i > j : i < j;
      });
      const int stop = (m <= 32 && mode == 0) ? m : 0;
      for (int first = -1; first < stop; ++first) {
        int n = 0, value = 0;
        for (int k = -1; k < m; ++k) {
          int i = k < 0 ? first : order[k];
          if (i < 0 || (k >= 0 && i == first))
            continue;
          int r = radius[i];
          for (int j = 0; j < n && r > 0; ++j)
            r = std::min(r, gap[i][used[j]] - 1 - paid[j]);
          if (r > 0) {
            used[n] = i;
            paid[n++] = r;
            value += r;
          }
        }
        best = std::max(best, value);
      }
    }
    return best;
  }
  int metric(int n, int m) {
    if (m < 3 || m > bound || n <= 5)
      return 0;
    int size[bound]{};
    for (int i = 0; i < n; ++i)
      ++size[label[i]];
    for (int i = 0; i < m; ++i) {
      radius[i] = 32;
      for (int j = 0; j < m; ++j)
        gap[i][j] = i == j ? 0 : 33;
    }
    for (int i = 1; i < n; ++i)
      for (int j = 0; j < i; ++j) {
        int a = label[i], b = label[j];
        if (gap[a][b] <= 2)
          continue;
        auto d = distance(word[i], word[j]);
        if (d < gap[a][b]) {
          gap[a][b] = gap[b][a] = d;
          radius[a] = std::min(radius[a], d - 1);
          radius[b] = std::min(radius[b], d - 1);
        }
      }
    if (m == 3 && size[0] * size[1] * size[2] <= 100000) {
      int best = 99;
      for (int i = 0; i < 3; ++i)
        best = std::min(best, gap[i][0] + gap[i][1] + gap[i][2]);
      auto bits = [](uint64_t w) {
        return (w | (w >> 1)) & 0x5555555555555555ULL;
      };
      for (int i = 0; i < n; ++i)
        if (label[i] == 0)
          for (int j = 0; j < n; ++j)
            if (label[j] == 1) {
              auto a = bits(word[i] ^ word[j]);
              for (int k = 0; k < n; ++k)
                if (label[k] == 2) {
                  auto b = bits(word[i] ^ word[k]), c = bits(word[j] ^ word[k]);
                  best = std::min(best, std::popcount(a | b | c) +
                                            std::popcount(a & b & c));
                }
            }
      return best - 2;
    }
    return shells(m);
  }
};
} // namespace
extern "C" int projected_metric(int tips, int columns, const uint8_t *states,
                                int rows, const int *sites, int *result) {
  if (tips < 2 || tips > limit || columns < 2 || rows < 0 || !states ||
      !sites || !result)
    return 0;
  for (size_t j = 0; j < size_t(tips) * columns; ++j)
    if (states[j] > 3)
      return 0;
  batch s;
  for (int i = 0; i < rows; ++i) {
    auto *r = result + size_t(i) * 5;
    if (!s.price(tips, columns, states, sites + size_t(i) * 33, r))
      return 0;
    r[3] = s.metric(r[0], r[1]);
    r[4] = r[1] >= 3 && r[1] <= 12 && r[2] <= 10 && r[3] <= r[2] &&
           s.disconnected(r[0], r[1], r[2]);
  }
  return 1;
}
