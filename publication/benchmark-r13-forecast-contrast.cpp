// A descriptive paired comparison for d4. Two old parents, two ways of
// sharing columns. This audit never supplies data to the forecast.
#include "benchmark-r13-forecast-features.hpp"
#include <tuple>

namespace partner {
struct Usage {
  bool direct{}, indirect{};
  void add(double paid, double used) {
    direct |= paid > 0;
    indirect |= used > 0;
  }
  bool has(bool support) const { return direct || (support && indirect); }
};
struct Comparison {
  Usage old, solo, joint, merged;
};
struct Counts {
  size_t total{}, old{}, solo{}, eligible{}, joint{}, merged{}, both{};
  void add(const Comparison &c, bool support) {
    ++total;
    old += c.old.has(support);
    solo += c.solo.has(support);
    if (c.old.has(support) || c.solo.has(support))
      return;
    ++eligible;
    joint += c.joint.has(support);
    merged += c.merged.has(support);
    both += c.joint.has(support) && c.merged.has(support);
  }
};
// Equal normalized signed inequalities after projecting the two banks to
// the common B column system. This quotient does not identify private
// variables during the actual joint solve.
using Key = tuple<uint64_t, uint64_t, vector<pair<int, int64_t>>>;
Key canonical(Row r) {
  uint64_t g = gcd(r.rhs, r.div);
  for (auto [j, v] : r.cells)
    g = gcd(g, v < 0 ? 0 - uint64_t(v) : uint64_t(v));
  check(g && g <= uint64_t(INT64_MAX), "invalid row scale");
  for (auto &cell : r.cells)
    cell.second /= int64_t(g);
  return {r.rhs / g, r.div / g, move(r.cells)};
}
void audit(const string &legacy, const string &panel) {
  auto full = [&](const string &name) {
    return Record(panel + "/d4/" + name + "/HISTORY.tsv");
  };
  auto A = full("a"), B = full("b"), J = full("ab");
  auto M = Record(legacy + "/d4combined.tsv");
  auto &a = A.side[0];
  auto &b = B.side[0];
  auto &m = M.side[0];
  for (auto source : {&B, &J, &M})
    A.same_data(*source);
  check(A.mode == "full" && B.mode == "full" && J.mode == "joint" &&
            M.mode == "archive",
        "input modes");
  Record(legacy + "/d4late.tsv").side[0].match(a, true);
  Record(legacy + "/d4integrated.tsv").side[0].match(b, true);
  a.match(J.side[0], true);
  b.match(J.side[1], true);
  b.match(m, false);
  Alignment map(a, Profile(a), b, Profile(b));
  check(a.columns == b.columns && map.blocks == int(a.blocks.size()) &&
            a.blocks.size() == b.blocks.size(),
        "unmatched partitions");
  check(a.np + b.np == m.np && a.rows.size() + b.rows.size() == m.rows.size(),
        "expected exact concatenation");
  auto Mused = m.ingredients(m.paid);
  set<Key> existing;
  for (auto &r : b.rows)
    existing.insert(canonical(r));
  std::map<Key, Comparison> combined;
  std::map<pair<string, string>, Counts> counts;
  auto tally = [&](const string &scope, const Comparison &c) {
    counts[{scope, "payment"}].add(c, false);
    counts[{scope, "support"}].add(c, true);
  };
  for (int k = 0; k < 2; ++k) {
    auto &p = k ? b : a;
    auto &q = J.side[k];
    auto old = p.ingredients(p.initial), solo = p.ingredients(p.paid),
         joint = q.ingredients(q.paid);
    string side = k ? "B" : "A";
    for (size_t i = 0; i < p.rows.size(); ++i) {
      bool primitive = int(i) < p.np;
      auto r = p.rows[i];
      size_t j = p.later(i, m);
      if (!k) {
        for (auto &cell : r.cells)
          cell.first = map.col.at(cell.first);
        sort(r.cells.begin(), r.cells.end());
        for (auto &dep : r.deps)
          dep.first += b.np;
        j += primitive ? b.np : b.rows.size() - b.np;
      }
      auto &expected = m.rows.at(j);
      check(r.cells == expected.cells && r.div == expected.div &&
                r.rhs == expected.rhs && r.deps == expected.deps &&
                (primitive || r.index == expected.index),
            "changed column or cut at " + side + " " + p.id(i));
      auto key = canonical(r);
      auto merge = [&](Comparison &c) {
        c.old.add(p.initial[i], old[i]);
        c.solo.add(p.paid[i], solo[i]);
        c.joint.add(q.paid[i], joint[i]);
        c.merged.add(m.paid[j], Mused[j]);
      };
      merge(combined[key]);
      Comparison c;
      merge(c);
      tally(side, c);
      tally(side + "_" + r.family(a.sites), c);
      if (r.kind == 3 || r.kind == 4) {
        tally(side + "_shape_incidence", c);
        if (!k && !existing.contains(key))
          tally("A_unseen_shape_incidence", c);
      }
    }
  }
  for (auto &[key, c] : combined)
    tally("unique_projected_inequality", c);
  cout << "group\ttarget\trows\told_active\tsolo_active\tdormant_in_"
          "both\tjoint\ttransfer\tintersection\tunion\n";
  for (auto &[key, c] : counts)
    cout << key.first << '\t' << key.second << '\t' << c.total << '\t' << c.old
         << '\t' << c.solo << '\t' << c.eligible << '\t' << c.joint << '\t'
         << c.merged << '\t' << c.both << '\t' << c.joint + c.merged - c.both
         << '\n';
  check(cout.good(), "cannot write comparison");
}
} // namespace partner
int main(int argc, char **argv) try {
  partner::check(argc == 3, "usage: contrast LEGACY PANEL");
  partner::audit(argv[1], argv[2]);
  return 0;
} catch (const std::exception &e) {
  std::cerr << "contrast: " << e.what() << '\n';
  return 1;
}
