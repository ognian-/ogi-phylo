// Retrospective opportunity analysis. Read completed full and restricted
// histories. No price, tie or row selected here affects a measured fit.
#include "benchmark-r15-forecast-cover.hpp"
namespace discover {
void compare(const string& id, const string& arm, const string& root) {
  Reader f, d;
  f.append(root + "/4-all/run/HISTORY.tsv", id, "all");
  d.append(root + "/" + arm + "/run/HISTORY.tsv", id, arm);
  check(f.frames.size() == 2 && d.frames.size() == 2, "need one frozen fit");
  auto& origin = f.frames[0].b;
  auto& end = f.frames[1];
  auto& smaller = d.frames[1];
  origin.match(d.frames[0].b, true);
  auto old = repair(origin);
  auto cover = repair(smaller.b);
  auto cost = cap(smaller, d.base, cover);
  auto x = repair(end.b);
  auto upper = cap(end, f.base, x);
  auto threshold = narrow(Wide(end.lower - 1) * scale);
  check(upper > threshold, "full cover below threshold");
  check(old.size() == cover.size(), "different columns");
  // For each private coordinate choose a site such that moving both
  // prices up equally preserves every existing inequality. Verify the
  // signed coefficient condition explicitly on the restricted bank.
  vector<int> site(origin.columns, -1);
  for (int j = origin.sites; j < origin.columns; ++j)
    site[j] = origin.blocks.at(origin.owner.at(j)).sites.at(0);
  for (auto& row : smaller.b.rows) {
    for (auto [j, a] : row.cells) {
      if (j < origin.sites) check(a > 0, "negative site");
      if (a >= 0) continue;
      auto k = lower_bound(row.cells.begin(), row.cells.end(), pair<int,T>{site[j], INT64_MIN});
      check(k != row.cells.end() && k->first == site[j] && Wide(k->second) + a >= 0, "no lift");
    }
  }
  set<Key> chosen;
  for (int i = origin.np; i < smaller.b.np; ++i) chosen.insert(normalized(smaller.b.rows[i]));
  Ids rest;
  Cost opening(end.b.np), gap(end.b.np);
  int paid = 0, violated = 0, live = 0;
  T maxgap = 0;
  for (int i = origin.np; i < end.b.np; ++i) {
    auto& r = end.b.rows[i];
    for (auto [j, a] : r.cells)
      check(j >= origin.sites && a == 1, "wrong incidence form");
    if (chosen.erase(normalized(r))) continue;
    opening[i] = deficit(r, old);
    gap[i] = deficit(r, cover);
    rest.push_back(i);
    paid += end.b.paid[i] > 0;
    violated += gap[i] > 0;
    live += gap[i] > 0 && end.b.paid[i] > 0;
    maxgap = max(maxgap, gap[i]);
  }
  check(chosen.empty() && rest.size() >= 64, "restricted membership");
  auto ranking = [&](const Cost& values) {
    auto order = rest;
    stable_sort(order.begin(), order.end(), [&](int a, int b) { return values[a] > values[b]; });
    return order;
  };
  auto before = ranking(opening), after = ranking(gap);
  // Interpolate to the charge just below the desired ceiling. Each
  // candidate still violated is a possible contributor. A successful
  // completion must add at least one such row. The second screen asks
  // which of them could possibly suffice as the sole addition.
  int needed = -1, solo = -1, supported = -1;
  if (cost <= threshold) {
    needed = solo = supported = 0;
    for (int i : rest) {
      auto z = deficit(end.b.rows[i],x);
      check(z <= 0, "full cover violation");
      Wide signal = Wide(upper - threshold) * gap[i] + Wide(threshold - cost) * z;
      if (signal <= 0) continue;
      ++needed;
      if (gap[i] > threshold - cost) {
        ++solo;
        supported += end.b.paid[i] > 0;
      }
    }
    check(needed > 0, "threshold contradicted");
  }
  auto recall = [&](const Ids& order, int n) {
    int hits = 0;
    for (int i = 0; i < n; ++i) hits += end.b.paid[order[i]] > 0;
    return hits;
  };
  // Any subset of k further rows has a feasible cover at cost no more
  // than the old charge plus its summed positive deficits. Thus the
  // sum of the k largest bounds *every* k-subset. No LP is needed.
  auto necessary = [&](Wide target, Wide denominator, bool strict) {
    Wide charge = cost;
    for (size_t i = 0; i <= after.size(); ++i) {
      if (charge * denominator > target * scale ||
          (!strict && charge * denominator == target * scale)) return int(i);
      if (i < after.size()) charge += max(T(0),gap[after[i]]);
    }
    throw runtime_error("cover contradicted packing");
  };
  cout << id << '\t' << arm << '\t' << rest.size() << '\t' << paid << '\t' << violated
       << '\t' << live << '\t' << maxgap << '\t' << scale << '\t'
       << necessary(end.lower - 1, 1, true) << '\t' << necessary(end.n, end.d, false)
       << '\t' << needed << '\t' << solo << '\t' << supported;
  for (int n : {8,16,32,64})
    cout << '\t' << recall(before,n) << '\t' << recall(after,n);
  cout << '\n';
}
}
int main(int argc, char **argv) try {
  using namespace discover;
  check(argc == 4, "usage: slack CASE ARM ROOT");
  compare(argv[1], argv[2], argv[3]);
} catch (const std::exception& e) {
  std::cerr << "depth slack: " << e.what() << '\n';
  return 1;
}
