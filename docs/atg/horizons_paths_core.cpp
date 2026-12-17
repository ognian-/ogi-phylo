// Discovery on a fixed d10 contact bank. The ordinary verifier reconstructs
// each selected equality.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <memory>
#include <numeric>
#include <vector>
namespace {
constexpr int T = 298, S = 667, L = 32;
using Point = uint16_t;
using List = std::vector<int>;
using Partition = std::array<Point, T>;
struct Step {
  int s;
  Point from, to;
};
struct Column {
  std::vector<Point> sites;
  std::vector<std::pair<Point, Point>> links;
};
struct Context {
  std::array<uint8_t, T * S> raw;
  std::vector<Column> bank;
  bool build(const uint8_t *obs, int m, const int *ptr, const int *idx) {
    std::copy_n(obs, T * S, raw.begin());
    if (m <= 0 || ptr[0] || *std::max_element(raw.begin(), raw.end()) >= 4)
      return false;
    bank.resize(m);
    for (int i = 0; i < m; ++i) {
      auto &col = bank[i];
      if (ptr[i + 1] <= ptr[i] || ptr[i + 1] - ptr[i] > 32)
        return false;
      int word[T]{};
      for (int j = ptr[i]; j < ptr[i + 1]; ++j) {
        int s = idx[j];
        if (s < 0 || s >= S)
          return false;
        col.sites.push_back(s);
        int tag[T * 4]{}, count = 0;
        for (int t = 0; t < T; ++t) {
          int &z = tag[4 * word[t] + raw[s * T + t]];
          if (!z)
            z = ++count;
          word[t] = z - 1;
        }
      }
      int first[T]{};
      for (int t = 0; t < T; ++t) {
        int &u = first[word[t]];
        if (u)
          col.links.emplace_back(u - 1, t);
        else
          u = t + 1;
      }
    }
    return true;
  }
};
Point root(const Partition &p, Point t) {
  while (p[t] != t)
    t = p[t];
  return t;
}
struct Solver {
  const Context &c;
  int count = 0, left[L]{}, right[L]{};
  Partition parent[S], weight[S];
  std::vector<Step> log;
  int active[S]{}, used[S]{}, length = 0;
  int64_t checks = 0, probes = 0, edges = 0;
  bool init(int k, const int *pairs) {
    if (k < 1 || k > L)
      return false;
    bool seen[T]{};
    count = k;
    for (int i = 0; i < k; ++i) {
      int a = pairs[2 * i], b = pairs[2 * i + 1];
      if (a < 0 || a >= T || b < 0 || b >= T || a == b || seen[a] || seen[b])
        return false;
      seen[a] = seen[b] = true;
      left[i] = a;
      right[i] = b;
    }
    for (int s = 0; s < S; ++s) {
      std::iota(parent[s].begin(), parent[s].end(), 0);
      weight[s].fill(1);
    }
    return true;
  }
  void add(int j) {
    ++probes;
    auto &col = c.bank[j];
    edges += col.sites.size() * col.links.size();
    for (int s : col.sites) {
      auto &p = parent[s];
      auto &w = weight[s];
      for (auto [i, t] : col.links) {
        if (p[i] == p[t])
          continue;
        Point a = root(p, i), b = root(p, t);
        if (a == b)
          continue;
        if (w[a] > w[b])
          std::swap(a, b);
        log.push_back({s, a, b});
        p[a] = b;
        w[b] += w[a];
        if (!used[s]++)
          active[length++] = s;
      }
    }
  }
  void restore(size_t m) {
    while (log.size() > m) {
      auto [s, a, b] = log.back();
      log.pop_back();
      parent[s][a] = a;
      weight[s][b] -= weight[s][a];
      if (!--used[s])
        --length;
    }
  }
  bool check(uint32_t *save = nullptr) {
    ++checks;
    uint32_t rows[L]{};
    Partition path;
    for (int i = 0; i < count; ++i) {
      std::iota(path.begin(), path.end(), 0);
      for (int index = 0; index < length; ++index) {
        int s = active[index];
        auto &p = parent[s];
        auto *raw = c.raw.data() + T * s;
        Point a = left[i], b = right[i];
        if (raw[a] != raw[b] || root(p, a) != root(p, b))
          continue;
        for (int t = 0; t < T; ++t)
          if (p[t] != t && raw[t] != raw[a]) {
            auto u = root(path, t), v = root(path, p[t]);
            path[u] = v;
          }
      }
      for (int j = 0; j < count; ++j)
        if (i != j) {
          bool ok = root(path, left[j]) == root(path, right[j]);
          if (ok) {
            rows[i] |= 1u << j;
            rows[j] |= 1u << i;
          } else if (!save && j < i && !(rows[i] >> j & 1))
            return false;
        }
    }
    if (save)
      std::copy_n(rows, count, save);
    for (int i = 0; i < count; ++i)
      if ((rows[i] | (1u << i)) != (~0u >> (32 - count)))
        return false;
    return true;
  }
  // A dichotomic deletion. Each recursive call has enough available premises,
  // and returns a subset minimal for sufficiency relative to the installed set.
  List solve(const int *begin, const int *end) {
    if (check())
      return {};
    if (end - begin == 1)
      return {*begin};
    auto mid = begin + (end - begin) / 2;
    auto checkpoint = log.size();
    for (auto it = begin; it < mid; ++it)
      add(*it);
    auto tail = solve(mid, end);
    restore(checkpoint);
    for (auto i : tail)
      add(i);
    auto head = solve(begin, mid);
    restore(checkpoint);
    head.insert(head.end(), tail.begin(), tail.end());
    return head;
  }
};
} // namespace
extern "C" void *prepare(const uint8_t *obs, int m, const int *ptr,
                         const int *idx) {
  auto d = std::make_unique<Context>();
  if (!d->build(obs, m, ptr, idx))
    return nullptr;
  return d.release();
}
extern "C" void release(void *ptr) { delete static_cast<Context *>(ptr); }
extern "C" int minimize(void *ptr, int k, const int *pairs, int n,
                        const int *offer, int *kept, int64_t *statistics,
                        uint32_t *loss) {
  if (!ptr || n < 1)
    return -1;
  auto &d = *static_cast<Context *>(ptr);
  auto s = std::make_unique<Solver>(Solver{d});
  if (!s->init(k, pairs))
    return -2;
  for (int i = 0; i < n; ++i) {
    if (offer[i] < 0 || size_t(offer[i]) >= d.bank.size())
      return -3;
    s->add(offer[i]);
  }
  if (!s->check())
    return 0;
  s->restore(0);
  auto v = s->solve(offer, offer + n);
  if (v.empty())
    return -4;
  for (auto j : v)
    s->add(j);
  if (!s->check())
    return -5;
  s->restore(0);
  if (loss)
    for (size_t r = 0; r < v.size(); ++r) {
      for (size_t t = 0; t < v.size(); ++t)
        if (r != t)
          s->add(v[t]);
      if (s->check(loss + k * r))
        return -6;
      s->restore(0);
    }
  statistics[0] = s->checks;
  statistics[1] = s->probes;
  statistics[2] = s->edges;
  std::copy(v.begin(), v.end(), kept);
  return int(v.size());
}
namespace {
int maximum(const uint32_t *row, uint32_t mask, int target) {
  int best = 0;
  while (std::popcount(mask) > best) {
    int i = std::countr_zero(mask);
    mask &= mask - 1;
    best = std::max(best, 1 + maximum(row, mask & row[i], target - 1));
    if (best >= target)
      break;
  }
  return best;
}
void subsets(Solver &s, int n, const int *ids, unsigned excluded, int *output,
             uint32_t *save) {
  if (n == 0) {
    uint32_t graph[L]{};
    s.check(graph);
    if (save)
      std::copy_n(graph, s.count, save + s.count * excluded);
    if (output)
      output[excluded] = maximum(graph, ~0u >> (32 - s.count), s.count);
    return;
  }
  auto before = s.log.size();
  s.add(ids[n - 1]);
  subsets(s, n - 1, ids, excluded, output, save);
  s.restore(before);
  subsets(s, n - 1, ids, excluded | (1u << (n - 1)), output, save);
}
} // namespace
extern "C" int quotas(void *ptr, int k, const int *pairs, int n, const int *ids,
                      int *output) {
  if (!ptr || n < 1 || n > 18 || k > 20)
    return -1;
  auto &d = *static_cast<Context *>(ptr);
  auto s = std::make_unique<Solver>(Solver{d});
  if (!s->init(k, pairs))
    return -2;
  for (int i = 0; i < n; ++i)
    if (ids[i] < 0 || size_t(ids[i]) >= d.bank.size())
      return -3;
  subsets(*s, n, ids, 0, output, nullptr);
  return 0;
}

extern "C" int graphs(void *ptr, int k, const int *pairs, int n, const int *ids,
                      uint32_t *data) {
  if (!ptr || n < 1 || n > 18 || k > 20)
    return -1;
  auto &d = *static_cast<Context *>(ptr);
  auto s = std::make_unique<Solver>(Solver{d});
  if (!s->init(k, pairs))
    return -2;
  for (int i = 0; i < n; ++i)
    if (ids[i] < 0 || size_t(ids[i]) >= d.bank.size())
      return -3;
  subsets(*s, n, ids, 0, nullptr, data);
  return 0;
}
