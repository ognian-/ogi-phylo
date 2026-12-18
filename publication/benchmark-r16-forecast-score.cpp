// Post-decision audit. Reconstruct the signed packing and all proposed
// covers independently of the planner and ensure the menu really arrived.
#define main score_r15
#include "benchmark-r15-forecast-score.cpp"
#undef main
namespace discover {
using Panel = vector<Cost>;
const vector<string> arms = {"direct",          "next",       "joint",
                             "spectral",        "near",       "attack-joint",
                             "attack-spectral", "attack-near"};
struct Check {
  Panel x;
  T price{};
  int first{}, last{};
  Check(const Bank &b, const Menu &menu) {
    ifstream in("prices.tsv");
    string s;
    check(bool(getline(in, s)) && s == "cover\tcoordinate\tvalue_ticks",
          "price header");
    int i, k;
    T v;
    vector<set<int>> inserted;
    while (in >> i >> k >> v) {
      check(i >= 0 && i <= int(x.size()) && i < 64, "panel order");
      if (i == int(x.size())) {
        x.push_back(i ? Cost(x.front()) : Cost(b.columns));
        inserted.emplace_back();
      }
      check(i == int(x.size()) - 1 && inserted[i].insert(k).second,
            "coordinate");
      x[i].at(k) = v;
    }
    check(in.eof() && !x.empty() && inserted[0].size() == size_t(b.columns),
          "truncated panel");
    price = verify(b, x.front());
    auto anchor = repair(b);
    check(price == verify(b, anchor) + 10000, "price budget");
    for (auto &r : menu.rows)
      check(deficit(r, x[0]) == deficit(r, anchor),
            "padding affected a menu coordinate");
    for (size_t j = 1; j < x.size(); ++j) {
      check(verify(b, x[j]) == price, "old cover infeasible");
      for (size_t k = 0; k < j; ++k)
        check(x[j] != x[k], "duplicate cover");
    }
    ifstream p("panels.tsv");
    getline(p, s);
    while (getline(p, s)) {
      auto t = split(s, '\t');
      check(t.size() == 12, "panel summary");
      int z = num(t[5]);
      check(z >= 1 && z <= int(x.size()), "panel length");
      if (t[0] == "base")
        first = z;
      if (t[0] == "attack")
        last = z;
    }
    check(p.eof() && first && last >= first, "missing panel");
  }
  pair<int, T> minLoss(const Menu &m, const set<int> &keep, int count) const {
    int low = INT32_MAX;
    T best = INT64_MAX;
    for (int k = 0; k < count; ++k) {
      Wide loss = 0;
      int n = 0;
      for (int j : keep) {
        auto v = deficit(m.rows[j], x[k]);
        if (v > 0)
          ++n, loss += v;
      }
      low = min(low, n);
      best = min(best, narrow(loss));
    }
    return {low, best};
  }
};
void assess(const string &name, const string &path, int index) {
  Reader z;
  z.append(path, "growth", "full");
  check(index > 0 && index < int(z.frames.size()), "missing frame");
  const auto &old = z.frames[index - 1], &full = z.frames[index];
  Menu menu(old.b, "BATCH.tsv");
  auto n = menu.rows.size();
  Check chk(old.b, menu);
  auto units = load(path, full);
  auto prior = charge(old), upper = ceiling(old, z.base);
  auto now = charge(full), limit = ceiling(full, z.base);
  int pos = 0;
  T paid = 0;
  check(full.b.np == old.b.np + int(n) &&
            old.b.rows.size() + n == full.b.rows.size(),
        "unexpected additions");
  for (int j = 0; j < int(n); ++j) {
    check(menu.rows[j] == full.b.rows[menu.start + j], "candidate changed");
    T t = units[menu.start + j];
    pos += t > 0;
    paid = narrow(Wide(paid) + t);
  }
  auto direct = selected("direct", menu);
  for (auto &arm : arms) {
    auto keep = selected(arm, menu);
    auto kept = retained(full, z.base, units, menu.start, keep);
    auto low = max(kept, prior);
    check(!(limit < low), "lower exceeds upper");
    int hit = 0, outsiders = 0, new_hits = 0, incidence = 0;
    T mass = 0;
    for (int j : keep) {
      bool outside = !direct.count(j), positive = units[menu.start + j] > 0;
      outsiders += outside;
      new_hits += outside && positive;
      incidence += menu.rows[j].kind == 3;
      hit += positive;
      mass += units[menu.start + j];
    }
    auto [base_v, base_z] = chk.minLoss(menu, keep, chk.first);
    auto [attack_v, attack_z] = chk.minLoss(menu, keep, chk.last);
    emit(cout, name, arm, old.converged && full.converged, n, keep.size(),
         incidence, outsiders, pos, hit, new_hits, paid, mass, full.d,
         chk.first, chk.last, base_v, attack_v, base_z, attack_z, prior.n,
         prior.d, upper.n, now.n, limit.n, low.n, low.d, max(0.L, now - upper),
         max(0.L, low - upper), limit - prior);
  }
}
} // namespace discover
int main(int argc, char **argv) try {
  using namespace discover;
  if (argc == 1) {
    emit(cout, "case", "arm", "converged", "menu", "budget", "incidence",
         "outsiders", "paid", "hits", "outside_hits", "paid_n", "kept_n",
         "full_d", "base_covers", "attack_covers", "min_base_violations",
         "min_attack_violations", "min_base_ticks", "min_attack_ticks", "old_n",
         "old_d", "old_cap_ticks", "full_n", "full_cap_ticks", "feasible_n",
         "feasible_d", "full_gain_low", "selected_gain_low", "gain_high");
  } else if (argc == 4)
    cout << setprecision(15), assess(argv[1], argv[2], num(argv[3]));
  else if (argc == 5 && string(argv[1]) == "fit")
    cout << setprecision(15), fit(argv[2], argv[3], argv[4]);
  else
    check(false, "usage: score [CASE HISTORY FRAME | fit CASE ARM DIR]");
  return 0;
} catch (const std::exception &e) {
  std::cerr << "R16 score: " << e.what() << '\n';
  return 1;
}
