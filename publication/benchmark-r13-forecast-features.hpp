#pragma once
#include "benchmark-r13-forecast-data.hpp"
#include <chrono>

namespace partner {
using Clock = chrono::steady_clock;
inline double elapsed(Clock::time_point t) {
  return chrono::duration<double>(Clock::now() - t).count();
}
inline double construction_s{}, decomposition_s{};
// Fields [0,20) are individual bank controls. Add partner mass [20,30),
// site-only prices [30,33), own occurrence prices [33,37), counterfactual
// responses [37,45), spectral summaries [45,53), previous fit [53,61),
// directed changes [61,65) and their spectra before/after a walk [65,73).
constexpr int local = 20, peer = 30, site = 33, own = 37, paired = 45,
              spectral = 53, lagged = 61, changes = 65, dim = 73;
using X = array<double, dim>;

struct Profile {
  Vec degree, plus, minus, load, cut, peak;
  explicit Profile(const Bank &b)
      : degree(b.columns), plus(b.columns), minus(b.columns), load(b.columns),
        cut(b.columns), peak(b.blocks.size()) {
    for (size_t i = 0; i < b.rows.size(); ++i) {
      auto &r = b.rows[i];
      for (auto [j, v] : r.cells) {
        ++degree[j];
        const double a = b.paid[i] * v / r.div;
        plus[j] += max(0., a);
        minus[j] += max(0., -a);
        if (r.kind != 2)
          load[j] += a;
        if (r.kind == 14)
          cut[j] += abs(a);
      }
    }
    for (int j = b.sites; j < b.columns; ++j) {
      int k = b.owner.at(j);
      peak[k] = max(peak[k], load[j]);
    }
  }
};

inline double dot(const Vec &a, const Vec &b) {
  return inner_product(a.begin(), a.end(), b.begin(), 0.);
}

// Columns are matched by original site. A private occurrence is comparable
// only inside an identical block at the same first-appearance rank. Matching
// is used as a predictor only. It never merges columns of a joint LP.
struct Alignment {
  vector<int> col;
  Vec saving;
  int blocks{};
  Alignment(const Bank &a, const Profile &p, const Bank &b, const Profile &q)
      : col(a.columns, -1), saving(a.blocks.size()) {
    map<vector<int>, int> index;
    for (size_t k = 0; k < b.blocks.size(); ++k)
      index.emplace(b.blocks[k].sites, k);
    iota(col.begin(), col.begin() + a.sites, 0);
    for (size_t k = 0; k < a.blocks.size(); ++k) {
      auto &x = a.blocks[k];
      auto it = index.find(x.sites);
      if (it == index.end())
        continue;
      auto &y = b.blocks[it->second];
      check(x.count == y.count, "inconsistent matched block rank count");
      ++blocks;
      double combined = 0;
      for (int j = 0; j < x.count; ++j) {
        col[x.first + j] = y.first + j;
        combined = max(combined, p.load[x.first + j] + q.load[y.first + j]);
      }
      saving[k] = max(0., p.peak[k] + q.peak[it->second] - combined);
    }
  }
};

using Matrix = vector<Vec>;
// Sparse row -> shared column -> row averaging. A cut has additional
// incidence on a token shared with each ingredient. No dense row kernel.
struct Walk {
  vector<vector<int>> edges;
  Vec counts;
  explicit Walk(const Bank &b)
      : edges(b.rows.size()), counts(b.columns + b.np) {
    for (size_t i = 0; i < edges.size(); ++i) {
      auto put = [&](int j) {
        edges[i].push_back(j);
        ++counts[j];
      };
      for (auto [j, z] : b.rows[i].cells)
        put(j);
      if (int(i) < b.np && b.fanout[i])
        put(b.columns + i);
      for (auto [j, z] : b.rows[i].deps)
        put(b.columns + j);
      check(!edges[i].empty(), "isolated row");
    }
  }
  Vec operator()(const Vec &z) const {
    Vec temp(counts.size()), out(z.size());
    for (size_t i = 0; i < z.size(); ++i)
      for (int j : edges[i])
        temp[j] += z[i];
    for (size_t i = 0; i < z.size(); ++i) {
      for (int j : edges[i])
        out[i] += temp[j] / counts[j];
      out[i] /= edges[i].size();
    }
    return out;
  }
};

// Residualize on pre-action support, price and response covariates.
// Diagonalize H^T H, keep ties intact and use sign-invariant features.
inline void modes(vector<X> &x, Matrix h, int slot) {
  const size_t n = x.size();
  const int m = h.size();
  Matrix q;
  vector<int> controls{-1, 0,  1,  2,  4,  5,  6,  7,  9,
                       16, 20, 21, 30, 33, 37, 41, 42, 43};
  if (slot >= changes)
    for (int j = spectral; j < changes; ++j)
      controls.push_back(j);
  for (int j : controls) {
    Vec z(n, 1.);
    if (j >= 0)
      for (size_t i = 0; i < n; ++i)
        z[i] = x[i][j];
    double before = dot(z, z);
    for (int pass = 0; pass < 2; ++pass)
      for (auto &u : q) {
        double f = dot(z, u);
        for (size_t i = 0; i < n; ++i)
          z[i] -= f * u[i];
      }
    double v = dot(z, z);
    if (v <= 1e-14 * max(1., before))
      continue;
    double f = 1 / sqrt(v);
    for (auto &a : z)
      a *= f;
    q.push_back(move(z));
  }
  for (auto &z : h)
    for (auto &u : q) {
      double f = dot(z, u);
      for (size_t i = 0; i < n; ++i)
        z[i] -= f * u[i];
    }
  Matrix g(m, Vec(m)), e(m, Vec(m));
  Vec values;
  double total = 0;
  for (int i = 0; i < m; ++i) {
    for (int j = 0; j <= i; ++j)
      g[j][i] = g[i][j] = dot(h[i], h[j]);
    e[i][i] = 1;
    total += g[i][i];
  }
  if (total < 1e-12)
    return;
  for (int sweep = 0; sweep < 80; ++sweep) {
    bool changed = false;
    for (int i = 0; i < m; ++i)
      for (int j = i + 1; j < m; ++j) {
        if (abs(g[i][j]) < 1e-12 * total)
          continue;
        changed = true;
        double a = .5 * atan2(2 * g[i][j], g[j][j] - g[i][i]);
        double c = cos(a), s = sin(a);
        auto rotate = [&](double &u, double &v) {
          double old = u;
          u = c * old - s * v;
          v = s * old + c * v;
        };
        for (int k = 0; k < m; ++k) {
          rotate(g[k][i], g[k][j]);
          rotate(e[k][i], e[k][j]);
        }
        for (int k = 0; k < m; ++k)
          rotate(g[i][k], g[j][k]);
      }
    if (!changed)
      break;
    check(sweep < 79, "Gram solver failed");
  }
  for (int k = 0; k < m; ++k)
    values.push_back(g[k][k]);
  sort(values.rbegin(), values.rend());
  const double threshold = max(total * 1e-10, values.at(1) - 1e-10 * total);
  double energy = 0, expected = 0;
  for (auto z : values)
    if (z >= threshold)
      expected += z;
  for (size_t i = 0; i < n; ++i) {
    double top = 0, two = 0, leverage = 0, sum = 0;
    for (auto &z : h)
      sum += z[i] * z[i];
    for (int j = 0; j < m; ++j)
      if (g[j][j] >= threshold) {
        double y = 0;
        for (int k = 0; k < m; ++k)
          y += h[k][i] * e[k][j];
        if (g[j][j] >= values[0] - 1e-10 * total)
          top += y * y;
        two += y * y;
        leverage += y * y / g[j][j];
      }
    x[i][slot] = sqrt(top);
    x[i][slot + 1] = sqrt(max(0., sum - two));
    x[i][slot + 2] = log1p(leverage * n);
    x[i][slot + 3] = two / (sum + 1e-9);
    energy += two;
  }
  check(abs(expected - energy) < 1e-6 * total, "lost Gram energy");
}

struct Features {
  vector<X> x;
  vector<string> family;
  Vec raw, degree;
  int matched{};
  // No post-action state is accepted as an argument. lag is a completed
  // earlier joint on a different partner, used only for the swap task.
  Features(const Bank &a, const Bank &b, bool priced,
           const Bank *lag = nullptr) {
    auto started = Clock::now();
    Profile p(a), q(b);
    Alignment map(a, p, b, q);
    matched = map.blocks;
    const auto n = a.rows.size();
    x.resize(n);
    raw.resize(n);
    degree.resize(n);
    auto initial = a.ingredients(a.initial);
    auto paid = a.ingredients(a.paid);
    auto last = lag ? lag->ingredients(lag->paid) : Vec{};
    Vec incoming(n), delta(n), hint(n);
    Matrix panel(8, Vec(n));
    Matrix change;
    if (lag)
      change.assign(8, Vec(n));
    for (size_t i = 0; i < n; ++i) {
      auto &r = a.rows[i];
      auto &z = x[i];
      family.push_back(r.family(a.sites));
      double w = r.cells.size(), rhs = double(r.rhs) / r.div;
      check(w > 0, "empty row");
      z[0] = log1p(w);
      z[2] = log1p(rhs);
      z[4] = r.kind == 14;
      z[5] = r.kind == 3;
      z[6] = r.kind == 2;
      z[7] = r.kind == 4;
      z[8] = r.kind == 0;
      z[9] = log1p(a.fanout[i]);
      z[10] = log1p(r.deps.size());
      z[11] = int(i) < a.np ? double(i) / a.np : double(i - a.np) / (n - a.np);
      z[12] = log1p(a.initial[i]);
      z[13] = log1p(initial[i]);
      z[14] = log1p(a.paid[i]);
      z[15] = log1p(paid[i]);
      double siteLoad = 0, ownLoad = 0, lagLoad = 0;
      array<double, 8> dots{};
      for (auto [j, c] : r.cells) {
        const double coeff = double(c) / r.div;
        bool s = j < a.sites;
        int k = map.col[j], g = a.owner[j];
        z[1] += s / w;
        z[3] += abs(coeff) / w;
        z[16] += log1p(p.degree[j]) / w;
        z[17] += log1p(p.plus[j] + p.minus[j]) / w;
        z[18] += p.cut[j] / w;
        if (!s)
          z[19] += max(0., p.peak[g] - p.load[j]) / w;
        if (k >= 0) {
          z[20] += 1 / w;
          z[21] += log1p(q.degree[k]) / w;
          z[22] += q.plus[k] / w;
          z[23] += q.minus[k] / w;
          z[24] += q.cut[k] / w;
          z[25] += abs(p.plus[j] - q.plus[k]) / w;
          z[26] += min(p.plus[j], q.plus[k]) / w;
          z[27] += min(p.plus[j], q.minus[k]) / w;
          if (!s)
            z[28] += map.saving[g] / w;
          z[29] += s ? q.plus[k] / w : 0.;
        }
        // A shared site changes price when the partner changes. Occurrence
        // substitutions are sensitivity probes on matched blocks only.
        if (priced) {
          double u = a.dual[j], v = k >= 0 ? b.dual[k] : u;
          ownLoad += coeff * u;
          if (s) {
            siteLoad += coeff * u;
            z[31] += u / w;
            z[32] += a.residual[j] / w;
          } else
            z[36] += a.residual[j] / w;
          if (lag)
            lagLoad += coeff * lag->dual[j];
          const double mix[] = {u,
                                s ? v : u,
                                s ? .5 * (u + v) : u,
                                s ? max(u, v) : u,
                                s ? min(u, v) : u,
                                s ? u : v,
                                v,
                                s ? v : max(u, v)};
          for (int l = 0; l < 8; ++l)
            dots[l] += coeff * mix[l];
        } else {
          // Archives retain payments but no covers. Profile the pressure
          // of actual old site and occurrence loads. Never use proxy prices.
          const double h = k < 0 ? 0 : q.plus[k], t = k < 0 ? 0 : q.minus[k],
                       m = k < 0 ? 0 : q.cut[k];
          double mix[] = {p.plus[j],
                          p.minus[j],
                          h,
                          t,
                          h - p.plus[j],
                          min(h, p.plus[j]),
                          min(t, p.plus[j]),
                          m - p.cut[j]};
          for (int l = 0; l < 8; ++l)
            dots[l] += coeff * mix[l];
        }
      }
      degree[i] = z[16];
      if (priced) {
        z[30] = asinh(rhs - siteLoad);
        z[33] = asinh(rhs - ownLoad);
        z[34] = abs(rhs - ownLoad) < 1e-7;
        z[35] = 1 / (1 + abs(rhs - ownLoad));
      }
      double avg = 0, peak = -1e30, sq = 0;
      for (int l = 0; l < 8; ++l) {
        double y = asinh(priced ? rhs - dots[l] : dots[l]);
        panel[l][i] = y;
        avg += y / 8;
        sq += y * y / 8;
        peak = max(peak, y);
      }
      z[37] = panel[1][i];
      z[38] = panel[6][i];
      z[39] = panel[4][i];
      z[40] = panel[3][i];
      z[41] = avg;
      z[42] = peak;
      z[43] = sqrt(max(0., sq - avg * avg));
      raw[i] = priced ? max(0., z[37]) : z[22];
      incoming[i] = panel[1][i];
      if (lag) {
        delta[i] = asinh(rhs - lagLoad) - z[33];
        hint[i] = lag->paid[i] - a.paid[i];
        z[53] = log1p(lag->paid[i]);
        z[54] = log1p(last[i]);
        z[55] = delta[i];
        z[56] = asinh(rhs - lagLoad);
        z[57] = abs(rhs - lagLoad) < 1e-7;
        z[58] = z[37] - z[56];
        // Directed movement is asymmetric. Separate increases from
        // decreases in three margins and in total old exposure.
        const double differences[] = {
            z[56] - z[33], z[37] - z[56], z[38] - z[56],
            asinh(lag->paid[i] + last[i]) - asinh(a.paid[i] + paid[i])};
        for (int j = 0; j < 4; ++j) {
          const double d = differences[j];
          change[2 * j][i] = max(0., d);
          change[2 * j + 1][i] = max(0., -d);
          z[61] += change[2 * j][i] / 4;
          z[62] += change[2 * j + 1][i] / 4;
          z[63] = max(z[63], abs(d));
          z[64] += d * d / 4;
        }
        z[64] = sqrt(z[64]);
      }
    }
    Walk graph(a);
    auto neighbors = graph(incoming);
    for (size_t i = 0; i < n; ++i)
      x[i][44] = neighbors[i];
    if (lag) {
      auto movement = graph(delta), turn = graph(hint);
      for (size_t i = 0; i < n; ++i) {
        x[i][59] = movement[i];
        x[i][60] = turn[i];
      }
    }
    auto spectral_start = Clock::now();
    modes(x, panel, 45);
    for (auto &z : panel)
      z = graph(z);
    modes(x, move(panel), 49);
    if (lag) {
      modes(x, change, changes);
      for (auto &z : change)
        z = graph(z);
      modes(x, move(change), changes + 4);
    }
    decomposition_s += elapsed(spectral_start);
    for (int j = 0; j < dim; ++j) {
      double mu = 0, sd = 0;
      for (auto &z : x)
        mu += z[j];
      mu /= n;
      for (auto &z : x)
        sd += (z[j] - mu) * (z[j] - mu);
      sd = sqrt(sd / n);
      check(isfinite(sd), "non-finite features");
      for (auto &z : x)
        z[j] = sd < 1e-9 ? 0 : clamp((z[j] - mu) / sd, -6., 6.);
    }
    construction_s += elapsed(started);
  }
};
} // namespace partner
