#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <unordered_map>
#include <vector>

// Stream exactly the same named split grammar as the Python prototype.
// Five words fit all 312 active sites. Unused bits are constant A.
using Word = std::array<uint64_t, 4>;
using Planes = std::array<Word, 5>;
struct State {
  Planes p;
  int score = 0, left = -1, right = -1;
};
static uint64_t combine(const Planes &p, const Planes &q, State &out, int sum) {
  uint64_t hash = 1434528;
  for (int j = 0; j < 5; ++j) {
    Word v;
    uint64_t clash = ~uint64_t(0);
    for (int a = 0; a < 4; a++) {
      v[a] = p[j][a] & q[j][a];
      clash &= ~v[a];
    }
    sum += std::popcount(clash);
    uint64_t h = 0;
    for (int a = 0; a < 4; a++) {
      out.p[j][a] = v[a] | ((p[j][a] | q[j][a]) & clash);
      h ^= std::rotl(out.p[j][a], a * 13);
    }
    hash = std::rotl(hash, 9) ^ (h * 0xd6e8feb86659fd93ULL);
  }
  out.score = sum;
  return hash;
}
static bool dominates(const State &p, const State &q) {
  int remaining = q.score - p.score;
  for (int j = 0; j < 5; j++) {
    uint64_t gap = 0;
    for (int a = 0; a < 4; a++)
      gap |= q.p[j][a] & ~p.p[j][a];
    remaining -= std::popcount(gap);
    if (remaining < 0)
      return false;
  }
  return true;
}
using Slot = std::pair<int, int>;
int main() {
  std::ios::sync_with_stdio(false);
  std::cin.tie(nullptr);
  int n, m, k;
  if (!(std::cin >> n >> m >> k) || n < 2 || m < 1 || m > 320 || k < 1)
    return 1;
  std::vector<std::vector<State>> states(n + k);
  State ref{};
  for (int i = -1; i < n; i++) {
    State x{};
    std::string letters;
    std::cin >> letters;
    assert(int(letters.size()) == m);
    for (int j = 0; j < 320; j++) {
      int a = j >= m ? 0 : letters[j] - '0';
      assert(a >= 0 && a < 4);
      x.p[j / 64][a] |= uint64_t(1) << (j % 64);
    }
    if (i == -1)
      ref = x;
    else {
      x.left = i;
      states[i].push_back(x);
    }
  }
  std::vector<std::vector<Slot>> edges(k);
  std::vector<int> uses(n + k);
  uint64_t splits = 0, joins = 0, generated = 0, comparisons = 0, peak = 0;
  for (int i = 0; i < k; i++) {
    int count;
    std::cin >> count;
    assert(count > 0);
    splits += count;
    edges[i].resize(count);
    for (auto &[a, b] : edges[i]) {
      std::cin >> a >> b;
      assert(a >= 0 && b >= 0 && a < n + i && b < n + i && a != b);
      uses[a]++;
      uses[b]++;
    }
  }
  assert(std::cin);
  std::vector<State> local;
  std::unordered_map<uint64_t, int> ids;
  std::vector<Slot> pointers(n, {-1, -1});
  std::vector<int> order;
  for (int i = 0; i < k; i++) {
    local.clear();
    ids.clear();
    for (auto [a, b] : edges[i]) {
      joins += uint64_t(states[a].size()) * states[b].size();
      for (auto &x : states[a])
        for (auto &y : states[b]) {
          State z;
          uint64_t key = combine(x.p, y.p, z, x.score + y.score);
          z.left = x.left;
          z.right = y.left;
          for (;;) {
            auto [it, created] = ids.try_emplace(key, local.size());
            if (created) {
              local.push_back(z);
              break;
            }
            auto &found = local[it->second];
            if (found.p == z.p) {
              if (z.score < found.score)
                found = z;
              break;
            }
            key = key * 0x9e3779b97f4a7c15ULL + 1;
          }
        }
      for (int j : {a, b})
        if (!--uses[j])
          std::vector<State>().swap(states[j]);
    }
    generated += local.size();
    order.resize(local.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
      return local[a].score < local[b].score;
    });
    auto &keep = states[i + n];
    for (int entry : order) {
      auto &q = local[entry];
      bool drop = false;
      for (auto &p : keep) {
        ++comparisons;
        if (dominates(p, q)) {
          drop = true;
          break;
        }
      }
      if (!drop) {
        pointers.emplace_back(q.left, q.right);
        q.left = int(pointers.size()) - 1;
        keep.push_back(q);
      }
    }
    peak = std::max<uint64_t>(peak, keep.size());
    if (i % 20000 == 0)
      std::cerr << i << " " << joins << " " << peak << " " << pointers.size()
                << std::endl;
  }
  int winner = -1, best = INT32_MAX;
  for (auto &p : states.back()) {
    State final;
    combine(p.p, ref.p, final, p.score);
    if (final.score < best) {
      best = final.score;
      winner = p.left;
    }
  }
  assert(winner >= n);
  std::vector<Slot> tree;
  auto visit = [&](auto &&self, int j) -> int {
    if (j < n)
      return j;
    auto [a, b] = pointers[j];
    int left = self(self, a), right = self(self, b);
    tree.emplace_back(left, right);
    return int(tree.size()) - 1 + n;
  };
  assert(visit(visit, winner) == 2 * n - 2);
  std::cout << best << " " << k << " " << splits << " " << joins << " "
            << generated << " " << comparisons << " " << peak << "\n";
  for (auto [a, b] : tree)
    std::cout << a << " " << b << " ";
  std::cout << "\n";
}
