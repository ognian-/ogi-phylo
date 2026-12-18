// Check finite-bank charges separately from the native proof replay.
// The two R16.4 d1 fits differ only by a primitive suffix. Compare every
// such inequality to both opening and repriced control covers.
#include "benchmark-r15-forecast-cover.hpp"
using namespace discover;
using namespace std;

int main(int argc, char** argv) try {
  const bool diagnostic = argc == 5 && string_view(argv[4]) == "--prefit";
  check(argc == 4 || diagnostic, "usage: audit CONTROL/HISTORY.tsv PORTABLE/HISTORY.tsv ROWS.tsv [--prefit]");
  Reader control, trial;
  control.append(argv[1], "d1", "control");
  trial.append(argv[2], "d1", "portable");
  check(control.obs == trial.obs && control.reference == trial.reference &&
        control.tips == trial.tips && control.base == trial.base &&
        control.frames.size() == 2 && trial.frames.size() == 2, "wrong histories");
  const auto& start = control.frames.front();
  const auto& other = trial.frames.front();
  const auto& plain = control.frames.back();
  const auto& final = trial.frames.back();
  start.b.match(other.b, true);
  plain.b.match(final.b, false);
  check(start.converged && other.converged && plain.converged && final.converged != diagnostic,
        "unexpected pricing status");
  if (diagnostic) check(final.n == start.n && final.d == start.d && final.b.dual == start.b.dual,
                        "not an unpriced extension");
  check(start.n == other.n && start.d == other.d && start.b.dual == other.b.dual &&
        start.b.paid == other.b.paid, "changed opening");
  const int count = final.b.np - plain.b.np;
  check(count >= 0 && count <= 64 &&
        plain.b.rows.size() + count == final.b.rows.size(), "unexpected menu size");
  const auto a = repair(start.b), b = repair(plain.b);
  const auto c = diagnostic ? b : repair(final.b);
  ofstream out(argv[3]);
  out << "row\twidth\tdebit\topening_gap_n\tcontrol_gap_n\tfinal_gap_n\tdenominator\tpaid\n";
  int initial{}, revised{}, both{}, tight{}, paid{};
  for (int i = plain.b.np; i < final.b.np; ++i) {
    auto& p = final.b.rows[i];
    check(p.kind == 6 && p.div == 1 && p.index == p.rhs &&
          p.cells.size() >= 4 && p.cells.size() <= 32, "unexpected addition");
    int last = -1;
    for (auto [j, v] : p.cells) {
      check(j > last && j < trial.sites && v == 1, "bad projected support");
      last = j;
    }
    const auto x = deficit(p, a), y = deficit(p, b), z = deficit(p, c);
    initial += x > 0;
    revised += y > 0;
    both += x > 0 && y > 0;
    tight += !z;
    paid += final.b.paid[i] > 0;
    out << final.b.id(i) << '\t' << p.cells.size() << '\t' << p.rhs << '\t'
        << x << '\t' << y << '\t' << z << '\t' << scale << '\t' << (final.b.paid[i] > 0) << '\n';
  }
  out.close();
  check(bool(out), "row output");
  cout << "frame\trows\tcharge_n\tcharge_d\tcover_n\tcover_d\tconnectors\t"
       << "opening_violations\tcontrol_violations\tboth\ttight\tpaid\n";
  const auto report = [&](string_view key, const Frame& f, const Cost& x) {
    cout << key << '\t' << f.b.rows.size() << '\t' << f.n << '\t' << f.d << '\t'
         << cap(f, control.base, x) << '\t' << scale << '\t';
  };
  report("opening", start, a);
  cout << "-\t-\t-\t-\t-\t-\n";
  report("control", plain, b);
  cout << "-\t-\t-\t-\t-\t-\n";
  if (!diagnostic) {
    report("portable", final, c);
  } else {
    cout << "prefit\t" << final.b.rows.size() << "\t-\t-\t";
    if (!revised) cout << cap(final, control.base, b) << '\t' << scale << '\t';
    else cout << "-\t-\t";
    check(!paid, "unpriced payment");
  }
  cout << count << '\t' << initial << '\t' << revised << '\t' << both << '\t' << tight << '\t'
       << (diagnostic ? "-" : to_string(paid)) << '\n';
} catch (const exception& e) {
  cerr << e.what() << '\n';
  return 1;
}
