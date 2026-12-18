// Offline predictions over a single shared bank. No privileges for
// siblings that ran first in wall-clock time.
#define main r15_nominate
#include "benchmark-r15-forecast.cpp"
#undef main
namespace discover {
template <class... Ts> void emit(ostream &out, const Ts &...xs) {
  int i = 0;
  ((out << (i++ ? "\t" : "") << xs), ...);
  out << '\n';
}
struct Event {
  Ids active;
  Cost deficit;
};
struct Metadata {
  I rhs{}, div{};
  bool operator==(const Metadata &) const = default;
};
using Stream = vector<Event>;
using History = vector<const Cost *>;
struct Sibling {
  map<string, Stream> arms;
  vector<Metadata> meta;
  Sibling(const string &path) {
    ifstream in(path);
    string head, arm;
    check(getline(in, head) &&
              head == "arm\tevent\trow\tactive\trhs\tdivisor\tdeficit_signed",
          "bad trace format");
    for (string line; getline(in, line);) {
      auto t = split(line, '\t');
      check(t.size() == 7, "partial trace");
      arm = t[0];
      int j = num(t[1]), i = num(t[2]), a = num(t[3]);
      Metadata row{num<I>(t[4]), num<I>(t[5])};
      T d = num<T>(t[6]);
      check((arm == "all" || arm == "first" || arm == "light" ||
             arm == "diverse") &&
                j > 0 && i >= 0 && row.div > 0 &&
                (a == 0 || (a == 1 && d <= 0)),
            "invalid rejection row");
      if (i == int(meta.size()))
        meta.push_back(row);
      check(meta.at(i) == row, "unstable shared coordinates");
      auto &stream = arms[arm];
      if (j == int(stream.size()) + 1)
        stream.emplace_back();
      auto &e = stream.back();
      check(j == int(stream.size()) && i == int(e.active.size()),
            "trace ordering");
      if (j > 1)
        check(stream[j - 2].active.at(i) <= a, "nonmonotone admissions");
      e.active.push_back(a);
      e.deficit.push_back(d);
    }
    check(in.eof() && !arms.empty(), "missing trace");
    for (auto &[key, s] : arms)
      for (auto &e : s)
        check(e.active.size() == meta.size() &&
                  *max_element(e.deficit.begin(), e.deficit.end()) > 0,
              "not a complete rejection event");
  }
  History prefix(size_t t, int &repeats) const {
    History h;
    repeats = 0;
    for (auto &[arm, s] : arms)
      for (size_t i = 0; i < min(s.size(), t); ++i) {
        auto &d = s[i].deficit;
        if (any_of(h.begin(), h.end(), [&](auto v) { return *v == d; }))
          ++repeats;
        else
          h.push_back(&d);
      }
    return h;
  }
  struct Scores {
    Ids candidates;
    Vec last, count;
    Mat v, h;
    int pairs{}, overlap{}, near_overlap{}, rank{}, near_rank{};
    Vec positive, near;
    double energy{}, near_energy{};
    Scores(const Sibling &b, const History &prefix, const Cost &recent,
           const Ids &active, bool novel) {
      for (size_t i = 0; i < active.size(); ++i)
        if (!active[i]) {
          int n = count_if(prefix.begin(), prefix.end(),
                           [&](auto p) { return p->at(i) > 0; });
          if (novel && n)
            continue;
          candidates.push_back(i);
          count.push_back(n);
          last.push_back(double(recent[i]) / b.meta[i].div);
        }
      size_t n = candidates.size(), m = prefix.size();
      if (!n)
        return;
      v.assign(n, Vec(m));
      h = v;
      Mat controls(5, Vec(n));
      for (size_t i = 0; i < n; ++i) {
        int j = candidates[i];
        auto q = b.meta[j];
        controls[0][i] = 1;
        controls[1][i] = last[i];
        controls[2][i] = count[i];
        controls[3][i] = double(q.rhs) / q.div;
        controls[4][i] = log(double(q.div));
        for (size_t k = 0; k < m; ++k) {
          auto d = double(prefix[k]->at(j)) / q.div;
          v[i][k] = max(0., d);
          h[i][k] = clamp(d, -1., 1.);
        }
      }
      for (size_t k = 0; k < m; ++k)
        for (size_t l = 0; l < k; ++l) {
          ++pairs;
          bool pos = false, nearby = false;
          for (size_t i = 0; i < n; ++i) {
            pos |= v[i][k] > 0 && v[i][l] > 0;
            nearby |= h[i][k] > -1 && h[i][l] > -1;
          }
          overlap += pos;
          near_overlap += nearby;
        }
      Spectrum a(v, controls), c(h, controls);
      rank = a.rank;
      near_rank = c.rank;
      energy = a.energy;
      near_energy = c.energy;
      positive = a.lift;
      near = c.lift;
    }
    Ids order(const string &strategy) const {
      Ids seq(candidates.size());
      iota(seq.begin(), seq.end(), 0);
      bool last_first = strategy == "last" || strategy == "count_last" ||
                        strategy == "last_near";
      stable_sort(seq.begin(), seq.end(), [&](int i, int j) {
        if (strategy == "physical")
          return false;
        if (strategy != "last" && count[i] != count[j])
          return count[i] > count[j];
        if (last_first && last[i] != last[j])
          return last[i] > last[j];
        if (strategy == "positive" || strategy == "near" ||
            strategy == "last_near") {
          auto &x = strategy == "positive" ? positive : near;
          return llround(x[i] * 1.e8) > llround(x[j] * 1.e8);
        }
        return false;
      });
      for (int &i : seq)
        i = candidates[i];
      return seq;
    }
  };
  void forecast(const string &dataset, ostream &metrics,
                ostream &results) const {
    for (auto &[arm, s] : arms)
      for (size_t t = 1; t < s.size(); ++t) {
        int repeats;
        auto h = prefix(t, repeats);
        for (bool novel : {false, true}) {
          auto scope = novel ? "fresh" : "all";
          Scores p(*this, h, s[t - 1].deficit, s[t].active, novel);
          vector<pair<string, Ids>> nominations;
          for (string name : {"physical", "last", "count", "count_last",
                              "positive", "near", "last_near"})
            nominations.emplace_back(name, p.order(name));
          // Current slacks are used only below, after all orders are frozen.
          auto &target = s[t].deficit;
          bool duplicate =
              any_of(h.begin(), h.end(), [&](auto v) { return *v == target; });
          int pos = count_if(p.candidates.begin(), p.candidates.end(),
                             [&](int i) { return target[i] > 0; });
          emit(metrics, dataset, arm, t + 1, scope, p.candidates.size(), pos,
               h.size(), repeats, duplicate, p.pairs, p.overlap, p.near_overlap,
               p.rank, p.near_rank, p.energy, p.near_energy);
          for (auto &[name, seq] : nominations) {
            int first = 0, one = 0, eight = 0, sixtyfour = 0;
            for (size_t j = 0; j < seq.size(); ++j)
              if (target[seq[j]] > 0) {
                if (!first)
                  first = j + 1;
                one += j < 1;
                eight += j < 8;
                sixtyfour += j < 64;
              }
            emit(results, dataset, arm, t + 1, scope, name, p.candidates.size(),
                 pos, first, one, eight, sixtyfour);
          }
        }
      }
  }
};
} // namespace discover
int main(int argc, char **argv) try {
  using namespace discover;
  check(argc >= 3 && argc % 2 == 1, "usage: sibling CASE PATH [CASE PATH...]");
  ofstream m("columns.tsv"), r("prediction.tsv");
  for (auto f : {&m, &r})
    f->exceptions(ios::badbit | ios::failbit);
  m << setprecision(12);
  emit(m, "case", "arm", "event", "scope", "slate", "positives", "columns",
       "duplicates", "repeated_target", "pairs", "overlap", "near_overlap",
       "rank", "near_rank", "energy", "near_energy");
  emit(r, "case", "arm", "event", "scope", "method", "slate", "positives",
       "first", "hit1", "hit8", "hit64");
  for (int j = 1; j < argc; j += 2)
    Sibling(argv[j + 1]).forecast(argv[j], m, r);
  return 0;
} catch (const std::exception &e) {
  std::cerr << "R16 sibling: " << e.what() << '\n';
  return 1;
}
