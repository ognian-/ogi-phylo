// Exhaust the Boolean cube between the two d1 payment assignments.
// Every intermediate point fixes all unchanged payments and uses only
// the two observed masses on each changed row. Re-evaluate the exact
// signed residual in every column touched by these changes.
#include "benchmark-r14-forecast-reader.hpp"
#include <bit>
using namespace growth;
using namespace std;

int main(int argc, char** argv) try {
  check(argc == 2, "usage: audit CONTROL/HISTORY.tsv");
  Reader control;
  control.append(argv[1], "d1", "control");
  check(control.frames.size() == 2, "opening and one fit required");
  const auto& a = control.frames.front();
  const auto& b = control.frames.back();
  check(a.d == 2 && b.d == 2 && a.converged && b.converged, "expected half-integer grid");
  a.b.match(b.b, false);
  const auto units = [](double x) {
    check(isfinite(x) && x >= 0 && x < 1e10 && x * 2 == floor(x * 2), "non-half-integral load");
    return int64_t(x * 2);
  };
  struct Change {
    string id;
    int64_t mass;
    const Row* row;
  };
  vector<Change> moves;
  set<int> touched;
  for (size_t j = 0; j < b.b.rows.size(); ++j) {
    int i = -1;
    if (int(j) < a.b.np) i = j;
    else if (int(j) >= b.b.np) i = int(j) + a.b.np - b.b.np;
    const auto delta = units(b.b.paid[j]) - (i < 0 ? 0 : units(a.b.paid[i]));
    if (!delta) continue;
    const auto& r = b.b.rows[j];
    check(r.div == 1, "changed row scale");
    moves.push_back({b.b.id(j), delta, &r});
    for (auto [k,v] : r.cells) touched.insert(k);
  }
  check(!moves.empty() && moves.size() <= 14, "unexpected neighborhood");
  const unsigned n = 1u << moves.size();
  struct Point {
    Wide value{};
    bool valid{};
    unsigned previous{}, width{100}, steps{100};
  };
  vector<Point> points(n);
  vector<Wide> slack(b.b.columns);
  unsigned feasible{}, ties{}, positive{};
  for (unsigned mask = 0; mask < n; ++mask) {
    auto& p = points[mask];
    p.value = a.n;
    for (int k : touched) slack[k] = units(a.b.residual[k]);
    for (size_t j = 0; j < moves.size(); ++j) if (mask & (1u << j)) {
      const auto& m = moves[j];
      p.value += Wide(m.mass) * m.row->rhs;
      for (auto [k, v] : m.row->cells) slack[k] -= Wide(m.mass) * v;
    }
    p.valid = all_of(touched.begin(), touched.end(), [&](int k){ return slack[k] >= 0; });
    if (!p.valid) continue;
    ++feasible;
    ties += p.value == a.n;
    positive += p.value > a.n;
    if (!mask) { p.width = p.steps = 0; continue; }
    for (unsigned sub = (mask - 1) & mask; ; sub = (sub - 1) & mask) {
      const auto& prev = points[sub];
      if (prev.valid && prev.value <= p.value) {
        const auto width = max(prev.width, unsigned(popcount(mask ^ sub)));
        if (width < p.width || (width == p.width && prev.steps + 1 < p.steps)) {
          p.previous = sub;
          p.steps = prev.steps + 1;
          p.width = width;
        }
      }
      if (!sub) break;
    }
  }
  const auto& last = points.back();
  check(last.valid && last.value == b.n && last.width < 100, "missing final packing");
  for (int k : touched) check(slack[k] == units(b.b.residual[k]), "target capacity");
  cout << "cube\tfeasible\tequal\tbetter\tmax_toggles\tstep\tmass_changes\tcharge_n\tcharge_d\n";
  vector<unsigned> chain;
  for (unsigned m = n - 1; m; m = points[m].previous) chain.push_back(m);
  reverse(chain.begin(), chain.end());
  for (auto m : chain) {
    const auto& p = points[m];
    cout << n << '\t' << feasible << '\t' << ties << '\t' << positive << '\t'
         << last.width << '\t' << p.steps << '\t';
    bool comma{};
    for (size_t i = 0; i < moves.size(); ++i) if ((m ^ p.previous) & (1u << i)) {
      const auto& v = moves[i];
      if (comma) cout << ',';
      cout << v.id << '=' << v.mass << "/2";
      comma = true;
    }
    cout << '\t' << uint64_t(p.value) << "\t2\n";
  }
} catch(const exception& e) {
  cerr<<e.what()<<'\n';
  return 1;
}
