// Research driver. Reuse the previously checked graph, bit-plane, and traceback
// code.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wreturn-type"
#define main previous_study_main
#include "turns_signal_tbr.cpp"
#undef main
#pragma GCC diagnostic pop

#include <map>
#include <numeric>

struct Direction {
  int cost = 0, size = 0;
  Mask profile, observed;
};
struct Option {
  Edge e;
  int index, bound, local, remain, walk;
};
using Marks = std::vector<uint64_t>;
template <class F> void each(uint64_t u, int j, F fn) {
  for (; u; u &= u - 1)
    fn(j * 64 + std::countr_zero(u));
}
struct Rated {
  Move move;
  int weight = INT32_MAX, score = INT32_MAX, delta = 0;
  std::tuple<int, int, uint64_t> tie{-1, -1, 0};
  std::vector<int> costs;
};
struct Lab : Scanner {
  int words;
  std::vector<std::array<Direction, 3>> table;
  std::vector<int> actual, target, order;
  std::vector<int> touched;
  Marks over, met;
  uint64_t tests = 0, entered = 0, priced = 0, forced = 0, top = 0,
           profiled = 0, can = 0;
  Lab(int leaves, int sites)
      : Scanner(leaves, sites), words(int(down[0].size())), table(ua + 1),
        actual(m), target(m), touched(ua + 1, -99), over(words), met(words) {
    for (auto &p : table)
      for (auto &z : p) {
        z.profile.resize(words);
        z.observed.resize(words);
      }
  }
  void reset() {
    for (auto &p : table)
      for (auto &z : p)
        z.size = 0;
    tests = entered = priced = forced = top = profiled = can = 0;
  }
  const Direction &direction(int x, int y) {
    int i = 0;
    while (adj[x][i] != y)
      ++i;
    auto &d = table[x][i];
    if (d.size)
      return d;
    d.size = 1;
    if (leaf(x)) {
      d.profile = d.observed = down[x];
      d.cost = 0;
    } else {
      auto [l, r] = branches(x, y);
      const auto &a = direction(l, x), &b = direction(r, x);
      d.size = a.size + b.size;
      d.cost = a.cost + b.cost + join(a.profile, b.profile, d.profile);
      for (int j = 0; j < words; ++j)
        for (int k = 0; k < 4; k++)
          d.observed[j][k] = a.observed[j][k] | b.observed[j][k];
    }
    return d;
  }
  int excess(const std::vector<int> &v) {
    int total = 0;
    for (int i = 0; i < m; i++)
      total += std::max(v[i] - target[i], 0);
    return total;
  }
  int vectorize() {
    std::fill(actual.begin(), actual.end(), 0);
    auto visit = [&](auto &&self, int a, int pa) -> void {
      if (leaf(a))
        return;
      auto [l, r] = branches(a, pa);
      self(self, l, a);
      self(self, r, a);
      for (int j = 0; j < words; ++j)
        each(clash(down[l][j], down[r][j]), j, [&](int i) { actual.at(i)++; });
    };
    int score = price(), r = adj[ua][0];
    visit(visit, r, ua);
    for (int j = 0; j < words; ++j)
      each(clash(down[r][j], down[ua][j]), j, [&](int i) { actual.at(i)++; });
    assert(std::accumulate(actual.begin(), actual.end(), 0) == score);
    std::fill(over.begin(), over.end(), 0);
    std::fill(met.begin(), met.end(), 0);
    for (int i = 0; i < m; i++) {
      int b = i / 64;
      uint64_t bit = uint64_t{1} << (i % 64);
      if (actual[i] > target[i])
        over[b] |= bit;
      if (actual[i] >= target[i])
        met[b] |= bit;
    }
    return score;
  }
  // A descendant insertion mask is contained in the union of observations in
  // this branch and the residual incoming state set at its root.
  bool impossible(const Mask &obs, const Mask &out, const Mask &other,
                  int cap) {
    int loss = 0;
    for (int j = 0; j < words; ++j) {
      uint64_t overlap = 0;
      for (int i = 0; i < 4; i++)
        overlap |= (obs[j][i] | out[j][i]) & other[j][i];
      loss += std::popcount(~overlap);
      if (loss > cap)
        return true;
    }
    return false;
  }
  void expand(int x, int parent, const Mask &exterior, int anchor, int opp,
              int cap, const Mask &other, std::vector<Option> &slots,
              int &idx) {
    if (leaf(x))
      return;
    if (impossible(direction(x, parent).observed, exterior, other, cap)) {
      idx += 2 * direction(x, parent).size - 2;
      return;
    }
    auto [a, b] = branches(x, parent);
    join(exterior, direction(b, x).profile, up[a]);
    join(exterior, direction(a, x).profile, up[b]);
    for (int t : {a, b}) {
      ++profiled;
      join(direction(t, x).profile, up[t], insert[t]);
      int bound = gap(insert[t], other, cap);
      ++idx;
      if (bound <= cap) {
        int local = 0, remain = 0;
        for (int j = 0; j < words; j++) {
          auto p = clash(insert[t][j], insert[opp][j]);
          auto q = clash(insert[anchor][j], insert[opp][j]);
          remain += std::popcount(p & q);
          local += std::popcount(p);
        }
        slots.push_back({{x, t}, t, bound, local, remain, idx});
      }
      expand(t, x, up[t], anchor, opp, cap, other, slots, idx);
    }
  }
  void menu(int x, int parent, int cap, std::vector<Option> &slots) {
    const auto &other = direction(parent, x).observed;
    slots.clear();
    int bound = gap(insert[x], other, cap), h = gap(insert[x], insert[parent]);
    if (bound <= cap)
      slots.push_back({{-1, -1}, x, bound, h, h, 0});
    if (leaf(x))
      return;
    int idx = 0;
    auto [a, b] = branches(x, parent);
    expand(a, x, direction(b, x).profile, x, parent, cap, other, slots, idx);
    expand(b, x, direction(a, x).profile, x, parent, cap, other, slots, idx);
    assert(idx == 2 * direction(x, parent).size - 4);
  }
  static int slots(int n) { return std::max(1, 2 * n - 3); }
  static std::array<int, 3> key(const Option &o, int strategy) {
    if (strategy == 0)
      return {o.local, o.walk, 0};
    if (strategy == 1)
      return {o.bound, o.local, o.walk};
    return {o.remain, o.local, o.walk};
  }
  static int rank(const std::vector<Option> &options, const Option &o,
                  int strategy) {
    int pos = o.walk ? 1 : 0;
    if (!pos)
      return 0;
    for (auto &q : options)
      if (q.walk && key(q, strategy) < key(o, strategy))
        ++pos;
    return pos;
  }
  void sweep(int index, int horizon, int variety, uint64_t seed) {
    const bool audit = variety == 0;
    std::fill(touched.begin(), touched.end(), -99);
    std::vector<Option> left, right;
    Graph keeper = adj;
    int low = INT32_MAX, closest = INT32_MAX;
    auto retain = [&](int score, int err) {
      if (std::pair{score, err} < std::pair{low, closest}) {
        low = score;
        closest = err;
        keeper = adj;
      }
    };
    for (int step = 0; step < horizon; step++) {
      reset();
      int start = vectorize();
      int total = excess(actual);
      retain(start, total);
      bool quota = variety == 1 || variety == 2;
      int extra = audit ? -1 : std::max(0, std::min(3, low + 3 - start));
      if (variety == 3 || variety == 4)
        extra = 0;
      int kick = (step % 8 == 4 || step % 8 == 5) ? 1 : 0;
      if (variety == 2)
        kick = 0;
      int strict = 0, both = 0, ties = 0;
      Rated best;
      for (int u = 0; u <= ua; u++)
        for (int v : adj[u])
          if (u < v) {
            auto &A = direction(u, v), &B = direction(v, u);
            int h = start - A.cost - B.cost, cap = h + extra;
            tests += uint64_t(slots(A.size)) * slots(B.size) - 1;
            if (cap < 0 || gap(A.observed, B.observed, cap) > cap)
              continue;
            Marks original(words);
            int positive = 0;
            for (int j = 0; j < words; j++) {
              original[j] = clash(A.profile[j], B.profile[j]);
              positive += std::popcount(original[j] & over[j]);
            }
            bool available = step - touched[u] > 5 && step - touched[v] > 5;
            if (quota && !positive && !(kick || step % 4 == 3))
              continue;
            if (!audit && !quota && h == 0 && step % 3 != 2)
              continue;
            ++entered;
            insert[u] = A.profile;
            insert[v] = B.profile;
            menu(u, v, cap, left);
            menu(v, u, cap, right);
            if (left.empty() || right.empty())
              continue;
            auto small = std::min(slots(A.size), slots(B.size));
            if (small >= 3)
              ++can;
            auto selected = [](const auto &items, int k) {
              return std::min(int(items.size()), k + int(items[0].walk == 0));
            };
            top += uint64_t(selected(left, 4)) * selected(right, 4);
            forced += uint64_t(selected(left, 16)) * selected(right, 16);
            for (auto &a : left)
              for (auto &b : right) {
                if (!a.walk && !b.walk)
                  continue;
                ++priced;
                int d = gap(insert[a.index], insert[b.index], cap);
                if (d > cap)
                  continue;
                int price = start + d - h;
                bool doubled = a.walk && b.walk;
                if (price < start) {
                  ++strict;
                  both += doubled;
                }
                if (price == start)
                  ++ties;
                if (audit) {
                  std::cout << "win " << index << " " << step << " " << u << " "
                            << v << " " << price << " " << h << " " << a.walk
                            << " " << b.walk << " " << slots(A.size) << " "
                            << slots(B.size) << " " << left.size() << " "
                            << right.size();
                  for (int style : {0, 1, 2})
                    std::cout << " " << rank(left, a, style) << " "
                              << rank(right, b, style);
                  std::cout << "\n";
                }
                int mod = 0, shift = 0;
                for (int j = 0; j < words; j++) {
                  uint64_t next = clash(insert[a.index][j], insert[b.index][j]);
                  mod += std::popcount(next & ~original[j] & met[j]) -
                         std::popcount(original[j] & ~next & over[j]);
                  shift += std::popcount(next ^ original[j]);
                }
                if (!audit && price >= low && !available && step >= 1)
                  continue;
                int weight = price;
                if (!audit && quota)
                  weight = (total + mod) * 8 + price;
                if (!audit && kick)
                  weight = std::max(weight, (quota ? total * 8 : 0) +
                                                std::min(start + 1, low + 2));
                if (price < low)
                  weight = price - 100000;
                if (!audit && variety == 4 && price == start && shift == 0)
                  continue;
                auto tie =
                    std::tuple{int(shift > 0), int(doubled),
                               mix(seed + priced + step * uint64_t(7320173))};
                if (!audit && variety == 4)
                  std::get<0>(tie) = shift;
                if (weight < best.weight ||
                    (weight == best.weight && tie > best.tie)) {
                  best.move = {u, v, a.e, b.e};
                  best.score = price;
                  best.weight = weight;
                  best.tie = tie;
                  best.costs = actual;
                  best.delta = mod;
                  for (int j = 0; j < words; j++) {
                    auto next = clash(insert[a.index][j], insert[b.index][j]);
                    each(original[j] & ~next, j,
                         [&](int i) { --best.costs[i]; });
                    each(next & ~original[j], j,
                         [&](int i) { ++best.costs[i]; });
                  }
                }
              }
          }
      std::cout << "pass " << index << " " << step << " " << start << " "
                << total << " " << tests << " " << entered << " " << can << " "
                << profiled << " " << priced << " " << top << " " << forced
                << " " << strict << " " << both << " " << ties << " "
                << best.move.u << " " << best.move.v << " " << best.score << " "
                << best.delta << " " << low << " " << closest << "\n"
                << std::flush;
      if (best.move.u < 0)
        break;
      touched[best.move.u] = touched[best.move.v] = step;
      auto w = best.move;
      replace(w.u, w.v, w.l);
      replace(w.v, w.u, w.r);
      int after = vectorize(), err = excess(actual);
      assert(after == best.score && err == total + best.delta &&
             best.costs == actual);
      retain(after, err);
      if (audit && after >= start)
        break;
      if (quota && after <= 628)
        break;
    }
    adj = keeper;
    assert(vectorize() == low && excess(actual) == closest);
    dump(index, low);
  }
};

#ifndef ATTACHMENT_LIBRARY
int main(int argc, char **argv) {
  int n, m, k, h;
  uint64_t seed;
  if (argc != 2 || !(std::cin >> n >> m >> k >> h >> seed) || n < 2 || m < 1 ||
      k < 1 || h < 1)
    return 1;
  Lab s(n, m);
  for (int i = 0; i < k; i++) {
    s.read_tree();
    for (int &q : s.target)
      if (!(std::cin >> q) || q < 0)
        return 1;
    s.sweep(i, h, std::stoi(argv[1]), mix(seed + i));
  }
}
#endif
