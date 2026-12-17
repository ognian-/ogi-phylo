// Unit-cost DNA. Reassign every internal state after cutting the unrooted tree.
// The extra named leaf is the fixed reference. Keep it when extracting the
// root.
#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using Bits = std::array<uint64_t, 4>;
using Mask = std::vector<Bits>;
using Edge = std::pair<int, int>;
using Graph = std::vector<std::vector<int>>;

static int join(const Mask &a, const Mask &b, Mask &out) {
  int cost = 0;
  for (size_t j = 0; j < a.size(); j++) {
    Bits p;
    uint64_t overlap = 0;
    for (int k = 0; k < 4; k++)
      overlap |= p[k] = a[j][k] & b[j][k];
    cost += std::popcount(~overlap);
    for (int k = 0; k < 4; k++)
      out[j][k] = p[k] | ((a[j][k] | b[j][k]) & ~overlap);
  }
  return cost;
}

static uint64_t clash(const Bits &a, const Bits &b) {
  return ~((a[0] & b[0]) | (a[1] & b[1]) | (a[2] & b[2]) | (a[3] & b[3]));
}
static int gap(const Mask &a, const Mask &b, int max = INT32_MAX) {
  int cost = 0;
  for (size_t j = 0; j < a.size(); j++) {
    cost += std::popcount(clash(a[j], b[j]));
    if (cost > max)
      return cost;
  }
  return cost;
}
static uint64_t mix(uint64_t x) {
  x += 0x9e3779b97f4a7c15ULL;
  x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
  x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
  return x ^ (x >> 31);
}

struct Slot {
  int index;
  Edge edge;
};
struct Move {
  int u = -1, v = -1;
  Edge l, r;
};

struct Scanner {
  int n, m, ua;
  Graph adj;
  std::vector<Mask> down, up, insert;
  std::vector<int> inside;
  Scanner(int leaves, int sites)
      : n(leaves), m(sites), ua(2 * n - 1), adj(2 * n),
        down(2 * n, Mask((m + 63) / 64)), up(down), insert(down),
        inside(2 * n) {
    read(down[ua]);
    for (int i = 0; i < n; i++)
      read(down[i]);
  }
  void read(Mask &out) {
    std::string s;
    std::cin >> s;
    assert(int(s.size()) == m);
    for (int j = 0; j < int(out.size()) * 64; j++) {
      int k = j < m ? s[j] - '0' : 0;
      assert(k >= 0 && k < 4);
      out[j / 64][k] |= uint64_t{1} << (j % 64);
    }
  }
  void connect(int a, int b) {
    adj[a].push_back(b);
    adj[b].push_back(a);
  }
  void unlink(int a, int b) {
    if (std::erase(adj[a], b) != 1)
      std::abort();
    if (std::erase(adj[b], a) != 1)
      std::abort();
  }
  void read_tree() {
    for (auto &v : adj)
      v.clear();
    for (int i = n; i < ua; i++) {
      int a, b;
      std::cin >> a >> b;
      assert(std::cin && a < i && b < i && a >= 0 && b >= 0 && a != b);
      connect(i, a);
      connect(i, b);
    }
    connect(ua, ua - 1);
    for (int i = 0; i <= ua; i++)
      assert(adj[i].size() == (leaf(i) ? 1 : 3));
  }
  bool leaf(int u) const { return u < n || u == ua; }
  Edge branches(int x, int parent) const {
    const auto &p = adj[x];
    return {p[p[0] == parent], p[2 - (p[2] == parent)]};
  }
  void build(int x, int parent) {
    if (leaf(x))
      return;
    auto [a, b] = branches(x, parent);
    build(a, x);
    build(b, x);
    inside[x] = inside[a] + inside[b] + join(down[a], down[b], down[x]);
  }
  int price() {
    const int root = adj[ua][0];
    build(root, ua);
    return inside[root] + gap(down[root], down[ua]);
  }
  void expand(int x, int parent, const Mask &exterior,
              std::vector<Slot> &slots) {
    if (leaf(x))
      return;
    const auto [a, b] = branches(x, parent);
    join(exterior, down[b], up[a]);
    join(exterior, down[a], up[b]);
    for (int t : {a, b}) {
      join(down[t], up[t], insert[t]);
      slots.push_back({t, {x, t}});
      expand(t, x, up[t], slots);
    }
  }
  void options(int x, int parent, std::vector<Slot> &slots) {
    slots.clear();
    if (leaf(x)) {
      insert[x] = down[x];
      slots.push_back({x, {-1, -1}});
      return;
    }
    auto [a, b] = branches(x, parent);
    insert[x] = down[x];
    slots.push_back({x, {-1, -1}});
    expand(a, x, down[b], slots);
    expand(b, x, down[a], slots);
  }
  void replace(int x, int parent, Edge e) {
    if (e.first < 0)
      return;
    auto [a, b] = branches(x, parent);
    unlink(x, a);
    unlink(x, b);
    connect(a, b);
    unlink(e.first, e.second);
    connect(e.first, x);
    connect(e.second, x);
  }
  void dump(int index, int value) {
    std::vector<Edge> joins;
    auto extract = [&](auto &&self, int x, int p) -> int {
      if (x < n)
        return x;
      const auto [a, b] = branches(x, p);
      const int l = self(self, a, x);
      const int r = self(self, b, x);
      joins.emplace_back(l, r);
      return n + int(joins.size()) - 1;
    };
    int root = extract(extract, adj[ua][0], ua);
    assert(root == ua - 1);
    std::cout << "tree " << index << " " << value;
    for (auto [a, b] : joins)
      std::cout << " " << a << " " << b;
    std::cout << "\n" << std::flush;
  }
  void scan(int index, int rounds, uint64_t seed, bool walk) {
    std::vector<int> last(ua + 1, -9);
    std::vector<Slot> left, right;
    int start = price();
    for (int step = 0; step < rounds; step++) {
      int best = start;
      Move chosen;
      uint64_t count = 0, ties = 0, strict = 0, double_strict = 0,
               double_queries = 0, moved = 0;
      std::tuple<int, int, int, uint64_t> priority{-1, 0, 0, 0};
      for (int u = 0; u <= ua; u++)
        for (int v : adj[u])
          if (u < v) {
            build(u, v);
            build(v, u);
            options(u, v, left);
            options(v, u, right);
            int offset = inside[u] + inside[v], allow = start - offset;
            assert(gap(insert[u], insert[v]) == allow);
            double_queries += (left.size() - 1) * (right.size() - 1);
            for (const auto &[a, e] : left)
              for (const auto &[b, f] : right) {
                if (a == u && b == v)
                  continue;
                ++count;
                int extra = gap(insert[a], insert[b], allow);
                if (extra > allow)
                  continue;
                bool doubled = (a != u && b != v);
                if (extra < allow) {
                  ++strict;
                  if (doubled)
                    ++double_strict;
                } else
                  ++ties;
                int newprice = extra + offset;
                if (newprice > best)
                  continue;
                int changes = 0;
                for (size_t j = 0; j < insert[a].size(); j++)
                  changes += std::popcount(clash(insert[a][j], insert[b][j]) ^
                                           clash(insert[u][j], insert[v][j]));
                if (changes && newprice == start)
                  ++moved;
                auto key = std::tuple{
                    int(!walk || (step - last[u] > 8 && step - last[v] > 8)),
                    changes, int(doubled),
                    mix(seed + count + step * uint64_t(7320173))};
                if (newprice < best || key > priority) {
                  best = newprice;
                  priority = key;
                  chosen = {u, v, e, f};
                }
              }
          }
      std::cout << index << " " << step << " " << start << " " << best << " "
                << count << " " << double_queries << " " << ties << " "
                << strict << " " << double_strict << " " << moved << " "
                << std::get<1>(priority) << " " << std::get<2>(priority) << " "
                << chosen.u << " " << chosen.v << "\n"
                << std::flush;
      if (chosen.u < 0)
        break;
      last[chosen.u] = last[chosen.v] = step;
      replace(chosen.u, chosen.v, chosen.l);
      replace(chosen.v, chosen.u, chosen.r);
      start = price();
      assert(start == best);
    }
    dump(index, start);
  }
};

int main(int argc, char **argv) {
  const bool walk = argc == 2 && std::string(argv[1]) == "--tabu";
  if (argc > 1 && !walk)
    return 1;
  int n, m, k, h;
  uint64_t seed;
  if (!(std::cin >> n >> m >> k >> h >> seed) || n < 2 || m < 1 || k < 1 ||
      h < 1)
    return 1;
  Scanner scanner(n, m);
  for (int i = 0; i < k; i++) {
    scanner.read_tree();
    scanner.scan(i, h, mix(seed + i), walk);
  }
}
