// Research diagnostics on banks reconstructed by benchmark-r12-forecast-export.
// Inputs are the local analysis files from the accompanying driver.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <numeric>
#include <set>
#include <stdexcept>
#include <string>
#include <sys/resource.h>
#include <vector>

namespace {
using namespace std;
using Clock = chrono::steady_clock;
using Support = vector<int>;
using Vec = vector<double>;
constexpr int direct = 16, history = 23, both = 31, ordered = 35, dim = 39,
              quota = 32;
using X = array<double, dim>;
using Mat = array<X, dim>;
double feature_s, spectral_s, solve_s;
void require(bool ok, const string &msg) {
  if (!ok)
    throw runtime_error(msg);
}
double elapsed(Clock::time_point t) {
  return chrono::duration<double>(Clock::now() - t).count();
}
double dot(const Vec &a, const Vec &b) {
  return inner_product(a.begin(), a.end(), b.begin(), 0.);
}

struct Row {
  int kind, keep;
  int64_t rhs, divisor;
  vector<pair<int, int64_t>> terms;
  double paid{};
  bool binding{};
  Support support() const {
    Support s;
    for (auto [j, v] : terms)
      if (v)
        s.push_back(j);
    return s;
  }
  bool within(int n) const { return !terms.empty() && terms.back().first < n; }
  double margin(const Vec &x) const {
    double y = double(rhs);
    for (auto [j, v] : terms)
      y -= x.at(j) * v;
    return y / divisor;
  }
  // Check integer coordinates independently, including every occurrence.
  bool excludes(const Vec &x) const {
    __int128_t y = rhs;
    for (auto [j, v] : terms)
      y -= __int128_t(v) * int64_t(x.at(j));
    return y > 0;
  }
  bool same(const Row &r) const {
    return kind == r.kind && rhs == r.rhs && divisor == r.divisor &&
           terms == r.terms;
  }
};

struct Bank {
  int sites{}, columns{}, np{}, pass{}, width{};
  vector<Row> rows;
  vector<Vec> spread, hints;
  explicit Bank(const string &key) {
    ifstream f("banks/" + key);
    f.exceptions(ios::failbit | ios::badbit);
    string tag;
    int n, paid, binding, nh, ni;
    f >> tag >> sites >> columns >> n >> np >> paid >> binding >> pass >> nh >>
        ni >> width;
    require(tag == "BANK" && n >= np && np > 0 && sites > 0 &&
                sites <= columns && nh <= 6 && ni <= 64 &&
                (!ni || width == sites || width == columns),
            "bad bank " + key);
    rows.resize(n);
    for (auto &r : rows) {
      int k;
      f >> r.kind >> r.keep >> r.rhs >> r.divisor >> k;
      require(r.divisor > 0 && k >= 0, "row dimensions");
      r.terms.resize(k);
      for (auto &[j, v] : r.terms) {
        f >> j >> v;
        require(j >= 0 && j < columns && v != 0, "term");
      }
      sort(r.terms.begin(), r.terms.end());
    }
    for (int i = 0; i < paid; ++i) {
      int j;
      double a, b;
      f >> j >> a >> b;
      require(a > 0 && b > 0, "payment");
      rows.at(j).paid += a / b;
    }
    for (int i = 0; i < binding; ++i) {
      int j;
      f >> j;
      rows.at(j).binding = true;
    }
    spread.assign(nh, Vec(sites));
    for (auto &a : spread)
      for (auto &v : a)
        f >> v;
    hints.assign(ni, Vec(width));
    for (auto &a : hints)
      for (auto &v : a) {
        f >> v;
        require(v >= 0 && v <= UINT32_MAX && floor(v) == v, "integer");
      }
    f >> tag;
    require(tag == "END", "truncated");
  }
  int later(int i, const Bank &child) const {
    return i < np ? i : i + child.np - np;
  }
  void compare(const Bank &child) const {
    require(child.np >= np &&
                child.rows.size() - child.np >= rows.size() - np &&
                child.sites == sites && child.columns == columns,
            "discontinuous bank");
    for (size_t i = 0; i < rows.size(); ++i)
      require(rows[i].same(child.rows[later(i, child)]),
              "changed prefix " + to_string(i));
  }
};

// Residualize the unlabelled response columns against early, direct
// covariates. Symmetric Jacobi on the small response Gram matrix avoids
// constructing an n x n row graph. The score uses squared projections,
// independent of mode sign. Keep an entire tied eigenvalue cluster.
void modes(vector<X> &x, vector<Vec> v, int output) {
  auto start = Clock::now();
  const int m = v.size(), n = x.size();
  vector<Vec> q;
  for (int j = -1; j < direct; ++j) {
    Vec z(n, 1.);
    if (j >= 0)
      for (int i = 0; i < n; ++i)
        z[i] = x[i][j];
    const double scale = dot(z, z);
    for (int t = 0; t < 2; ++t)
      for (auto &u : q) {
        const auto a = dot(z, u);
        for (int i = 0; i < n; ++i)
          z[i] -= a * u[i];
      }
    const double norm = sqrt(dot(z, z));
    if (norm * norm <= 1e-14 * max(1., scale))
      continue;
    for (auto &y : z)
      y /= norm;
    q.push_back(move(z));
  }
  for (auto &z : v)
    for (auto &u : q) {
      const auto a = dot(z, u);
      for (int i = 0; i < n; ++i)
        z[i] -= a * u[i];
    }
  vector<Vec> g(m, Vec(m)), e(m, Vec(m));
  double total = 0;
  for (int i = 0; i < m; ++i) {
    e[i][i] = 1;
    for (int j = 0; j <= i; ++j)
      g[i][j] = g[j][i] = dot(v[i], v[j]);
    total += g[i][i];
  }
  if (total < 1e-14) {
    spectral_s += elapsed(start);
    return;
  }
  for (int t = 0; t < 80; ++t) {
    bool changed = false;
    for (int a = 0; a < m; ++a)
      for (int b = a + 1; b < m; ++b) {
        const auto z = g[a][b];
        if (abs(z) < 1e-13 * total)
          continue;
        changed = true;
        const double angle = 0.5 * atan2(2 * z, g[b][b] - g[a][a]),
                     c = cos(angle), s = sin(angle);
        auto rotate = [&](double &u, double &w) {
          const auto y = u;
          u = c * y - s * w;
          w = s * y + c * w;
        };
        for (int k = 0; k < m; ++k) {
          rotate(g[k][a], g[k][b]);
          rotate(e[k][a], e[k][b]);
        }
        for (int k = 0; k < m; ++k)
          rotate(g[a][k], g[b][k]);
      }
    if (!changed)
      break;
    require(t < 79, "eigensolver");
  }
  vector<int> order(m);
  iota(order.begin(), order.end(), 0);
  sort(order.begin(), order.end(),
       [&](int a, int b) { return g[a][a] > g[b][b]; });
  const double high = g[order.front()][order.front()];
  const double second = g[order[min(m - 1, 1)]][order[min(m - 1, 1)]];
  double mass = 0;
  for (int i = 0; i < n; ++i) {
    double energy = 0, top = 0, two = 0, leverage = 0;
    for (int k = 0; k < m; ++k)
      energy += v[k][i] * v[k][i];
    for (int a : order) {
      if (g[a][a] < max(second - total * 1e-10, total * 1e-10))
        break;
      double y = 0;
      for (int k = 0; k < m; ++k)
        y += e[k][a] * v[k][i];
      if (g[a][a] >= high - total * 1e-10)
        top += y * y;
      two += y * y;
      leverage += y * y / g[a][a];
    }
    x[i][output] = sqrt(top);
    x[i][output + 1] = sqrt(max(0., energy - two));
    x[i][output + 2] = log1p(n * leverage);
    x[i][output + 3] = two / (energy + 1e-9);
    mass += two;
  }
  double expected = 0;
  for (int a : order)
    if (g[a][a] >= max(second - total * 1e-10, total * 1e-10))
      expected += g[a][a];
  require(abs(expected - mass) < 1e-7 * total, "lost energy");
  spectral_s += elapsed(start);
}

struct Table {
  vector<X> x;
  vector<int> ids;
  vector<double> degree, violation;
  void add(int i, const X &z) {
    ids.push_back(i);
    x.push_back(z);
  }
  void normalize(bool group) {
    require(!x.empty(), "empty predictor table");
    for (auto &z : x) {
      degree.push_back(group ? z[15] : z[2]);
      violation.push_back(z[11]);
    }
    for (int j = 0; j < dim; ++j) {
      double mean = 0, sd = 0;
      for (auto &z : x)
        mean += z[j];
      mean /= x.size();
      for (auto &z : x)
        sd += (z[j] - mean) * (z[j] - mean);
      sd = sqrt(sd / x.size());
      for (auto &z : x)
        z[j] = sd < 1e-8 ? 0 : clamp((z[j] - mean) / sd, -6., 6.);
    }
  }
};

// Secondary order-sensitive ablation. Each stream has its own append order.
// The two streams do not supply joint physical timestamps. For each old row,
// build a leave-self-out series of pressure in its shared column groups.
// This uses only current binding/payment, never a later payment as a feature.
void order_features(const Bank &b, const vector<int> &ids,
                    const vector<int> &degree, vector<X> &x) {
  constexpr int bins = 8;
  vector<array<double, bins>> counts(degree.size());
  auto age = [&](int i) {
    int j = ids[i];
    return j < b.np ? bins * j / b.np
                    : bins * (j - b.np) / int(b.rows.size() - b.np);
  };
  auto pressure = [&](int i) { return 1 + x[i][3] + x[i][10] + x[i][17]; };
  for (size_t i = 0; i < ids.size(); ++i)
    for (auto [j, v] : b.rows[ids[i]].terms)
      counts[j][age(i)] += pressure(i);
  vector<Vec> innovations(bins - 1, Vec(ids.size()));
  for (size_t i = 0; i < ids.size(); ++i) {
    auto &r = b.rows[ids[i]];
    array<double, bins> y{};
    for (auto [j, v] : r.terms)
      if (degree[j] > 1)
        for (int k = 0; k < bins; ++k)
          y[k] += (counts[j][k] - (k == age(i) ? pressure(i) : 0.)) /
                  ((degree[j] - 1.) * r.terms.size());
    x[i][both] = accumulate(y.begin(), y.end(), 0.);
    x[i][both + 1] = y.back();
    x[i][both + 2] = y.back() - y.front();
    for (int k = 1; k < bins; ++k) {
      innovations[k - 1][i] = y[k] - y[k - 1];
      x[i][both + 3] += abs(y[k] - y[k - 1]);
    }
  }
  modes(x, move(innovations), ordered);
}
struct Parent {
  Table dormant, groups;
  int width{}, sites{}, checked{}, partial{}, used{};
  vector<Vec> hints;
  set<Support> prior;
  explicit Parent(const Bank &b) : sites(b.sites) {
    const auto start = Clock::now();
    for (auto &p : b.hints) {
      if (b.width == b.columns) {
        for (auto &r : b.rows)
          require(!r.excludes(p), "stale whole-bank hint");
        ++checked;
      } else
        ++partial;
      hints.push_back(p);
    }
    width = checked ? b.columns : b.sites;
    vector<Vec> panel;
    if (!checked)
      panel = b.spread;
    panel.insert(panel.end(), hints.begin(), hints.end());
    require(!panel.empty(), "no observed history");
    // All supports and features are frozen before opening the child bank.
    vector<int> ids;
    vector<int> degree(width);
    for (size_t i = 0; i < b.rows.size(); ++i) {
      auto &r = b.rows[i];
      if (!r.within(width))
        continue;
      ids.push_back(i);
      prior.insert(r.support());
      for (auto [j, v] : r.terms)
        ++degree[j];
    }
    used = ids.size();
    require(used > 0, "empty panel");
    // The local perturbations never enter the list of checked assignments.
    vector<Vec> shocks(8, panel.back());
    for (int j = 0; j < width; ++j) {
      auto &z = shocks[(uint32_t(j) * 2654435761U) >> 29][j];
      z = max(0., z - 1.);
    }
    vector<X> x(used);
    vector<Vec> observations(panel.size(), Vec(used)),
        stress(shocks.size(), Vec(used));
    for (int i = 0; i < used; ++i) {
      auto &r = b.rows[ids[i]];
      int count = 0, tight = 0;
      double largest = 0, avg = 0, meanNear = 0, shock = 0, peak = 0,
             degreeMean = 0;
      for (auto [j, v] : r.terms)
        degreeMean += log1p(degree[j]);
      const auto n = panel.size();
      for (size_t k = 0; k < n; ++k) {
        double y = r.margin(panel[k]);
        auto h = log1p(max(0., y));
        observations[k][i] = h;
        largest = max(largest, h);
        avg += h / n;
        meanNear += 1 / (1 + abs(y)) / n;
        count += y > 1e-9;
        tight += abs(y) <= 1e-9;
      }
      double y = r.margin(panel.back());
      for (size_t k = 0; k < shocks.size(); ++k) {
        double h = log1p(max(0., r.margin(shocks[k])));
        stress[k][i] = h;
        shock += h / shocks.size();
        peak = max(peak, h);
      }
      x[i] = {log1p(r.terms.size()),
              log1p(double(r.rhs) / r.divisor),
              degreeMean / r.terms.size(),
              double(r.binding),
              double(r.keep),
              log1p(r.paid),
              double(r.kind == 100),
              double(r.kind == 3),
              double(r.kind == 4),
              double(r.terms.back().first >= b.sites),
              double(r.paid > 0),
              log1p(max(0., y)),
              log1p(max(0., -y)),
              1. / (1. + abs(y)),
              double(ids[i]) / b.rows.size(),
              1.,
              largest,
              avg,
              double(count) / n,
              double(tight) / n,
              meanNear,
              shock,
              peak};
    }
    modes(x, move(observations), history);
    modes(x, move(stress), history + 4);
    order_features(b, ids, degree, x);
    vector<X> groupsByCol(width);
    for (int i = 0; i < used; ++i) {
      auto &r = b.rows[ids[i]];
      if (!r.paid)
        dormant.add(ids[i], x[i]);
      for (auto [j, v] : r.terms)
        for (int k = 0; k < dim; ++k)
          groupsByCol[j][k] += x[i][k] / degree[j];
    }
    for (int j = 0; j < width; ++j)
      if (degree[j]) {
        groupsByCol[j][15] = log1p(degree[j]);
        groups.add(j, groupsByCol[j]);
      }
    dormant.normalize(false);
    groups.normalize(true);
    feature_s += elapsed(start);
  }
};

struct Trial {
  string name, dataset, key, task;
  shared_ptr<Parent> prior;
  vector<unsigned char> y;
  vector<Support> targets;
  const Table &data() const {
    return task == "pay" ? prior->dormant : prior->groups;
  }
  int positives() const { return accumulate(y.begin(), y.end(), 0); }
  bool external() const { return name.starts_with("future_"); }
};

void label(vector<Trial> &trials, const string &name, const string &dataset,
           const string &key, shared_ptr<Parent> p, const Bank &b,
           const Bank &later, ostream &report) {
  b.compare(later);
  Trial a{name, dataset, key, "pay", p, {}, {}};
  for (auto i : p->dormant.ids)
    a.y.push_back(later.rows[b.later(i, later)].paid > 0);
  report << name << '\t' << dataset << '\t' << b.pass << '\t' << later.pass
         << '\t' << b.rows.size() << '\t' << later.rows.size() << '\t'
         << p->checked << '\t' << p->partial << '\t' << b.spread.size() << '\t'
         << p->used << '\t' << a.y.size() << '\t' << a.positives() << '\t'
         << p->groups.x.size();
  trials.push_back(move(a));
  set<Support> fresh, positive, excluded;
  for (auto &r : later.rows)
    if (r.within(p->width)) {
      auto s = r.support();
      if (p->prior.contains(s))
        continue;
      fresh.insert(s);
      if (r.paid)
        positive.insert(s);
      for (auto &h : p->hints)
        if (r.excludes(h))
          excluded.insert(s);
    }
  auto add = [&](string task, const set<Support> &targets) {
    Trial t{name, dataset, key, task, p, {}, {}};
    vector<bool> touched(p->width);
    for (auto &s : targets) {
      for (int j : s)
        touched[j] = true;
      t.targets.push_back(s);
    }
    for (int j : p->groups.ids)
      t.y.push_back(touched[j]);
    report << '\t' << targets.size() << '\t' << t.positives();
    trials.push_back(move(t));
  };
  report << '\t' << fresh.size();
  add("new", positive);
  if (!p->hints.empty())
    add(p->checked ? "exclude" : "hint", excluded);
  else
    report << "\t-\t-";
  report << '\n';
}

// Balanced least squares yields ranking scores only. Each training dataset
// has one vote shared among its distinct parents and then sibling horizons.
// Ignore one-class training comparisons. No test label enters a fit.
struct Fit {
  Mat gram{};
  X rhs{};
  void add(const Trial &t) {
    auto &x = t.data().x;
    const int pos = t.positives(), neg = int(x.size()) - pos;
    require(pos && neg, "single class");
    for (size_t i = 0; i < x.size(); ++i) {
      auto &z = x[i];
      const double w = .5 / (t.y[i] ? pos : neg);
      for (int j = 0; j < dim; ++j) {
        const double a = z[j] * w;
        rhs[j] += (t.y[i] ? a : -a);
        for (int k = 0; k <= j; ++k)
          gram[j][k] += a * z[k];
      }
    }
  }
  void mix(const Fit &f, double w) {
    for (int j = 0; j < dim; ++j) {
      rhs[j] += f.rhs[j] * w;
      for (int k = 0; k <= j; ++k)
        gram[j][k] += f.gram[j][k] * w;
    }
  }
  X solve(int p) const {
    Mat a = gram;
    X y = rhs;
    for (int j = 0; j < p; ++j) {
      a[j][j] += .1;
      for (int k = 0; k <= j; ++k) {
        for (int l = 0; l < k; ++l)
          a[j][k] -= a[j][l] * a[k][l];
        if (k == j) {
          require(a[j][j] > 0, "ridge");
          a[j][j] = sqrt(a[j][j]);
        } else {
          a[j][k] /= a[k][k];
          y[j] -= a[j][k] * y[k];
        }
      }
      y[j] /= a[j][j];
    }
    for (int j = p - 1; j >= 0; --j) {
      for (int k = j + 1; k < p; ++k)
        y[j] -= a[k][j] * y[k];
      y[j] /= a[j][j];
    }
    return y;
  }
};

struct Result {
  double auc{}, ap{};
  int hits{}, reached{};
  set<int> found;
};
Result score(const Trial &t, const X &beta, int nvar, ostream &leaders,
             const string &model) {
  auto &v = t.data();
  const int n = t.y.size(), pos = t.positives(), neg = n - pos;
  vector<pair<double, int>> ranked;
  for (int i = 0; i < n; ++i) {
    auto s =
        inner_product(v.x[i].begin(), v.x[i].begin() + nvar, beta.begin(), 0.);
    require(isfinite(s), "nonfinite score");
    if (model == "degree")
      s = v.degree[i];
    if (model == "violation")
      s = v.violation[i];
    ranked.emplace_back(-s, i);
  }
  sort(ranked.begin(), ranked.end());
  Result r;
  int p = 0;
  for (int i = 0; i < n;) {
    int j = i, yes = 0;
    while (j < n && ranked[i].first == ranked[j].first)
      yes += t.y[ranked[j++].second];
    r.auc += yes * (neg - (i - p) - .5 * (j - i - yes));
    p += yes;
    r.ap += double(yes) * p / j;
    i = j;
  }
  if (pos && neg)
    r.auc /= double(pos) * neg;
  if (pos)
    r.ap /= pos;
  set<int> chosen;
  for (int j = 0; j < min(n, quota); ++j) {
    auto [s, i] = ranked[j];
    int id = v.ids[i];
    chosen.insert(id);
    r.hits += t.y[i];
    if (t.task == "pay" && t.y[i])
      r.found.insert(id);
    leaders << t.name << '\t' << t.dataset << '\t' << t.task << '\t' << model
            << '\t' << j + 1 << '\t' << id << '\t' << -s << '\t' << int(t.y[i])
            << '\n';
  }
  if (t.task != "pay")
    for (size_t k = 0; k < t.targets.size(); ++k)
      for (int j : t.targets[k]) {
        if (chosen.contains(j)) {
          r.found.insert(k);
          break;
        }
      }
  r.reached = r.found.size();
  return r;
}
// Exact expected number of targets reached by uniform sampling without
// replacement. Widely supported future proposals can be easy to touch.
double chance(const Trial &t, int lo, int hi) {
  const int n = hi - lo, k = min(n, quota);
  if (t.task == "pay")
    return double(k) * t.positives() / n;
  vector<bool> seen(t.prior->width);
  for (int i = lo; i < hi; ++i)
    seen[t.data().ids[i]] = true;
  double expected = 0;
  for (auto &s : t.targets) {
    int count = 0;
    for (int j : s)
      count += seen[j];
    double miss = 1;
    for (int i = 0; i < k && miss > 0; ++i)
      miss *= 1 - double(count) / (n - i);
    expected += 1 - miss;
  }
  return expected;
}
int unique_hits(const Result &a, const Result &b) {
  int n = 0;
  for (int x : a.found)
    n += !b.found.contains(x);
  return n;
}
// Secondary diagnostic, keeping the same held-out model coefficients.
// Site ordinals precede occurrences, so an all-tied shortlist can be a
// strong coordinate-type selector. Hold the candidate type fixed here.
void strata(const Trial &t, const map<string, X> &beta, ostream &out) {
  auto &v = t.data();
  int boundary =
      lower_bound(v.ids.begin(), v.ids.end(), t.prior->sites) - v.ids.begin();
  int n = v.ids.size();
  for (string pool : {"all", "sites", "occurrences"}) {
    int lo = pool == "occurrences" ? boundary : 0;
    int hi = pool == "sites" ? boundary : n;
    if (hi - lo < quota)
      continue;
    auto expected = chance(t, lo, hi);
    Result prefix;
    for (auto [model, d] :
         array<pair<string, int>, 6>{{{"ordinal", 0},
                                      {"degree", 0},
                                      {"direct", direct},
                                      {"panel", history},
                                      {"spectrum", history + 4},
                                      {"both", both}}}) {
      vector<pair<double, int>> scores;
      for (int i = lo; i < hi; ++i) {
        double z = 0;
        if (d)
          z = inner_product(v.x[i].begin(), v.x[i].begin() + d,
                            beta.at(model).begin(), 0.);
        if (model == "degree")
          z = v.degree[i];
        scores.emplace_back(-z, i);
      }
      sort(scores.begin(), scores.end());
      for (int retain : {0, quota / 2}) {
        if (model == "ordinal" && retain)
          continue;
        vector<bool> seen(t.prior->width);
        Result r;
        for (int i = lo; i < lo + retain; ++i) {
          seen[v.ids[i]] = true;
          r.hits += t.y[i];
        }
        int selected = retain;
        for (auto [z, i] : scores) {
          if (seen[v.ids[i]])
            continue;
          seen[v.ids[i]] = true;
          r.hits += t.y[i];
          if (++selected == quota)
            break;
        }
        for (size_t j = 0; j < t.targets.size(); ++j)
          for (int col : t.targets[j])
            if (seen[col]) {
              r.found.insert(j);
              break;
            }
        if (model == "ordinal")
          prefix = r;
        out << t.name << '\t' << t.dataset << '\t' << t.task << '\t' << pool
            << '\t' << hi - lo << '\t' << model << '\t' << retain << '\t'
            << r.hits << '\t' << r.found.size() << '\t' << t.targets.size()
            << '\t' << unique_hits(r, prefix) << '\t' << unique_hits(prefix, r)
            << '\t' << expected << '\n';
      }
    }
  }
}
struct Summary {
  int n{};
  double auc{}, ap{}, hits{}, reach{}, gain{}, loss{};
  void add(const Result &a, int total, int gained, int lost) {
    ++n;
    auc += a.auc;
    ap += a.ap;
    hits += a.hits;
    reach += double(a.reached) / total;
    gain += gained;
    loss += lost;
  }
  void pool(const Summary &b) {
    ++n;
    auc += b.auc / b.n;
    ap += b.ap / b.n;
    hits += b.hits / b.n;
    reach += b.reach / b.n;
    gain += b.gain / b.n;
    loss += b.loss / b.n;
  }
  void emit(ostream &out, const string &task, const string &model,
            const string &level, const string &id) const {
    out << task << '\t' << model << '\t' << level << '\t' << id << '\t' << n
        << '\t' << auc / n << '\t' << ap / n << '\t' << hits / n << '\t'
        << reach / n << '\t' << gain / n << '\t' << loss / n << '\n';
  }
};
const pair<const char *, int> models[] = {
    {"degree", 0},      {"violation", 0},          {"direct", direct},
    {"panel", history}, {"spectrum", history + 4}, {"both", both},
    {"order", ordered}, {"innovations", dim}};
void analyze(const vector<Trial> &trials) {
  auto start = Clock::now();
  ofstream out("predictions.tsv"), weights("weights.tsv"),
      leaders("leaders.tsv"), summary("summary.tsv"), pools("pools.tsv");
  for (auto f : {&out, &weights, &leaders, &summary, &pools})
    f->exceptions(ios::failbit | ios::badbit);
  pools << "name\tcase\ttask\tpool\teligible\tmodel\tretain\thits32\tcovered\tt"
           "argets\tadded_vs_ordinal\tlost_vs_ordinal\tuniform_expected\n";
  weights << "task\tmodel\theld\ttrain_sets\tcoefficients\n";
  leaders << "name\tcase\ttask\tmodel\trank\tordinal\tscore\tobserved\n";
  out << "name\tcase\ttask\tmodel\ttrain_"
         "sets\tn\tpos\tauc\tap\thits32\tcovered\ttargets\tadded_vs_"
         "panel\tlost_vs_panel\tadded_vs_direct\tlost_vs_direct\tuniform_"
         "expected\n";
  summary << "task\tmodel\tlevel\tid\tunits\tauc\tap\thits32\treach32\tadded_"
             "vs_panel\tlost_vs_panel\n";
  for (string task : {"pay", "new", "hint", "exclude"}) {
    map<string, map<string, vector<Fit>>> fits;
    set<string> folds;
    for (auto &t : trials)
      if (t.task == task) {
        folds.insert(t.dataset);
        const int pos = t.positives();
        if (!t.external() && pos > 0 && pos < int(t.y.size()))
          fits[t.dataset][t.key].emplace_back().add(t);
      }
    map<string, Summary> pooled;
    for (auto &held : folds) {
      int train = int(fits.size()) - int(fits.contains(held));
      Fit training;
      for (auto &[id, parents] : fits)
        if (id != held)
          for (auto &[key, arms] : parents)
            for (auto &arm : arms)
              training.mix(arm, 1. / train / parents.size() / arms.size());
      map<string, X> beta;
      if (train)
        for (auto [model, d] : models) {
          auto z = training.solve(d);
          beta[model] = z;
          weights << task << '\t' << model << '\t' << held << '\t' << train
                  << '\t';
          for (int i = 0; i < d; ++i)
            weights << (i ? "," : "") << z[i];
          weights << '\n';
        }
      map<string, map<string, Summary>> per;
      for (auto &t : trials)
        if (t.task == task && t.dataset == held) {
          int pos = t.positives(),
              total = t.task == "pay" ? pos : int(t.targets.size());
          double expected = chance(t, 0, t.y.size());
          if (train && task != "pay")
            strata(t, beta, pools);
          map<string, Result> results;
          if (train)
            for (auto [model, d] : models)
              results[model] = score(t, beta.at(model), d, leaders, model);
          for (auto [model, d] : models) {
            out << t.name << '\t' << held << '\t' << task << '\t' << model
                << '\t' << train << '\t' << t.y.size() << '\t' << pos;
            if (!train) {
              out << "\t-\t-\t-\t-\t" << total << "\t-\t-\t-\t-\t" << expected
                  << '\n';
              continue;
            }
            auto &r = results.at(model);
            const bool valid = pos > 0 && pos < int(t.y.size());
            auto &ref = results.at("panel");
            const int gain = unique_hits(r, ref), loss = unique_hits(ref, r);
            if (valid) {
              if (!t.external())
                per[model][t.key].add(r, total, gain, loss);
              out << '\t' << r.auc << '\t' << r.ap;
            } else
              out << "\t-\t-";
            out << '\t' << r.hits << '\t' << r.reached << '\t' << total << '\t'
                << gain << '\t' << loss << '\t'
                << unique_hits(r, results.at("direct")) << '\t'
                << unique_hits(results.at("direct"), r) << '\t' << expected
                << '\n';
          }
        }
      for (auto &[model, parents] : per) {
        Summary s;
        for (auto &[key, arms] : parents)
          s.pool(arms);
        s.emit(summary, task, model, "case", held);
        pooled[model].pool(s);
      }
    }
    for (auto &[model, s] : pooled)
      s.emit(summary, task, model, "macro", "all");
  }
  solve_s = elapsed(start);
}
} // namespace
int main() try {
  auto begin = Clock::now();
  ifstream f("panel.tsv");
  ofstream coverage("coverage.tsv");
  coverage.exceptions(ios::failbit | ios::badbit);
  coverage << "name\tcase\tpass\tlater_pass\trows\tlater_"
              "rows\tchecked\thints\tspread\teligible\tdormant\tpaid\tgroups\tf"
              "resh\tnew_pay\tpay_groups\tnew_violation\tviolating_groups\n";
  string key, priorKey, c, child, name, heading;
  uint64_t work, verify;
  getline(f, heading);
  vector<Trial> trials;
  shared_ptr<Parent> p;
  unique_ptr<Bank> b;
  while (f >> name >> c >> key >> child >> work >> verify) {
    cerr << "analyzing " << name << '\n';
    if (key != priorKey) {
      b = make_unique<Bank>(key);
      p = make_shared<Parent>(*b);
      priorKey = key;
    }
    label(trials, name, c, key, p, *b, Bank(child), coverage);
    coverage.flush();
  }
  require(f.eof() && !trials.empty(), "panel");
  analyze(trials);
  rusage u{};
  require(!getrusage(RUSAGE_SELF, &u), "cost");
  cout << "feature_seconds\tspectral_seconds\theldout_seconds\twall_"
          "seconds\trss_kib\tuser_seconds\tsystem_seconds\n";
  cout << feature_s << '\t' << spectral_s << '\t' << solve_s << '\t'
       << elapsed(begin) << '\t' << u.ru_maxrss << '\t'
       << u.ru_utime.tv_sec + 1e-6 * u.ru_utime.tv_usec << '\t'
       << u.ru_stime.tv_sec + 1e-6 * u.ru_stime.tv_usec << '\n';
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
