// Fixed-prefix bundle audit. Verify raw charges, signed capacities and
// repaired finite-bank covers. Only native proof replay certifies a tree LB.
#include "benchmark-r14-forecast-reader.hpp"
#include <iomanip>
#include <unordered_map>
using namespace growth;
using T = int64_t;
using Cost = vector<T>;
using Amount = pair<I, I>;
using Mass = map<string, Amount>;
template <class... Ts> void emit(ostream &o, const Ts &...x) {
  size_t n = 0;
  ((o << (n++ ? "\t" : "") << x), ...);
  o << '\n';
}
T narrow(Wide x) {
  check(x >= INT64_MIN && x <= INT64_MAX, "arithmetic extent");
  return T(x);
}
long double diff(Amount a, Amount b) {
  return static_cast<long double>(Wide(a.first) * b.second -
                                  Wide(b.first) * a.second) /
         a.second / b.second;
}

// Keep unnormalized recipes, labels, weight premises and exact input
// payments too. Equality of reduced matrices alone cannot establish
// equality of the recipe catalogue or the restored slate.
struct Raw {
  string coordinates;
  map<string, string> recipe;
  map<int, Mass> mass;
  explicit Raw(const string &path) {
    ifstream in(path);
    string line;
    while (getline(in, line)) {
      if (line.starts_with("H\t") || line.starts_with("B\t") ||
          line.starts_with("W\t"))
        coordinates += line + '\n';
      else if (line.starts_with("R\t")) {
        auto t = split(line, '\t');
        check(recipe.emplace(t.at(3), line.substr(t.at(4).data() - line.data()))
                  .second,
              "repeated recipe");
      } else if (line.starts_with("M\t")) {
        auto t = split(line, '\t');
        auto n = num<I>(t.at(4)), d = num<I>(t.at(5));
        check(n && d &&
                  mass[num(t.at(1))].emplace(t.at(3), Amount{n, d}).second,
              "invalid mass");
      }
    }
    check(in.eof() && !recipe.empty(), "missing raw history");
  }
};

struct Cover {
  Amount cap{};
  Cost x;
  T repairs{};
  T gap(const Row &r) const {
    Wide z = Wide(r.rhs) * cap.second;
    for (auto [j, c] : r.cells)
      z -= Wide(x.at(j)) * c;
    return narrow(z);
  }
  static Cover make(const Frame &f, I scale, I base) {
    Cover a;
    a.cap.second = scale;
    for (double v : f.b.dual) {
      check(isfinite(v) && v >= -1.e-5 && v < 1.e5, "bad dual price");
      a.x.push_back(llround(static_cast<long double>(max(0., v)) * scale));
    }
    // Repair occurrence-only inequalities first. Any row touching a
    // site has strictly positive site coefficients in these banks.
    for (int pass = 0; pass < 2; ++pass)
      for (auto &r : f.b.rows) {
        bool site = false;
        int idx = -1;
        T best = 0;
        for (auto [j, c] : r.cells) {
          bool real = j < f.b.sites;
          if (real) {
            check(c > 0, "negative site coefficient");
            site = true;
          }
          if (real == bool(pass) && c > best) {
            best = c;
            idx = j;
          }
        }
        if (site != bool(pass))
          continue;
        auto z = a.gap(r);
        if (z <= 0)
          continue;
        check(best > 0, "cannot repair");
        a.x[idx] = narrow(Wide(a.x[idx]) + (Wide(z) + best - 1) / best);
        ++a.repairs;
      }
    for (auto &r : f.b.rows)
      check(a.gap(r) <= 0, "infeasible final cover");
    Wide total = Wide(base) * scale;
    for (int j = 0; j < f.b.sites; ++j)
      total += a.x[j];
    a.cap.first = narrow(total);
    check(diff(a.cap, {f.n, f.d}) >= 0, "weak duality failed");
    return a;
  }
};

struct Trial {
  string name;
  set<int> added, paid;
  Amount q{}, corrected{}, upper{}, lower{};
  Mass alternate;
  I rows{}, payments{}, pivots{};
  int lo{}, hi{};
  Cover cover;
  set<int> violated;
  bool has(const set<int> &s) const {
    return includes(added.begin(), added.end(), s.begin(), s.end());
  }
  bool accepts(const Cover &x, const Bank &bank) const {
    for (auto i : added)
      if (x.gap(bank.rows[i]) > 0)
        return false;
    return true;
  }
  // The stored positive payments were sometimes rounded to a common
  // decimal grid. Search for a coarser scale on their normalized masses.
  // Floating point only screens candidates. Each survivor starts anew
  // from the exact stored fractions and checks every signed capacity.
  void recover(const Frame &f, const Mass &mass, I base,
               const map<int, int> &remap) {
    corrected = q;
    if (diff(cover.cap, q) <= 1.e-8L)
      return;
    auto &b = f.b;
    struct Point {
      int i;
      I n, d;
      double units, away;
    };
    vector<Point> points;
    for (auto &[key, w] : mass) {
      int i = b.row(key);
      auto d = narrow(Wide(w.second) * b.rows[i].div);
      double v = double(w.first) / d;
      points.push_back({i, w.first, I(d), v, abs(v * 16 - round(v * 16))});
    }
    sort(points.begin(), points.end(),
         [](auto &a, auto &b) { return a.away > b.away; });
    vector<Wide> load(b.columns);
    for (I d = 1; d <= 2000000; ++d) {
      bool close = true;
      for (auto &p : points) {
        const auto z = p.units * d;
        if (abs(z - round(z)) > .20) {
          close = false;
          break;
        }
      }
      if (!close)
        continue;
      fill(load.begin(), load.end(), 0);
      Wide total = Wide(base) * d;
      Mass next;
      for (auto &p : points) {
        const auto u = (Wide(p.n) * d + p.d / 2) / p.d;
        if (!u)
          continue;
        auto &r = b.rows[p.i];
        total += u * r.rhs;
        for (auto [j, c] : r.cells)
          load[j] += u * c;
        auto key =
            remap.contains(p.i) ? "p" + to_string(remap.at(p.i)) : b.id(p.i);
        check(next.emplace(key, Amount{I(narrow(u * r.div)), d}).second,
              "recovery key");
      }
      Amount test{I(narrow(total)), d};
      if (diff(test, corrected) <= 0)
        continue;
      bool valid = true;
      for (int j = 0; j < b.columns; ++j)
        if (load[j] > (j < b.sites ? d : 0)) {
          valid = false;
          break;
        }
      if (!valid)
        continue;
      check(diff(cover.cap, test) >= 0, "recovery exceeds cover");
      corrected = test;
      alternate = move(next);
      break;
    }
  }
};
struct Audit {
  Reader master;
  Raw raw;
  int t{}, first{}, last{};
  string parent;
  vector<Trial> fits;
  const Bank &bank() const { return master.frames.at(t).b; }
  Audit(const string &source, int f, const string &proof)
      : raw(source), t(f), parent(proof) {
    master.append(source, "", "master");
    check(t > 0 && size_t(t) < master.frames.size(), "unknown frame");
    auto &b = bank();
    first = master.frames[t - 1].b.np;
    last = b.np;
    check(first < last, "empty batch");
    for (int i = first; i < last; ++i) {
      auto &r = b.rows[i];
      check((r.kind == 3 || r.kind == 4) && r.div == 1, "unsupported addition");
    }
    for (int i = last; i < int(b.rows.size()); ++i)
      for (auto [j, q] : b.rows[i].deps)
        check(j < first, "new row backs an inherited cut");
    add("old", master.frames[t - 1], raw, {});
    add("observed", master.frames[t], raw, {});
  }
  void add(const string &name, const Frame &f, const Raw &v,
           const map<int, int> &remap) {
    const auto &b = f.b;
    auto &full = bank();
    auto &prior = master.frames[t - 1].b;
    prior.match(b, false);
    check(v.coordinates == raw.coordinates &&
              b.rows.size() - b.np == full.rows.size() - last && f.converged,
          "input identity");
    auto &a = fits.emplace_back();
    a.name = name;
    a.rows = b.rows.size();
    a.payments = v.mass.at(f.t).size();
    a.pivots = f.pivots;
    a.q = {f.n, f.d};
    int previous = first - 1;
    for (int j = 0; j < int(b.rows.size()); ++j) {
      int i = j;
      if (j >= b.np)
        i = j - b.np + last;
      else if (j >= first) {
        if (!remap.empty())
          i = remap.at(j);
        check(i > previous && i < last && a.added.insert(i).second,
              "unordered addition");
        previous = i;
        if (b.paid[j] > 0)
          a.paid.insert(i);
      }
      check(b.rows[j] == full.rows[i] &&
                v.recipe.at(b.id(j)) == raw.recipe.at(full.id(i)),
            "changed recipe or inequality " + b.id(j));
    }
    for (auto d : {f.d, I(100000000000), I(10000000000000)}) {
      auto c = Cover::make(f, d, master.base);
      if (!a.cover.cap.second || diff(c.cap, a.cover.cap) < 0)
        a.cover = move(c);
    }
    a.recover(f, v.mass.at(f.t), master.base, remap);
    for (int i = first; i < last; ++i)
      if (a.cover.gap(full.rows[i]) > 0)
        a.violated.insert(i);
  }
  void extra(const string &name, const string &path) {
    auto history = path + "/run/HISTORY.tsv";
    Reader r;
    r.append(history, "", name);
    check(r.frames.size() == 1 && r.frames[0].b.proof == parent,
          "wrong parent");
    Raw v(history);
    check(v.mass.at(-1) == raw.mass.at(t == 1 ? -1 : t - 1),
          "changed warm start");
    ifstream in(path + "/map.tsv");
    string line;
    map<int, int> remap;
    check(getline(in, line) && line == "current\toriginal", "no map");
    while (getline(in, line)) {
      auto p = split(line, '\t');
      check(p.size() == 2 && p[0].starts_with("p") && p[1].starts_with("p") &&
                remap.emplace(num(p[0].substr(1)), num(p[1].substr(1))).second,
            "bad map");
    }
    check(in.eof() && !remap.empty() &&
              r.frames[0].b.np == first + int(remap.size()),
          "map length");
    add(name, r.frames[0], v, remap);
  }
  void report() {
    ofstream output("banks.tsv"), bounds("bounds.tsv"), legs("deltas.tsv"),
        witness("covers.tsv"), violations("violations.tsv"),
        weights("support.tsv"), alternate("alternate.tsv");
    for (auto p : {&output, &bounds, &legs, &witness, &violations, &weights,
                   &alternate}) {
      p->exceptions(ios::badbit | ios::failbit);
      *p << setprecision(16);
    }
    emit(output, "bank", "added", "rows", "paid", "new_paid", "pivots", "n",
         "d", "cap_n", "cap_d", "repairs", "uncovered", "recovered_n",
         "recovered_d");
    emit(alternate, "bank", "original", "n", "d");
    emit(bounds, "bank", "low_from", "low_n", "low_d", "high_from", "high_n",
         "high_d", "width", "min_gain", "max_gain");
    emit(legs, "larger", "smaller", "min_advantage", "max_advantage", "strict");
    emit(witness, "bank", "column", "x_n", "x_d");
    emit(violations, "bank", "row", "deficit_n", "d");
    emit(weights, "bank", "row", "family", "old_deficit_n", "old_d");
    auto &b = bank();
    // A packing travels to any bank containing all its positive
    // additions. A cover travels to every bank it actually satisfies.
    // These are post-hoc brackets, never input to a candidate selector.
    for (int j = 0; j < int(fits.size()); ++j) {
      auto &a = fits[j];
      a.lo = a.hi = j;
      a.lower = a.corrected;
      a.upper = a.cover.cap;
      for (int k = 0; k < int(fits.size()); ++k) {
        auto &z = fits[k];
        if (a.has(z.paid) && diff(z.corrected, a.lower) > 0) {
          a.lower = z.corrected;
          a.lo = k;
        }
        if (a.accepts(z.cover, b) && diff(z.cover.cap, a.upper) < 0) {
          a.upper = z.cover.cap;
          a.hi = k;
        }
      }
      check(diff(a.upper, a.lower) >= 0, "cross-bank contradiction");
      emit(output, a.name, a.added.size(), a.rows, a.payments, a.paid.size(),
           a.pivots, a.q.first, a.q.second, a.cover.cap.first,
           a.cover.cap.second, a.cover.repairs, a.violated.size(),
           a.corrected.first, a.corrected.second);
      for (auto &[key, w] : a.alternate)
        emit(alternate, a.name, key, w.first, w.second);
      auto &old = fits[0];
      emit(bounds, a.name, fits[a.lo].name, a.lower.first, a.lower.second,
           fits[a.hi].name, a.upper.first, a.upper.second,
           diff(a.upper, a.lower), j ? max(0.L, diff(a.lower, old.upper)) : 0.L,
           j ? diff(a.upper, old.lower) : 0.L);
      for (int i = 0; i < b.columns; ++i)
        emit(witness, a.name, i, a.cover.x[i], a.cover.cap.second);
      for (auto i : a.violated)
        emit(violations, a.name, b.id(i), a.cover.gap(b.rows[i]),
             a.cover.cap.second);
      for (auto i : a.paid)
        emit(weights, a.name, b.id(i),
             (b.rows[i].kind == 4 ? "shape" : "incidence"),
             old.cover.gap(b.rows[i]), old.cover.cap.second);
    }
    for (auto &a : fits)
      for (auto &z : fits)
        if (a.name != z.name && a.has(z.added)) {
          auto delta = diff(a.lower, z.upper);
          emit(legs, a.name, z.name, max(0.L, delta),
               a.added == z.added ? 0.L : diff(a.upper, z.lower),
               int(delta > 0));
        }
    for (auto p :
         {&output, &bounds, &legs, &witness, &violations, &weights, &alternate})
      p->close();
  }
};

// Search the full signed matrix including RHS and private occurrences.
// A linear fingerprint only indexes possible matches. Reconstruct each
// equality on integers before claiming a swap. In these banks all row
// divisors divide two, so doubling clears every scale.
uint64_t mix(uint64_t x) {
  x += 0x9e3779b97f4a7c15ull;
  x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull;
  x = (x ^ (x >> 27)) * 0x94d049bb133111ebull;
  return x ^ (x >> 31);
}
void equivalents(const Audit &q) {
  auto &b = q.bank();
  unordered_map<uint64_t, Ids> bucket;
  vector<uint64_t> keys;
  Ids paid;
  for (auto &r : b.rows) {
    check(r.div == 1 || r.div == 2, "unknown denominator");
    uint64_t key = r.rhs * mix(0);
    for (auto [j, c] : r.cells)
      key += mix(j + 1) * uint64_t(c);
    key *= 2 / r.div;
    if (b.paid[keys.size()] > 0)
      paid.push_back(int(keys.size()));
    bucket[key].push_back(int(keys.size()));
    keys.push_back(key);
  }
  auto equal = [&](int a, int c, int e, int f) {
    map<int, Wide> s;
    auto term = [&](int i, Wide sign) {
      if (i < 0)
        return;
      auto &r = b.rows.at(i);
      auto v = sign * (2 / r.div);
      s[-1] += v * r.rhs;
      for (auto [j, z] : r.cells)
        s[j] += v * z;
    };
    term(a, 1);
    term(c, 1);
    term(e, -1);
    term(f, -1);
    for (auto [j, n] : s)
      if (n)
        return false;
    return true;
  };
  auto &mass = q.raw.mass.at(q.t);
  ofstream out("equivalent.tsv");
  out.exceptions(ios::badbit | ios::failbit);
  emit(out, "target", "partner", "replacement", "second", "complete");
  for (int x : q.fits.at(1).paid) {
    for (auto i : bucket.at(keys[x]))
      if (i != x && equal(x, -1, i, -1))
        emit(out, b.id(x), "-", b.id(i), "-", 1);
    for (int y : paid) {
      auto w = mass.at(b.id(x)), v = mass.at(b.id(y));
      bool full = x == y || diff(v, w) >= 0;
      auto total = keys[x] + keys[y];
      for (int i = 0; i < int(keys.size()); ++i) {
        if (i == x || i == y)
          continue;
        auto found = bucket.find(total - keys[i]);
        if (found == bucket.end())
          continue;
        for (auto j : found->second)
          if (i <= j && j != x && j != y && equal(x, y, i, j))
            emit(out, b.id(x), b.id(y), b.id(i), b.id(j), int(full));
      }
    }
  }
  out.close();
}

int main(int argc, char **argv) try {
  check(argc >= 4, "usage: audit HISTORY FRAME PARENT_SHA [NAME=FIT_DIR ...]");
  Audit audit(argv[1], num(argv[2]), argv[3]);
  set<string> names{"observed", "old"};
  for (int i = 4; i < argc; ++i) {
    View s = argv[i];
    string name(pop(s, '='));
    check(!s.empty() && names.insert(name).second,
          "duplicate or missing label");
    audit.extra(name, string(s));
  }
  audit.report();
  equivalents(audit);
} catch (const exception &e) {
  cerr << e.what() << '\n';
  return 1;
}
