// Verify each exact cover against its own native history, then against
// every proposal. Every complementary inequality must occur in the union.
#define main score_r15
#include "benchmark-r15-forecast-score.cpp"
#undef main
// The old CLI uses the implicit zero return reserved for main. Only its
// checker is called here.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wreturn-type"
#define main exact_r15
#include "benchmark-r15-contact-verify.cpp"
#pragma GCC diagnostic pop
#undef main
namespace discover {
struct Exact {
  vector<Nat> x;
  Nat denominator;
  Exact(const Reader &r, const string &path) {
    ifstream in(path);
    string head;
    check(getline(in, head) && head == "frame\tcolumn\tnumerator\tdenominator",
          "cover header");
    for (auto &f : r.frames)
      exact(f, r.base, in);
    check(!(in >> head) && in.eof(), "trailing exact witness");
    in.close();
    ifstream again(path);
    getline(again, head);
    int frame, k;
    string n, d;
    while (again >> frame >> k >> n >> d)
      if (frame == r.frames.back().t) {
        check(k == int(x.size()), "exact order");
        x.emplace_back(n);
        denominator = Nat(d);
      }
    check(again.eof() && int(x.size()) == r.frames.back().b.columns,
          "exact columns");
  }
  bool rejects(const Row &r) const {
    Nat lhs, rhs;
    rhs.append(denominator, r.rhs);
    for (auto [j, c] : r.cells) {
      check(c > 0, "new signed primitive");
      lhs.append(x.at(j), c);
    }
    return lhs < rhs;
  }
};
void run(const string &root, const string &r15, const vector<string> &arms) {
  Reader old, other;
  old.append("OLD.tsv", "old", "mixed");
  other.append(r15 + "/contact/complements/run/HISTORY.tsv", "other",
               "complements");
  check(old.obs == other.obs && old.reference == other.reference &&
            old.base == other.base && old.tips == other.tips &&
            old.frames.size() == 2 && other.frames.size() == 2,
        "sibling identity");
  auto &before = old.frames.back();
  auto &b = before.b;
  old.frames.front().b.match(other.frames.front().b, true);
  Menu m(b, "BATCH.tsv");
  set<Key> keys, unique;
  for (auto &r : b.rows)
    keys.insert(normalized(r));
  for (auto &r : other.frames.back().b.rows)
    if (!keys.count(normalized(r)))
      unique.insert(normalized(r));
  for (auto &r : m.rows)
    check(unique.erase(normalized(r)), "invalid union row");
  check(unique.empty(), "missing complement");
  auto target = charge(before);
  ofstream out("exact.tsv"), prices("escaping.tsv");
  out.exceptions(ios::badbit | ios::failbit);
  prices.exceptions(ios::badbit | ios::failbit);
  emit(out, "origin", "slate", "covered_rows", "charge_n", "charge_d",
       "admitted", "rejections", "all_rejections");
  prices << "origin\trow\trejected\n";
  auto score = [&](const Reader &r, const string &arm, const string &file) {
    auto &g = r.frames.back();
    auto z = charge(g);
    check(!(target < z || z < target), "changed charge");
    Exact x(r, file);
    set<int> violated;
    for (int j = 0; j < int(m.rows.size()); ++j) {
      bool rejected = x.rejects(m.rows[j]);
      if (rejected)
        violated.insert(j);
      emit(prices, arm, m.id(j), rejected);
    }
    for (string label :
         {"direct", "next", "joint", "spectral", "near", "attack-joint",
          "attack-spectral", "attack-near", "escape-joint", "escape-spectral",
          "escape-near", "all"}) {
      set<int> slate;
      if (label == "all") {
        for (int j = 0; j < int(m.rows.size()); ++j)
          slate.insert(j);
      } else
        slate = selected(label, m);
      int hit = 0;
      for (int j : slate)
        hit += violated.count(j);
      if (arm == label || arm == "all")
        check(!hit, "selected rows uncovered");
      emit(out, arm, label, g.b.rows.size(), z.n, z.d, slate.size(), hit,
           violated.size());
    }
  };
  score(old, "mixed", r15 + "/contact/exact/mixed.dual");
  for (auto &arm : arms) {
    Reader r;
    r.append(root + "/" + arm + "/run/HISTORY.tsv", "refit", arm);
    check(r.obs == old.obs && r.reference == old.reference &&
              r.base == old.base && r.tips == old.tips && r.frames.size() == 1,
          "expanded identity");
    auto &g = r.frames[0];
    auto &c = g.b;
    b.match(c, false);
    set<int> keep;
    if (arm == "all")
      for (int j = 0; j < int(m.rows.size()); ++j)
        keep.insert(j);
    else
      keep = selected(arm, m);
    check(c.np == b.np + int(keep.size()) &&
              c.rows.size() == b.rows.size() + keep.size(),
          "refit extent");
    int i = b.np;
    for (int j : keep) {
      check(c.rows[i] == m.rows[j], "substitution in append");
      ++i;
    }
    score(r, arm, root + "/exact/" + arm + ".dual");
  }
}
} // namespace discover
#ifndef R16_COVER_LIBRARY
int main(int argc, char **argv) try {
  using namespace discover;
  check(argc >= 4, "usage: audit ROOT R15 REFITS...");
  run(argv[1], argv[2], vector<string>(argv + 3, argv + argc));
  return 0;
} catch (const std::exception &e) {
  std::cerr << "R16 union: " << e.what() << '\n';
  return 1;
}
#endif
