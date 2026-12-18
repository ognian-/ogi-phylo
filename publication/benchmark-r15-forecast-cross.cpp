// Fixed-choice audit only. Map a checked pricing result to any other
// shortlist, delete missing positive primitives and test its dual again.
#define main score_program
#include "benchmark-r15-forecast-score.cpp"
#undef main
namespace discover {
void compare(const string &name, const string &path, const string &origin) {
  Reader old, r;
  old.append("OLD.tsv", "old", "prefix");
  r.append(path + "/run/HISTORY.tsv", "new", "subset");
  check(old.obs == r.obs && old.reference == r.reference &&
            old.tips == r.tips && old.base == r.base && r.frames.size() == 1,
        "reprice identity");
  auto &before = old.frames.back(), &f = r.frames.front();
  auto &b = before.b, &c = f.b;
  b.match(c, false);
  Menu menu(b, "BATCH.tsv");
  auto paid = load(path + "/run/HISTORY.tsv", f);
  auto ids = selected(origin, menu);
  auto x = repair(c);
  T cap_n = cap(f, r.base, x);
  check(c.np == b.np + int(ids.size()) &&
            c.rows.size() == b.rows.size() + ids.size(),
        "reprice extent");
  int index = b.np;
  for (auto j : ids)
    check(c.rows[index++] == menu.rows[j], "unmatched admission");
  for (string arm : {"direct", "displaced", "joint", "spectral"}) {
    auto keep = selected(arm, menu);
    set<int> mapped;
    int pos = 0, omitted = 0, violated = 0;
    for (int j : ids) {
      if (keep.count(j))
        mapped.insert(pos);
      else
        omitted += paid[b.np + pos] > 0;
      ++pos;
    }
    for (int j : keep)
      violated += deficit(menu.rows[j], x) > 0;
    auto low = retained(f, r.base, paid, b.np, mapped);
    if (!violated)
      check(!(Fraction{cap_n, scale} < low), "inconsistent transfer");
    emit(cout, name, origin, arm, omitted, violated, low.n, low.d,
         violated ? 0 : cap_n, max(0.L, low - ceiling(before, r.base)));
  }
}
} // namespace discover
int main(int argc, char **argv) try {
  using namespace discover;
  check(argc == 4, "usage: cross NAME REFIT ARM");
  cout << setprecision(14);
  compare(argv[1], argv[2], argv[3]);
  return 0;
} catch (const std::exception &e) {
  std::cerr << "cross: " << e.what() << '\n';
  return 1;
}
