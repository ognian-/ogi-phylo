#define ATTACHMENT_LIBRARY
#include "repairs_signal.cpp"
#undef ATTACHMENT_LIBRARY

// Endpoint mismatch before and after is the entire mutation-cost vector delta.
struct Front : Lab {
  using Lab::Lab;
  std::map<std::vector<int>, uint64_t> patterns;
  void enumerate(int extra) {
    reset();
    int start = vectorize();
    std::vector<Option> left, right;
    for (int u = 0; u <= ua; u++)
      for (int v : adj[u])
        if (u < v) {
          const auto &a = direction(u, v), &b = direction(v, u);
          int cap = start - a.cost - b.cost + extra;
          tests += uint64_t(slots(a.size)) * slots(b.size) - 1;
          if (gap(a.observed, b.observed, cap) > cap)
            continue;
          insert[u] = a.profile;
          insert[v] = b.profile;
          menu(u, v, cap, left);
          menu(v, u, cap, right);
          for (auto &l : left)
            for (auto &r : right) {
              if (!l.walk && !r.walk)
                continue;
              priced++;
              int d = gap(insert[l.index], insert[r.index], cap);
              if (d > cap)
                continue;
              std::vector<int> delta;
              for (int j = 0; j < words; ++j) {
                auto before = clash(a.profile[j], b.profile[j]);
                auto after = clash(insert[l.index][j], insert[r.index][j]);
                each(before & ~after, j,
                     [&](int i) { delta.push_back(-(i + 1)); });
                each(after & ~before, j,
                     [&](int i) { delta.push_back(i + 1); });
              }
              patterns[delta]++;
            }
        }
    std::cout << start << " " << tests << " " << priced << " "
              << patterns.size() << "\n";
    for (auto &[key, count] : patterns) {
      std::cout << count;
      for (int j : key)
        std::cout << " " << j;
      std::cout << "\n";
    }
  }
};

int main() {
  int n, m, k, h;
  uint64_t seed;
  if (!(std::cin >> n >> m >> k >> h >> seed) || n < 2 || m < 1 || k != 1 ||
      h < 0)
    return 1;
  Front s(n, m);
  s.read_tree();
  s.enumerate(h);
}
