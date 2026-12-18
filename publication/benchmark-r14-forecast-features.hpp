#pragma once
#include "benchmark-r13-forecast-features.hpp"
#include "benchmark-r14-forecast-reader.hpp"

namespace growth {
constexpr int basic = 15, trajectory = 30, spatial = 34, fields = 38;
using Vector = array<double, fields>;
using Rank = array<double, 3>;
inline double bin(double x) { return round(1e7 * x) / 1e7; }
struct Sample {
  Vector x{};
  double width{}, margin{}, prior{}, earlier{}, motion{}, degree{}, amplitude{},
      leverage{}, diffused{};
  bool incidence{}, occurrence{}, untouched{}, seen_birth{};
  // Zero means no earlier direct or indirect payment. A primitive only
  // used in a paid cut is not a clean first payment or a direct return.
  int status{}, block{};
};
struct Viewpoint {
  vector<Sample> rows, cols;
  size_t sites{};
};
inline void standardize(vector<Sample> &a) {
  for (int j = 0; j < fields; ++j) {
    double m = 0, v = 0;
    for (auto &q : a)
      m += q.x[j];
    m /= a.size();
    for (auto &q : a)
      v += (q.x[j] - m) * (q.x[j] - m);
    double sd = sqrt(v / a.size());
    check(isfinite(sd), "nonfinite input");
    for (auto &q : a)
      q.x[j] = sd < 1.e-10 ? 0 : clamp((q.x[j] - m) / sd, -6., 6.);
  }
}

// A row is incident on each constrained column once, even when several
// recipes give the same normalized inequality. Cut keys additionally touch
// tokens shared with their known input rows.
struct Connections {
  vector<Ids> edges;
  Vec degree;
  Connections(const Bank &b, const Ids &key, int n)
      : edges(n), degree(b.columns + n) {
    for (size_t i = 0; i < key.size(); ++i) {
      auto &e = edges[key[i]];
      if (e.empty())
        e = support(b.rows[i]);
      for (auto [k, v] : b.rows[i].deps) {
        int token = b.columns + key[k];
        e.push_back(token);
        edges[key[k]].push_back(token);
      }
    }
    for (auto &e : edges) {
      sort(e.begin(), e.end());
      e.erase(unique(e.begin(), e.end()), e.end());
      for (int j : e)
        ++degree[j];
    }
  }
  Vec walk(const Vec &z) const {
    Vec column(degree.size()), result(z.size());
    for (size_t i = 0; i < edges.size(); ++i)
      for (int j : edges[i])
        column[j] += z[i];
    for (size_t i = 0; i < edges.size(); ++i) {
      for (int j : edges[i])
        result[i] += column[j] / degree[j];
      result[i] /= edges[i].size();
    }
    return result;
  }
};

// Observe only prices through now. A new inequality can be projected
// retrospectively onto older covers in this same column system. Its age
// records how long it has actually been in the catalogue.
inline Viewpoint features(const vector<const Bank *> &past, const Index &index,
                          const Ids &key, const Slate &now, const Vec &prior,
                          int step) {
  auto &b = *past.back();
  const int n = index.size();
  Viewpoint v;
  v.rows.resize(n);
  v.cols.resize(b.columns);
  v.sites = b.sites;
  Connections graph(b, key, n);
  Ids rep(n, -1), mult(n), fanout(n);
  for (size_t i = 0; i < key.size(); ++i) {
    if (rep[key[i]] == -1)
      rep[key[i]] = i;
    ++mult[key[i]];
    fanout[key[i]] += b.fanout[i];
  }
  auto at = [&](int t) -> const Bank & {
    return *past[past.size() - 1 - min(t, int(past.size()) - 1)];
  };
  Matrix h(8, Vec(n));
  Vec movement(n);
  for (int i = 0; i < n; ++i) {
    auto &r = b.rows[rep[i]];
    auto &q = v.rows[i];
    auto &x = q.x;
    auto &m = index.history[i];
    q.status = now.direct[i] > 0 ? 3 : m.paid ? 1 : m.used ? 2 : 0;
    q.untouched = !index.active.contains(index.columns[i]);
    q.seen_birth = m.born > 0;
    q.prior = i < int(prior.size()) ? prior[i] : 0;
    q.incidence = r.kind == 3;
    q.occurrence = r.auxiliary(b.sites);
    x[2] = log1p(double(r.rhs) / r.div);
    x[3] = log1p(r.cells.size());
    x[4] = r.kind == 14;
    x[5] = q.incidence;
    x[6] = r.kind == 2;
    x[7] = r.kind == 4;
    x[8] = log1p(fanout[i]);
    x[10] = log1p(mult[i]);
    x[14] = log1p(q.prior);
    x[15] = log1p(m.peak);
    x[16] = double(m.num_paid) / (step + 1);
    x[17] = log1p(step - m.born);
    x[18] = m.last < 0 ? 0 : 1. / (1 + step - m.last);
    x[19] = log1p(m.peak_use);
    double margins[4];
    fill_n(margins, 4, double(r.rhs) / r.div);
    for (auto [j, c] : r.cells) {
      double a = double(c) / r.div;
      q.width += abs(a);
      x[1] += double(j < b.sites) / r.cells.size();
      x[9] += log1p(graph.degree[j]) / r.cells.size();
      x[13] += asinh(b.residual[j]) / r.cells.size();
      for (int k = 0; k < 4; ++k)
        margins[k] -= a * at(k).dual[j];
      for (int k = 0; k < 2; ++k) {
        double d = a * (at(k).dual[j] - at(k + 1).dual[j]);
        h[4 + 2 * k][i] += max(0., d);
        h[5 + 2 * k][i] += max(0., -d);
      }
    }
    q.degree = x[9];
    q.margin = margins[0];
    q.earlier = margins[1];
    q.motion = min(h[4][i], h[5][i]) / q.width;
    for (int k = 0; k < 4; ++k)
      h[k][i] = margins[k];
    for (auto &col : h)
      col[i] = asinh(col[i]);
    x[0] = log1p(q.width);
    x[11] = h[0][i];
    x[12] = bin(q.margin) == 0;
    x[20] = asinh(q.margin - q.earlier);
    x[21] = asinh(q.motion);
    x[22] = h[1][i];
    x[24] = h[0][i];
    x[25] = asinh(2 * q.margin - q.earlier);
    for (int k = 0; k < 4; ++k) {
      x[23] += h[k][i] / 4;
      x[24] = max(x[24], h[k][i]);
      x[26] += h[k][i] * h[k][i] / 4;
      x[27] += bin(margins[k]) == 0;
    }
    x[26] = sqrt(max(0., x[26] - x[23] * x[23]));
    movement[i] = x[20];
  }
  auto w = graph.walk(movement), p = graph.walk(h[0]);
  // Use the previous study's small Gram eigensolver. Supply the precise
  // structural, price and trend nuisance columns before decomposition.
  constexpr int slots[] = {0,  1,  2,  4,  5,  6,  7,  9, 16,
                           20, 21, 30, 33, 37, 41, 42, 43};
  constexpr int controls[] = {0,  1,  2,  4,  5,  6,  7,  9, 17,
                              20, 21, 12, 11, 22, 23, 24, 26};
  vector<X> z(n);
  for (int i = 0; i < n; ++i) {
    auto &x = v.rows[i].x;
    x[28] = w[i];
    x[29] = p[i];
    for (size_t j = 0; j < size(slots); ++j)
      z[i][slots[j]] = x[controls[j]];
  }
  auto started = Clock::now();
  modes(z, h, 45);
  for (auto &u : h)
    u = graph.walk(u);
  modes(z, move(h), 49);
  decomposition_s += elapsed(started);
  for (int i = 0; i < n; ++i) {
    auto &s = v.rows[i];
    s.amplitude = z[i][45];
    s.leverage = z[i][47];
    s.diffused = z[i][49];
    copy_n(z[i].begin() + 45, 8, s.x.begin() + trajectory);
    for (auto [j, c] : b.rows[rep[i]].cells) {
      auto &q = v.cols[j];
      for (int k = 0; k < fields; ++k)
        q.x[k] += s.x[k] / graph.degree[j];
      q.prior += s.prior * abs(double(c) / b.rows[rep[i]].div);
    }
  }
  for (int j = 0; j < b.columns; ++j) {
    auto &q = v.cols[j];
    q.occurrence = j >= b.sites;
    q.width = q.degree = graph.degree[j];
    q.block = b.owner[j] >= 0 ? b.owner[j] : int(b.blocks.size()) + j;
    q.margin = b.dual[j];
    q.earlier = at(1).dual[j];
    q.motion = abs(q.margin - q.earlier);
    q.amplitude = q.x[30];
    q.leverage = q.x[32];
    q.diffused = q.x[34];
    q.x[1] = q.occurrence;
    q.x[3] = log1p(q.degree);
    q.x[8] = asinh(q.margin);
    q.x[10] = asinh(b.residual[j]);
    q.x[14] = log1p(q.prior);
    q.x[18] = asinh(q.motion);
  }
  standardize(v.rows);
  standardize(v.cols);
  return v;
}

inline Rank fixed(const Sample &q, const string &name) {
  if (name == "uniform")
    return {};
  if (name == "degree")
    return {bin(q.degree)};
  if (name == "margin")
    return {bin(q.margin)};
  if (name == "prior")
    return {bin(q.prior)};
  if (name == "direct")
    return {bin(q.prior), bin(q.margin), bin(q.width)};
  if (name == "motion")
    return {bin(q.motion)};
  if (name == "closing")
    return {bin(q.margin - q.earlier)};
  if (name == "energy")
    return {bin(q.amplitude)};
  if (name == "leverage")
    return {bin(q.leverage)};
  if (name == "diffusion")
    return {bin(q.diffused)};
  throw runtime_error("unknown fixed ranking");
}
} // namespace growth
