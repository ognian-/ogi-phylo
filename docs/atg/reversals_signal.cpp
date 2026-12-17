#define BEAM_LIBRARY
#include "stitches_signal.cpp"
#undef BEAM_LIBRARY
#include <fstream>
#include <set>
#include <string>

struct Forest : Search {
  using Search::Search;
  Vector dropped, first, second, tips, roots, costs;
  std::vector<Vector> options;
  Marks tight;
  uint64_t probes = 0, matched = 0;
  void pack() {
    dropped.resize(ua + 1);
    first.resize(ua + 1);
    second.resize(ua + 1);
    costs.resize(m);
    tight.resize(words);
  }
  int reduce(int x, int parent) {
    int root = x;
    if (!leaf(x)) {
      auto [a, b] = branches(x, parent);
      int p = reduce(a, x), q = reduce(b, x);
      if (p < 0 || q < 0)
        root = std::max(p, q);
      else {
        first[x] = p;
        second[x] = q;
        join(down[p], down[q], down[x]);
        for (int w = 0; w < words; w++)
          each(clash(down[p][w], down[q][w]), w, [&](int j) { ++costs[j]; });
      }
    }
    if (dropped[x]) {
      if (root >= 0)
        roots.push_back(root);
      return -1;
    }
    return root;
  }
  // Root the original unrooted tree at the midpoint of the reference edge.
  bool split(const Vector &cuts) {
    std::fill(dropped.begin(), dropped.end(), 0);
    std::fill(costs.begin(), costs.end(), 0);
    for (int x : cuts) {
      assert(x >= 0 && x <= ua && x != ua - 1 && !dropped[x]);
      dropped[x] = 1;
    }
    roots.clear();
    int r = reduce(ua - 1, ua);
    if (dropped[ua]) {
      roots.push_back(ua);
      if (r >= 0)
        roots.push_back(r);
    } else if (r < 0)
      roots.push_back(ua);
    else {
      // Dummy vertex adds no extra position. Its two arms are the same edge.
      int x = ua + 1;
      first[x] = r;
      second[x] = ua;
      join(down[r], down[ua], down[x]);
      for (int w = 0; w < words; w++)
        each(clash(down[r][w], down[ua][w]), w, [&](int j) { ++costs[j]; });
      roots.push_back(x);
    }
    return roots.size() == cuts.size() + 1;
  }
  void spread(int x, const Mask &incoming, Vector &row) {
    join(down[x], incoming, insert[x]);
    row.push_back(x);
    if (leaf(x))
      return;
    int p = first[x], q = second[x];
    join(down[p], incoming, up[q]);
    join(down[q], incoming, up[p]);
    spread(p, up[p], row);
    spread(q, up[q], row);
  }
  void positions(int r, Vector &row) {
    row.clear();
    if (leaf(r)) {
      insert[r] = down[r];
      row.push_back(r);
      return;
    }
    auto a = first[r], b = second[r];
    spread(a, down[b], row);
    int origin = int(row.size());
    spread(b, down[a], row);
    // Duplicated central edge can be represented by either direction.
    row.erase(row.begin() + origin);
  }
  bool edge(int a, int b) {
    ++probes;
    for (int j = 0; j < words; ++j)
      if (clash(insert[a][j], insert[b][j]) & tight[j])
        return false;
    ++matched;
    return true;
  }
  bool possible(const Vector &a, const Vector &b) {
    for (int x : a)
      for (int y : b)
        if (edge(x, y))
          return true;
    return false;
  }
  int check(int g, const Vector &cuts) {
    if (!split(cuts))
      return 0;
    std::fill(tight.begin(), tight.end(), 0);
    for (int j = 0; j < m; j++) {
      int h = goals[g][j] - costs[j];
      if (h < 0 || h > int(cuts.size()))
        return 1;
      if (!h)
        tight[j / 64] |= uint64_t(1) << (j % 64);
    }
    int k = int(roots.size());
    options.resize(k);
    for (int i = 0; i < k; i++)
      positions(roots[i], options[i]);
    int set = 1;
    for (int next = 1; next;) {
      int i = std::countr_zero(unsigned(next));
      next &= next - 1;
      for (int j = 1; j < k; j++)
        if (!(set & (1 << j)) && possible(options[i], options[j])) {
          set |= 1 << j;
          next |= 1 << j;
        }
    }
    return set + 1 == (1 << k) ? 3 : 2;
  }
  void run(const char *file) {
    pack();
    first.push_back(0);
    second.push_back(0);
    down.emplace_back(words);
    std::ifstream input(file);
    assert(input);
    std::map<Edge, std::array<uint64_t, 4>> stats;
    int g, k;
    while (input >> g >> k) {
      assert(k >= 0 && k <= 10 && g >= 0 && g < int(goals.size()));
      Vector cuts(k);
      for (auto &x : cuts)
        input >> x;
      assert(input);
      int stage = check(g, cuts);
      ++stats[{g, k}][stage];
      if (stage == 3) {
        std::cout << "open " << g << " " << k;
        for (int x : cuts)
          std::cout << " " << x;
        std::cout << "\n";
      }
    }
    for (const auto &[idx, a] : stats)
      std::cout << "level " << idx.first << " " << idx.second << " " << a[0]
                << " " << a[1] << " " << a[2] << " " << a[3] << "\n";
    std::cout << "contacts " << probes << " " << matched << "\n";
  }
};
#ifndef REVERSALS_LIBRARY
int main(int argc, char **argv) {
  int n, m, w, h, cap, mode, reps, k;
  uint64_t seed;
  if (argc != 2 ||
      !(std::cin >> n >> m >> w >> h >> seed >> cap >> mode >> reps >> k))
    return 1;
  Forest t(n, m, cap, mode, reps, k, seed);
  t.run(argv[1]);
}
#endif
