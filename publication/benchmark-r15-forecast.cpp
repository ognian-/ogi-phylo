#include "benchmark-r15-forecast-cover.hpp"
namespace discover {
using Mat = vector<Vec>;
inline double dot(const Vec &a, const Vec &b) {
  return inner_product(a.begin(), a.end(), b.begin(), 0.);
}
// Residualize the response to each price after removing a row's
// across-price average. Jacobi rotations on an at-most 17 x 17 Gram.
struct Spectrum {
  double energy{};
  int rank{};
  Vec lift;
  Spectrum(const Mat &value, Mat controls) : lift(value.size()) {
    size_t m = value.front().size();
    Mat q;
    for (auto &x : controls) {
      auto before = dot(x, x);
      for (int pass = 0; pass < 2; ++pass)
        for (auto &u : q) {
          auto z = dot(x, u);
          for (size_t i = 0; i < x.size(); ++i)
            x[i] -= z * u[i];
        }
      double len = sqrt(dot(x, x));
      if (len <= 1e-10 * max(1., sqrt(before)))
        continue;
      for (double &z : x)
        z /= len;
      q.push_back(x);
    }
    Mat h(m, Vec(value.size()));
    for (size_t i = 0; i < value.size(); ++i) {
      double mean = accumulate(value[i].begin(), value[i].end(), 0.) / m;
      for (size_t k = 0; k < m; ++k)
        h[k][i] = value[i][k] - mean;
    }
    for (auto &x : h)
      for (auto &u : q) {
        double z = dot(x, u);
        for (size_t i = 0; i < x.size(); ++i)
          x[i] -= z * u[i];
      }
    Mat g(m, Vec(m)), e = g;
    for (size_t i = 0; i < m; ++i) {
      for (size_t j = 0; j <= i; ++j)
        g[j][i] = g[i][j] = dot(h[i], h[j]);
      e[i][i] = 1.;
      energy += g[i][i];
    }
    if (energy < 1e-16)
      return;
    for (int t = 0; t < 80; ++t) {
      bool changed = false;
      for (size_t i = 0; i < m; ++i)
        for (size_t j = i + 1; j < m; ++j) {
          if (abs(g[i][j]) < 1e-12 * energy)
            continue;
          changed = true;
          auto angle = .5 * atan2(2 * g[i][j], g[j][j] - g[i][i]),
               c = cos(angle), s = sin(angle);
          auto rotate = [&](double &x, double &y) {
            double z = c * x - s * y;
            y = s * x + c * y;
            x = z;
          };
          for (size_t k = 0; k < m; ++k) {
            rotate(g[k][i], g[k][j]);
            rotate(e[k][i], e[k][j]);
          }
          for (size_t k = 0; k < m; ++k)
            rotate(g[i][k], g[j][k]);
        }
      if (!changed)
        break;
    }
    Vec vals;
    for (size_t k = 0; k < m; ++k)
      vals.push_back(g[k][k]);
    sort(vals.rbegin(), vals.rend());
    double threshold =
        max(energy * 1e-10, vals[min<size_t>(2, m - 1)] - energy * 1e-10);
    for (size_t k = 0; k < m; ++k)
      if (g[k][k] >= threshold) {
        ++rank;
        for (size_t i = 0; i < value.size(); ++i) {
          double z = 0;
          for (size_t j = 0; j < m; ++j)
            z += h[j][i] * e[j][k];
          lift[i] += z * z / g[k][k];
        }
      }
    check(rank > 0 &&
              abs(accumulate(lift.begin(), lift.end(), 0.) - rank) < 1e-5,
          "leverage");
    for (double &z : lift)
      z = z / (z + double(rank) / lift.size());
  }
};
void run(const Frame &f, I base, const Menu &menu) {
  Exchanges a(f.b, menu.rows);
  auto &covers = a.panel;
  int n = menu.rows.size(), m = covers.size();
  Mat v(n, Vec(m)), controls(5, Vec(n));
  vector<Cost> w(n, Cost(m));
  ofstream prices("prices.tsv"), out("panel.tsv"), matrix("violations.tsv");
  for (auto p : {&out, &prices, &matrix})
    p->exceptions(ios::failbit | ios::badbit);
  prices << "cover\tcoordinate\tvalue_ticks\n";
  for (int j = 0; j < m; ++j)
    for (int k = 0; k < f.b.columns; ++k)
      if (!j || covers[j][k] != covers[0][k])
        prices << j << '\t' << k << '\t' << covers[j][k] << '\n';
  Ids groups[2];
  set<Cost> profiles;
  for (int i = 0; i < n; ++i) {
    auto &r = menu.rows[i];
    for (int j = 0; j < m; ++j) {
      w[i][j] = deficit(r, covers[j]);
      v[i][j] = max(0., double(w[i][j]) / scale);
    }
    profiles.insert(w[i]);
    controls[0][i] = 1;
    controls[1][i] = double(w[i][0]) / scale;
    controls[2][i] = r.kind == 3;
    groups[r.kind == 3].push_back(i);
    for (auto [j, c] : r.cells) {
      controls[3][i] += c;
      controls[4][i] += log1p(a.col[j].size()) / r.cells.size();
    }
  }
  Spectrum sp(v, controls);
  out << "added\tincidence\tcovers\told_cap_"
         "n\tden\texchanges\tupdates\tprofiles\tenergy\trank\n"
      << n << '\t' << groups[1].size() << '\t' << m << '\t'
      << cap(f, base, covers[0]) << '\t' << scale << '\t' << a.moved << '\t'
      << a.work << '\t' << profiles.size() << '\t' << setprecision(12)
      << sp.energy << '\t' << sp.rank << '\n';
  matrix << "row\tkind\tlift";
  for (int j = 0; j < m; ++j)
    matrix << "\td" << j;
  matrix << '\n';
  for (int i = 0; i < n; ++i) {
    matrix << menu.id(i) << '\t' << menu.rows[i].kind << '\t'
           << setprecision(15) << sp.lift[i];
    for (auto z : w[i])
      matrix << '\t' << z;
    matrix << '\n';
  }
  for (string arm : {"direct", "displaced", "joint", "spectral"}) {
    ofstream output(arm + ".txt");
    output.exceptions(ios::failbit | ios::badbit);
    set<int> selected;
    for (int s = 0; s < 2; ++s) {
      auto g = groups[s];
      int quota = min<int>(g.size(), 64 - min<int>(32, groups[1 - s].size()));
      int keep = arm == "direct"
                     ? quota
                     : max((3 * quota + 3) / 4, 2 * quota - int(g.size()));
      stable_sort(g.begin(), g.end(),
                  [&](int i, int j) { return w[i][0] > w[j][0]; });
      Vec total(m);
      auto take = [&](int i) {
        selected.insert(i);
        for (int j = 0; j < m; ++j)
          total[j] += v[i][j];
      };
      for (int k = 0; k < keep; ++k)
        take(g[k]);
      for (int k = keep; k < quota; ++k) {
        int best = -1;
        double high = -1;
        for (size_t z = quota; z < g.size(); ++z) {
          auto i = g[z];
          if (selected.count(i))
            continue;
          if (arm == "displaced") {
            best = i;
            break;
          }
          double score = 0;
          for (int j = 0; j < m; ++j)
            score += v[i][j] / (1. + total[j]);
          if (arm == "spectral")
            score *= 1. + sp.lift[i];
          if (score > high || (score == high && i < best)) {
            best = i;
            high = score;
          }
        }
        check(best >= 0, "empty outside menu");
        take(best);
      }
    }
    check(int(selected.size()) == min(64, n), "quota mismatch");
    for (int i : selected)
      output << menu.id(i) << '\n';
  }
}
} // namespace discover
int main(int argc, char **argv) try {
  using namespace discover;
  check(argc == 3, "usage: nominate OLD.tsv BATCH.tsv");
  Reader r;
  r.append(argv[1], "old", "prefix");
  auto &f = r.frames.back();
  Menu menu(f.b, argv[2]);
  run(f, r.base, menu);
  return 0;
} catch (const std::exception &e) {
  std::cerr << "forecast: " << e.what() << '\n';
  return 1;
}
