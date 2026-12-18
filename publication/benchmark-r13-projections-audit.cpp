// Post-run d1 attribution. Uses only a completed HISTORY.tsv trace and
// the historical paid shape list and BANK1. No discovery, no proof credit.
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace std;
using support = vector<pair<unsigned, int>>;
constexpr unsigned sites = 10649;

struct shape {
  int frame{}, rhs{};
  string id;
  support factors; // zero-based site, integer factor
};

struct history {
  vector<shape> rows;
  map<support, int> known, added;
  set<string> paid[3];
  vector<double> dual[3];
  explicit history(const char* path) {
    ifstream f(path);
    string line, tag;
    bool complete{};
    while (getline(f, line)) {
      istringstream in(line);
      in >> tag;
      if (tag == "H") {
        int version;
        string mode, obs, ref;
        unsigned n;
        in >> version >> mode >> obs >> ref >> n;
        assert(version == 1 && mode == "full" && n == sites &&
               obs == "bff2e7afed3f381bfd43e59f2bd0f862ce664f7d432dea74ed24771ccb7bbbc6");
      }
      if (tag == "E") {
        int count;
        in >> count;
        complete = count == 3;
      }
      if (tag != "R" && tag != "M" && tag != "D") continue;
      int frame, side;
      in >> frame >> side;
      assert(in && frame >= -1 && frame < 3 && !side);
      if (tag == "D") {
        unsigned col;
        uint64_t bits;
        in >> col >> bits;
        if (col >= sites) continue;
        assert(frame >= 0 && in && dual[frame].size() == col);
        double value;
        static_assert(sizeof(value) == sizeof(bits));
        memcpy(&value, &bits, sizeof(value));
        assert(isfinite(value));
        dual[frame].push_back(value);
        continue;
      }
      string id;
      in >> id;
      if (tag == "M") {
        if (frame >= 0) paid[frame].insert(id);
        continue;
      }
      int kind, index, rhs, divisor;
      string terms;
      in >> kind >> index >> rhs >> divisor >> terms;
      if (kind != 4) continue;
      assert(in && rhs > 0 && divisor == 1);
      istringstream expr(terms);
      string term;
      support coefficients;
      while (getline(expr, term, ',')) {
        auto sep = term.find(':');
        assert(sep != string::npos);
        auto site = stoul(term.substr(0, sep));
        auto coefficient = stoi(term.substr(sep + 1));
        assert(site < sites && coefficient > 0);
        coefficients.emplace_back(site, coefficient);
      }
      if (coefficients.size() < 2 || coefficients.size() > 4) continue;
      sort(coefficients.begin(), coefficients.end());
      auto& best = (frame > 0 ? added : known)[coefficients];
      best = max(best, rhs);
      rows.push_back({frame, rhs, id, coefficients});
    }
    assert(complete);
    for (const auto& d : dual) assert(d.size() == sites);
  }
};

vector<shape> historical(const char* table, const char* bank) {
  string line;
  ifstream old(table), input(bank);
  set<string> wanted;
  while (getline(old, line)) {
    istringstream s(line);
    string id, ord, active, panel, terms;
    s >> id >> ord >> active >> panel >> terms;
    if (id == "d1" && active == "1") wanted.insert(panel + ";" + terms);
  }
  assert(wanted.size() == 457);
  vector<int> debit;
  vector<shape> result;
  size_t position = 0, expected = 0;
  while (getline(input, line)) {
    istringstream s(line);
    string tag;
    s >> tag;
    if (tag == "BANK1") {
      unsigned n, columns, base;
      s >> n >> columns >> base >> expected;
      assert(n == sites && base == 4934);
    }
    if (tag == "R") {
      int rhs;
      s >> rhs;
      debit.push_back(rhs);
    }
    if (tag != "P") continue;
    size_t i = position++;
    int kind, tips, n;
    s >> kind >> tips >> n;
    if (kind != 4) continue;
    string panel, terms;
    support coefficients;
    for (int j = 0; j < n; ++j) {
      unsigned site;
      int factor;
      s >> site >> factor;
      assert(s);
      if (site == 0) {
        if (panel.size()) panel += ",";
        panel += to_string(factor);
      } else {
        if (terms.size()) terms += ",";
        terms += to_string(site) + ":" + to_string(factor);
        coefficients.emplace_back(site - 1, factor);
      }
    }
    if (!wanted.erase(panel + ";" + terms)) continue;
    sort(coefficients.begin(), coefficients.end());
    result.push_back({-1, debit.at(i), "", coefficients});
  }
  assert(position == expected && wanted.empty());
  return result;
}

bool violated(const shape& r, const vector<double>& d) {
  double lhs{};
  for (auto [s, c] : r.factors) lhs += c * d.at(s);
  return lhs < r.rhs - 1e-7;
}
bool covered(const shape& r, const map<support,int>& bank) {
  auto it = bank.find(r.factors);
  return it != bank.end() && it->second >= r.rhs;
}

int main(int argc, char** argv) {
  assert(argc == 4);
  history h(argv[1]);
  const auto old = historical(argv[2], argv[3]);
  // Distinguish missing individual sites from a failure to combine
  // present sites or contacts. Restrict each comparison to its arity.
  set<unsigned> represented[5];
  set<pair<unsigned,unsigned>> edges[5];
  auto visit = [](const support& terms, auto site, auto edge) {
    for (size_t j = 0; j < terms.size(); ++j) {
      site(terms[j].first);
      for (size_t k = 0; k < j; ++k) edge(terms[k].first, terms[j].first);
    }
  };
  for (const auto& r : h.rows) if (r.frame > 0) {
    const auto w = r.factors.size();
    visit(r.factors, [&](unsigned s) { represented[w].insert(s); },
          [&](unsigned s, unsigned t) { edges[w].insert({s,t}); });
  }
  cout << "group\twidth\ttotal\tprior_shape\tadded_shape\tviol_0\tviol_1\tviol_2"
          "\tcovered_viol_0\tpaid_1\tpaid_2\tall_sites\tany_pair\twedge\n";
  for (int frame : {-1, 1, 2}) {
    for (size_t w : {2,3,4}) {
      int count{}, prior{}, added{}, covered0{}, paid1{}, paid2{}, viol[3]{};
      int all_sites{}, pair{}, wedge{};
      for (const auto& r : frame == -1 ? old : h.rows) {
        if (r.frame != frame || r.factors.size() != w) continue;
        ++count;
        prior += covered(r, h.known);
        added += covered(r, h.added);
        for (int k = 0; k < 3; ++k) viol[k] += violated(r, h.dual[k]);
        covered0 += violated(r, h.dual[0]) && covered(r, h.added);
        paid1 += h.paid[1].count(r.id);
        paid2 += h.paid[2].count(r.id);
        size_t n{}, contacts{};
        visit(r.factors, [&](unsigned s) { n += represented[w].count(s); },
              [&](unsigned s, unsigned t) { contacts += edges[w].count({s,t}); });
        all_sites += n == w;
        pair += contacts >= 1;
        wedge += contacts >= 2 && w == 3;
      }
      cout << (frame == -1 ? "historical" : "round" + to_string(frame))
           << '\t' << w << '\t' << count << '\t' << prior << '\t' << added;
      for (int k : viol) cout << '\t' << k;
      cout << '\t' << covered0 << '\t' << paid1 << '\t' << paid2
           << '\t' << all_sites << '\t' << pair << '\t' << wedge << '\n';
    }
  }
}
