#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <map>
#include <set>
#include <tuple>
#include <unordered_map>
#include <vector>

using U = uint64_t;
struct Anchor {
  int fee;
  int p[298], color[298], raw[298];
  bool read() {
    if (!(std::cin >> fee))
      return false;
    for (auto *x : {p, color, raw})
      for (int i = 0; i < 298; i++)
        std::cin >> x[i];
    assert(std::cin);
    return true;
  }
};

struct Trial {
  struct Partition {
    std::array<U, 64> q;
    Partition() {
      for (int i = 0; i < 64; i++)
        q[i] = U(1) << i;
    }
    bool merge(U mask) {
      U r = q[std::countr_zero(mask)];
      if (!(mask & ~r))
        return false;
      for (U t = mask & ~r; t; t &= t - 1)
        r |= q[std::countr_zero(t)];
      for (U t = r; t; t &= t - 1)
        q[std::countr_zero(t)] = r;
      return true;
    }
  };
  int count = 0, target = 0, base = 0;
  int group[298]{};
  U colors[4]{}, full = 0;
  std::vector<std::pair<U, U>> rules;
  std::vector<U> moves;
  std::vector<int> options[64];
  std::vector<std::array<int, 4>> fees;
  std::unordered_map<U, int> cache[4];
  size_t maxstates = 100000;
  bool limit = false;
  uint64_t visited = 0, work = 0, steps = 0;
  Trial(const std::vector<Anchor> &data, int s) {
    const auto &t = data.at(s);
    std::map<int, int> im;
    for (int i = 0; i < 298; i++) {
      int g = im.emplace(t.p[i], im.size()).first->second;
      group[i] = g;
    }
    count = int(im.size());
    target = t.fee;
    base = t.raw[0];
    if (count > 63)
      return;
    full = (U(1) << count) - 1;
    for (int i = 0; i < 298; i++)
      colors[t.raw[i]] |= U(1) << group[i];
    std::set<std::pair<U, U>> unique;
    for (int j = 0; j < int(data.size()); j++) {
      const auto &r = data[j];
      if (j == s || r.fee == 0)
        continue;
      std::array<U, 298> masks{};
      for (int a = 0; a < 298; a++)
        masks[r.p[a]] |= U(1) << group[a];
      for (int a = 0; a < 298; a++)
        if (std::popcount(masks[a]) >= 2)
          for (int b = 0; b < a; b++)
            if (std::popcount(masks[b]) >= 2 && r.color[a] != r.color[b]) {
              auto [u, v] = std::minmax(masks[a], masks[b]);
              unique.insert({u, v});
            }
    }
    for (auto [u, v] : unique)
      rules.emplace_back(u, v);
  }
  bool fixed(U a, U b, Partition &q) {
    for (auto [u, v] : rules) {
      ++work;
      if ((a & u) && (b & u)) {
        if ((a & v) && (b & v))
          return false;
        q.merge(v);
      } else if ((a & v) && (b & v))
        q.merge(u);
    }
    return true;
  }
  void visit(U a, U b, Partition q) {
    if (limit)
      return;
    if (++visited > maxstates || moves.size() > 24000) {
      limit = true;
      return;
    }
    while (true) {
      if (!fixed(a, b, q))
        return;
      U l = 0, r = 0;
      for (U x = a; x; x &= x - 1)
        l |= q.q[std::countr_zero(x)];
      for (U x = b; x; x &= x - 1)
        r |= q.q[std::countr_zero(x)];
      if (l & r)
        return;
      if (l == a && r == b)
        break;
      a = l;
      b = r;
    }
    if ((a | b) == full) {
      if (b)
        moves.push_back(b);
      return;
    }
    U selected = q.q[std::countr_zero(full & ~(a | b))];
    visit(a | selected, b, q);
    visit(a, b | selected, q);
  }
  int cover(U allowed, int anchor) {
    U must = allowed & ~colors[anchor];
    if (!must)
      return 0;
    auto it = cache[anchor].find(allowed);
    if (it != cache[anchor].end())
      return it->second;
    int answer = 1000;
    int g = std::countr_zero(must);
    for (int id : options[g]) {
      if (++steps > 25000000) {
        limit = true;
        return 0;
      }
      U subtree = moves[id];
      if (subtree & ~allowed)
        continue;
      for (int child = 0; child < 4; child++)
        if (child != anchor && fees[id][child] < answer) {
          int score = 1 + fees[id][child] + cover(allowed ^ subtree, anchor);
          answer = std::min(answer, score);
          if (limit)
            return 0;
        }
    }
    cache[anchor][allowed] = answer;
    return answer;
  }
  int solve() {
    std::sort(moves.begin(), moves.end());
    for (U clade : moves) {
      for (auto &c : cache)
        c.erase(clade);
      std::array<int, 4> cost{};
      for (int a = 0; a < 4; a++)
        cost[a] = (clade & colors[a]) ? cover(clade, a) : 1000;
      if (limit)
        return 0;
      for (U t = clade; t; t &= t - 1)
        options[std::countr_zero(t)].push_back(int(fees.size()));
      fees.push_back(cost);
      for (auto &c : cache)
        c.erase(clade);
    }
    for (auto &c : cache)
      c.clear();
    return cover(full, base);
  }
  bool run(int idx, bool fast) {
    if (count > 63)
      return false;
    visit(1, 0, Partition());
    bool exact = !limit;
    if (fast && moves.size() > 256)
      return false;
    int cost = limit ? 0 : solve();
    if (exact) {
      std::cout << "cover " << idx + 1;
      for (auto u : moves)
        std::cout << " " << u;
      std::cout << "\n";
    }
    std::cout << "result " << idx + 1 << " " << target << " " << count << " "
              << rules.size() << " " << visited << " " << moves.size() << " "
              << exact << " " << steps << " " << !limit << " " << cost
              << std::endl;
    return !limit && cost > target;
  }
};
int main(int argc, char **argv) {
  std::vector<Anchor> data;
  Anchor r;
  while (r.read())
    data.push_back(r);
  std::set<int> seen;
  for (int j = 1; j < argc; j++) {
    int i = std::stoi(argv[j]) - 1;
    seen.insert(i);
    if (data.at(i).fee > 0 && Trial(data, i).run(i, true))
      return 0;
  }
  for (int i = 0; i < int(data.size()); i++)
    if (data[i].fee > 0 && !seen.contains(i) &&
        Trial(data, i).run(i, argc > 1) && argc > 1)
      return 0;
  return 0;
}
