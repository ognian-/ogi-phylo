#pragma once
// Research reader for a frozen full fit, two-part joint fit or R12 export.
// Restrict inputs deliberately to one completed frame. An unsupported
// trajectory is an error, never a set of zero payments.
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <numeric>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace partner {
using namespace std;
using View = string_view;
using Vec = vector<double>;
inline void check(bool valid, const string &msg) {
  if (!valid)
    throw runtime_error(msg);
}
template <class T = int> T num(View s) {
  T n{};
  auto r = from_chars(s.data(), s.data() + s.size(), n);
  if (r.ec != errc{} || r.ptr != s.data() + s.size())
    throw runtime_error("invalid number " + string(s));
  return n;
}
inline View pop(View &s, char sep) {
  auto k = s.find(sep);
  auto t = s.substr(0, k);
  s = k == View::npos ? View{} : s.substr(k + 1);
  return t;
}
inline vector<View> split(View line, char sep) {
  vector<View> v;
  while (!line.empty())
    v.push_back(pop(line, sep));
  return v;
}
inline double fraction(View a, View b) {
  auto q = num<uint64_t>(b);
  check(q != 0, "zero denominator");
  return double(num<uint64_t>(a)) / q;
}

struct Row {
  int kind{-1};
  uint64_t index{}, rhs{}, div{};
  vector<pair<int, int64_t>> cells;
  vector<pair<int, uint64_t>> deps;
  bool operator==(const Row &) const = default;
  bool auxiliary(int sites) const {
    return any_of(cells.begin(), cells.end(),
                  [&](auto p) { return p.first >= sites; });
  }
  string family(int sites) const {
    if (kind == 14)
      return auxiliary(sites) ? "cut_occ" : "cut_site";
    if (kind == 3)
      return "incidence";
    if (kind == 2)
      return "bridge";
    return auxiliary(sites) ? "other_occ" : "site";
  }
};
struct Block {
  int first{}, count{};
  vector<int> sites;
  bool operator==(const Block &) const = default;
};
struct Bank {
  int sites{}, columns{}, np{};
  string proof;
  vector<Row> rows;
  vector<Block> blocks;
  vector<int> owner; // local site or occurrence -> owning block, if any
  vector<int> fanout;
  Vec initial, paid, dual, residual;
  int row(View rid) const {
    check(rid.size() > 1 && (rid[0] == 'p' || rid[0] == 'g'), "row key");
    auto i = num<unsigned>(rid.substr(1));
    check(rid[0] == 'p' ? i < unsigned(np) : i < rows.size() - np,
          "unknown row");
    return rid[0] == 'p' ? int(i) : np + int(i);
  }
  string id(int i) const {
    return (i < np ? "p" : "g") + to_string(i < np ? i : i - np);
  }
  void prepare(int s, const vector<View> &t) {
    check(columns == 0 && t.size() == 6, "duplicate part");
    proof = t[2];
    sites = s;
    columns = num(t[3]);
    np = num(t[4]);
    int cuts = num(t[5]);
    check(np > 0 && np <= 2000000 && cuts >= 0 && cuts <= 2000000 &&
              columns >= s && columns <= 2000000,
          "invalid bank extent");
    rows.resize(np + cuts);
    initial.resize(rows.size());
    paid.resize(rows.size());
    owner.assign(columns, -1);
    fanout.resize(rows.size());
    dual.assign(columns, numeric_limits<double>::quiet_NaN());
    residual = dual;
  }
  void block(const vector<View> &t) {
    check(t.size() == 6 && num(t[2]) == int(blocks.size()), "unordered blocks");
    Block b;
    b.first = num(t[3]);
    b.count = num(t[4]);
    check(b.first >= sites && b.count > 0 && b.count <= columns - b.first,
          "bad occurrence range");
    auto put = [&](int j) {
      check(owner.at(j) == -1, "overlap");
      owner[j] = blocks.size();
    };
    for (int j = b.first; j < b.first + b.count; ++j)
      put(j);
    for (auto x : split(t[5], ',')) {
      int j = num(x) - 1;
      check(j >= 0 && j < sites, "site out of range");
      b.sites.push_back(j);
      put(j);
    }
    check(!b.sites.empty(), "empty block");
    sort(b.sites.begin(), b.sites.end());
    blocks.push_back(move(b));
  }
  void recipe(const vector<View> &t) {
    check(t.size() == 11 && t[1] == "-1", "unexpected appended recipe");
    int i = row(t[3]);
    auto &r = rows[i];
    check(r.kind < 0, "duplicate row");
    r.kind = num(t[4]);
    r.index = num<uint64_t>(t[5]);
    r.rhs = num<uint64_t>(t[6]);
    r.div = num<uint64_t>(t[7]);
    check(r.kind >= 0 && r.kind <= 14 && ((r.kind == 14) == (i >= np)) &&
              r.div > 0 && (r.kind != 14 || r.index >= 2),
          "row kind/divisor");
    auto pairs = [&](View v, auto put) {
      if (v == "-")
        return;
      while (!v.empty()) {
        auto z = pop(v, ',');
        auto j = pop(z, ':');
        put(j, z);
      }
    };
    pairs(t[8], [&](View j, View v) {
      auto a = num(j);
      auto c = num<int64_t>(v);
      if (a < 0 || a >= columns || !c)
        throw runtime_error("bad coefficient");
      r.cells.emplace_back(a, c);
    });
    sort(r.cells.begin(), r.cells.end());
    if (i >= np) {
      pairs(t[9], [&](View j, View v) {
        int a = row(j);
        auto c = num<uint64_t>(v);
        check(a < np && c > 0, "bad cut dependency");
        r.deps.emplace_back(a, c);
        ++fanout[a];
      });
      sort(r.deps.begin(), r.deps.end());
      check(!r.deps.empty(), "missing cut inputs");
    }
  }
  Vec ingredients(const Vec &w) const {
    Vec ans(rows.size());
    for (size_t i = np; i < rows.size(); ++i)
      if (w[i] > 0)
        for (auto [j, k] : rows[i].deps)
          ans[j] += w[i] * k / rows[i].index;
    return ans;
  }
  // Existing primitives precede all cuts. New primitives shift old cuts.
  int later(int i, const Bank &other) const {
    return i < np ? i : i + other.np - np;
  }
  void match(const Bank &after, bool same) const {
    check(sites == after.sites && columns == after.columns &&
              blocks == after.blocks,
          "partition drift");
    check(np <= after.np && rows.size() - np <= after.rows.size() - after.np,
          "truncated ancestor");
    if (same)
      check(rows.size() == after.rows.size() && proof == after.proof &&
                initial == after.initial,
            "changed partner input");
    for (size_t i = 0; i < rows.size(); ++i)
      if (!(rows[i] == after.rows[later(i, after)]))
        throw runtime_error("changed inequality or cut " + id(i));
  }
};

struct Record {
  string obs, ref, mode;
  int sites{}, parts{};
  uint64_t leaves{}, base{}, work{}, pivots{};
  double den{};
  bool converged{};
  array<Bank, 2> side;
  explicit Record(const string &path) {
    ifstream in(path);
    check(in.good(), "missing " + path);
    string line;
    bool ended = false, fit = false;
    int lineno = 0;
    try {
      while (getline(in, line)) {
        ++lineno;
        auto t = split(line, '\t');
        check(!t.empty() && !ended, "trailing data");
        const auto key = t[0];
        if (lineno == 1) {
          check(key == "H" && t.size() == 9 && t[1] == "1", "unknown header");
          mode = t[2];
          obs = t[3];
          ref = t[4];
          sites = num(t[5]);
          leaves = num<uint64_t>(t[6]);
          base = num<uint64_t>(t[7]);
          parts = num(t[8]);
          check(sites > 0 && parts == (mode == "joint" ? 2 : 1) &&
                    (mode == "joint" || mode == "full" || mode == "archive"),
                "mode");
          continue;
        }
        if (key == "E") {
          check(t.size() == 2 && num(t[1]) == (mode == "archive" ? 0 : 1),
                "frame count");
          ended = true;
          continue;
        }
        if (key == "F") {
          check(!fit && t.size() == 11 && t[1] == "0" && num(t[10]) == parts,
                "unexpected fit frame");
          fit = true;
          work = num<uint64_t>(t[2]);
          pivots = num<uint64_t>(t[3]);
          converged = t[5] == "1" && t[6] == "0";
          den = double(num<uint64_t>(t[8]));
          check(den > 0, "zero scale");
          continue;
        }
        int k = num(t.at(key == "R" || key == "M" || key == "D" ? 2 : 1));
        check(k >= 0 && k < parts, "unknown part");
        auto &b = side[k];
        if (key == "P")
          b.prepare(sites, t);
        else if (key == "B")
          b.block(t);
        else if (key == "R")
          b.recipe(t);
        else if (key == "M") {
          check(t.size() == 6 && t[1] == (fit ? "0" : "-1"), "invalid slate");
          double &a = (t[1] == "-1" ? b.initial : b.paid)[b.row(t[3])];
          check(a == 0, "duplicate payment");
          a = fraction(t[4], t[5]);
          check(a > 0, "empty payment");
        } else if (key == "D") {
          check(t.size() == 6 && fit && t[1] == "0", "invalid dual frame");
          int j = num(t[3]);
          check(!isfinite(b.dual.at(j)), "duplicate price");
          b.dual[j] = bit_cast<double>(num<uint64_t>(t[4]));
          b.residual[j] = double(num<uint64_t>(t[5])) / den;
          check(isfinite(b.dual[j]) && b.dual[j] >= -1e-4,
                "non-finite or negative cover");
        } else if (key != "W")
          throw runtime_error("unknown record " + string(key));
      }
      check(ended && (fit == (mode != "archive")), "unterminated history");
      for (int k = 0; k < parts; ++k) {
        auto &b = side[k];
        check(b.np > 0, "missing bank");
        for (auto &row : b.rows)
          check(row.kind != -1, "missing recipe");
        for (int j = sites; j < b.columns; ++j)
          check(b.owner[j] >= 0, "unknown occurrence");
        if (mode == "archive")
          b.paid = b.initial;
        else {
          if (k)
            for (int j = 0; j < sites; ++j) {
              b.dual[j] = side[0].dual[j];
              b.residual[j] = side[0].residual[j];
            }
          for (auto x : b.dual)
            check(isfinite(x), "missing price");
        }
      }
      verify_load();
    } catch (const exception &e) {
      throw runtime_error(path + ":" + to_string(lineno) + " " + e.what());
    }
  }
  void verify_load() const {
    array<Vec, 2> loads;
    for (int k = 0; k < parts; ++k) {
      auto &b = side[k];
      loads[k].resize(b.columns);
      for (size_t i = 0; i < b.rows.size(); ++i)
        if (b.paid[i] > 0)
          for (auto [j, z] : b.rows[i].cells)
            loads[k][j] += b.paid[i] * z / b.rows[i].div;
    }
    for (int k = 0; k < parts; ++k)
      for (int j = k ? sites : 0; j < side[k].columns; ++j) {
        double slack = (j < sites ? 1. : 0.) - loads[k][j] -
                       (j < sites && parts == 2 ? loads[1][j] : 0.);
        if (slack < -1e-5 ||
            (mode != "archive" && abs(slack - side[k].residual[j]) > 1e-5))
          throw runtime_error("mismatched residual at " + to_string(k) + "/" +
                              to_string(j));
      }
  }
  void same_data(const Record &other) const {
    check(obs == other.obs && ref == other.ref && sites == other.sites &&
              leaves == other.leaves && base == other.base,
          "incompatible dataset");
  }
};
} // namespace partner
