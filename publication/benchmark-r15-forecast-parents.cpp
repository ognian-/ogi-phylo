// Ex post block-set associations; these do not identify generation events.
#include "benchmark-r14-forecast-reader.hpp"
namespace lineage {
using namespace growth;
using Ids = vector<int>;
Ids blocks(const Bank &b, int i) {
  Ids v;
  for (auto [j, k] : b.rows[i].cells) {
    check(j >= b.sites && b.owner[j] >= 0, "foreign occurrence");
    v.push_back(b.owner[j]);
  }
  sort(v.begin(), v.end());
  v.erase(unique(v.begin(), v.end()), v.end());
  return v;
}
string list(const Ids &s) {
  string r;
  for (auto i : s)
    r += (r.empty() ? "" : ",") + to_string(i);
  return r.empty() ? "-" : r;
}
Ids absent(const Ids &a, const Ids &b) {
  Ids z;
  set_difference(a.begin(), a.end(), b.begin(), b.end(), back_inserter(z));
  return z;
}
struct Sources {
  map<Ids, int> groups;
  set<Ids> incidence;
  set<int> seen, active;
  size_t parents{}, widest{};
  Sources(const Bank &b, bool all) {
    auto u = b.ingredients(b.paid);
    for (int i = 0; i < b.np; ++i) {
      auto &r = b.rows[i];
      if (r.kind != 3 || (!all && !b.paid[i] && !u[i]))
        continue;
      auto g = blocks(b, i);
      if (g.size() > 16)
        continue;
      groups.try_emplace(g, i);
      widest = max(widest, g.size());
      ++parents;
      seen.insert(g.begin(), g.end());
      for (auto [j, k] : r.cells)
        active.insert(j);
      incidence.insert(support(r));
    }
  }
  void report(const string &scope, const Bank &b, int row) const {
    auto t = blocks(b, row), a = support(b.rows[row]);
    vector<Ids> proper;
    int near = -1, gap = 1000, one = 0, two = 0, pairs = 0, u = -1, v = -1,
        matched = 0, best = -1;
    Ids missing, needed, added, predecessors;
    for (auto i : t)
      if (!seen.count(i))
        missing.push_back(i);
    for (auto i : a)
      if (!active.count(i))
        needed.push_back(i);
    for (auto &[p, j] : groups) {
      auto q = absent(t, p);
      int distance = int(q.size() + p.size() + q.size() - t.size());
      if (distance < gap) {
        gap = distance;
        near = j;
      }
      if (p.size() < t.size() &&
          includes(t.begin(), t.end(), p.begin(), p.end())) {
        proper.push_back(p);
        if (q.size() == 1) {
          added.push_back(q.front());
          predecessors.push_back(j);
        }
        one += q.size() == 1;
        two += q.size() == 2;
      }
    }
    for (size_t i = 0; i < proper.size(); ++i)
      for (size_t j = 0; j < i; ++j) {
        auto &p = proper[i], &q = proper[j];
        if (p.size() + q.size() <= t.size() || !absent(absent(t, p), q).empty())
          continue;
        if (!pairs) {
          u = groups.at(p);
          v = groups.at(q);
        }
        ++pairs;
      }
    if (near >= 0) {
      auto &p = b.rows[near];
      auto z = support(p);
      matched = int(a.size() - absent(a, z).size());
      best = near;
    }
    auto id = [&](int i) { return i < 0 ? string("-") : b.id(i); };
    cout << b.id(row) << '\t' << scope << '\t' << parents << '\t'
         << groups.size() << '\t' << widest << '\t' << list(t) << '\t'
         << t.size() << '\t' << list(missing) << '\t' << a.size() << '\t'
         << needed.size() << '\t' << incidence.count(a) << '\t'
         << groups.count(t) << '\t' << id(best) << '\t' << gap << '\t'
         << matched << '\t' << one << '\t' << two << '\t' << pairs << '\t'
         << id(u) << '\t' << id(v) << '\t' << list(predecessors) << '\t'
         << list(added) << '\t' << list(needed) << '\n';
  }
};
} // namespace lineage
int main(int argc, char **argv) try {
  using namespace lineage;
  check(argc == 2, "usage: parents HISTORY");
  Reader r;
  r.append(argv[1], "d4", "follow");
  check(r.frames.size() == 5, "expected four growth rounds");
  auto &opening = r.frames[0].b, &pre = r.frames[3].b, &final = r.frames[4].b;
  Sources f0(opening, false), f3(pre, false), catalog(opening, true);
  cout
      << "row\tscope\tparents\tgroups\twidest\tblocks\twidth\tunseen_"
         "blocks\toccurrences\tunseen_occurrences\tidentical_"
         "columns\tidentical_group\tnearest\tdistance\tshared_occurrences\tone_"
         "smaller\ttwo_smaller\toverlapping_unions\tparent1\tparent2\t"
         "predecessor_ids\tadded_blocks\tmissing_columns\n";
  int count = 0;
  for (int i = pre.np; i < final.np; ++i)
    if (final.paid[i]) {
      check(final.rows[i].kind == 3, "unexpected paid shape");
      f0.report("F0-active", final, i);
      f3.report("F3-active", final, i);
      catalog.report("F0-all", final, i);
      ++count;
    }
  check(count == 21, "changed cohort");
  return 0;
} catch (const std::exception &e) {
  std::cerr << "parents: " << e.what() << '\n';
  return 1;
}
