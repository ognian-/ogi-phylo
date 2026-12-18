#pragma once
#include "benchmark-r14-forecast-reader.hpp"
#include <chrono>
#include <iomanip>

// The site budget of each repaired dual is preserved exactly. Negative
// entries on occurrences matter in both repair and the exchange test.
namespace discover {
using namespace growth;
using T = int64_t;
using Cost = vector<T>;
constexpr T scale = 100000000000LL;
inline T narrow(Wide x) {
  check(x >= INT64_MIN && x <= INT64_MAX, "price range");
  return T(x);
}
inline T deficit(const Row &r, const Cost &x) {
  Wide z = Wide(r.rhs) * scale;
  for (auto [j, a] : r.cells)
    z -= Wide(a) * x[j];
  return narrow(z);
}
inline T verify(const Bank &b, const Cost &x) {
  check(int(x.size()) == b.columns && *min_element(x.begin(), x.end()) >= 0,
        "negative or absent cover coordinate");
  for (auto &r : b.rows)
    check(deficit(r, x) <= 0, "cover violates old inequality");
  return narrow(accumulate(x.begin(), x.begin() + b.sites, Wide(0)));
}
inline Cost repair(const Bank &b) {
  Cost x;
  for (double v : b.dual) {
    check(isfinite(v) && v >= -1.e-4 && v <= 1.e6, "invalid price");
    x.push_back(llround(max(0., v) * scale));
  }
  for (int pass = 0; pass <= 1; ++pass)
    for (auto &r : b.rows) {
      bool site = false;
      T best = 0;
      int k = -1;
      for (auto [j, a] : r.cells) {
        if (j < b.sites) {
          site = true;
          check(a > 0, "negative site load");
        }
        if ((j < b.sites) == bool(pass) && a > best) {
          best = a;
          k = j;
        }
      }
      if (site == bool(pass)) {
        auto z = deficit(r, x);
        if (z > 0) {
          check(k >= 0, "no repair");
          x[k] = narrow(Wide(x[k]) + (Wide(z) + best - 1) / best);
        }
      }
    }
  verify(b, x);
  return x;
}
inline T cap(const Frame &f, I base, const Cost &x) {
  T n = narrow(Wide(base) * scale + verify(f.b, x));
  check(Wide(n) * f.d >= Wide(f.n) * scale, "weak duality");
  return n;
}
struct Random {
  I state;
  I pick(I n) {
    I z = (state += 0x9e3779b97f4a7c15ull);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return (z ^ (z >> 31)) % n;
  }
  void shuffle(Ids &v) {
    for (size_t n = v.size(); n > 1; --n)
      swap(v[n - 1], v[pick(n)]);
  }
};
struct Exchanges {
  const Bank &b;
  vector<vector<pair<int, T>>> col;
  vector<Cost> panel;
  Cost slack, coeff;
  Ids donors, touched;
  I work{}, moved{};
  vector<int> stamp;
  int tick{};
  void add(int j, T sign) {
    for (auto [i, a] : col[j]) {
      if (stamp[i] != tick) {
        stamp[i] = tick;
        touched.push_back(i);
        coeff[i] = 0;
      }
      coeff[i] += sign * a;
      ++work;
    }
  }
  bool move(Cost &x, int j, int k, int a = -1, int c = -1) {
    touched.clear();
    ++tick;
    T limit = x[j];
    add(j, -1);
    if (k >= 0)
      add(k, 1);
    if (a >= 0) {
      limit = min(limit, x[a]);
      add(a, -1);
      add(c, 1);
    }
    for (int i : touched)
      if (coeff[i] < 0) {
        limit = min(limit, slack[i] / (-coeff[i]));
        if (!limit)
          return false;
      }
    if (!limit)
      return false;
    x[j] -= limit;
    if (k >= 0)
      x[k] = narrow(Wide(x[k]) + limit);
    if (a >= 0) {
      x[a] -= limit;
      x[c] = narrow(Wide(x[c]) + limit);
    }
    for (int i : touched)
      slack[i] = narrow(Wide(slack[i]) + Wide(limit) * coeff[i]);
    ++moved;
    return true;
  }
  void route(Cost &x, int j, Random &r) {
    if (!x[j])
      return;
    T limit = x[j];
    int tight = -1;
    for (auto [i, z] : col[j])
      if (z > 0 && slack[i] / z < limit) {
        tight = i;
        limit = slack[i] / z;
      }
    const bool site = j < b.sites;
    if (!site && tight < 0) {
      move(x, j, -1);
      return;
    }
    Ids destinations;
    if (tight >= 0) {
      for (auto [k, z] : b.rows[tight].cells)
        if (z > 0 && k != j && (k < b.sites) == site)
          destinations.push_back(k);
    } else {
      auto &block = b.blocks.at(b.owner[j]);
      destinations = block.sites;
    }
    r.shuffle(destinations);
    for (size_t h = 0; h < min<size_t>(8, destinations.size()); ++h) {
      int k = destinations[h];
      if (k == j)
        continue;
      if (move(x, j, k))
        return;
      // Across two blocks also move a site price to keep both signed
      // site-to-occurrence bridges tight. All other rows are rechecked.
      if (!site && b.owner[j] != b.owner[k]) {
        auto &src = b.blocks.at(b.owner[j]).sites;
        auto &dst = b.blocks.at(b.owner[k]).sites;
        size_t start = r.pick(src.size());
        for (size_t m = 0; m < min<size_t>(6, src.size()); ++m) {
          int a = src[(m + start) % src.size()];
          if (x[a] && move(x, j, k, a, dst[r.pick(dst.size())]))
            return;
        }
      }
    }
  }
  Exchanges(const Bank &bank, const vector<Row> &menu)
      : b(bank), col(b.columns), slack(b.rows.size()), coeff(slack.size()),
        stamp(slack.size()) {
    panel.push_back(repair(b));
    auto budget = verify(b, panel.front());
    for (size_t i = 0; i < b.rows.size(); ++i)
      for (auto [j, a] : b.rows[i].cells)
        col[j].emplace_back(i, a);
    for (auto &row : menu)
      for (auto [j, z] : row.cells)
        if (panel.front()[j] && b.owner[j] >= 0)
          donors.push_back(j);
    sort(donors.begin(), donors.end());
    donors.erase(unique(donors.begin(), donors.end()), donors.end());
    for (int seed = 1; seed <= 16; ++seed) {
      auto x = panel.front();
      for (size_t i = 0; i < slack.size(); ++i)
        slack[i] = -deficit(b.rows[i], x);
      Random r{I(2201 * seed)};
      auto order = donors;
      r.shuffle(order);
      for (int j : order)
        route(x, j, r);
      check(verify(b, x) == budget, "site budget changed");
      if (find(panel.begin(), panel.end(), x) == panel.end())
        panel.push_back(std::move(x));
    }
  }
};
struct Menu {
  vector<Row> rows;
  int start;
  Menu(const Bank &b, const string &path) : start(b.np) {
    ifstream in(path);
    string line;
    Bank key;
    key.columns = b.columns;
    key.sites = b.sites;
    key.np = b.np;
    key.rows.resize(b.np);
    while (getline(in, line)) {
      auto f = split(line, '\t');
      check(f.size() == 11 && f[0] == "R" && f[2] == "0" &&
                f[3].starts_with("p"),
            "bad batch");
      ++key.np;
      key.rows.emplace_back();
      check(key.row(f[3]) == key.np - 1, "batch order");
      f[1] = "-1";
      key.recipe(f);
      auto &r = key.rows.back();
      check((r.kind == 3 || r.kind == 4) && r.div == 1 && !r.cells.empty() &&
                f[9] == "-",
            "batch family");
      for (auto [j, a] : r.cells)
        check(a > 0, "new row would not be safe to drop");
      rows.push_back(std::move(r));
    }
    check(!rows.empty() && in.eof(), "empty menu");
  }
  string id(int i) const { return "p" + to_string(start + i); }
};
} // namespace discover
