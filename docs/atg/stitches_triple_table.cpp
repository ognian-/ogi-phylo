// Research-only candidate search over the compressed pair table.
// Every emitted offer also goes through an independent Python rank
// reconstruction.
#include "repairs_triple_cycle.cpp"
#include <numeric>
#include <random>
#include <vector>
namespace {
struct State {
  unsigned id = 0, r = 0;
  uint8_t marks[80]{};
  bool cycle(unsigned k) const { return marks[40 + k / 8] & (1u << (k % 8)); }
};
struct Tester {
  const uint16_t *labels;
  unsigned stamp = 0, epoch = 0;
  int16_t heads[N], next[N];
  uint16_t parent[2 * N], height[2 * N];
  unsigned live[2 * N]{};
  core finder{};
  explicit Tester(const uint16_t *p) : labels(p) {}
  const uint16_t *at(unsigned i) const { return labels + size_t(i) * N; }
  void setup(unsigned a) {
    std::fill_n(heads, N, int16_t(-1));
    for (unsigned j = 0; j < N; ++j) {
      auto w = at(a)[j];
      next[j] = heads[w];
      heads[w] = j;
    }
  }
  unsigned root(unsigned j) {
    if (live[j] != epoch) {
      parent[j] = j;
      height[j] = 1;
      live[j] = epoch;
      return j;
    }
    while (parent[j] != j) {
      parent[j] = parent[parent[j]];
      j = parent[j];
    }
    return j;
  }
  bool possible(const State &b, const State &c, unsigned x) {
    if (++epoch == 0) {
      std::fill_n(live, 2 * N, 0u);
      epoch = 1;
    }
    auto u = at(b.id), v = at(c.id);
    for (int t = heads[x]; t >= 0; t = next[t]) {
      auto i = root(u[t]), j = root(N + v[t]);
      if (i == j)
        continue;
      if (height[i] < height[j])
        std::swap(i, j);
      height[i] += height[j];
      parent[j] = i;
    }
    unsigned h = 2 * N, k = 2 * N;
    bool s = false, two = false;
    for (int t = heads[x]; t >= 0; t = next[t]) {
      auto group = root(u[t]);
      if (b.cycle(u[t])) {
        s |= h < 2 * N && h != group;
        h = group;
      }
      if (c.cycle(v[t])) {
        two |= k < 2 * N && k != group;
        k = group;
      }
      if (s && two)
        return true;
    }
    return false;
  }
  bool blocked(const State &b, const State &c) {
    for (unsigned t = 0; t < 40; ++t) {
      unsigned bits = b.marks[t] & c.marks[t];
      while (bits) {
        auto x = t * 8 + __builtin_ctz(bits);
        if (possible(b, c, x))
          return false;
        bits &= bits - 1;
      }
    }
    return true;
  }
};
} // namespace
extern "C" int scan(const uint16_t *labels, unsigned n, const uint32_t *ids,
                    const int16_t *q, const uint8_t *ranks, unsigned extent,
                    unsigned budget, unsigned width, unsigned seed,
                    unsigned cap, int *out, uint64_t *stats) {
  if (!n || !extent || n > 1000000 || !budget || width > 128)
    return -1;
  std::vector<unsigned> all, zero, one;
  for (unsigned i = 0; i < n; ++i) {
    if (ids[i] >= extent)
      continue;
    if (q[i] == 1)
      all.push_back(i);
    if (q[i] == 0)
      zero.push_back(i);
    else if (q[i] > 0 && q[i] < 4)
      one.push_back(i);
  }
  std::mt19937 rng(seed);
  for (auto *list : {&all, &zero, &one})
    std::shuffle(list->begin(), list->end(), rng);
  Tester t{labels};
  unsigned accepted = 0;
  for (unsigned a : all) {
    std::vector<State> arms;
    unsigned first = 0;
    for (unsigned phase = 0; phase < 2; ++phase) {
      auto &list = phase ? one : zero;
      if (list.empty())
        break;
      unsigned start = rng() % list.size();
      unsigned found = 0;
      for (unsigned j = 0; j < list.size() && found < width; ++j) {
        auto b = list[(start + j) % list.size()];
        unsigned x = ids[a], y = ids[b];
        if (x == y)
          continue;
        if (x < y)
          std::swap(x, y);
        unsigned r = ranks[size_t(x) * (x - 1) / 2 + y];
        ++stats[0];
        if (int(r) != q[b] + 1)
          continue;
        State h{b, r};
        if (!t.finder.run(t.at(a), t.at(b), ++t.stamp, h.marks))
          return -1;
        arms.push_back(h);
        ++found;
      }
      if (!phase) {
        first = found;
        if (!first)
          break;
      }
    }
    if (!first || arms.size() < 2)
      continue;
    ++stats[1];
    t.setup(a);
    for (unsigned i = 0; i < first; ++i)
      for (unsigned j = i + 1; j < arms.size(); ++j) {
        ++stats[2];
        if (t.blocked(arms[i], arms[j])) {
          out[accepted * 4] = a;
          out[accepted * 4 + 1] = arms[i].id;
          out[accepted * 4 + 2] = arms[j].id;
          out[accepted * 4 + 3] = 1 + arms[j].r;
          if (++accepted >= cap)
            return accepted;
        }
        if (stats[2] >= budget)
          return accepted;
      }
  }
  return accepted;
}
