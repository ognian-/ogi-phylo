// Independent metrology only. Neither this utility nor a sibling history
// participates in generating or pricing a candidate.
#include "benchmark-r15-forecast-cover.hpp"

namespace discover {
void compare(const string& id, const string& arm, const string& history,
             const string& reference, int floor) {
  Reader run;
  run.append(history, id, arm);
  const auto& opening = run.frames.front();
  const auto start = opening.b.np;
  const auto& final = run.frames.back();
  const auto& last = final.b;
  auto initial = repair(opening.b);
  int crossing = -1;
  I first_work = 0;
  auto lo = cap(opening, run.base, initial);
  for (const auto& frame : run.frames) {
    auto hi = cap(frame, run.base, repair(frame.b));
    int count = 0, arrivals = 0, late = 0;
    for (int i = start; i < frame.b.np; ++i) {
      auto& row = frame.b.rows[i];
      check(row.kind == 3 && row.div == 1 && row.index == row.rhs, "expected incidence");
      if (frame.b.paid[i] > 0) {
        ++count;
        if (i >= run.frames.at(frame.t - 1).b.np) ++arrivals;
        else if (!run.frames.at(frame.t - 1).b.paid[i]) ++late;
      }
    }
    if (frame.lower > I(floor) && crossing < 0) {
      crossing = frame.t;
      first_work = frame.work;
    }
    cout << id << '\t' << arm << '\t' << frame.t << '\t' << frame.work << '\t'
         << frame.pivots << '\t' << frame.n << '\t' << frame.d << '\t' << frame.lower
         << '\t' << hi << '\t' << scale << '\t' << frame.b.np - start << '\t' << count
         << '\t' << arrivals << '\t' << late << '\n';
  }
  int common = -1, shared_paid = -1, found_paid = -1, paid = 0;
  for (int i = start; i < last.np; ++i) paid += last.paid[i] > 0;
  if (reference != "-") {
    Reader all;
    all.append(reference, id, "4-all");
    auto& old = all.frames.front();
    auto& full = all.frames.back().b;
    old.b.match(opening.b, true);
    check(old.b.dual == opening.b.dual && old.b.paid == opening.b.paid &&
          old.n == opening.n && old.d == opening.d, "opening price or slate changed");
    vector<int> ranking;
    map<Key, int> pool;
    for (int i = start; i < full.np; ++i) {
      ranking.push_back(i);
      check(pool.emplace(normalized(full.rows[i]), i).second, "duplicate full inequality");
    }
    if (arm == "4-direct") {
      stable_sort(ranking.begin(), ranking.end(), [&](int i, int j) {
        return deficit(full.rows[i], initial) > deficit(full.rows[j], initial);
      });
    }
    bool restricted = arm == "4-first" || arm == "4-direct";
    if (restricted) {
      ranking.resize(min<size_t>(64, ranking.size()));
      sort(ranking.begin(), ranking.end());
      check(last.np - start == int(ranking.size()), "short restricted menu");
    }
    common = shared_paid = found_paid = 0;
    for (int i = start; i < last.np; ++i) {
      if (restricted) check(last.rows[i] == full.rows[ranking[i - start]], "wrong nominee or order");
      auto k = pool.find(normalized(last.rows[i]));
      if (k == pool.end()) continue;
      ++common;
      if (full.paid[k->second] > 0) {
        ++found_paid;
        shared_paid += last.paid[i] > 0;
      }
    }
  }
  cerr << id << '\t' << arm << '\t' << crossing << '\t' << first_work << '\t' << lo << '\t'
       << cap(final, run.base, repair(last)) << '\t' << scale << '\t' << last.np - start << '\t'
       << paid << '\t' << common << '\t' << found_paid << '\t' << shared_paid << '\n';
}
}
int main(int argc, char **argv) try {
  using namespace discover;
  check(argc == 6, "usage: check CASE ARM HISTORY FULL_OR_DASH FLOOR");
  compare(argv[1], argv[2], argv[3], argv[4], stoi(argv[5]));
} catch (const std::exception& e) {
  std::cerr << "depth audit: " << e.what() << '\n';
  return 1;
}
