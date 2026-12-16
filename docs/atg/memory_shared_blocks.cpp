// Research oracle for exact coherent block scores on a physical DAG.
// Compile as a shared library and call through memory_shared_blocks.py.
// All arrays are owned by that checked wrapper. Node IDs are in postorder.
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace {
int distance(unsigned x, unsigned y, int width) {
  unsigned d = x ^ y;
  int total = 0;
  for (int k = 0; k < width; ++k, d >>= 2)
    total += bool(d & 3);
  return total;
}

// Hamming min-plus transform. Each coordinate can be changed independently
// after a single physical alternative has been chosen for the whole block.
void propagate(int *row, int states) {
  for (int stride = 1; stride < states; stride *= 4) {
    for (int base = 0; base < states; base += 4 * stride) {
      for (int j = base; j < base + stride; ++j) {
        int best = std::min({row[j], row[j + stride], row[j + 2 * stride],
                             row[j + 3 * stride]}) +
                   1;
        for (int t = 0; t < 4; ++t)
          row[j + t * stride] = std::min(row[j + t * stride], best);
      }
    }
  }
}

// Price every variable site on the extracted topology. For an incoming edge
// each nonminimal state can reach a minimizing child state at cost one.
void profile(int n, int width, const int *offsets, const int *leaf,
             const uint8_t *obs, const int *selected, const int *assignments,
             uint16_t *out) {
  std::vector<uint8_t> masks(size_t(n) * width);
  std::fill_n(out, width, 0);
  for (int v = 0; v < n; ++v) {
    if (assignments[v] < 0)
      continue;
    auto dest = masks.data() + size_t(v) * width;
    if (leaf[v] >= 0) {
      auto source = obs + size_t(leaf[v]) * width;
      for (int j = 0; j < width; ++j)
        dest[j] = uint8_t(1u << source[j]);
      continue;
    }
    int start = offsets[v], end = offsets[v + 1];
    auto first = masks.data() + size_t(selected[start]) * width;
    if (v == n - 1) {
      for (int j = 0; j < width; ++j)
        out[j] += !(first[j] & (1u << obs[j]));
    } else if (end - start == 2) {
      auto second = masks.data() + size_t(selected[start + 1]) * width;
      for (int j = 0; j < width; ++j) {
        auto overlap = first[j] & second[j];
        dest[j] = uint8_t(overlap ? overlap : first[j] | second[j]);
        out[j] += !overlap;
      }
    } else {
      for (int j = 0; j < width; ++j) {
        int c0 = 0, c1 = 0, c2 = 0, c3 = 0;
        for (int i = start; i < end; ++i) {
          unsigned m = masks[size_t(selected[i]) * width + j];
          c0 += m & 1;
          c1 += (m >> 1) & 1;
          c2 += (m >> 2) & 1;
          c3 += (m >> 3) & 1;
        }
        int best = std::max({c0, c1, c2, c3});
        dest[j] = uint8_t((c0 == best) + 2 * (c1 == best) + 4 * (c2 == best) +
                          8 * (c3 == best));
        out[j] += end - start - best;
      }
    }
  }
}
} // namespace

extern "C" int block_price(int n, int width, const int *node, const int *slot,
                           const int *child, const int *leaf,
                           const uint8_t *obs, int k, const int *columns,
                           int *selected, uint16_t *costs) {
  if (k < 1 || k > 5 || n < 2 || width < 1 || node[n] - node[n - 1] != 1)
    return -1;
  const int states = 1 << (2 * k);
  std::vector<int> dp(size_t(n) * states), assignment(n, -1);
  auto code = [&](int row) {
    int result = 0;
    for (int p = 0; p < k; ++p)
      result += obs[size_t(row) * width + columns[p]] << (2 * p);
    return result;
  };
  auto messages = [&](int v) { return dp.data() + size_t(v) * states; };
  auto raw = [&](int v, int *dst) {
    std::fill_n(dst, states, 0);
    for (int j = node[v]; j < node[v + 1]; ++j) {
      auto x = messages(child[slot[j]]);
      if (slot[j + 1] == slot[j] + 1) {
        for (int t = 0; t < states; ++t)
          dst[t] += x[t];
      } else {
        for (int t = 0; t < states; ++t) {
          int value = x[t];
          for (int i = slot[j] + 1; i < slot[j + 1]; ++i)
            value = std::min(value, messages(child[i])[t]);
          dst[t] += value;
        }
      }
    }
  };
  for (int v = 0; v < n; ++v) {
    auto dst = messages(v);
    if (leaf[v] >= 0) {
      const int fixed = code(leaf[v]);
      for (int t = 0; t < states; ++t)
        dst[t] = distance(fixed, t, k);
    } else {
      raw(v, dst);
      if (v < n - 1)
        propagate(dst, states);
    }
  }
  const int optimum = messages(n - 1)[code(0)];
  std::fill_n(selected, node[n], -1);
  assignment[n - 1] = code(0);
  std::vector<int> buffer(states);
  for (int v = n - 1; v >= 0; --v) {
    const int a = assignment[v];
    if (a < 0)
      continue;
    for (int j = node[v]; j < node[v + 1]; ++j) {
      int best = child[slot[j]];
      for (int i = slot[j] + 1; i < slot[j + 1]; ++i) {
        const int alternative = child[i];
        if (messages(alternative)[a] < messages(best)[a])
          best = alternative;
      }
      if (assignment[best] >= 0)
        return -2;
      selected[j] = best;
      if (leaf[best] >= 0) {
        assignment[best] = code(leaf[best]);
      } else {
        raw(best, buffer.data());
        for (int t = 0; t < states; ++t)
          if (buffer[t] + distance(t, a, k) == messages(best)[a]) {
            assignment[best] = t;
            break;
          }
        if (assignment[best] < 0)
          return -3;
      }
    }
  }
  profile(n, width, node, leaf, obs, selected, assignment.data(), costs);
  int check = 0;
  for (int p = 0; p < k; ++p)
    check += costs[columns[p]];
  return check == optimum ? optimum : -4;
}
