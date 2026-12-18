#pragma once
// Full-price append histories only. Separate primitive and cut ordinals
// survive growth. Each frame is reconstructed solely from its prefix.
#include "benchmark-r13-forecast-data.hpp"
#include <tuple>

namespace growth {
using namespace partner;
using I = uint64_t;
using Wide = __int128_t;
struct Frame {
  Bank b;
  int t{-1};
  bool converged{};
  I n{}, d{}, lower{}, work{}, pivots{};
  string path, epoch, arm;
  // A new transaction first reopens a checked slate. Its payments
  // count as observations even when a degenerate refit changes support.
  bool reopened() const { return t == 0; }
};

struct Reader {
  string obs, reference;
  I base{}, tips{};
  int sites{};
  vector<Frame> frames;
  void append(const string &path, const string &epoch, const string &arm) {
    ifstream in(path);
    check(in.good(), "missing " + path);
    Frame f;
    f.path = path;
    f.epoch = epoch;
    f.arm = arm;
    string line;
    int lineno = 0;
    bool ended = false, prepared = false;
    vector<string> added, payments, prices;
    auto finish = [&]() {
      check(prepared && f.t >= 0, "missing fit");
      auto &b = f.b;
      int extra = 0;
      for (auto &text : added) {
        auto parts = split(text, '\t');
        if (parts.at(3).starts_with("p"))
          ++extra;
      }
      check(added.size() + b.rows.size() <= 4000000,
            "unexpected catalogue growth");
      if (!added.empty()) {
        int old = b.rows.size();
        b.rows.resize(old + added.size());
        if (extra) {
          move_backward(b.rows.begin() + b.np, b.rows.begin() + old,
                        b.rows.begin() + old + extra);
          for (int i = b.np; i < b.np + extra; ++i)
            b.rows[i] = Row{};
        }
        b.np += extra;
        b.fanout.resize(b.rows.size());
        for (auto &text : added) {
          auto t = split(text, '\t');
          t[1] = "-1"; // The frame and side were already checked at intake.
          b.recipe(t);
        }
      }
      added.clear();
      for (auto &r : b.rows)
        check(r.kind >= 0 && !r.cells.empty(), "missing row");
      check(b.columns >= sites && b.np > 0, "empty bank");
      for (int j = sites; j < b.columns; ++j)
        check(b.owner[j] >= 0, "unknown occurrence");
      b.paid.assign(b.rows.size(), 0);
      if (f.t)
        b.initial.clear();
      b.dual.assign(b.columns, numeric_limits<double>::quiet_NaN());
      b.residual = b.dual;
      vector<Wide> load(b.columns);
      Wide sum = Wide(base) * f.d;
      for (auto &text : payments) {
        auto t = split(text, '\t');
        int i = b.row(t[3]);
        auto &row = b.rows[i];
        I n = num<I>(t[4]), d = num<I>(t[5]);
        check(n && d && b.paid[i] == 0 && n <= INT64_MAX,
              "invalid or duplicate payment");
        Wide units = Wide(n) * f.d;
        check(units % d == 0 && units / d <= INT64_MAX &&
                  units / d % row.div == 0,
              "unrepresentable mass");
        units = units / d / row.div;
        b.paid[i] = double(n) / d;
        sum += units * row.rhs;
        for (auto [j, c] : row.cells)
          load[j] += units * c;
      }
      payments.clear();
      check(sum == f.n, "reported charge mismatch");
      for (auto &text : prices) {
        auto t = split(text, '\t');
        int j = num(t[3]);
        check(!isfinite(b.dual.at(j)), "duplicate price");
        b.dual[j] = bit_cast<double>(num<I>(t[4]));
        I residual = num<I>(t[5]);
        check(load[j] + residual == (j < sites ? f.d : 0),
              "wrong signed residual");
        b.residual[j] = double(residual) / f.d;
      }
      prices.clear();
      for (auto x : b.dual)
        check(isfinite(x) && x >= -1.e-4, "missing or negative price");
      if (!frames.empty())
        frames.back().b.match(b, false);
      frames.push_back(move(f));
    };
    try {
      while (getline(in, line)) {
        ++lineno;
        auto t = split(line, '\t');
        check(!t.empty() && !ended, "trailing data");
        auto key = t[0];
        if (lineno == 1) {
          check(key == "H" && t.size() == 9 && t[1] == "1" && t[2] == "full" &&
                    t[8] == "1",
                "need single-bank full history");
          if (obs.empty()) {
            obs = t[3];
            reference = t[4];
            sites = num(t[5]);
            tips = num<I>(t[6]);
            base = num<I>(t[7]);
          }
          check(sites > 0 && obs == t[3] && reference == t[4] &&
                    sites == num(t[5]) && tips == num<I>(t[6]) &&
                    base == num<I>(t[7]),
                "dataset changed");
        } else if (key == "P") {
          check(f.t < 0 && t.at(1) == "0" && !prepared, "unexpected partition");
          f.b.prepare(sites, t);
          prepared = true;
        } else if (key == "B") {
          check(f.t < 0 && prepared && t.at(1) == "0", "unexpected block");
          f.b.block(t);
        } else if (key == "F") {
          int index = f.t + 1;
          check(t.size() == 11 && num(t[1]) == index && t[10] == "1",
                "fit index");
          if (f.t >= 0) {
            finish();
            f = Frame{};
            f.path = path;
            f.epoch = epoch;
            f.arm = arm;
            f.b = frames.back().b;
          }
          f.t = index;
          f.work = num<I>(t[2]);
          f.pivots = num<I>(t[3]);
          f.converged = t[5] == "1" && t[6] == "0";
          f.n = num<I>(t[7]);
          f.d = num<I>(t[8]);
          f.lower = num<I>(t[9]);
          check(f.d > 0 && f.d <= INT64_MAX &&
                    (Wide(f.n) + f.d - 1) / f.d == f.lower,
                "invalid objective ceiling");
        } else if (key == "R" || key == "M" || key == "D") {
          check(t.size() == (key == "R" ? 11 : 6) && prepared &&
                    num(t[1]) == f.t && t[2] == "0",
                "invalid frame or side");
          if (key == "R") {
            if (f.t < 0)
              f.b.recipe(t);
            else {
              check(f.t > 0, "unexpected opening insert");
              added.push_back(line);
            }
          } else if (key == "M") {
            if (f.t < 0) {
              auto &v = f.b.initial[f.b.row(t[3])];
              check(!v, "duplicate opening payment");
              v = fraction(t[4], t[5]);
              check(v > 0, "nonpositive payment");
            } else
              payments.push_back(line);
          } else {
            check(f.t >= 0, "price before fit");
            prices.push_back(line);
          }
        } else if (key == "E") {
          check(t.size() == 2 && f.t >= 0 && num(t[1]) == f.t + 1,
                "wrong frame count");
          finish();
          ended = true;
        } else
          check(key == "W" && f.t == -1 && t.at(1) == "0",
                "unsupported history record");
      }
      check(ended, "truncated history");
    } catch (const exception &e) {
      throw runtime_error(path + ":" + to_string(lineno) + " " + e.what());
    }
  }
};

// Alias an inequality by its normalized signed coefficients and RHS in
// the fixed block coordinates. Provenance and label names can differ.
using Key = tuple<I, I, vector<pair<int, int64_t>>>;
inline Key normalized(const Row &r) {
  auto cells = r.cells;
  I g = gcd(r.rhs, r.div);
  for (auto [j, v] : cells)
    g = gcd(g, v < 0 ? 0 - I(v) : I(v));
  check(g && g <= I(INT64_MAX), "invalid normalization");
  for (auto &p : cells)
    p.second /= int64_t(g);
  return {r.rhs / g, r.div / g, move(cells)};
}
using Ids = vector<int>;
inline Ids support(const Row &r) {
  Ids v;
  for (auto [j, z] : r.cells)
    v.push_back(j);
  return v;
}

struct Slate {
  Vec direct, use;
  // Aggregate aliases on the prefix on which they existed.
  Slate(const Bank &b, const Ids &key, int n, const Vec &mass)
      : direct(n), use(n) {
    auto u = b.ingredients(mass);
    for (size_t i = 0; i < key.size(); ++i) {
      direct[key[i]] += mass[i];
      use[key[i]] += u[i];
    }
  }
};
struct Memory {
  bool paid{}, used{};
  int born{}, last{-1}, num_paid{};
  double peak{}, peak_use{};
  void observe(const Slate &v, int i, int step, bool priced) {
    if (v.direct[i] > 0) {
      paid = true;
      last = step;
      num_paid += priced;
      peak = max(peak, v.direct[i]);
    }
    if (v.use[i] > 0) {
      used = true;
      peak_use = max(peak_use, v.use[i]);
    }
  }
};
struct Index {
  map<Key, int> ids;
  vector<Memory> history;
  set<Ids> supports, active;
  vector<Ids> columns;
  Ids add(const Bank &b, int step) {
    Ids result;
    for (auto &r : b.rows) {
      auto [it, fresh] = ids.emplace(normalized(r), int(ids.size()));
      if (fresh) {
        history.push_back(Memory{.born = step});
        columns.push_back(support(r));
        supports.insert(columns.back());
      }
      result.push_back(it->second);
    }
    return result;
  }
  void observe(const Slate &v, int step, bool priced) {
    for (size_t i = 0; i < history.size(); ++i) {
      history[i].observe(v, i, step, priced);
      if (v.direct[i] > 0 || v.use[i] > 0)
        active.insert(columns[i]);
    }
  }
  int size() const { return int(history.size()); }
};
} // namespace growth
