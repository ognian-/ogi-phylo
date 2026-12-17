#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <iostream>
#include <random>
#include <utility>
#include <vector>

// Develop a literal binary tree from a laminar partial answer.
// Narrow rows are nucleotide masks, with the reference at terminal zero.
using State = std::vector<uint8_t>;
using Counts = std::vector<std::array<int, 4>>;
struct Trial {
  int n, m, k;
  std::vector<std::vector<int>> children;
  std::vector<State> bottom, top, live;
  std::vector<int> owner;
  Counts freq;
  std::vector<std::pair<int, int>> pairs;
  std::mt19937_64 random;
  std::vector<int> weights;
  Trial(int n_, int m_, int k_, uint64_t seed)
      : n(n_), m(m_), k(k_), children(n + k), bottom(n + k, State(m)),
        top(n + k, State(m)), live(2 * n, State(m)), owner(n + k), freq(m),
        random(seed), weights(m) {
    for (int i = 0; i < n; ++i) {
      for (int j = 0; j < m; ++j) {
        int a;
        std::cin >> a;
        live[i][j] = bottom[i][j] = 1 << a;
      }
      owner[i] = i;
    }
    for (int v = n; v < n + k; ++v) {
      int d;
      std::cin >> d;
      children[v].resize(d);
      clear();
      for (int &t : children[v]) {
        std::cin >> t;
        add(bottom[t], 1);
      }
      bottom[v] = consensus();
    }
    top.back() = bottom[0];
    for (int v = n + k - 1; v >= n; --v) {
      clear();
      add(top[v], 1);
      for (int u : children[v])
        add(bottom[u], 1);
      for (int u : children[v])
        if (u >= n) {
          add(bottom[u], -1);
          top[u] = consensus();
          add(bottom[u], 1);
        }
    }
  }
  void clear() { std::fill(freq.begin(), freq.end(), std::array<int, 4>{}); }
  void add(const State &s, int z) {
    for (int j = 0; j < m; ++j)
      for (int a = 0; a < 4; a++)
        freq[j][a] += ((s[j] >> a) & 1) * z;
  }
  State consensus() const {
    State out(m);
    for (int j = 0; j < m; ++j) {
      int mx = *std::max_element(freq[j].begin(), freq[j].end());
      for (int a = 0; a < 4; a++)
        if (freq[j][a] == mx)
          out[j] |= 1 << a;
    }
    return out;
  }
  std::pair<int, int> pick(const std::vector<int> &set, int mode) {
    if (set.size() == 2)
      return {1, 0};
    auto ref = consensus();
    std::pair<int, int> answer{-1, -1};
    int hi = -1000000;
    for (int i = 1; i < int(set.size()); ++i) {
      const auto &a = live[set[i]];
      for (int l = 0; l < i; ++l) {
        const auto &b = live[set[l]];
        int savings = 0, distance = 0;
        for (int j = 0; j < m; ++j) {
          savings += weights[j] *
                     int((a[j] & b[j]) != 0 && ((a[j] | b[j]) & ref[j]) == 0);
          distance += int((a[j] & b[j]) == 0);
        }
        // Reward a common child change, then prefer near-compatible siblings.
        int score = savings * 128 - distance * (mode == 0   ? 1
                                                : mode == 1 ? 3
                                                            : 12);
        if (mode)
          score += int(random() % unsigned(mode * 8));
        if (score > hi) {
          hi = score;
          answer = {i, l};
        }
      }
    }
    return answer;
  }
  void resolve(int mode) {
    for (int j = 0; j < m; ++j)
      weights[j] = mode ? 2 + int(random() % 3) : 3;
    int score = 0;
    pairs.clear();
    for (int v = n; v < n + k; v++) {
      std::vector<int> set;
      clear();
      add(top[v], 1);
      for (int t : children[v]) {
        set.push_back(owner[t]);
        add(live[owner[t]], 1);
      }
      while (set.size() > 1) {
        auto [i, l] = pick(set, mode);
        int a = set[i], b = set[l], w = n + int(pairs.size());
        for (int j = 0; j < m; ++j) {
          int z = live[a][j] & live[b][j];
          score += !z;
          live[w][j] = z ? z : live[a][j] | live[b][j];
        }
        add(live[a], -1);
        add(live[b], -1);
        add(live[w], 1);
        pairs.emplace_back(a, b);
        set.erase(set.begin() + i);
        set[l] = w;
      }
      owner[v] = set[0];
    }
    for (int j = 0; j < m; ++j)
      score += !(live[owner.back()][j] & live[0][j]);
    std::cout << score;
    for (auto [a, b] : pairs)
      std::cout << " " << a << " " << b;
    std::cout << "\n";
  }
};
int main() {
  int n, m, k, runs;
  uint64_t seed;
  while (std::cin >> n >> m >> k >> seed >> runs) {
    Trial t(n, m, k, seed);
    if (!std::cin)
      return 1;
    for (int i = 0; i < runs; i++)
      t.resolve(i == 0 ? 0 : 1 + (i % 2));
  }
}
