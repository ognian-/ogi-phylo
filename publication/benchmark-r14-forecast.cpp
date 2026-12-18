// Growth forecasts. The next batch is used only to score decisions on the
// current bank and its existing coordinates. No new proof is constructed.
#include "benchmark-r14-forecast-features.hpp"
#include <iomanip>
#include <sys/resource.h>

namespace growth {
struct Case {
  string dataset, epoch, arm;
  int step{};
  Viewpoint v;
  Vec y, columns;
  vector<Ids> novel;
};
struct Outputs {
  ofstream coverage{"coverage.tsv"}, frames{"frames.tsv"}, scores{"scores.tsv"},
      hashes{"scores.hash.tsv"}, summary{"summary.tsv"};
  Outputs() {
    for (auto f : {&coverage, &frames, &scores, &hashes, &summary}) {
      f->exceptions(ios::badbit | ios::failbit);
      *f << setprecision(10);
    }
    frames << "dataset\tepoch\tarm\tstep\tframe\trows\tunique\tpaid\topening_"
              "support_changes\tconverged\tn\td\tlower\twork\n";
    coverage
        << "dataset\tepoch\tarm\tstep\told_rows\tadded_rows\told_"
           "unique\tunique_added\tfirst_eligible\tfirst\treturns_"
           "eligible\treturns\tprior_cut\tcontinuing\tpaid_on_arrival\tnovel_"
           "paid_supports\talias_only_hits\tlower_before\tlower_after\tfirst_"
           "seen_birth\tfirst_after_one_batch\n";
    scores << "train\ttest\ttarget\tdataset\tarm\tstep\tmodel\ttrain_"
              "sets\teligible\tevents\tauc\tap\thits50\thits200\tmass50\toutsid"
              "e_direct50\tsupport_reach50\n";
    hashes
        << "train\ttest\ttarget\tdataset\tarm\tstep\tmodel\tscore_bits_hash\n";
    summary << "train\ttest\ttarget\tmodel\tdatasets\ttransitions\tauc\tap\thit"
               "s50\thits200\tmass50\toutside_direct50\tsupport_reach50\n";
  }
};

struct Experiment {
  vector<Case> cases;
  map<string, string> obs;
  Outputs out;
  void path(const string &dataset, const Reader &reader) {
    for (auto &[key, v] : obs)
      check((key == dataset) == (v == reader.obs), "identity crosses folds");
    obs[dataset] = reader.obs;
    auto &frames = reader.frames;
    check(frames.size() >= 2, "missing trajectory");
    Index index;
    vector<const Bank *> past;
    Vec prior;
    int step = -1;
    for (size_t t = 0; t < frames.size(); ++t) {
      auto &f = frames[t];
      auto &b = f.b;
      bool reprice = t && frames[t - 1].b.rows.size() == b.rows.size();
      if (reprice) {
        check(f.reopened(), "unchanged growth frame");
        auto &old = frames[t - 1].b.paid;
        for (size_t i = 0; i < old.size(); ++i)
          if (abs(old[i] - b.initial[i]) > 1.e-10)
            throw runtime_error("changed incoming payment");
        past.back() = &b;
      } else {
        ++step;
        past.push_back(&b);
      }
      auto key = index.add(b, step);
      Slate now(b, key, index.size(), b.paid);
      int moved = 0;
      if (f.reopened()) {
        Slate opening(b, key, index.size(), b.initial);
        index.observe(opening, step, false);
        for (size_t i = 0; i < b.rows.size(); ++i)
          moved += (b.initial[i] > 0) != (b.paid[i] > 0);
        // A standalone prefix supplied by repricing must not change its
        // actual discovery support. A same-bank restart may choose a new slate.
        if (t && !reprice)
          check(moved == 0, "reprice changed discovery support");
      }
      index.observe(now, step, !reprice);
      out.frames << dataset << '\t' << f.epoch << '\t' << f.arm << '\t' << step
                 << '\t' << f.t << '\t' << b.rows.size() << '\t' << index.size()
                 << '\t'
                 << count_if(b.paid.begin(), b.paid.end(),
                             [](double x) { return x > 0; })
                 << '\t' << moved << '\t' << f.converged << '\t' << f.n << '\t'
                 << f.d << '\t' << f.lower << '\t' << f.work << '\n';
      if (t + 1 == frames.size() ||
          frames[t + 1].b.rows.size() == b.rows.size())
        continue;
      auto &c = cases.emplace_back();
      c.dataset = dataset;
      c.step = step;
      c.v = features(past, index, key, now, prior, step);
      prior = now.direct;
      // Only after producing features can we use the next slate.
      auto &future = frames[t + 1];
      auto &next = future.b;
      c.epoch = future.epoch;
      c.arm = future.arm;
      auto &target = future.reopened() ? next.initial : next.paid;
      c.y.resize(index.size());
      c.columns.resize(b.columns);
      int front[4] = {}, hits[4] = {}, born = 0, alias = 0;
      set<Key> added, birth;
      set<Ids> unique;
      Ids inherited(index.size());
      for (size_t i = 0; i < next.rows.size(); ++i) {
        auto &r = next.rows[i];
        bool newrow = int(i) < next.np
                          ? int(i) >= b.np
                          : int(i) - next.np >= int(b.rows.size()) - b.np;
        if (!newrow) {
          int j = int(i) < next.np ? int(i) : int(i) - next.np + b.np;
          c.y[key[j]] += target[i];
          if (target[i])
            inherited[key[j]] = 1;
          continue;
        }
        Key k = normalized(r);
        auto it = index.ids.find(k);
        if (it != index.ids.end()) {
          c.y[it->second] += target[i];
          continue;
        }
        added.insert(k);
        if (target[i]) {
          birth.insert(k);
          auto cols = support(r);
          if (!index.supports.contains(cols))
            unique.insert(move(cols));
        }
      }
      born = birth.size();
      int delayed = 0, after_one = 0;
      for (int i = 0; i < index.size(); ++i) {
        auto status = c.v.rows[i].status;
        ++front[status];
        if (c.y[i] > 0) {
          ++hits[status];
          if (!status && c.v.rows[i].seen_birth) {
            ++delayed;
            after_one += index.history[i].born == step;
          }
          alias += !inherited[i];
        }
      }
      for (auto &cols : unique) {
        c.novel.push_back(cols);
        for (int j : cols)
          ++c.columns[j];
      }
      out.coverage << dataset << '\t' << c.epoch << '\t' << c.arm << '\t'
                   << step << '\t' << b.rows.size() << '\t'
                   << next.rows.size() - b.rows.size() << '\t' << index.size()
                   << '\t' << added.size() << '\t' << front[0] << '\t'
                   << hits[0] << '\t' << front[1] << '\t' << hits[1] << '\t'
                   << hits[2] << '\t' << hits[3] << '\t' << born << '\t'
                   << unique.size() << '\t' << alias << '\t' << f.lower << '\t'
                   << future.lower << '\t' << delayed << '\t' << after_one
                   << '\n';
    }
  }
};

// Fit class-balanced ridge on sufficient statistics. Every informative
// dataset has equal weight, divided among arms and then forecasts.
struct Stats {
  array<Vector, fields> g{};
  Vector rhs{};
  void add(const Stats &s, double w) {
    for (int j = 0; j < fields; ++j) {
      rhs[j] += w * s.rhs[j];
      for (int k = 0; k <= j; ++k)
        g[j][k] += w * s.g[j][k];
    }
  }
  Vector fit(int n) const {
    array<Vector, fields> l{};
    Vector z{}, beta{};
    for (int j = 0; j < n; ++j) {
      double u = rhs[j];
      for (int k = 0; k <= j; ++k) {
        double v = g[j][k];
        for (int i = 0; i < k; ++i)
          v -= l[j][i] * l[k][i];
        if (j == k) {
          check(v > -.01, "Gram");
          l[j][j] = sqrt(.01 + v);
        } else {
          l[j][k] = v / l[k][k];
          u -= l[j][k] * z[k];
        }
      }
      z[j] = u / l[j][j];
    }
    for (int j = n - 1; j >= 0; --j) {
      double u = z[j];
      for (int k = j + 1; k < n; ++k)
        u -= l[k][j] * beta[k];
      beta[j] = u / l[j][j];
    }
    return beta;
  }
};
struct Work {
  const Case &c;
  const vector<Sample> &a;
  const Vec &y;
  Ids ids;
  int pos{};
  Stats s;
  Work(const Case &t, int task)
      : c(t), a(task == 2 ? t.v.cols : t.v.rows),
        y(task == 2 ? t.columns : t.y) {
    for (int i = 0; i < int(a.size()); ++i)
      if (task == 2 || a[i].status == task) {
        ids.push_back(i);
        pos += y[i] > 0;
      }
    if (!valid())
      return;
    for (int i : ids) {
      auto &x = a[i].x;
      double w = y[i] ? .5 / pos : .5 / (ids.size() - pos);
      for (int j = 0; j < fields; ++j) {
        s.rhs[j] += (y[i] ? w : -w) * x[j];
        for (int k = 0; k <= j; ++k)
          s.g[j][k] += w * x[j] * x[k];
      }
    }
  }
  bool valid() const { return pos > 0 && pos < int(ids.size()); }
};
struct Selection {
  // 0 excluded, 1 included, 2 in the randomized boundary bin.
  vector<uint8_t> member;
  int tied{}, slots{};
  explicit Selection(size_t n) : member(n) {}
  double reach(const vector<Ids> &groups) const {
    if (groups.empty())
      return 0;
    double hits = 0;
    for (auto &g : groups) {
      int t = 0;
      bool sure = false;
      for (int j : g) {
        sure |= member[j] == 1;
        t += member[j] == 2;
      }
      double miss = sure ? 0 : 1;
      for (int k = 0; k < t && miss > 0; ++k)
        miss *= double(tied - slots - k) / (tied - k);
      hits += 1 - miss;
    }
    return hits / groups.size();
  }
};
using Measures = array<double, 7>;
struct Metrics {
  Measures value{};
  int n{}, pos{};
  bool valid() const { return pos > 0 && pos < n; }
  Metrics(Ids order, const Vec &y, const vector<Rank> &pred,
          Selection &shortlist, const Selection &baseline,
          const vector<Ids> &novel)
      : n(order.size()) {
    sort(order.begin(), order.end(), [&](int i, int j) {
      return pred[i] == pred[j] ? i < j : pred[i] > pred[j];
    });
    double errors = 0, mass = 0;
    auto &[auc, ap, h50, h200, paid, extra, reach] = value;
    for (int i = 0; i < n;) {
      int j = i, t = 0;
      double sum = 0;
      do {
        int u = order[j++];
        sum += y[u];
        t += y[u] > 0;
      } while (j < n && pred[order[i]] == pred[order[j]]);
      auto fraction = [&](int k) {
        return double(clamp(k - i, 0, j - i)) / (j - i);
      };
      double p = fraction(50);
      if (p > 0 && p < 1) {
        shortlist.tied = j - i;
        shortlist.slots = 50 - i;
      }
      for (int k = i; k < j; ++k) {
        int u = order[k];
        shortlist.member[u] = (p == 1 ? 1 : p > 0 ? 2 : 0);
        if (y[u] && !baseline.member[u])
          extra += p;
      }
      h50 += p * t;
      h200 += fraction(200) * t;
      paid += p * sum;
      mass += sum;
      errors += double(t) * (i - pos + .5 * (j - i - t));
      pos += t;
      ap += double(t) * pos / j;
      i = j;
    }
    if (valid()) {
      auc = 1 - errors / (double(pos) * (n - pos));
      ap /= pos;
    }
    if (mass)
      paid /= mass;
    reach = shortlist.reach(novel);
  }
};
struct Mean {
  int n{};
  Measures sums{};
  void add(const Measures &v) {
    ++n;
    for (int k = 0; k < int(sums.size()); ++k)
      sums[k] += v[k];
  }
  Measures mean() const {
    auto v = sums;
    for (auto &x : v)
      x /= n;
    return v;
  }
};
using Groups = map<string, map<string, Mean>>;
// Exploratory alternatives added after the two-step pilot, before
// scoring later batches. The fixed, equal-budget comparator breaks ties
// in the same known input order. No outcome enters either policy.
vector<Rank> order_policy(const vector<Sample> &a, Ids order,
                          const vector<Rank> &scores, const string &policy) {
  vector<Rank> result(a.size());
  auto rank = [&](const auto &score) {
    sort(order.begin(), order.end(), [&](int i, int j) {
      auto x = score(i), y = score(j);
      return x == y ? i < j : x > y;
    });
  };
  rank([&](int i) { return scores[i]; });
  if (policy == "reserve") {
    auto alternative = order;
    rank([&](int i) { return fixed(a[i], "direct"); });
    for (size_t j = 0; j < order.size(); ++j)
      result[order[j]] = {j < 40 ? 2. : 0., -double(j)};
    int k = 0;
    for (int row : alternative)
      if (result[row][0] == 0 && k < 10)
        result[row] = {1., -double(k++)};
  } else {
    map<int, int> used;
    for (size_t j = 0; j < order.size(); ++j) {
      int row = order[j];
      result[row] = {policy == "block" ? -double(used[a[row].block]++) : 0.,
                     -double(j)};
    }
  }
  return result;
}

void evaluate(Experiment &study, int task, const string &name) {
  vector<Work> work;
  work.reserve(study.cases.size());
  for (auto &c : study.cases)
    work.emplace_back(c, task);
  auto &out = study.out;
  map<string, Groups> table;
  for (string train : {"pooled", "r13_only"}) {
    for (auto &[held, obs] : study.obs) {
      map<string, map<string, vector<const Work *>>> pool;
      for (auto &w : work)
        if (w.c.dataset != held && w.valid() &&
            (train == "pooled" || w.c.epoch == "r13"))
          pool[w.c.dataset][w.c.arm].push_back(&w);
      Stats s;
      for (auto &[d, arms] : pool)
        for (auto &[arm, cases] : arms)
          for (auto p : cases)
            s.add(p->s, 1. / pool.size() / arms.size() / cases.size());
      for (auto &w : work) {
        auto &c = w.c;
        if (c.dataset != held || (train == "r13_only" && c.epoch == "r13"))
          continue;
        // Direct is first so subsequent hits outside its complete tie
        // support can never benefit from an arbitrary tie order.
        vector<pair<string, int>> models{{"direct", 0},
                                         {"uniform", 0},
                                         {"degree", 0},
                                         {"margin", 0},
                                         {"prior", 0},
                                         {"closing", 0},
                                         {"motion", 0},
                                         {"energy", 0},
                                         {"leverage", 0},
                                         {"diffusion", 0},
                                         {"local_fit", basic},
                                         {"temporal_fit", trajectory},
                                         {"residual_fit", spatial},
                                         {"walk_fit", fields}};
        Ids subset, untouched, births;
        for (int i : w.ids)
          if (task == 2 ? w.a[i].occurrence : w.a[i].incidence)
            subset.push_back(i);
        if (!task)
          for (int i : w.ids) {
            if (w.a[i].untouched)
              untouched.push_back(i);
            if (w.a[i].seen_birth)
              births.push_back(i);
          }
        Selection base(w.a.size()), secondary(w.a.size()), clean(w.a.size()),
            introduced(w.a.size());
        for (auto &[tag, n] : models) {
          if (n && pool.empty())
            continue;
          auto beta = s.fit(n);
          vector<Rank> pred(w.a.size());
          for (int i : w.ids) {
            if (!n)
              pred[i] = fixed(w.a[i], tag);
            else
              pred[i][0] = bin(inner_product(beta.begin(), beta.begin() + n,
                                             w.a[i].x.begin(), 0.));
          }
          string id =
              c.dataset + "\t" + c.arm + "\t" + to_string(c.step) + "\t";
          string phase = train + "\t" + c.epoch + "\t";
          auto report = [&](const Ids &rows, Selection &prior,
                            const string &target, const string &label,
                            const vector<Rank> &scores) {
            uint64_t hash = 14695981039346656037ull;
            for (int i : rows)
              for (auto x : scores[i]) {
                check(isfinite(x), "non-finite score");
                hash = (hash ^ bit_cast<uint64_t>(x)) * 1099511628211ull;
              }
            out.hashes << phase << target << '\t' << id << label << '\t' << hash
                       << '\n';
            Selection selected(w.a.size());
            Metrics m(rows, w.y, scores, selected, prior,
                      task == 2 ? c.novel : vector<Ids>{});
            if (label == "direct") {
              prior = move(selected);
              m.value[5] = 0;
            }
            out.scores << phase << target << '\t' << id << label << '\t'
                       << (n ? pool.size() : 0) << '\t' << m.n << '\t' << m.pos;
            for (int j = 0; j < 7; ++j) {
              out.scores << '\t';
              if ((!m.valid() && j < 2) || (!m.pos && j == 4) ||
                  (j == 6 && (task != 2 || c.novel.empty())))
                out.scores << "NA";
              else
                out.scores << m.value[j];
            }
            out.scores << '\n';
            if (m.valid())
              table[phase + target + "\t" + label][held][c.arm].add(m.value);
          };
          report(w.ids, base, name, tag, pred);
          report(subset, secondary,
                 name + (task == 2 ? "_occurrence" : "_incidence"), tag, pred);
          if (!task)
            report(untouched, clean, "first_unused_support", tag, pred);
          if (!task)
            report(births, introduced, "first_seen_birth", tag, pred);
          if (tag == "direct") {
            report(w.ids, base, name, "ordered_direct",
                   order_policy(w.a, w.ids, pred, "ordered"));
          }
          if (task == 2 && (n || tag == "direct" || tag == "degree"))
            report(w.ids, base, name, "block_" + tag,
                   order_policy(w.a, w.ids, pred, "block"));
          if (n || tag == "leverage")
            report(w.ids, base, name, "reserve_" + tag,
                   order_policy(w.a, w.ids, pred, "reserve"));
        }
      }
    }
  }
  for (auto &[prefix, sets] : table) {
    Mean avg;
    int total = 0;
    for (auto &[d, arms] : sets) {
      Mean m;
      for (auto &[arm, v] : arms) {
        m.add(v.mean());
        total += v.n;
      }
      avg.add(m.mean());
    }
    out.summary << prefix << '\t' << avg.n << '\t' << total;
    auto result = avg.mean();
    for (int i = 0; i < 7; ++i) {
      out.summary << '\t';
      if (i == 6 && task != 2)
        out.summary << "NA";
      else
        out.summary << result[i];
    }
    out.summary << '\n';
  }
}
} // namespace growth
int main(int argc, char **argv) try {
  using namespace growth;
  check(argc == 2, "usage: r14-forecast roster.tsv");
  auto started = Clock::now();
  Experiment study;
  ifstream files(argv[1]);
  string line, dataset, last;
  Reader reader;
  set<string> done;
  auto finish = [&]() {
    if (dataset.empty())
      return;
    study.path(dataset, reader);
    reader = Reader{};
  };
  while (getline(files, line)) {
    auto t = split(line, '\t');
    check(t.size() == 5, "roster columns");
    if (t[0] != last) {
      finish();
      dataset = t[1];
      last = t[0];
      check(done.insert(last).second, "nonadjacent history");
    }
    check(t[1] == dataset && (t[2] == "r13" || t[2] == "r14"),
          "roster assignment");
    cerr << line << '\n';
    reader.append(string(t[4]), string(t[2]), string(t[3]));
  }
  finish();
  check(!study.cases.empty(), "empty roster");
  evaluate(study, 0, "first");
  evaluate(study, 1, "return");
  evaluate(study, 2, "column");
  rusage u{};
  check(!getrusage(RUSAGE_SELF, &u), "resource query");
  ofstream costs("costs.tsv");
  costs << "elapsed_s\tdecomposition_s\trss_kib\n"
        << elapsed(started) << '\t' << decomposition_s << '\t' << u.ru_maxrss
        << '\n';
  return 0;
} catch (const std::exception &e) {
  std::cerr << "r14-forecast: " << e.what() << '\n';
  return 1;
}
