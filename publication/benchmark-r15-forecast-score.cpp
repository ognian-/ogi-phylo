#include "benchmark-r15-forecast-cover.hpp"
namespace discover {
template <class... Ts> void emit(ostream &out, const Ts &...xs) {
  int i = 0;
  ((out << (i++ ? "\t" : "") << xs), ...);
  out << '\n';
}
struct Fraction {
  T n, d;
  bool operator<(const Fraction &g) const {
    return Wide(n) * g.d < Wide(g.n) * d;
  }
  long double operator-(const Fraction &g) const {
    return static_cast<long double>(Wide(n) * g.d - Wide(g.n) * d) / d / g.d;
  }
};
inline Fraction charge(const Frame &f) { return {narrow(f.n), narrow(f.d)}; }
inline Fraction ceiling(const Frame &f, I base) {
  return {cap(f, base, repair(f.b)), scale};
}

// Existence of a strictly separating positive combination of two signed
// deficits is an interval intersection in one unknown mixture weight.
// Every inequality in the family must hold, not just its positive part.
bool separate(const Cost &a, const Cost &b) {
  Fraction lo{0, 1}, hi{1, 1};
  for (size_t k = 0; k < a.size(); ++k) {
    if (a[k] <= 0 && b[k] <= 0)
      return false;
    if (a[k] <= 0)
      hi = min(hi, Fraction{b[k], narrow(Wide(b[k]) - a[k])});
    if (b[k] <= 0)
      lo = max(lo, Fraction{-b[k], narrow(Wide(a[k]) - b[k])});
  }
  return lo < hi;
}
// Full-menu packing in exact multiples of 1/f.d. The frame reader
// separately checks objective and all original residuals.
Cost load(const string &path, const Frame &f) {
  ifstream in(path);
  string line;
  Cost mass(f.b.rows.size());
  while (getline(in, line))
    if (line.starts_with("M\t")) {
      auto u = split(line, '\t');
      if (num(u[1]) != f.t)
        continue;
      int i = f.b.row(u[3]);
      Wide n = Wide(num<I>(u[4])) * f.d;
      Wide d = Wide(num<I>(u[5])) * f.b.rows[i].div;
      check(d > 0 && n % d == 0 && !mass[i], "inexact mass");
      mass[i] = narrow(n / d);
    }
  check(in.eof(), "no payments file");
  return mass;
}
Fraction retained(const Frame &f, I base, const Cost &units, int start,
                  const set<int> &keep) {
  vector<Wide> z(f.b.columns);
  Wide n = Wide(base) * f.d;
  for (int i = 0; i < int(units.size()); ++i) {
    if (i >= start && i < f.b.np && !keep.count(i - start))
      continue;
    auto &r = f.b.rows[i];
    n += Wide(r.rhs) * units[i];
    for (auto [j, k] : r.cells)
      z[j] += Wide(k) * units[i];
  }
  for (int j = 0; j < int(z.size()); ++j)
    check(z[j] <= (j < f.b.sites ? Wide(f.d) : 0), "invalid retained load");
  check(n <= f.n, "retained objective exceeds full");
  return {narrow(n), narrow(f.d)};
}
vector<Cost> recover(const Bank &b) {
  ifstream in("prices.tsv");
  string head;
  getline(in, head);
  int id, col;
  T value;
  vector<Cost> panel;
  vector<set<int>> seen;
  while (in >> id >> col >> value) {
    check(id >= 0 && id <= int(panel.size()) && id < 17, "panel order");
    if (id == int(panel.size())) {
      Cost x = id ? panel.front() : Cost(b.columns);
      panel.push_back(std::move(x));
      seen.emplace_back();
    }
    check(id == int(panel.size()) - 1 && seen[id].insert(col).second,
          "price replay");
    panel[id].at(col) = value;
  }
  check(in.eof() && !panel.empty() && int(seen[0].size()) == b.columns &&
            panel[0] == repair(b),
        "inherited dual");
  auto value0 = verify(b, panel.front());
  for (size_t i = 1; i < panel.size(); ++i) {
    check(verify(b, panel[i]) == value0, "moved budget");
    for (size_t j = 0; j < i; ++j)
      check(panel[i] != panel[j], "duplicate cover");
  }
  return panel;
}
set<int> selected(const string &arm, const Menu &menu) {
  ifstream in(arm + ".txt");
  string name;
  set<int> choices;
  while (in >> name) {
    int i = num(View(name).substr(1)) - menu.start;
    check(i >= 0 && i < int(menu.rows.size()) && menu.id(i) == name &&
              choices.insert(i).second,
          "selection");
  }
  check(in.eof() && choices.size() == min<size_t>(64, menu.rows.size()),
        "quota");
  return choices;
}
void score(const string &label, const string &history, int index) {
  Reader r;
  r.append(history, "growth", "full");
  check(index > 0 && index < int(r.frames.size()), "bad frame");
  const auto &old = r.frames[index - 1], &full = r.frames[index];
  Menu menu(old.b, "BATCH.tsv");
  auto covers = recover(old.b);
  auto old_low = charge(old), old_up = ceiling(old, r.base);
  auto full_low = charge(full), full_up = ceiling(full, r.base);
  auto units = load(history, full);
  int n = menu.rows.size(), m = covers.size();
  check(old.b.np + n == full.b.np &&
            old.b.rows.size() + n == full.b.rows.size(),
        "growth shape");
  vector<Cost> deficits(n, Cost(m));
  int positives = 0;
  Wide mass = 0;
  for (int i = 0; i < n; ++i) {
    check(menu.rows[i] == full.b.rows[menu.start + i], "changed menu");
    positives += units[menu.start + i] > 0;
    mass += units[menu.start + i];
    for (int k = 0; k < m; ++k)
      deficits[i][k] = deficit(menu.rows[i], covers[k]);
  }
  auto direct = selected("direct", menu);
  T boundary[2] = {INT64_MAX, INT64_MAX};
  for (int i : direct) {
    auto &x = boundary[menu.rows[i].kind == 3];
    x = min(x, deficits[i][0]);
  }
  for (string arm : {"direct", "displaced", "joint", "spectral"}) {
    auto choices = selected(arm, menu);
    auto kept = retained(full, r.base, units, menu.start, choices);
    auto low = max(old_low, kept);
    Cost col(m);
    int incidence = 0, outsiders = 0, strict = 0, hits = 0, unique_hits = 0,
        strict_hits = 0, universal = 0, pairs = 0, beyond = 0;
    Wide selected_mass = 0;
    Ids partial;
    for (int i : choices) {
      auto &d = deficits[i];
      bool is_inc = menu.rows[i].kind == 3;
      bool paid = units[menu.start + i] > 0;
      bool other = !direct.count(i), unique = other && d[0] < boundary[is_inc];
      incidence += is_inc;
      outsiders += other;
      strict += unique;
      hits += paid;
      unique_hits += paid && other;
      strict_hits += paid && unique;
      selected_mass += units[menu.start + i];
      for (int k = 0; k < m; ++k)
        col[k] = narrow(Wide(col[k]) + max<T>(0, d[k]));
      if (*min_element(d.begin(), d.end()) > 0)
        ++universal;
      else {
        for (int j : partial)
          if (separate(d, deficits[j])) {
            ++pairs;
            beyond += other || !direct.count(j);
          }
        partial.push_back(i);
      }
    }
    int blocked = count_if(col.begin(), col.end(), [](T v) { return v > 0; });
    auto high = blocked == m ? full_up : min(old_up, full_up);
    check(!(high < low), "packing exceeds cap");
    emit(cout, label, arm, n, choices.size(), incidence, m, blocked, universal,
         pairs, beyond, *min_element(col.begin(), col.end()), outsiders, strict,
         positives, hits, unique_hits, strict_hits, narrow(mass),
         narrow(selected_mass), full.d, old_low.n, old_low.d, old_up.n,
         full_low.n, full_up.n, kept.n, low.n, low.d, high.n, full_low - old_up,
         max(0.L, low - old_up), high - old_low);
  }
}
// Refit on exactly the chosen old bank plus remapped admitted primitives.
// All old cuts must still have their original recipes.
void fit(const string &label, const string &arm, const string &path) {
  Reader left, right;
  left.append("OLD.tsv", "old", "prefix");
  right.append(path + "/run/HISTORY.tsv", "new", "subset");
  check(left.obs == right.obs && left.reference == right.reference &&
            left.tips == right.tips && left.base == right.base &&
            right.frames.size() == 1,
        "reprice identity");
  auto &before = left.frames.back(), &after = right.frames.front();
  auto &b = before.b, &c = after.b;
  b.match(c, false);
  Menu menu(b, "BATCH.tsv");
  auto keep = selected(arm, menu);
  check(c.np == b.np + int(keep.size()) &&
            c.rows.size() == b.rows.size() + keep.size(),
        "refit extent");
  ifstream ids(path + "/map.tsv");
  string line;
  getline(ids, line);
  int i = b.np, paid = 0;
  for (int j : keep) {
    check(getline(ids, line) && line == c.id(i) + "\t" + menu.id(j) &&
              c.rows[i] == menu.rows[j],
          "wrong admission");
    paid += c.paid[i++] > 0;
  }
  check(!getline(ids, line) && ids.eof(), "extraneous ID");
  auto z = charge(before), u = ceiling(before, left.base), p = charge(after),
       q = ceiling(after, right.base);
  check(!(q < z), "empty gain interval");
  emit(cout, label, arm, paid, z.n, z.d, u.n, p.n, p.d, q.n, max(0.L, p - u),
       q - z, after.lower);
}
} // namespace discover
int main(int argc, char **argv) try {
  using namespace discover;
  cout << setprecision(14);
  if (argc == 4)
    score(argv[1], argv[2], num(argv[3]));
  else if (argc == 5 && string(argv[1]) == "fit")
    fit(argv[2], argv[3], argv[4]);
  else
    throw runtime_error("usage: score NAME HISTORY FRAME | fit NAME ARM DIR");
  return 0;
} catch (const std::exception &e) {
  std::cerr << "score: " << e.what() << '\n';
  return 1;
}
