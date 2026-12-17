// D10 intersection graphs. Count independent cycles after parallel observed
// tuples are collapsed. The Python verifier reconstructs every offered rank.
#include <algorithm>
#include <array>
#include <cstdint>
#include <numeric>
#include <vector>

namespace {
constexpr int T = 298;
constexpr int S = 667;
constexpr int N = 61;
constexpr int Max = 64;
struct Group {
  std::array<uint64_t, 11> mask{};
  uint8_t label[T]{}; // singleton labels are 0, repeated labels 1..149
  uint16_t items[T]{};
  int len = 0;
  int classes = 0;
  int first = T;
  uint16_t edge[151]{};
  uint64_t minority[5]{};
  bool init(const uint8_t *raw, const int *sites) {
    if (*sites < 1 || *sites > Max)
      return false;
    int a[T]{};
    for (int j = 1; j <= sites[0]; ++j) {
      auto s = sites[j];
      if (s < 0 || s >= S || (j > 1 && sites[j - 1] >= s))
        return false;
      mask[s / 64] |= 1ULL << (s % 64);
      int tag[T * 4]{}, k = 0;
      for (int i = 0; i < T; ++i) {
        auto u = raw[s * T + i];
        if (u >= 4)
          return false;
        int &id = tag[a[i] * 4 + u];
        if (!id)
          id = ++k;
        a[i] = id - 1;
      }
    }
    int counts[T]{}, map[T]{};
    for (int i : a)
      ++counts[i];
    int largest = int(std::max_element(counts, counts + T) - counts);
    int ids[T]{};
    std::iota(ids, ids + T, 0);
    std::sort(ids, ids + T, [&](int i, int j) {
      return (a[i] ^ largest) < (a[j] ^ largest);
    });
    for (int i : ids)
      if (counts[a[i]] > 1) {
        if (!map[a[i]]) {
          map[a[i]] = ++classes;
          edge[classes] = len;
        }
        if (classes > 1)
          minority[i / 64] |= 1ULL << (i % 64);
        if (classes == 2 && first == T)
          first = len;
        label[i] = map[a[i]];
        items[len++] = i;
      }
    edge[classes + 1] = len;
    return true;
  }
};
bool overlap(const Group &a, const Group &b) {
  for (int j = 0; j < 11; ++j)
    if (a.mask[j] & b.mask[j])
      return true;
  return false;
}
int reference_rank(const Group &a, const Group &b) {
  // For each vertex on the left, union its distinct neighbors on the right.
  // This is the same spanning-forest calculation after contracting one
  // incident edge per left vertex. Isolated or degree-one vertices do not
  // matter.
  if (a.classes < 2 || b.classes < 2)
    return 0;
  if (a.len > b.len)
    return reference_rank(b, a);
  int seen[151]{}, parent[151]{};
  int rank = 0, head = 0, prev = 0;
  auto root = [&](int j) {
    while (parent[j])
      j = parent[j];
    return j;
  };
  for (int k = 0; k < a.len; ++k) {
    int t = a.items[k], x = a.label[t], y = b.label[t];
    if (!y || seen[y] == x)
      continue;
    seen[y] = x;
    int u = root(y);
    if (prev != x) {
      prev = x;
      head = u;
    } else if (head == u)
      ++rank;
    else
      parent[u] = head;
  }
  return rank;
}

// A cycle must visit an edge between non-majority labels with at least
// two observations each. The neighbors of the left majority label all
// belong to a single initial component. Determine membership lazily on
// the right using its stored adjacency lists, without scanning that star.
int fast_rank(const Group &a, const Group &b) {
  if (a.classes < 2 || b.classes < 2)
    return 0;
  if ((a.len - a.first) > (b.len - b.first))
    return fast_rank(b, a);
  uint64_t common = 0;
  for (int j = 0; j < 5; ++j)
    common |= a.minority[j] & b.minority[j];
  if (!common)
    return 0;
  uint8_t seen[151]{}, parent[151]{};
  parent[150] = 150;
  int answer = 0;
  for (int x = 2; x <= a.classes; ++x) {
    int head = 0;
    for (int k = a.edge[x]; k < a.edge[x + 1]; ++k) {
      int y = b.label[a.items[k]];
      if (!y || seen[y] == x)
        continue;
      seen[y] = uint8_t(x);
      if (!parent[y]) {
        parent[y] = uint8_t(y);
        for (int p = b.edge[y]; p < b.edge[y + 1]; ++p) {
          if (a.label[b.items[p]] == 1) {
            parent[y] = 150;
            break;
          }
        }
      }
      while (parent[y] != y)
        y = parent[y];
      if (!head)
        head = y;
      else if (head == y)
        ++answer;
      else
        parent[y] = uint8_t(head);
    }
  }
  return answer;
}
} // namespace

// flags 0 disjoint only, 1 also overlapping. Enumerate pairs (i,j) with
// i < pivots and i < j. The output cap affects materialization only.
extern "C" int cycles(const uint8_t *raw, const int *sites, int n, int pivots,
                      int flags, const int16_t *gap, const double *dual,
                      int cap, int *out, int64_t *stats) {
  if (n <= 0 || pivots < 0 || pivots > n || cap < 0)
    return -1;
  std::vector<Group> groups(n);
  for (int i = 0; i < n; ++i)
    if (!groups[i].init(raw, sites + i * (Max + 1)))
      return -1;
  int emitted = 0;
  for (int i = 0; i < pivots; ++i)
    for (int j = i + 1; j < n; ++j) {
      bool same = overlap(groups[i], groups[j]);
      int64_t *st = stats + 8 * same;
      ++st[0];
      if (same && !flags)
        continue;
#ifdef DIRECT_SCAN
      int r = reference_rank(groups[i], groups[j]);
#else
      int r = fast_rank(groups[i], groups[j]);
#ifdef DIFFERENTIAL_SCAN
      if (r != reference_rank(groups[i], groups[j]))
        return -1;
#endif
#endif
      if (!r)
        continue;
      ++st[1];
      st[2] += r;
      st[3] = std::max<int64_t>(r, st[3]);
      int count = 0, worst = 0;
      for (int t = 0; t < N; ++t) {
        int v = r - gap[N * i + t] - gap[N * j + t];
        if (v > 0) {
          ++count;
          worst = std::max(v, worst);
        }
      }
      bool live = r > dual[i] + dual[j] + 1e-7;
      st[4] += count > 0;
      st[5] += count;
      st[6] += live;
      st[7] += count == N;
      if ((live || count) && emitted < cap) {
        int data[] = {i, j, r, count, worst, int(same), int(live)};
        std::copy(data, data + 7, out + 7 * emitted++);
      }
    }
  return emitted;
}
