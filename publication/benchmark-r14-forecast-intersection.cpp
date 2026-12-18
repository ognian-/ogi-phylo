// Diagnostic only. Reuse the frozen case builder, features, fit and
// metrics. Validate every score against the original held-out ranking
// before evaluating an intersection of the two realizations.
#define main frozen_growth_program
#include "benchmark-r14-forecast.cpp"
#undef main
namespace growth {
struct Agreement {
  int n{}, base{}, reuse{}, both{};
  void add(double u, double v) {
    ++n;
    base += u > 0;
    reuse += v > 0;
    both += u > 0 && v > 0;
  }
};
struct Intersection {
  Vec minimum, other;
  map<string, Agreement> counts;
  Intersection(const Reader &path, const Case &c, const string &alternate) {
    Reader r;
    r.append(alternate, "r14", "reuse");
    auto &frames = path.frames;
    check(r.frames.size() == 3 && path.obs == r.obs &&
              path.reference == r.reference && path.base == r.base &&
              path.tips == r.tips,
          "wrong sensitivity parent");
    for (size_t t = 0; t < 3; ++t) {
      auto &a = frames.at(frames.size() - 3 + t).b;
      auto &b = r.frames[t].b;
      a.match(b, true);
      if (t < 2)
        check(a.paid == b.paid && a.dual == b.dual && a.residual == b.residual,
              "two arms do not share pricing history through the decision");
    }
    Index idx;
    for (size_t t = 0; t + 1 < frames.size(); ++t)
      idx.add(frames[t].b, t);
    check(size_t(idx.size()) == c.y.size(), "wrong temporal endpoint");
    auto &a = frames.back().b;
    auto &b = r.frames.back().b;
    auto keys = idx.add(a, frames.size() - 1);
    Slate x(a, keys, idx.size(), a.paid), y(b, keys, idx.size(), b.paid);
    minimum = c.y;
    other = c.y;
    for (size_t i = 0; i < a.rows.size(); ++i)
      counts["ordinal"].add(a.paid[i], b.paid[i]);
    for (int i = 0; i < idx.size(); ++i) {
      auto u = x.direct[i], v = y.direct[i];
      counts["normalized"].add(u, v);
      if (size_t(i) >= minimum.size()) {
        counts["arrival"].add(u, v);
        continue;
      }
      check(u == c.y[i], "normalized base targets disagree");
      auto &s = c.v.rows[i];
      const char *group[] = {"first", "return", "prior_cut", "continuing"};
      counts[group[s.status]].add(u, v);
      if (s.status == 0 && s.seen_birth)
        counts["first_seen_birth"].add(u, v);
      minimum[i] = min(u, v);
      other[i] = v;
    }
  }
};
struct Compare {
  Experiment study;
  map<string, Intersection> alt;
  map<string, I> hashes;
  ofstream overlap{"overlap.tsv"}, performance{"comparison.tsv"};
  Compare() {
    overlap << "dataset\ttarget\teligible\tbase\treuse\tintersection\tunion\n";
    performance << "dataset\ttarget\tmodel\tbase_hits50\treuse_hits50\tboth_"
                   "hits50\tboth_hits200\tboth_auc\tboth_ap\n"
                << setprecision(10);
  }
  void load(const string &base) {
    ifstream in(base + "/roster.tsv");
    string line;
    map<string, Reader> readers;
    map<string, string> fresh;
    while (getline(in, line)) {
      auto t = split(line, '\t');
      check(t.size() == 5, "roster columns");
      string d(t[1]), path(t[4]);
      if (t[2] == "r14") {
        string marker = "-base/HISTORY.tsv";
        if (!path.ends_with(marker))
          continue;
        fresh[d] =
            path.substr(0, path.size() - marker.size()) + "-reuse/HISTORY.tsv";
      }
      readers[d].append(path, string(t[2]), string(t[3]));
    }
    for (auto &[d, r] : readers) {
      study.path(d, r);
      if (fresh.contains(d)) {
        auto &comparison =
            alt.try_emplace(d, r, study.cases.back(), fresh[d]).first->second;
        for (auto &[name, a] : comparison.counts)
          overlap << d << '\t' << name << '\t' << a.n << '\t' << a.base << '\t'
                  << a.reuse << '\t' << a.both << '\t'
                  << a.base + a.reuse - a.both << '\n';
      }
      r = Reader{};
    }
    check(alt.size() == 2, "expected d3 and d4 sensitivity arms");
    ifstream report(base + "/scores.hash.tsv");
    while (getline(report, line)) {
      auto t = split(line, '\t');
      if (t[0] == "r13_only")
        hashes[line.substr(0, line.rfind('\t'))] = num<I>(t.at(7));
    }
  }
  void audit(int task, const string &target) {
    vector<Work> work;
    for (auto &c : study.cases)
      work.emplace_back(c, task);
    for (auto &[d, alternative] : alt) {
      map<string, map<string, vector<const Work *>>> pool;
      const Work *test = nullptr;
      for (auto &w : work) {
        if (w.c.dataset == d && w.c.epoch == "r14")
          test = &w;
        if (w.c.dataset != d && w.c.epoch == "r13" && w.valid())
          pool[w.c.dataset][w.c.arm].push_back(&w);
      }
      check(test && !pool.empty(), "no training data");
      Stats fit;
      for (auto &[key, arms] : pool)
        for (auto &[arm, cases] : arms)
          for (auto p : cases)
            fit.add(p->s, 1. / pool.size() / arms.size() / cases.size());
      auto &w = *test;
      vector<pair<string, int>> models{{"direct", 0},
                                       {"margin", 0},
                                       {"prior", 0},
                                       {"local_fit", basic},
                                       {"temporal_fit", trajectory},
                                       {"residual_fit", spatial},
                                       {"walk_fit", fields}};
      for (auto &[tag, n] : models) {
        auto beta = fit.fit(n);
        vector<Rank> pred(w.a.size());
        I hash = 14695981039346656037ull;
        for (int i : w.ids) {
          if (!n)
            pred[i] = fixed(w.a[i], tag);
          else
            pred[i][0] = bin(inner_product(beta.begin(), beta.begin() + n,
                                           w.a[i].x.begin(), 0.));
          for (double x : pred[i])
            hash = (hash ^ bit_cast<I>(x)) * 1099511628211ull;
        }
        auto key = "r13_only\tr14\t" + target + "\t" + d + "\t" + w.c.arm +
                   "\t" + to_string(w.c.step) + "\t" + tag;
        check(hashes.at(key) == hash, "held score changed " + key);
        auto measure = [&](const Vec &y) {
          Selection chosen(y.size()), baseline(y.size());
          return Metrics(w.ids, y, pred, chosen, baseline, {});
        };
        auto a = measure(w.y), b = measure(alternative.other),
             both = measure(alternative.minimum);
        performance << d << '\t' << target << '\t' << tag << '\t' << a.value[2]
                    << '\t' << b.value[2] << '\t' << both.value[2] << '\t'
                    << both.value[3] << '\t';
        if (both.valid())
          performance << both.value[0] << '\t' << both.value[1];
        else
          performance << "NA\tNA";
        performance << '\n';
      }
    }
  }
};
} // namespace growth
int main(int argc, char **argv) try {
  growth::check(argc == 2, "usage: intersection REPORT");
  growth::Compare experiment;
  experiment.load(argv[1]);
  experiment.audit(0, "first");
  experiment.audit(1, "return");
  return 0;
} catch (const std::exception &e) {
  std::cerr << "intersection: " << e.what() << '\n';
  return 1;
}
