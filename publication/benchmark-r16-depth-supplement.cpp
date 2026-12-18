// Feed a single restricted history and a list of omitted recipes to
// the R15 catalog exporter. No covering prices from the all-rows fit.
#include "benchmark-r15-forecast-cover.hpp"
int main(int argc, char **argv) try {
  using namespace discover;
  check(argc == 3 || argc == 4, "usage: select RESTRICTED RAW_ROWS [NEW_HISTORY]");
  Reader r;
  r.append(argv[1], "prior", "direct");
  check(r.frames.size() == 2, "expected frozen direct run");
  auto& prior = r.frames.back().b;
  auto prices = repair(prior);
  auto limit = cap(r.frames.back(), r.base, prices);
  set<Key> keys;
  for (auto &row : prior.rows) keys.insert(normalized(row));
  ifstream raw(argv[2]);
  Bank pool{};
  pool.columns = prior.columns;
  pool.sites = prior.sites;
  int tested = 0, cells = 0;
  string line;
  Ids take;
  while (getline(raw, line)) {
    auto t = split(line, '\t');
    check(t.size() == 11 && t[0] == "R" && t[1] == "2" && t[2] == "0" &&
          t[3] == "p" + to_string(prior.np + tested), "bad recipe");
    string id = "p" + to_string(tested++);
    t[1] = "-1";
    t[3] = id;
    pool.np++;
    pool.rows.emplace_back();
    pool.recipe(t);
    auto& row = pool.rows.back();
    check(row.kind == 3 && row.index == row.rhs && row.div == 1 &&
          !row.cells.empty() && keys.insert(normalized(row)).second, "unexpected incidence");
    for (auto [j, coeff] : row.cells)
      check(j >= prior.sites && coeff == 1, "wrong incidence columns");
    cells += int(row.cells.size());
    if (deficit(row, prices) > 0) take.push_back(tested - 1);
  }
  check(raw.eof() && tested == 300 && take.size() == 26, "wrong offer counts");
  if (argc == 3) {
    for (int j : take) cout << 'p' << prior.np + j << '\n';
    return 0;
  }
  Reader audit;
  audit.append(argv[3], "follow", "supplement");
  check(audit.frames.size() == 1 && audit.obs == r.obs && audit.reference == r.reference &&
        audit.base == r.base && audit.tips == r.tips, "different prices or input");
  auto& f = audit.frames.back();
  auto& b = f.b;
  prior.match(b, false);
  check(b.rows.size() == prior.rows.size() + take.size() &&
        b.np == prior.np + int(take.size()), "different extent");
  int paid = 0;
  for (int k = 0; k < int(take.size()); ++k) {
    check(b.rows[prior.np + k] == pool.rows[take[k]], "wrong incidence appended");
    paid += b.paid[prior.np + k] > 0;
  }
  auto next = repair(b);
  int left = 0;
  for (auto &row : pool.rows) left += deficit(row, next) > 0;
  cout << tested << '\t' << cells << '\t' << take.size() << '\t' << paid << '\t' << left
       << '\t' << limit << '\t' << cap(f, audit.base, next) << '\t' << scale << '\n';
  return 0;
} catch (const std::exception& e) {
  std::cerr << "supplement: " << e.what() << '\n';
  return 1;
}
