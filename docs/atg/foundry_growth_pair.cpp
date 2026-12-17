// Offline pricing on a laminar backbone. Every emitted inequality
// is reconstructed by the caller from actual terminal word counts.
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

using Bits = unsigned __int128;
struct State {
  uint64_t mask;
  int score;
  Bits cuts;
};
struct Cluster {
  int col, parent, optimum{};
  std::vector<int> tips, children;
  std::vector<State> best;
};

int main(int argc, char **argv) {
  const bool triples = argc == 2 && !std::strcmp(argv[1], "--triples");
  if (argc != 1 && !triples)
    return 1;
  int n, m, l;
  if (std::scanf("%d%d%d", &n, &m, &l) != 3 || n < 2 || n > 65536 || m < 1 ||
      m > 65536 || int64_t(n) * m > 16777216 || l < 1 || l > 127)
    return 1;
  std::vector<Cluster> nodes(l);
  std::vector<int> col(m), cost(m);
  std::vector<std::vector<unsigned>> code(m, std::vector<unsigned>(n));
  for (int i = 0; i < l; ++i) {
    int p;
    if (std::scanf("%d%d", &nodes[i].col, &p) != 2 || p <= i || p > l ||
        (p == l) != (i == l - 1))
      return 1;
    nodes[i].parent = p;
    if (p < l)
      nodes[p].children.push_back(i);
  }
  for (int i = 0; i < n; ++i) {
    int p;
    if (std::scanf("%d", &p) != 1 || p < 0 || p >= l)
      return 1;
    nodes[p].tips.push_back(i);
  }
  for (int j = 0; j < m; ++j) {
    if (std::scanf("%d%d", &col[j], &cost[j]) != 2)
      return 1;
    for (auto &c : code[j])
      if (std::scanf("%u", &c) != 1 || c >= 4)
        return 1;
  }
  std::vector<int> ids(65536, -1);
  std::vector<State> current, next;
  auto price = [&](int a, int b, int d) {
    auto word = [&](int t) {
      auto z = code[a][t] * 4 + code[b][t];
      if (d >= 0)
        z = z * 4 + code[d][t];
      return uint64_t{1} << z;
    };
    for (auto &node : nodes) {
      uint64_t direct = 0;
      for (int t : node.tips)
        direct |= word(t);
      current.assign(1, State{direct, std::popcount(direct) - 1, 0});
      for (int c : node.children) {
        const auto &child = nodes[c];
        next.clear();
        auto add = [&](State s) {
          // Triples have 64 possible terminal words. Use the small
          // list of reached masks instead of indexing the power set.
          if (d >= 0) {
            for (auto &old : next) {
              if (old.mask != s.mask)
                continue;
              if (s.score > old.score)
                old = s;
              return;
            }
            next.push_back(s);
            return;
          }
          auto &i = ids[s.mask];
          if (i < 0) {
            i = (int)next.size();
            next.push_back(s);
          } else if (s.score > next[i].score)
            next[i] = s;
        };
        for (auto s : current) {
          s.score += child.optimum;
          add({s.mask, s.score, s.cuts | child.best[0].cuts | (Bits{1} << c)});
          // Keeping instead of cutting earns exactly one minus
          // the number of shared labels. Any overlap is dominated
          // by a cut, as is any suboptimal child state.
          for (auto t : child.best)
            if (!(s.mask & t.mask))
              add({s.mask | t.mask, s.score + 1, s.cuts | t.cuts});
        }
        current.swap(next);
        if (d < 0)
          for (auto s : current)
            ids[s.mask] = -1;
      }
      node.optimum = -1000;
      node.best.clear();
      for (auto s : current) {
        if (s.score > node.optimum) {
          node.optimum = s.score;
          node.best.clear();
        }
        if (s.score == node.optimum)
          node.best.push_back(s);
      }
    }
    auto &root = nodes.back();
    if (root.optimum <=
        int64_t(cost[a]) + (a == b ? 0 : cost[b]) + (d < 0 ? 0 : cost[d]))
      return;
    auto support = root.best[0].cuts;
    // A tie can admit gratuitous cuts. Contract a boundary when
    // both sides contain one shared focal word. That preserves the
    // optimum and may bring the support below the native width cap.
    uint64_t labels[128]{};
    auto owner = [&](int i) {
      while (i < l - 1 && !((support >> i) & 1))
        i = nodes[i].parent;
      return i;
    };
    for (int i = 0; i < l; ++i)
      for (int t : nodes[i].tips)
        labels[owner(i)] |= word(t);
    for (int i = 0; i < l - 1; ++i) {
      if (!((support >> i) & 1))
        continue;
      const auto p = owner(nodes[i].parent);
      if (std::popcount(labels[i] & labels[p]) == 1) {
        support ^= Bits{1} << i;
        labels[p] |= labels[i];
      }
    }
    std::printf("%d %d %d", root.optimum, col[a], col[b]);
    if (d >= 0)
      std::printf(" %d", col[d]);
    for (int i = 0; i < l - 1; ++i)
      if ((support >> i) & 1)
        std::printf(" %d", nodes[i].col);
    std::puts("");
  };
  for (int a = 0; a < m; ++a)
    for (int b = a + int(triples); b < m; ++b) {
      if (triples) {
        for (int d = b + 1; d < m; ++d)
          price(a, b, d);
      } else
        price(a, b, -1);
    }
}
