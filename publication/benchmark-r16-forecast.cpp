// The planner accepts a complete prefix, incoming descriptions and,
// optionally, old price probes. It never opens a target history.
#define main r15_nominate
#include "benchmark-r15-forecast.cpp"
#undef main
namespace discover {
using Panel = vector<Cost>;
using SlateIds = set<int>;
struct Policy {
  const Menu &m;
  const Panel &x;
  int n;
  Mat v, h;
  Ids groups[2];
  Vec lift, near_lift;
  double energy{}, near_energy{};
  int rank{}, near_rank{};
  Policy(const Menu &batch, const Panel &prices, const Exchanges &a)
      : m(batch), x(prices), n(m.rows.size()), v(n, Vec(x.size())), h(v) {
    Mat controls(5, Vec(n));
    for (int i = 0; i < n; ++i) {
      auto &r = m.rows[i];
      for (size_t j = 0; j < x.size(); ++j) {
        auto d = double(deficit(r, x[j])) / scale;
        v[i][j] = max(0., d);
        // Keep a quarter-unit strip on both sides of the boundary.
        h[i][j] = clamp(d, -.25, .25);
      }
      controls[0][i] = 1;
      controls[1][i] = double(deficit(r, x.front())) / scale;
      controls[2][i] = r.kind == 3;
      for (auto [j, c] : r.cells) {
        controls[3][i] += c;
        controls[4][i] += log1p(a.col[j].size()) / r.cells.size();
      }
      groups[r.kind == 3].push_back(i);
    }
    for (auto &g : groups)
      stable_sort(g.begin(), g.end(), [&](int i, int j) {
        return controls[1][i] > controls[1][j];
      });
    Spectrum s(v, controls), near(h, controls);
    lift = s.lift;
    near_lift = near.lift;
    energy = s.energy;
    near_energy = near.energy;
    rank = s.rank;
    near_rank = near.rank;
  }
  SlateIds choose(string arm) const {
    SlateIds selected;
    for (int family = 1; family >= 0; --family) {
      auto &g = groups[family];
      int quota = min<int>(64 - selected.size(), g.size());
      int keep = arm == "direct"
                     ? quota
                     : max((quota + 1) / 2, 2 * quota - int(g.size()));
      Vec total(x.size());
      auto take = [&](int i) {
        selected.insert(i);
        for (size_t k = 0; k < total.size(); ++k)
          total[k] += v[i][k];
      };
      for (int i = 0; i < keep; ++i)
        take(g[i]);
      for (int i = keep; i < quota; ++i) {
        double high = -1;
        int best = -1;
        for (int p = quota; p < int(g.size()); ++p) {
          int j = g[p];
          if (selected.count(j))
            continue;
          if (arm == "next") {
            best = j;
            break;
          }
          double score = 0;
          for (size_t k = 0; k < x.size(); ++k)
            score += v[j][k] / (1. + total[k]);
          if (arm == "spectral")
            score *= 1. + lift[j];
          if (arm == "near")
            score *= 1. + near_lift[j];
          if (score > high) {
            high = score;
            best = j;
          }
        }
        check(best >= 0, "quota");
        take(best);
      }
    }
    check(selected.size() == min<size_t>(64, n), "selection size");
    return selected;
  }
};
// Move resources against a proposed list. For each donor a most
// restrictive old row bounds possible destinations. Failed moves do
// not change the balance. A failed search is never an infeasibility test.
struct Probe {
  Exchanges &a;
  const Bank &b;
  const Menu &m;
  T price;
  Ids incoming;
  Probe(Exchanges &ex, const Menu &menu)
      : a(ex), b(a.b), m(menu), price(verify(b, a.panel[0])) {
    for (int j = 0; j < b.columns; ++j)
      if (a.panel[0][j])
        incoming.push_back(j);
  }
  Cost attack(const SlateIds &s, I seed) {
    auto x = a.panel.front();
    for (size_t i = 0; i < b.rows.size(); ++i)
      a.slack[i] = -deficit(b.rows[i], x);
    Random rng{seed};
    auto order = incoming;
    Vec value(x.size());
    Cost demand(x.size());
    for (int pass = 0; pass < 2; ++pass) {
      fill(value.begin(), value.end(), 0.);
      fill(demand.begin(), demand.end(), 0);
      for (int i : s) {
        auto &r = m.rows[i];
        auto d = deficit(r, x);
        if (d > 0)
          for (auto [k, c] : r.cells) {
            value[k] += double(d) * c;
            demand[k] = max(demand[k], narrow((Wide(d) + c - 1) / c));
          }
      }
      rng.shuffle(order);
      for (int j : order) {
        if (!x[j])
          continue;
        int tight = -1;
        T limit = x[j];
        for (auto [i, c] : a.col[j])
          if (c > 0) {
            T q = a.slack[i] / c;
            if (q < limit ||
                (q == limit && tight >= 0 &&
                 b.rows[i].cells.size() < b.rows[tight].cells.size())) {
              limit = q;
              tight = i;
            }
          }
        Ids targets;
        bool site = j < b.sites;
        if (tight >= 0) {
          for (auto [k, c] : b.rows[tight].cells)
            if (c > 0 && (k < b.sites) == site && value[k] > value[j] &&
                demand[k])
              targets.push_back(k);
        } else if (site && b.owner[j] >= 0) {
          for (int k : b.blocks[b.owner[j]].sites)
            if (value[k] > value[j] && demand[k])
              targets.push_back(k);
        }
        rng.shuffle(targets);
        stable_sort(targets.begin(), targets.end(),
                    [&](int k, int t) { return value[k] > value[t]; });
        if (targets.size() > 8)
          targets.resize(8);
        for (int k : targets) {
          auto saved = x[j], before = x[k];
          x[j] = min(saved, demand[k]);
          auto excess = saved - x[j];
          bool done = a.move(x, j, k);
          if (!done && !site && b.owner[j] != b.owner[k]) {
            auto &u = b.blocks[b.owner[j]].sites;
            auto &w = b.blocks[b.owner[k]].sites;
            size_t start = rng.pick(u.size());
            for (size_t t = 0; t < min<size_t>(5, u.size()) && !done; ++t) {
              int v = u[(start + t) % u.size()];
              if (x[v])
                done = a.move(x, j, k, v, w[rng.pick(w.size())]);
            }
          }
          x[j] += excess;
          demand[k] -= x[k] - before;
          if (done)
            break;
        }
      }
    }
    check(verify(b, x) == price, "changed attack budget");
    return x;
  }
};
// Sum of the selected positive parts, then total count, both exact.
pair<Wide, int> loss(const Menu &m, const SlateIds &s, const Cost &x) {
  Wide sum{};
  int hits{};
  for (int i : s) {
    T d = deficit(m.rows[i], x);
    if (d > 0) {
      sum += d;
      ++hits;
    }
  }
  return {sum, hits};
}
void add(Panel &p, const Cost &x) {
  if (find(p.begin(), p.end(), x) == p.end())
    p.push_back(x);
}
void plan(int argc, char **argv) {
  check(argc >= 3,
        "usage: nominate OLD.tsv BATCH.tsv [known-price-history...]");
  Reader r;
  r.append(argv[1], "old", "prefix");
  auto &f = r.frames.back();
  auto &b = f.b;
  Menu m(b, argv[2]);
  Exchanges a(b, m.rows);
  Probe p(a, m);
  const vector<string> arms = {"direct", "next", "joint", "spectral", "near"};
  Panel panel = a.panel;
  ofstream out("panels.tsv"), attempt("attempt.tsv"), prices("prices.tsv");
  for (auto q : {&out, &attempt, &prices}) {
    q->exceptions(ios::badbit | ios::failbit);
    *q << setprecision(15);
  }
  out << "panel\told_cap_ticks\tcommon_"
         "ticks\trows\tincidence\tprices\tupdates\tmoved\tenergy\trank\tnear_"
         "energy\tnear_rank\n";
  attempt << "origin\tpass\tbudget_ticks\tviolations\tpositive_ticks\tkept\n";
  prices << "cover\tcoordinate\tvalue_ticks\n";
  // A fixed 1e-7 pad admits sibling refits with small decimal repairs.
  // Choose an unused site so signed menu deficits stay exactly unchanged.
  Ids used(b.sites);
  for (auto &q : m.rows)
    for (auto [j, c] : q.cells)
      if (j < b.sites)
        used[j] = 1;
  int pad = find(used.begin(), used.end(), 0) - used.begin();
  check(pad < b.sites, "no unused site for filter pad");
  T budget = p.price + 10000;
  auto emit = [&](const string &name, const Policy &w) {
    out << name << '\t' << cap(f, r.base, a.panel[0]) << '\t'
        << narrow(Wide(r.base) * scale + budget) << '\t' << m.rows.size()
        << '\t' << w.groups[1].size() << '\t' << panel.size() << '\t' << a.work
        << '\t' << a.moved << '\t' << w.energy << '\t' << w.rank << '\t'
        << w.near_energy << '\t' << w.near_rank << '\n';
    for (auto &arm : arms) {
      if ((arm == "direct" || arm == "next") && name != "base")
        continue;
      auto choices = w.choose(arm);
      ofstream ids((name == "base" ? arm : name + "-" + arm) + ".txt");
      ids.exceptions(ios::badbit | ios::failbit);
      for (int i : choices)
        ids << m.id(i) << '\n';
    }
  };
  Policy baseline(m, a.panel, a);
  emit("base", baseline);
  int serial = 0;
  for (string arm : {"direct", "joint", "spectral", "near"}) {
    auto chosen = baseline.choose(arm);
    auto best = loss(m, chosen, panel.front());
    attempt << arm << "\t0\t" << p.price << '\t' << best.second << '\t'
            << narrow(best.first) << "\t1\n";
    for (int t = 1; t <= 2; ++t) {
      auto x = p.attack(chosen, 373 * (++serial));
      auto v = loss(m, chosen, x);
      auto count = panel.size();
      if (v < best)
        add(panel, x);
      attempt << arm << '\t' << t << '\t' << p.price << '\t' << v.second << '\t'
              << narrow(v.first) << '\t' << (count != panel.size()) << '\n';
    }
  }
  emit("attack", Policy(m, panel, a));
  for (auto &x : panel)
    x[pad] += budget - p.price;
  for (int k = 3; k < argc; ++k) {
    Reader z;
    z.append(argv[k], "probe", "external");
    check(z.obs == r.obs && z.reference == r.reference && z.base == r.base &&
              z.tips == r.tips,
          "probe dataset mismatch");
    auto &g = z.frames.back();
    b.match(g.b, false);
    Cost x = repair(g.b);
    T c = verify(g.b, x);
    check(c <= budget, "external cover exceeds fixed allowance");
    x[pad] += budget - c;
    check(verify(g.b, x) == budget, "padded cover infeasible");
    add(panel, x);
  }
  if (argc > 3)
    emit("escape", Policy(m, panel, a));
  for (size_t j = 0; j < panel.size(); ++j) {
    check(verify(b, panel[j]) == budget, "price failed final check");
    for (int k = 0; k < b.columns; ++k)
      if (!j || panel[j][k] != panel[0][k])
        prices << j << '\t' << k << '\t' << panel[j][k] << '\n';
  }
}
} // namespace discover
int main(int argc, char **argv) try {
  discover::plan(argc, argv);
  return 0;
} catch (const std::exception &e) {
  std::cerr << "R16 nomination: " << e.what() << '\n';
  return 1;
}
