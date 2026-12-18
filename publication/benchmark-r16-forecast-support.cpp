// Exploratory evaluation only. Restore payment on the strongest old
// occurrence subset or pair of disjoint subsets fitting the old LP.
#define main score_r15
#include "benchmark-r15-forecast-score.cpp"
#undef main
namespace discover {
struct Choice {
  int a{-1}, b{-1};
  I value{};
  bool use(set<int> const &keep, int start) const {
    return (a < start || keep.count(a - start)) &&
           (b < start || keep.count(b - start));
  }
};
bool subset(const Row &r, const Row &s) {
  return includes(s.cells.begin(), s.cells.end(), r.cells.begin(),
                  r.cells.end());
}
bool disjoint(const Row &r, const Row &s) {
  auto i = r.cells.begin(), j = s.cells.begin();
  while (i != r.cells.end() && j != s.cells.end()) {
    if (i->first == j->first)
      return false;
    if (i->first < j->first)
      ++i;
    else
      ++j;
  }
  return true;
}
void transfer(const string &name, const string &path, int index) {
  Reader z;
  z.append(path, "growth", "full");
  auto &before = z.frames.at(index - 1), &fit = z.frames.at(index);
  const Bank &b = fit.b;
  Menu menu(before.b, "BATCH.tsv");
  int start = menu.start;
  check(fit.converged && before.converged &&
            b.np == start + int(menu.rows.size()) &&
            b.rows.size() == before.b.rows.size() + menu.rows.size(),
        "growth mismatch");
  auto units = load(path, fit);
  auto price = ceiling(before, z.base);
  auto low = charge(before);
  auto cap = ceiling(fit, z.base);
  Ids bank;
  for (int j = 0; j < b.np; ++j)
    if (b.rows[j].kind == 3) {
      auto &r = b.rows[j];
      check(r.div == 1, "unsupported incidence scale");
      int last = -1;
      for (auto [k, c] : r.cells) {
        check(c == 1 && k > last && k >= b.sites, "unsupported incidence cell");
        last = k;
      }
      bank.push_back(j);
    }
  map<int, vector<Choice>> candidates;
  for (int j = start; j < b.np; ++j) {
    auto &r = b.rows[j];
    check(r == menu.rows[j - start] && r.kind == 3, "unexpected candidate");
    if (!units[j])
      continue;
    auto &options = candidates[j];
    Ids smaller;
    for (int k : bank)
      if (k != j && subset(b.rows[k], r)) {
        auto &v = b.rows[k];
        options.push_back({k, -1, v.rhs});
        for (int l : smaller)
          if (disjoint(b.rows[l], v))
            options.push_back({l, k, b.rows[l].rhs + v.rhs});
        smaller.push_back(k);
      }
    stable_sort(options.begin(), options.end(),
                [](auto &a, auto &b) { return a.value > b.value; });
  }
  for (string arm : {"direct", "next", "joint", "spectral", "near",
                     "attack-joint", "attack-spectral", "attack-near"}) {
    auto keep = selected(arm, menu);
    auto account = units;
    int missing = 0, single = 0, pairs = 0;
    for (auto &[j, options] : candidates) {
      if (keep.count(j - start))
        continue;
      ++missing;
      auto mass = account[j];
      account[j] = 0;
      for (auto &v : options)
        if (v.use(keep, start)) {
          account[v.a] = narrow(Wide(account[v.a]) + mass);
          if (v.b >= 0) {
            account[v.b] = narrow(Wide(account[v.b]) + mass);
            ++pairs;
          } else
            ++single;
          break;
        }
    }
    auto original = retained(fit, z.base, units, start, keep);
    auto moved = retained(fit, z.base, account, start, keep);
    auto floor = max(low, moved);
    check(!(moved < original || cap < floor), "inconsistent transfer");
    emit(cout, name, arm, missing, single, pairs, original.n, moved.n, moved.d,
         price.n, max(0.L, floor - price), max(0.L, cap - floor));
  }
}
} // namespace discover
int main(int argc, char **argv) try {
  using namespace discover;
  if (argc == 1)
    emit(cout, "case", "arm", "missing", "single", "pair", "delete_n",
         "transfer_n", "d", "old_cap_ticks", "gain_low", "loss_cap");
  else {
    check(argc == 4, "usage: support CASE PATH INDEX");
    cout << setprecision(15);
    transfer(argv[1], argv[2], num(argv[3]));
  }
  return 0;
} catch (const std::exception &e) {
  std::cerr << "R16 transfer: " << e.what() << '\n';
  return 1;
}
