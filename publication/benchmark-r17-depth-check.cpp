// Fixed-menu metrology only. This utility runs after native proof replay.
#include "benchmark-r15-forecast-cover.hpp"

namespace discover {
void compare(const string& id, const string& history, const string& previous) {
  Reader trial, full, direct;
  trial.append(history, id, "live");
  full.append(previous + "/" + id + "/4-all/run/HISTORY.tsv", id, "full");
  direct.append(previous + "/" + id + "/4-direct/run/HISTORY.tsv", id, "direct");
  auto same_input = [&](const Reader& old) {
    check(trial.obs == old.obs && trial.reference == old.reference && trial.tips == old.tips &&
          trial.base == old.base, "changed trial identity");
  };
  auto same_fit = [&](const Frame& a, const Frame& b) {
    a.b.match(b.b, true);
    check(a.b.dual == b.b.dual && a.b.paid == b.b.paid && a.n == b.n && a.d == b.d &&
          a.pivots == b.pivots && a.converged && b.converged, "changed control fit");
  };
  same_input(full);
  same_input(direct);
  check(trial.frames.size() == 3 && full.frames.size() == 2 && direct.frames.size() == 2,
        "unexpected trajectory");
  auto& start = trial.frames[0];
  auto& limited = trial.frames[1];
  auto& live = trial.frames[2];
  auto& target = full.frames[1];
  same_fit(start, full.frames[0]);
  same_fit(start, direct.frames[0]);
  same_fit(limited, direct.frames[1]);
  if (id == "d3") {
    Reader reopened;
    reopened.append(previous + "/supplement/run/HISTORY.tsv", id, "reopened");
    same_input(reopened);
    auto& old = reopened.frames.at(0);
    check(reopened.frames.size() == 1 && old.b.rows == live.b.rows, "different supplemental bank");
    old.b.match(live.b, false);
    cap(old, reopened.base, repair(old.b));
  }
  check(live.converged && target.converged, "incomplete pricing");
  auto x = repair(start.b), y = repair(limited.b), z = repair(live.b);
  auto upper = cap(target, full.base, repair(target.b));
  cap(start, trial.base, x);
  auto before = cap(limited, trial.base, y);
  auto after = cap(live, trial.base, z);
  check(Wide(live.n) * scale <= Wide(upper) * live.d, "live packing above full cap");
  auto first = start.b.np, second = limited.b.np;
  auto& menu = target.b;
  check(second == first + 64 && menu.np > second, "short direct batch");
  Ids order;
  set<Key> keys;
  for (int i = first; i < menu.np; ++i) {
    check(keys.insert(normalized(menu.rows[i])).second, "duplicate menu equality");
    order.push_back(i);
  }
  stable_sort(order.begin(), order.end(), [&](int a, int b) {
    return deficit(menu.rows[a], x) > deficit(menu.rows[b], x);
  });
  set<int> direct64(order.begin(), order.begin() + 64);
  int a = first, b = second, paid = 0, direct_paid = 0, retained = 0;
  int matched = 0, late = 0, missed = 0, escaped = 0, also_paid = 0;
  T peak = 0;
  for (int i = first; i < menu.np; ++i) {
    auto& row = menu.rows[i];
    int j = -1;
    if (direct64.count(i)) {
      j = a++;
      check(limited.b.rows[j] == row, "different direct ranking");
      direct_paid += limited.b.paid[j] > 0;
      retained += limited.b.paid[j] > 0 && live.b.paid[j] > 0;
      late += !limited.b.paid[j] && live.b.paid[j] > 0;
    } else if (deficit(row, y) > 0) {
      j = b++;
      check(j < live.b.np && live.b.rows[j] == row, "changed supplemental selection or order");
      paid += live.b.paid[j] > 0;
    } else {
      auto gap = deficit(row, z);
      escaped += gap > 0;
      peak = max(peak, gap);
      missed += menu.paid[i] > 0;
    }
    if (j >= 0 && menu.paid[i] > 0) {
      ++matched;
      also_paid += live.b.paid[j] > 0;
    }
  }
  check(a == second && b == live.b.np, "unexpected new rows");
  cout << id << '\t' << menu.np - first << '\t' << menu.np - second << '\t' << b - second
       << '\t' << paid << '\t' << direct_paid << '\t' << retained << '\t' << late
       << '\t' << matched << '\t' << also_paid << '\t' << missed << '\t' << escaped
       << '\t' << peak << '\t' << before << '\t' << after << '\t' << upper << '\t' << scale
       << '\t' << limited.work << '\t' << live.work << '\t' << live.pivots
       << '\t' << live.n << '\t' << live.d << '\t' << live.lower << '\n';
}
}
int main(int argc, char **argv) try {
  using namespace discover;
  check(argc == 4, "usage: audit CASE HISTORY R16_DEPTH");
  compare(argv[1], argv[2], argv[3]);
  return 0;
} catch (const std::exception& e) {
  std::cerr << "depth audit: " << e.what() << '\n';
  return 1;
}
