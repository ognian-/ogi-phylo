// Retrospective comparison of new d1 support menus to two old exact
// covers. These covers never enter nomination or the native producer.
#define R16_COVER_LIBRARY
#include "benchmark-r16-forecast-union.cpp"
namespace discover {
void compare(const string &prefix, const string &r15, const string &control,
             const string &portable) {
  Reader z, c, a, b;
  z.append(prefix + "/all/run/HISTORY.tsv", "old", "union");
  c.append(r15 + "/contact/complements/run/HISTORY.tsv", "old", "complement");
  a.append(control, "trial", "control");
  b.append(portable, "trial", "portable");
  Exact combined(z, prefix + "/exact/all.dual"),
      opening(c, r15 + "/contact/exact/complements.dual");
  const auto &old = c.frames.back();
  auto &union_bank = z.frames.back().b;
  check(z.base == c.base && z.obs == c.obs && z.reference == c.reference &&
            union_bank.blocks == old.b.blocks &&
            union_bank.columns == old.b.columns,
        "union coordinates");
  set<Key> keys;
  for (auto &r : union_bank.rows)
    keys.insert(normalized(r));
  for (auto &r : old.b.rows)
    check(keys.count(normalized(r)), "missing ancestor");
  emit(cout, "arm", "group", "rows", "new_to_union", "cuts_opening",
       "cuts_union", "cuts_both", "paid", "paid_union_hits");
  for (bool second : {false, true}) {
    auto &trial = second ? b : a;
    auto &other = second ? a : b;
    check(trial.frames.size() == 2 && other.frames.size() == 2 &&
              trial.base == c.base && trial.obs == c.obs &&
              trial.reference == c.reference && trial.tips == c.tips,
          "trial identity");
    auto &q = trial.frames[0].b;
    old.b.match(q, false);
    check(q.rows.size() == old.b.rows.size(), "opening rows");
    auto &p = other.frames[1].b;
    auto &r = trial.frames[1].b;
    check(r.rows.size() - r.np == q.rows.size() - q.np, "unexpected cut");
    set<Key> others;
    for (int i = q.np; i < p.np; ++i)
      others.insert(normalized(p.rows[i]));
    for (string group : {"all", "shared", "exclusive"}) {
      int n = 0, fresh = 0, base = 0, hits = 0, both = 0, paid = 0,
          paid_hit = 0;
      for (int i = q.np; i < r.np; ++i) {
        auto &row = r.rows[i];
        auto key = normalized(row);
        bool shared = others.count(key);
        if ((group == "shared" && !shared) || (group == "exclusive" && shared))
          continue;
        bool v = opening.rejects(row), u = combined.rejects(row);
        ++n;
        fresh += !keys.count(key);
        base += v;
        hits += u;
        both += u && v;
        paid += r.paid[i] > 0;
        paid_hit += r.paid[i] > 0 && u;
      }
      emit(cout, second ? "portable" : "control", group, n, fresh, base, hits,
           both, paid, paid_hit);
    }
  }
}
} // namespace discover
int main(int argc, char **argv) try {
  using namespace discover;
  check(argc == 5,
        "usage: portable R16_FORECAST R15 CONTROL_HISTORY PORTABLE_HISTORY");
  compare(argv[1], argv[2], argv[3], argv[4]);
  return 0;
} catch (const std::exception &e) {
  std::cerr << "R16 sibling coverage: " << e.what() << '\n';
  return 1;
}
