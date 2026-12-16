// Price exact two-character projections. Each occupied reference-polarized
// state pair is an edge in a bipartite graph on four plus four vertices.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <vector>

namespace {
int cycles(unsigned mask) {
  unsigned parent[8]{0, 1, 2, 3, 4, 5, 6, 7};
  auto root = [&](unsigned i) {
    while (i != parent[i])
      i = parent[i];
    return i;
  };
  int result{};
  while (mask) {
    auto edge = std::countr_zero(mask);
    mask &= mask - 1;
    auto u = root(edge / 4), v = root(4 + edge % 4);
    if (u == v)
      ++result;
    else
      parent[u] = v;
  }
  return result;
}
struct panel {
  unsigned short mask;
  unsigned char debt, count;
};
auto offers() {
  std::array<panel, 65536> out{};
  for (unsigned i = 1; i < out.size(); i += 2) {
    int k = std::popcount(i);
    if (k <= 8)
      out[i] = {static_cast<unsigned short>(i),
                static_cast<unsigned char>(cycles(i)),
                static_cast<unsigned char>(k)};
    for (unsigned m = i - 1; m; m &= m - 1) {
      auto a = out[i ^ (m & -m)], b = out[i];
      if (a.debt > b.debt || (a.debt == b.debt && a.count < b.count))
        out[i] = a;
    }
  }
  return out;
}
static const auto prices = offers();
} // namespace

extern "C" int pairs(unsigned tips, unsigned sites, const unsigned char *input,
                     int *out) {
  int n = 0;
  for (unsigned i = 0; i < sites; i++) {
    auto x = input + i * tips;
    for (unsigned j = i + 1; j < sites; j++) {
      auto y = input + j * tips;
      unsigned mask = 1;
      for (unsigned k = 0; k < tips; k++)
        mask |= 1u << (x[k] * 4 + y[k]);
      auto p = prices[mask];
      if (!p.debt)
        continue;
      out[n * 4] = i;
      out[n * 4 + 1] = j;
      out[n * 4 + 2] = p.debt;
      out[n * 4 + 3] = p.mask;
      ++n;
    }
  }
  return n;
}

// All irredundant strictly positive normals of the binary three-site
// profile polytopes after adding the nonnegative orthant. The Python
// checker derives these again from all labeled shapes. A positive entry
// encodes equal coefficients, a negative entry doubles one coefficient.
namespace {
constexpr int facet(unsigned m) {
  switch (m) {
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
using bits = uint64_t;
} // namespace
extern "C" void triples(int n, int words, const bits *data, const double *price,
                        const int *ids, int *out) {
  std::vector<std::vector<int>> adj(n);
  std::vector<double> best(n);
  for (int i = 0; i < n; i++) {
    auto x = data + 2 * i * words;
    for (int j = 0; j < i; j++) {
      if (ids[i] == ids[j] || price[i] + price[j] > 4. - 1.e-7)
        continue;
      auto y = data + 2 * j * words;
      bits a{}, b{}, c{};
      for (int w = 0; w < words; w++) {
        a |= x[w] & y[w + words];
        b |= x[w + words] & y[w];
        c |= x[w + words] & y[w + words];
      }
      if (a && b && c) {
        adj[i].push_back(j);
        adj[j].push_back(i);
      }
    }
  }
  for (int i = 0; i < n; i++) {
    const auto x = data + 2 * i * words;
    for (int j : adj[i]) {
      const auto y = data + 2 * j * words;
      const double room = 4. - price[i] - price[j];
      for (int k : adj[i]) {
        if (k >= j)
          break;
        double maxgap = room - price[k];
        if (ids[k] == ids[j] || maxgap <= 1.e-7 ||
            (maxgap <= best[i] && maxgap <= best[j] && maxgap <= best[k]))
          continue;
        const auto z = data + 2 * k * words;
        unsigned occupied = 1;
        for (int w = 0; w < words; w++) {
          const auto r = x[w], a = x[words + w], s = y[w], b = y[words + w],
                     t = z[w], c = z[words + w];
          occupied |= unsigned((a & s & t) != 0) << 1;
          occupied |= unsigned((r & b & t) != 0) << 2;
          occupied |= unsigned((a & b & t) != 0) << 3;
          occupied |= unsigned((r & s & c) != 0) << 4;
          occupied |= unsigned((a & s & c) != 0) << 5;
          occupied |= unsigned((r & b & c) != 0) << 6;
          occupied |= unsigned((a & b & c) != 0) << 7;
        }
        int f = facet(occupied);
        if (!f)
          continue;
        double gap = maxgap - 4 +
                     (f < 0 ? 3 - price[f == -1   ? i
                                        : f == -2 ? j
                                                  : k]
                            : f);
        for (int v : {i, j, k})
          if (gap > best[v] + 1.e-7) {
            best[v] = gap;
            auto p = out + v * 5;
            p[0] = i;
            p[1] = j;
            p[2] = k;
            p[3] = f;
            p[4] = int(occupied);
          }
      }
    }
  }
}

// A target state split and three guard splits. Pick four distinct
// guard words that each contain both target states, including the
// all-reference word. Their eight profiles need at least seven changes.
// One change per character is unavoidable, leaving debit at least three.
extern "C" void stars(int n, int words, const bits *data, const double *price,
                      const int *ids, int *out) {
  std::vector<double> best(n);
  for (int i = 0; i < n; i++) {
    if (price[i] < .75 - 1.e-7 || price[i] > 3. - 1.e-7)
      continue;
    auto x = data + 2 * i * words;
    int count = 0, zeros = 0;
    for (int w = 0; w < words; w++) {
      count += std::popcount(x[words + w]);
      zeros += std::popcount(x[w]);
    }
    if (count < 4 || zeros < 3)
      continue;
    std::vector<int> g;
    for (int j = 0; j < n; j++) {
      if (ids[i] == ids[j] || price[j] > price[i] + 1.e-7 ||
          price[j] + price[i] > 3. - 1.e-7)
        continue;
      auto y = data + 2 * j * words;
      bits a{}, b{}, c{};
      for (int w = 0; w < words; w++) {
        a |= x[w] & y[w + words];
        b |= x[w + words] & y[w];
        c |= x[w + words] & y[w + words];
      }
      if (a && b && c)
        g.push_back(j);
    }
    std::stable_sort(g.begin(), g.end(),
                     [&](int a, int b) { return price[a] < price[b]; });
    for (int a = 0; a < int(g.size()); a++) {
      const auto j = g[a];
      if (price[i] + 3 * price[j] > 3. - 1.e-7)
        break;
      for (int b = a + 1; b < int(g.size()); b++) {
        const auto k = g[b];
        if (price[i] + price[j] + 2 * price[k] > 3. - 1.e-7)
          break;
        if (ids[j] == ids[k])
          continue;
        const double left = 3. - price[i] - price[j] - price[k];
        for (int c = b + 1; c < int(g.size()); c++) {
          const auto l = g[c];
          double gap = left - price[l];
          if (gap < 1.e-7)
            break;
          if (ids[l] == ids[j] || ids[l] == ids[k] ||
              (gap <= best[i] + 1.e-7 && gap <= best[j] + 1.e-7 &&
               gap <= best[k] + 1.e-7 && gap <= best[l] + 1.e-7))
            continue;
          int ranks[7]{}, occupied = 0;
          for (int u = 0; u < 8 && occupied < 7; u++) {
            auto y = data + (2 * j + (u & 1)) * words;
            auto z = data + (2 * k + ((u >> 1) & 1)) * words;
            auto t = data + (2 * l + ((u >> 2) & 1)) * words;
            int lo = -1, hi = -1;
            for (int w = 0; w < words; w++) {
              const auto cell = y[w] & z[w] & t[w];
              if ((cell & x[w]) && lo < 0)
                lo = 64 * w + std::countr_zero(cell & x[w]);
              if ((cell & x[words + w]) && hi < 0)
                hi = 64 * w + std::countr_zero(cell & x[words + w]);
            }
            if (u == 0) {
              if (hi < 0)
                break;
              ranks[occupied++] = hi;
            } else if (lo >= 0 && hi >= 0) {
              ranks[occupied++] = lo;
              ranks[occupied++] = hi;
            }
          }
          if (occupied != 7)
            continue;
          for (int v : {i, j, k, l})
            if (gap > best[v] + 1.e-7) {
              best[v] = gap;
              auto p = out + v * 11;
              p[0] = i;
              p[1] = j;
              p[2] = k;
              p[3] = l;
              std::copy(ranks, ranks + 7, p + 4);
            }
        }
      }
    }
  }
}
extern "C" int projected_facet(unsigned m) { return facet(m); }
