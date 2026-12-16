// Simultaneous minimization of up to four site diagrams on one slot assignment.
// Input terminals -cost, nodes 1..n-1 in order, labels descending to children.
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <vector>

namespace {
using Key = std::array<int, 4>;

struct Entry {
  Key key{};
  int value{};
};

struct Minimum {
  const int *rank, *begin, *edge;
  std::vector<int> low;
  std::vector<Entry> memo;

  int price(Key key) {
    int base = 0;
    for (int &v : key)
      if (v < 0) {
        base -= v;
        v = 0;
      }
    // Sorting networks canonicalize permutations of the same block.
    auto order = [&](int i, int j) {
      if (key[i] > key[j])
        std::swap(key[i], key[j]);
    };
    order(0, 1);
    order(2, 3);
    order(0, 2);
    order(1, 3);
    order(1, 2);
    if (!key[2])
      return base + low[key[3]];
    uint32_t hash = 0;
    for (auto v : key)
      hash = (hash ^ uint32_t(v)) * 16777619u;
    auto &cell = memo[hash & (memo.size() - 1)];
    if (cell.key == key)
      return base + cell.value;
    int bound = 0, head = 0;
    for (auto v : key) {
      bound += low[v];
      if (rank[v] > rank[head])
        head = v;
    }
    int best = std::numeric_limits<int>::max();
    for (int j = 0; j < begin[head + 1] - begin[head]; ++j) {
      Key child = key;
      for (int &v : child)
        if (rank[v] == rank[head])
          v = edge[begin[v] + j];
      best = std::min(best, price(child));
      if (best == bound)
        break;
    }
    cell = {key, best};
    return best + base;
  }
};
} // namespace

extern "C" int diagram_price(int n, const int *rank, const int *begin,
                             const int *edge, const int *roots, int rows,
                             int width, const int *query, uint16_t *out) {
  if (width < 1 || width > 4 || n < 1 || rank[0] != -1)
    return -1;
  Minimum solver{rank, begin, edge, std::vector<int>(n),
                 std::vector<Entry>(1 << 21)};
  for (int v = 1; v < n; ++v) {
    if (rank[v] < 0 || begin[v] >= begin[v + 1])
      return -2;
    int best = std::numeric_limits<int>::max();
    for (int j = begin[v]; j < begin[v + 1]; ++j) {
      int k = edge[j];
      if (k >= v || (k >= 0 && rank[k] >= rank[v]))
        return -3;
      best = std::min(best, k < 0 ? -k : solver.low[k]);
    }
    solver.low[v] = best;
  }
  for (int i = 0; i < rows; ++i) {
    Key key{};
    for (int j = 0; j < width; ++j)
      key[j] = roots[query[i * width + j]];
    int cost = solver.price(key);
    if (cost < 0 || cost > 65535)
      return -4;
    out[i] = static_cast<uint16_t>(cost);
  }
  return 0;
}
