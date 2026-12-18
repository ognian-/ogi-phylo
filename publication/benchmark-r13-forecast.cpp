// Offline only. Rank existing rows using the separate fits. A later joint
// fit (or R12 transfer) is consulted only for identity checks and outcomes.
#include "benchmark-r13-forecast-features.hpp"
#include <iomanip>
#include <sys/resource.h>
#include <tuple>

namespace partner {
struct Trial {
  string dataset, name;
  Features features;
  Vec solo, before, after, beforeUse, afterUse;
  vector<int> fanout;
  vector<bool> novel;
  // Archived transfer did not export its map. Shape and incidence rows
  // form an identifiable subsequence. All shapes survive, incidences need
  // all their old occurrence blocks in the receiving bank. Check each
  // translated inequality in append order, keeping repeated rows distinct.
  struct Imported {};
  Trial(const string &d, const string &action, const Bank &src, const Bank &dst,
        const Bank &post, Imported)
      : dataset(d), name(action), features(src, dst, false), solo(src.paid),
        before(solo), after(solo.size(), -1), beforeUse(src.ingredients(solo)),
        afterUse(solo.size()), fanout(src.fanout) {
    auto u = post.ingredients(post.paid);
    Alignment map(src, Profile(src), dst, Profile(dst));
    auto kept = [](const Row &r) { return r.kind == 3 || r.kind == 4; };
    auto signature = [](const Row &r) {
      return tuple{r.kind, r.index, r.rhs, r.div, r.cells};
    };
    set<decltype(signature(dst.rows.front()))> old;
    for (auto &row : dst.rows)
      if (kept(row))
        old.insert(signature(row));
    novel.resize(solo.size());
    int j = dst.np;
    for (int i = 0; i < src.np; ++i) {
      Row r = src.rows[i];
      if (!kept(r))
        continue;
      bool transferable = true;
      for (auto &cell : r.cells) {
        cell.first = map.col.at(cell.first);
        if (cell.first < 0)
          transferable = false;
      }
      if (!transferable)
        continue;
      sort(r.cells.begin(), r.cells.end());
      novel[i] = !old.contains(signature(r));
      while (j < post.np && !kept(post.rows[j]))
        ++j;
      check(j < post.np && post.rows[j] == r,
            "unexpected donor append order or coefficients " + name + " " +
                src.id(i));
      after[i] = post.paid[j];
      afterUse[i] = u[j++];
    }
  }
  Trial(const string &d, const string &action, const Bank &a, const Bank &b,
        const Bank &post, bool priced, const Bank *lag = nullptr)
      : dataset(d), name(action), features(a, b, priced, lag), solo(a.paid),
        before(lag ? lag->paid : solo), beforeUse(a.ingredients(before)),
        fanout(a.fanout) {
    auto u = post.ingredients(post.paid);
    for (size_t i = 0; i < solo.size(); ++i) {
      auto j = a.later(i, post);
      after.push_back(post.paid.at(j));
      afterUse.push_back(u.at(j));
    }
  }
};
using Mask = vector<int>;
using Gram = array<X, dim>;
// Sufficient statistics with equal positive/negative mass per informative
// case. Entire held-out datasets are excluded before summing these matrices.
struct Stats {
  Gram g{};
  X rhs{};
  void add(const Stats &s, double w) {
    for (int i = 0; i < dim; ++i) {
      rhs[i] += w * s.rhs[i];
      for (int j = 0; j <= i; ++j)
        g[i][j] += w * s.g[i][j];
    }
  }
  X fit(const Mask &use) const {
    Gram l{};
    X z{}, beta{};
    for (int i : use) {
      auto y = rhs[i];
      for (int j : use) {
        if (j > i)
          break;
        double v = g[i][j];
        for (int k : use) {
          if (k >= j)
            break;
          v -= l[i][k] * l[j][k];
        }
        if (j == i) {
          check(v > -.01, "non-positive Gram");
          l[i][i] = sqrt(v + .01);
        } else {
          l[i][j] = v / l[j][j];
          y -= l[i][j] * z[j];
        }
      }
      z[i] = y / l[i][i];
    }
    for (auto it = use.rbegin(); it != use.rend(); ++it) {
      int i = *it;
      beta[i] = z[i];
      for (int j : use)
        if (j > i)
          beta[i] -= l[j][i] * beta[j];
      beta[i] /= l[i][i];
    }
    return beta;
  }
};
struct Labels {
  Mask ids;
  Vec y;
  Stats stats;
  int pos{}, reactivated{}, returned{};
  double mass{};
  Labels(const Trial &t, const string &task) : y(t.before.size()) {
    for (size_t i = 0; i < y.size(); ++i) {
      if (t.after[i] < 0)
        continue; // outside the transferred ingredient slate
      double z;
      if (task == "payment") {
        if (t.before[i] > 0)
          continue;
        z = t.after[i];
      } else if (task == "support") {
        if (t.before[i] > 0 || t.beforeUse[i] > 0)
          continue;
        z = t.after[i] + t.afterUse[i];
      } else if (task == "ingredient") {
        if (t.fanout[i] == 0 || t.beforeUse[i] > 0)
          continue;
        z = t.afterUse[i];
      } else {
        check(task == "loss", "unknown target");
        if (t.before[i] == 0)
          continue;
        z = t.after[i] == 0 ? t.before[i] : 0;
      }
      if (t.solo[i] > 0 && t.before[i] == 0) {
        ++reactivated;
        returned += z > 0;
      }
      ids.push_back(i);
      y[i] = z;
      pos += z > 0;
      mass += z;
    }
    if (!valid())
      return;
    for (int i : ids) {
      auto &x = t.features.x[i];
      const double w = y[i] > 0 ? .5 / pos : .5 / (ids.size() - pos);
      for (int j = 0; j < dim; ++j) {
        stats.rhs[j] += (y[i] > 0 ? w : -w) * x[j];
        for (int k = 0; k <= j; ++k)
          stats.g[j][k] += w * x[j] * x[k];
      }
    }
  }
  bool valid() const { return pos > 0 && pos < int(ids.size()); }
};
struct Metric {
  int n{}, pos{}, hits{}, unique{};
  double mass{}, captured{}, auc{}, ap{};
  set<int> found;
  Metric(Mask ids, const Vec &y, const Vec &score, int budget,
         const set<int> &baseline)
      : n(ids.size()) {
    // Ties grouped for AUC and step-function AP. The actionable top-k
    // order breaks ties by fixed pre-fit row ordinal.
    sort(ids.begin(), ids.end(), [&](int i, int j) {
      return score[i] == score[j] ? i < j : score[i] > score[j];
    });
    double errors = 0;
    for (int i = 0; i < n;) {
      int j = i, t = 0;
      do {
        int u = ids[j];
        mass += y[u];
        if (y[u] > 0) {
          ++t;
          if (j < budget) {
            ++hits;
            unique += !baseline.contains(u);
            captured += y[u];
            found.insert(u);
          }
        }
        ++j;
      } while (j < n && score[ids[j]] == score[ids[i]]);
      errors += double(t) * (i - pos + .5 * (j - i - t));
      pos += t;
      ap += double(t) * pos / j;
      i = j;
    }
    if (valid()) {
      auc = 1 - errors / (double(pos) * (n - pos));
      ap /= pos;
    }
  }
  bool valid() const { return pos > 0 && pos < n; }
};
struct Mean {
  double auc{}, ap{}, hits{}, reach{}, extra{};
  int n{};
  void add(const Metric &m) {
    if (!m.valid())
      return;
    ++n;
    auc += m.auc;
    ap += m.ap;
    hits += m.hits;
    reach += m.captured / m.mass;
    extra += m.unique;
  }
  void add(const Mean &b) {
    if (!b.n)
      return;
    ++n;
    auc += b.auc / b.n;
    ap += b.ap / b.n;
    hits += b.hits / b.n;
    reach += b.reach / b.n;
    extra += b.extra / b.n;
  }
};
struct Model {
  string name;
  Mask fields;
  Model(string s, initializer_list<pair<int, int>> ranges) : name(move(s)) {
    for (auto [a, b] : ranges)
      for (int j = a; j < b; ++j)
        fields.push_back(j);
    check(is_sorted(fields.begin(), fields.end()), "bad fields");
  }
};
vector<Model> models(const string &cohort) {
  // The R12 transfer archive has only one dataset with activation events.
  // Compare fixed, label-free rankings without borrowing any joint labels.
  if (cohort == "transfer" || cohort == "donor")
    return {{"degree", {}},  {"pressure", {}}, {"low_pressure", {}},
            {"spread", {}},  {"leverage", {}}, {"energy", {}},
            {"smoothed", {}}};
  vector<Model> m{
      {"local", {{0, local}}}, {"pressure", {}}, {"partner", {{0, peer}}}};
  m.push_back({"site", {{0, local}, {peer, site}}});
  m.push_back({"full", {{0, local}, {peer, own}}});
  m.push_back({"paired", {{0, paired}}});
  m.push_back({"spectrum", {{0, 49}}});
  m.push_back({"diffused", {{0, spectral}}});
  if (cohort == "swap") {
    m.push_back({"temporal", {{0, paired}, {spectral, lagged}}});
    m.push_back({"combined", {{0, lagged}}});
    m.push_back({"change", {{0, paired}, {spectral, changes}}});
    m.push_back({"change_spectrum", {{0, paired}, {spectral, changes + 4}}});
    m.push_back({"change_diffused", {{0, paired}, {spectral, dim}}});
    m.push_back({"all", {{0, dim}}});
  }
  return m;
}

struct Report {
  ofstream coverage{"coverage.tsv"}, scores{"scores.tsv"},
      summary{"summary.tsv"}, switches{"switches.tsv"},
      forecasts{"forecasts.tsv"}, budget{"budget.tsv"};
  map<string, string> obs;
  Report() {
    coverage << "cohort\ttarget\tdataset\tcase\trows\tmatched_"
                "blocks\teligible\tevents\tmass\tsidelined\treturned\n";
    scores << "cohort\ttarget\tdataset\tcase\tmodel\tgroup\ttrain_"
              "sets\teligible\tevents\tbudget\thits\textra_vs_"
              "control\tmass\tcaptured\tauc\tap\n";
    summary << "cohort\ttarget\tmodel\tgroup\tsets\tcases\tauc\tap\thits\tmass_"
               "recall\textra_vs_control\n";
    switches << "dataset\ttarget\tmodel\tshared_eligible\tB_only\tC_only\tB_"
                "correct\tC_correct\tties\taccuracy\tbalanced\n";
    forecasts << "cohort\ttarget\tdataset\tcase\tmodel\tscore_hash_fnv64\n";
    budget << "dataset\tbank\twork_at_fit\tpivots\tconverged\tparts\trows\n";
    for (auto f :
         {&coverage, &scores, &summary, &switches, &forecasts, &budget}) {
      f->exceptions(ios::badbit | ios::failbit);
      *f << setprecision(10);
    }
  }
  void input(const string &id, const string &name, const Record &r) {
    for (auto &[key, v] : obs)
      check((key == id) == (v == r.obs),
            "dataset assigned to inconsistent fold");
    obs[id] = r.obs;
    budget << id << '\t' << name << '\t' << r.work << '\t' << r.pivots << '\t'
           << r.converged << '\t' << r.parts << '\t'
           << r.side[0].rows.size() + r.side[1].rows.size() << '\n';
  }
  void choice(const string &prefix, const Labels &l, const Vec &b,
              const Labels &r, const Vec &c) {
    check(l.ids == r.ids, "different eligibility in paired forecast");
    int n[2] = {}, ties = 0;
    double good[2] = {};
    for (int i : l.ids) {
      int side = r.y[i] > 0;
      if (side == (l.y[i] > 0))
        continue;
      ++n[side];
      if (c[i] == b[i]) {
        ++ties;
        good[side] += .5;
      } else
        good[side] += (c[i] > b[i]) == side;
    }
    switches << prefix << '\t' << l.ids.size() << '\t' << n[0] << '\t' << n[1]
             << '\t' << good[0] << '\t' << good[1] << '\t' << ties << '\t';
    if (n[0] + n[1])
      switches << (good[0] + good[1]) / (n[0] + n[1]);
    else
      switches << "NA";
    switches << '\t';
    if (n[0] && n[1])
      switches << .5 * (good[0] / n[0] + good[1] / n[1]);
    else
      switches << "NA";
    switches << '\n';
  }
  void run(const vector<Trial> &cases, const string &cohort,
           const string &task) {
    vector<Labels> labels;
    map<string, vector<size_t>> folds;
    labels.reserve(cases.size());
    const auto key = cohort + "\t" + task + "\t";
    for (auto &t : cases) {
      folds[t.dataset].push_back(labels.size());
      auto &l = labels.emplace_back(t, task);
      coverage << key << t.dataset << '\t' << t.name << '\t' << l.y.size()
               << '\t' << t.features.matched << '\t' << l.ids.size() << '\t'
               << l.pos << '\t' << l.mass << '\t' << l.reactivated << '\t'
               << l.returned << '\n';
    }
    using Tally = map<string, map<string, Mean>>;
    Tally table;
    for (auto &[d, test] : folds) {
      map<string, Stats> normalized;
      for (auto &[other, ids] : folds)
        if (other != d) {
          int count = 0;
          for (auto i : ids)
            count += labels[i].valid();
          if (count)
            for (auto i : ids)
              if (labels[i].valid())
                normalized[other].add(labels[i].stats, 1. / count);
        }
      Stats train;
      for (auto &[other, s] : normalized)
        train.add(s, 1. / normalized.size());
      map<pair<size_t, string>, set<int>> baseline;
      for (auto &model : models(cohort)) {
        auto &tag = model.name;
        if (normalized.empty() && !model.fields.empty())
          continue;
        auto beta = train.fit(model.fields);
        Vec b;
        size_t first = cases.size();
        for (auto i : test) {
          auto &t = cases[i];
          auto &l = labels[i];
          Vec pred(l.y.size());
          uint64_t hash = 14695981039346656037ull;
          map<string, Mask> groups;
          for (int row : l.ids) {
            double &v = pred[row];
            if (model.fields.empty()) {
              const auto &x = t.features.x[row];
              if (tag == "pressure")
                v = t.features.raw[row];
              else if (tag == "low_pressure")
                v = -t.features.raw[row];
              else if (tag == "spread")
                v = x[43];
              else if (tag == "degree")
                v = t.features.degree[row];
              else if (tag == "energy")
                v = x[45];
              else if (tag == "leverage")
                v = x[47];
              else if (tag == "smoothed")
                v = x[49];
              else
                throw runtime_error("unknown probe");
              if (task == "loss")
                v *= -1;
            } else
              for (int j : model.fields)
                v += beta[j] * t.features.x[row][j];
            if (!isfinite(v))
              throw runtime_error("invalid score");
            hash = (hash ^ bit_cast<uint64_t>(v)) * 1099511628211ull;
            groups[t.features.family[row]].push_back(row);
            if (!t.novel.empty() && t.novel[row])
              groups["new_inequality"].push_back(row);
            if (cohort == "swap" && task == "payment" && t.solo[row] > 0)
              groups["sidelined"].push_back(row);
          }
          groups["all"] = l.ids;
          string prefix = key + d + "\t" + t.name + "\t" + tag + "\t";
          forecasts << prefix << hash << '\n';
          for (auto &[family, ids] : groups) {
            int k = min(family == "all" ? 64 : 16, int(ids.size()));
            auto &base = baseline[{i, family}];
            Metric m(move(ids), l.y, pred, k, base);
            if (tag == "local" || tag == "degree") {
              base = m.found;
              m.unique = 0;
            }
            // Later models report additional hits beyond the complete
            // nonspectral partner score, using the same top-k budget.
            if (tag == "paired")
              base = m.found;
            table[tag + "\t" + family][d].add(m);
            scores << prefix << family << '\t'
                   << (model.fields.empty() ? 0 : normalized.size()) << '\t'
                   << m.n << '\t' << m.pos << '\t' << k << '\t' << m.hits
                   << '\t' << m.unique << '\t' << m.mass << '\t' << m.captured
                   << '\t';
            if (m.valid())
              scores << m.auc << '\t' << m.ap;
            else
              scores << "NA\tNA";
            scores << '\n';
          }
          if (t.name == "ab0") {
            b = move(pred);
            first = i;
          }
          if (t.name == "ac0" && first < cases.size())
            choice(d + "\t" + task + "\t" + tag, labels[first], b, l, pred);
        }
      }
    }
    for (auto &[tag, s] : table) {
      Mean m;
      int count = 0;
      for (auto &[id, v] : s) {
        m.add(v);
        count += v.n;
      }
      if (m.n)
        summary << key << tag << '\t' << m.n << '\t' << count << '\t'
                << m.auc / m.n << '\t' << m.ap / m.n << '\t' << m.hits / m.n
                << '\t' << m.reach / m.n << '\t' << m.extra / m.n << '\n';
    }
  }
  void evaluate(const vector<Trial> &cases, const string &cohort) {
    for (string target : {"payment", "ingredient", "support", "loss"})
      run(cases, cohort, target);
  }
  void legacy(const string &root) {
    vector<Trial> cases, donors;
    for (auto [d, a, b, c] : vector<array<string, 4>>{
             {"d1", "d1early", "d1retained", "d1both"},
             {"d4", "d4prior", "d4historical", "d4transfer"},
             {"d4", "d4portfolio", "d4early", "d4native"},
             {"d4", "d4portfolio", "d4historical", "d4integrated"},
             {"d4", "d4integrated", "d4late", "d4combined"}}) {
      cerr << "transfer " << c << '\n';
      auto read = [&](const string &name) {
        Record r(root + "/" + name + ".tsv");
        check(r.mode == "archive", "not archive");
        input(d, name, r);
        return r;
      };
      auto x = read(a), y = read(b), z = read(c);
      x.same_data(y);
      x.same_data(z);
      x.side[0].match(z.side[0], false);
      cases.emplace_back(d, c, x.side[0], y.side[0], z.side[0], false);
      donors.emplace_back(d, c, y.side[0], x.side[0], z.side[0],
                          Trial::Imported{});
    }
    evaluate(cases, "transfer");
    evaluate(donors, "donor");
  }
  void panel(const string &root, bool ab_only) {
    vector<Trial> pairs, swaps;
    for (string d : {"d1", "d3", "d4"}) {
      cerr << "panel " << d << '\n';
      auto read = [&](const string &name) {
        Record r(root + "/" + d + "/" + name + "/HISTORY.tsv");
        check(r.mode == (name.size() == 1 ? "full" : "joint"),
              "not full/joint");
        input(d, name, r);
        return r;
      };
      auto a = read("a"), b = read("b"), ab = read("ab");
      a.same_data(b);
      a.same_data(ab);
      auto pair = [&](const string &name, const Record &peer,
                      const Record &out) {
        auto &x = a.side[0];
        auto &y = peer.side[0];
        x.match(out.side[0], true);
        y.match(out.side[1], true);
        pairs.emplace_back(d, name + "0", x, y, out.side[0], true);
        pairs.emplace_back(d, name + "1", y, x, out.side[1], true);
      };
      pair("ab", b, ab);
      if (ab_only)
        continue;
      auto c = read("c"), ac = read("ac");
      a.same_data(c);
      a.same_data(ac);
      pair("ac", c, ac);
      swaps.emplace_back(d, "ab_to_ac", a.side[0], c.side[0], ac.side[0], true,
                         &ab.side[0]);
    }
    evaluate(pairs, "joint");
    if (!ab_only)
      evaluate(swaps, "swap");
  }
};
} // namespace partner
int main(int argc, char **argv) try {
  using namespace partner;
  auto started = Clock::now();
  check(argc == 3 || (argc == 4 && string(argv[3]) == "--ab-only"),
        "usage: forecast LEGACY|- PANEL|- [--ab-only]");
  Report report;
  if (string(argv[1]) != "-")
    report.legacy(argv[1]);
  if (string(argv[2]) != "-")
    report.panel(argv[2], argc == 4);
  check(!report.obs.empty(), "no inputs");
  rusage u{};
  check(getrusage(RUSAGE_SELF, &u) == 0, "no costs");
  ofstream out("costs.tsv");
  out << "elapsed_s\tfeatures_s\tdecomposition_s\trss_kib\n"
      << elapsed(started) << '\t' << construction_s << '\t' << decomposition_s
      << '\t' << u.ru_maxrss << '\n';
  return 0;
} catch (const std::exception &e) {
  std::cerr << "forecast: " << e.what() << '\n';
  return 1;
}
