// Fixed-budget diagnostic. First screen only by A's own solo margin.
// Then choose B or C per row using the separate fits. The two joint
// results enter only in evaluation. Ties use a 50:50 expectation.
#include "benchmark-r13-forecast-features.hpp"
#include <iomanip>

namespace partner {
struct Offer {
  int id{};
  double margin{};
  // Probability of choosing B when there is budget for one row+partner.
  array<double, 9> choose{};
};
const array<string, 9> method{"B",        "C",        "uniform",
                              "positive", "incoming", "spread",
                              "energy",   "leverage", "smoothed"};
vector<Offer> screen(const Bank &a, const Bank &b, const Bank &c) {
  Features x(a, b, true), y(a, c, true);
  vector<Offer> out;
  auto vote = [](double u, double v) { return u == v ? .5 : double(u > v); };
  for (size_t i = 0; i < a.rows.size(); ++i)
    if (!a.paid[i]) {
      check(x.x[i][33] == y.x[i][33], "solo margin changed");
      Offer o;
      o.id = i;
      o.margin = x.x[i][33];
      o.choose[0] = 1;
      o.choose[1] = 0;
      o.choose[2] = .5;
      o.choose[3] = vote(x.raw[i], y.raw[i]);
      int j = 4;
      for (int col : {37, 43, 45, 47, 49})
        o.choose[j++] = vote(x.x[i][col], y.x[i][col]);
      out.push_back(o);
    }
  stable_sort(out.begin(), out.end(),
              [](auto &p, auto &q) { return p.margin > q.margin; });
  return out;
}
void evaluate(const string &d, const string &prefix) {
  auto read = [&](const string &name) {
    Record r(prefix + "/" + d + "/" + name + "/HISTORY.tsv");
    check(r.mode == (name.size() == 1 ? "full" : "joint"), "input modes");
    return r;
  };
  auto a = read("a"), b = read("b"), c = read("c");
  a.same_data(b);
  a.same_data(c);
  auto offers = screen(a.side[0], b.side[0], c.side[0]);
  auto ab = read("ab"), ac = read("ac");
  a.same_data(ab);
  a.same_data(ac);
  a.side[0].match(ab.side[0], true);
  a.side[0].match(ac.side[0], true);
  b.side[0].match(ab.side[1], true);
  c.side[0].match(ac.side[1], true);
  int both = 0, onlyB = 0, onlyC = 0;
  array<double, 9> hit{}, mass{}, chosen{};
  for (size_t j = 0; j < offers.size(); ++j) {
    auto &o = offers[j];
    const auto u = ab.side[0].paid[o.id], v = ac.side[0].paid[o.id];
    both += u && v;
    onlyB += u && !v;
    onlyC += !u && v;
    size_t n = j + 1;
    for (size_t m = 0; m < method.size(); ++m) {
      double p = o.choose[m];
      chosen[m] += p;
      hit[m] += p * (u > 0) + (1 - p) * (v > 0);
      mass[m] += p * u + (1 - p) * v;
      if (n == 64 || n == 256 || n == 1024 || n == offers.size())
        cout << d << '\t' << n << '\t' << method[m] << '\t' << chosen[m] << '\t'
             << onlyB << '\t' << onlyC << '\t' << both << '\t' << hit[m] << '\t'
             << mass[m] << '\n';
    }
  }
}
} // namespace partner
int main(int argc, char **argv) try {
  using namespace partner;
  check(argc >= 3, "usage: choice PANEL DATASET...");
  cout << setprecision(10)
       << "dataset\trows\tchoice\tassigned_B\tB_only\tC_"
          "only\tboth\thits\tmass\n";
  for (int j = 2; j < argc; ++j)
    evaluate(argv[j], argv[1]);
  check(cout.good(), "cannot write diagnostic");
  return 0;
} catch (const std::exception &e) {
  std::cerr << "choice: " << e.what() << '\n';
  return 1;
}
