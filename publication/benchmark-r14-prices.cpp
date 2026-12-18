// Offline study of historical discovery. Only the native proof checker
// establishes a bound on trees. The rational covers below bound the value
// of one finite row packing and never enter a certificate.
#include "benchmark-r13-forecast-data.hpp"
#include <iomanip>
#include <sstream>

using namespace std;
using namespace partner;
using I = int64_t;
using Wide = __int128_t;
using Amount = pair<I, I>;
using Slate = map<string, Amount>;
using Real = long double;

template <class... Ts> void emit(ostream &o, const Ts &...x) {
  size_t n = 0;
  ((o << (n++ ? "\t" : "") << x), ...);
  o << '\n';
}
I number(View s) { return num<I>(s); }
Real value(Amount q) { return Real(q.first) / q.second; }
Real difference(Amount a, Amount b) {
  return Real(Wide(a.first) * b.second - Wide(b.first) * a.second) / a.second /
         b.second;
}
I ceiling(Amount q) { return q.first / q.second + (q.first % q.second != 0); }
I as_i64(Wide n) {
  check(n >= 0 && n <= INT64_MAX, "arithmetic extent");
  return I(n);
}

struct Run {
  string label, proof, path;
  Amount q;
  int paid, rows, frames;
  I pricing, pivots, after, extra;
  explicit Run(const vector<View> &t) {
    check(t.size() == 17, "run width");
    label = t[1];
    proof = t[14];
    path = t[16];
    frames = num(t[15]);
    q = {number(t[2]), number(t[3])};
    paid = num(t[5]);
    rows = num(t[6]);
    pricing = number(t[10]);
    pivots = number(t[11]);
    after = number(t[12]);
    extra = number(t[13]);
    check(q.second > 0 && ceiling(q) == number(t[4]),
          label + " rounded charge");
  }
};

struct Term {
  string identity;
  int kind;
  I rhs, div;
  vector<pair<int, I>> cells;
};
struct Frame {
  Amount q;
  I pricing{}, pivots{};
  int rows{};
  Slate mass;
  vector<uint64_t> price;
  vector<I> residual;
  bool operator==(const Frame &) const = default;
};
struct Cover {
  Amount q{};
  vector<I> x;
  int repairs{};
  Wide margin(const Term &row) const {
    Wide d = -Wide(row.rhs) * q.second;
    for (auto [j, c] : row.cells)
      d += Wide(x.at(j)) * c;
    return d;
  }
};
struct Prefix {
  string owner;
  Amount original{};
  Slate mass;
  Frame pre;    // pre-action frame, reconstructed for earlier discovery calls
  Frame frozen; // independent refit, or the pre-action frame
  Frame post;   // pricing statistics for admitting this batch
  bool independent{};
  Cover cover;
};

struct Panel {
  string id, header, coordinates;
  int sites{}, columns{}, base{}, cuts{-1};
  map<string, Term> catalog;
  vector<string> primitives, cutkeys;
  map<string, Run> runs;
  vector<Prefix> p;
  explicit Panel(string name) : id(move(name)) {}
  template <class Fn> void each(int rows, Fn fn) const {
    check(rows >= cuts && size_t(rows - cuts) <= primitives.size() &&
              int(cutkeys.size()) == cuts,
          "bank dimensions");
    for (int j = 0; j < rows - cuts; ++j)
      fn(primitives[j], catalog.at(primitives[j]));
    for (auto &k : cutkeys)
      fn(k, catalog.at(k));
  }
  void recipe(const string &line, const vector<View> &t, int &np, int &ng) {
    check(t.size() == 11 && t[2] == "0", "recipe width");
    string key(t[3]);
    bool cut = key.starts_with("g");
    check(key == (cut ? "g" + to_string(ng++) : "p" + to_string(np++)),
          "nonconsecutive ID " + key);
    string identity = line.substr(t[3].data() - line.data());
    auto [it, inserted] = catalog.try_emplace(key);
    auto &r = it->second;
    if (!inserted) {
      check(identity == r.identity, "changed recipe " + key);
      return;
    }
    (cut ? cutkeys : primitives).push_back(key);
    r.identity = move(identity);
    r.kind = num(t[4]);
    r.rhs = number(t[6]);
    r.div = number(t[7]);
    check(r.div > 0 && r.rhs >= 0 && cut == (r.kind == 14), "invalid term");
    for (auto pair : split(t[8], ',')) {
      int j = num(pop(pair, ':'));
      I c = number(pair);
      check(j >= 0 && j < columns && c != 0, "invalid coefficient");
      r.cells.emplace_back(j, c);
    }
    check(!r.cells.empty(), "empty recipe");
  }

  // Check an integer-scaled primal independently. All columns beyond the
  // sites have zero budget, including private bridge and incidence columns.
  void verify(int n, Amount q, const Slate &mass,
              const vector<I> *residual = nullptr) const {
    check(q.second > 0, "invalid scale");
    vector<Wide> load(columns);
    Wide rhs = Wide(base) * q.second;
    for (auto &[key, w] : mass) {
      auto &r = catalog.at(key);
      check(num(View(key).substr(1)) < (key[0] == 'p' ? n - cuts : cuts),
            "payment on absent row");
      const auto a = Wide(w.first) * q.second, d = Wide(w.second) * r.div;
      check(a > 0 && d > 0 && a % d == 0, "unrepresentable weight");
      const auto z = as_i64(a / d);
      rhs += Wide(z) * r.rhs;
      for (auto [j, c] : r.cells)
        load[j] += Wide(z) * c;
    }
    check(rhs == q.first, "incorrect objective");
    for (int j = 0; j < columns; ++j) {
      Wide left = (j < sites ? q.second : 0) - load[j];
      check(left >= 0 && (!residual || left == residual->at(j)),
            "signed residual mismatch");
    }
  }

  struct Trace {
    Slate in;
    int start{};
    vector<Frame> f;
  };
  Trace read(const Run &r, const Run &source) {
    Trace tr;
    string line, basis;
    int np = 0, ng = 0;
    bool ended = false, part = false;
    ifstream in(r.path);
    check(bool(in), "missing history " + r.path);
    while (getline(in, line)) {
      auto t = split(line, '\t');
      check(!t.empty() && !ended, "trailing data");
      const auto tag = t[0];
      if (tag == "H") {
        check(t.size() == 9 && t[1] == "1" && t[2] == "full" && t[8] == "1",
              "unexpected history");
        if (header.empty()) {
          header = line;
          sites = num(t[5]);
          base = num(t[7]);
        }
        check(line == header, "changed case identity");
      } else if (tag == "P") {
        check(!part && t.size() == 6 && t[1] == "0" && t[2] == source.proof,
              "bad parent proof for " + r.label);
        if (cuts < 0) {
          cuts = num(t[5]);
          columns = num(t[3]);
        }
        tr.start = num(t[4]) + cuts;
        check(num(t[5]) == cuts && num(t[3]) == columns &&
                  source.rows == tr.start,
              "parent dimensions " + r.label);
        part = true;
      } else if (tag == "B" || tag == "W") {
        basis += line + '\n';
      } else if (tag == "R") {
        check(t.size() == 11 && num(t[1]) == int(tr.f.size()) - 1,
              "bad recipe time");
        recipe(line, t, np, ng);
        if (!tr.f.empty()) {
          check(t[3][0] == 'p' && tr.f.size() > 1, "unexpected addition");
          tr.f.back().rows++;
        }
      } else if (tag == "M") {
        check(t.size() == 6 && t[2] == "0" && num(t[1]) == int(tr.f.size()) - 1,
              "bad mass time");
        auto &m = tr.f.empty() ? tr.in : tr.f.back().mass;
        check(
            m.emplace(string(t[3]), Amount{number(t[4]), number(t[5])}).second,
            "duplicate payment");
      } else if (tag == "F") {
        check(t.size() == 11 && num(t[1]) == int(tr.f.size()) && t[5] == "1" &&
                  t[6] == "0" && t[10] == "1",
              "incomplete solve");
        auto &f = tr.f.emplace_back();
        f.rows = np + ng;
        f.pricing = number(t[4]);
        f.pivots = number(t[3]);
        f.q = {number(t[7]), number(t[8])};
        check(f.q.second > 0 && ceiling(f.q) == number(t[9]),
              "bad frame charge");
      } else if (tag == "D") {
        auto &f = tr.f.at(tr.f.size() - 1);
        check(t.size() == 6 && num(t[1]) == int(tr.f.size()) - 1 &&
                  t[2] == "0" && num(t[3]) == int(f.price.size()),
              "unordered price");
        f.price.push_back(num<uint64_t>(t[4]));
        f.residual.push_back(number(t[5]));
      } else {
        check(tag == "E" && t.size() == 2 && num(t[1]) == r.frames,
              "missing end");
        ended = true;
      }
    }
    if (coordinates.empty())
      coordinates = basis;
    check(coordinates == basis,
          "changed partition, occurrence ranks or weight catalog");
    check(part && ended && !tr.f.empty() && int(tr.f.size()) == r.frames &&
              ng == cuts && np + ng == r.rows && tr.start == tr.f.front().rows,
          "history size");
    verify(tr.start, source.q, tr.in);
    check(int(tr.in.size()) == source.paid, "initial payees");
    I work = 0, pivots = 0;
    for (auto &f : tr.f) {
      check(int(f.price.size()) == columns, "missing prices");
      verify(f.rows, f.q, f.mass, &f.residual);
      work += f.pricing;
      pivots += f.pivots;
    }
    auto &first = tr.f.front();
    auto &last = tr.f.back();
    check(first.pricing == r.pricing && first.pivots == r.pivots &&
              work == r.pricing + r.after && pivots == r.pivots + r.extra &&
              last.q == r.q && int(last.mass.size()) == r.paid,
          "run mismatch " + r.label);
    return tr;
  }

  // Round a dual into nonnegative integer ticks. First satisfy inequalities
  // supported entirely on occurrences. Then increase site coordinates,
  // which cannot invalidate any earlier constraint. Recheck every row.
  Cover make_cover(const Frame &f, I scale) const {
    Cover c;
    c.q.second = scale;
    for (auto u : f.price) {
      auto x = bit_cast<double>(u);
      check(isfinite(x) && x >= -1e-5 && x < 1e6, "bad numerical price");
      c.x.push_back(llround(max(0., x) * scale));
    }
    for (int pass = 0; pass < 2; ++pass)
      each(f.rows, [&](auto &key, auto &r) {
        bool hasSite = false;
        I best = 0;
        int index = -1;
        for (auto [j, z] : r.cells) {
          if (j < sites) {
            check(z > 0, "negative site coefficient");
            hasSite = true;
          }
          if ((j < sites) == bool(pass) && z > best) {
            best = z;
            index = j;
          }
        }
        if (hasSite != bool(pass))
          return;
        auto deficit = -c.margin(r);
        if (deficit <= 0)
          return;
        check(best > 0, "unrepairable row " + key);
        c.x[index] = as_i64(Wide(c.x[index]) + (deficit + best - 1) / best);
        ++c.repairs;
      });
    each(f.rows, [&](auto &key, auto &r) {
      check(c.margin(r) >= 0, "infeasible cover " + key);
    });
    Wide amount = Wide(base) * scale;
    for (int j = 0; j < sites; ++j)
      amount += c.x[j];
    c.q.first = as_i64(amount);
    check(difference(c.q, f.q) >= 0, "weak duality failed");
    return c;
  }
  void assemble() {
    const bool d3 = id == "d3";
    const auto original = [&](int i) -> const Run & {
      return runs.at("discovery" + to_string(i));
    };
    const auto repriced = [&](int i) -> const Run & {
      return runs.at("frozen" + to_string(i));
    };
    if (d3)
      for (int t = 0; t < 4; ++t) {
        // These four stand-alone histories predate the study. The input
        // payments, not their repriced alternatives, are the discovery labels.
        const auto &src = original(t);
        auto snap = read(repriced(t), src);
        Prefix x;
        x.owner = src.label;
        x.original = src.q;
        x.mass = move(snap.in);
        x.pre = x.frozen = snap.f.at(0);
        x.independent = true;
        if (t) {
          x.post.pricing = src.after;
          x.post.pivots = src.extra;
        }
        const auto &action = original(t + 1);
        check(x.pre.pricing == action.pricing && x.pre.pivots == action.pivots,
              "different discovery restart");
        p.push_back(move(x));
      }
    const Run *parent = &original(d3 ? 4 : 0);
    check(!runs.contains("incremental") || runs.contains("more"),
          "incremental tail without intermediate path");
    for (const string &stage : {"tail"s, "extra"s, "more"s, "incremental"s}) {
      const bool primary = stage == "tail" || stage == "extra";
      if (!primary && !runs.contains(stage))
        break;
      const auto &action = runs.at(stage);
      auto tr = read(action, *parent);
      if (stage == "tail") {
        Prefix x;
        x.original = parent->q;
        x.owner = parent->label;
        x.mass = tr.in;
        if (d3) {
          x.post.pricing = parent->after;
          x.post.pivots = parent->extra;
        }
        p.push_back(move(x));
      }
      auto &start = p.back();
      check(start.mass == tr.in && start.original == parent->q,
            "changed input packing");
      start.pre = tr.f.front();
      const int origin = int(p.size()) - 1;
      if (d3 && primary) {
        const auto &repeat = runs.at("single" + to_string(origin + 1));
        auto replica = read(repeat, *parent);
        check(replica.in == tr.in && replica.f.size() == 2 &&
                  replica.f[0] == tr.f[0] && replica.f[1] == tr.f[1],
              "inconsistent single-round replication");
        for (int j : {0, 1}) {
          auto alone = read(repriced(origin + j), j ? repeat : *parent);
          check(alone.start == tr.f[j].rows &&
                    alone.in == (j ? tr.f[j].mass : tr.in),
                "frozen checkpoint drift");
          if (!j)
            check(alone.f[0] == tr.f[0], "parent refit is not identical");
          else {
            // The reinstalled basis may select a different optimal point.
            // Neither its price nor its payments replace the real trajectory.
            Prefix x;
            x.original = tr.f[1].q;
            x.mass = tr.f[1].mass;
            x.owner = repeat.label;
            x.independent = true;
            x.frozen = alone.f[0];
            x.pre = x.post = tr.f[1];
            p.push_back(move(x));
            continue;
          }
          start.independent = true;
          start.frozen = alone.f[0];
        }
      }
      for (size_t j = p.size() - origin; j < tr.f.size(); ++j) {
        auto &f = tr.f[j];
        Prefix x;
        x.original = f.q;
        x.mass = f.mass;
        x.pre = x.post = f;
        x.owner =
            (j + 1 == tr.f.size() ? stage : stage + "-frame" + to_string(j));
        p.push_back(move(x));
      }
      parent = &action;
    }
    for (size_t i = 0; i < p.size(); ++i) {
      auto &x = p[i];
      if (!x.independent)
        x.frozen = x.pre;
      if (i)
        check(p[i - 1].pre.rows < x.pre.rows && x.post.pricing > 0,
              "non-growing prefix");
      check(x.pre.rows == x.frozen.rows, "frozen dimensions");
      verify(x.pre.rows, x.original, x.mass);
      // Try both the packing scale and a fine decimal scale. Every
      // candidate must pass the full integer check before comparison.
      for (const Frame *frame : {&x.pre, &x.frozen}) {
        for (I scale : array<I, 2>{frame->q.second, 100000000000LL}) {
          auto y = make_cover(*frame, scale);
          if (!x.cover.q.second || difference(y.q, x.cover.q) < 0)
            x.cover = move(y);
        }
      }
      for (auto q : {x.original, x.pre.q, x.frozen.q})
        check(difference(x.cover.q, q) >= 0, "invalid primal-dual bracket");
    }
  }
};

struct Output {
  ofstream prefix{"prefixes.tsv"}, batch{"batches.tsv"}, classes{"classes.tsv"},
      retain{"retention.tsv"}, trace{"payments.tsv"}, bounds{"covers.tsv"},
      state{"states.tsv"}, balance{"balance.tsv"};
  Output() {
    for (auto *s : {&prefix, &batch, &classes, &retain, &trace, &bounds, &state,
                    &balance}) {
      s->exceptions(ios::badbit | ios::failbit);
      *s << setprecision(14);
    }
    prefix << "case\tstep\towner\trows\tadded\tpaid\toriginal_n\toriginal_"
              "d\tceiling\tpost_work\tpost_pivots\t"
           << "withheld_n\twithheld_d\twithheld_work\twithheld_"
              "pivots\tindependent\t"
           << "old_cap_n\told_cap_d\tnew_cap_n\tnew_cap_d\tcharge_delta\tmin_"
              "gain\tmax_gain\tstrict\n";
    batch << "case\tbirth\tobserved_through\tfamily\told_"
             "violation\tadded\timmediate\tdelayed_first\t"
          << "never_direct\tpaid_at_end\treturned_by_end\n";
    classes << "case\tstep\tbirth\tfamily\tpaid\tpersistent\timmediate\tdelayed"
               "_first\treturned\texited\n";
    retain << "case\tfrom\tto\tpaid_from\tpaid_to\tin_"
              "both\tuninterrupted\treentered\tunion\n";
    trace << "case\trow\tfamily\tbirth\tfirst_paid\told_violation\tdirect_"
             "mask\treturn_events\t"
          << "margin_n\tmargin_d\n";
    bounds << "case\tstep\tcolumn\tx_n\tx_d\n";
    balance << "case\tstep\td\tviolating_payees\tpositive_n\tother_new_n\t"
               "old_n\tunused_sites_n\tunused_occurrences_n\tnet_n\n";
    state << "case\tstep\trows\tpre_n\tpre_d\tfrozen_n\tfrozen_"
             "d\tindependent\tchanged_price_bits\t"
          << "changed_support\tchanged_masses\tcap_n\tcap_d\tcap_repairs\tcap_"
             "minus_original\tprice_delta_above_1e7_inverse\tprice_delta_max\n";
  }
  void finish() {
    for (auto *s : {&prefix, &batch, &classes, &retain, &trace, &bounds, &state,
                    &balance})
      s->close();
  }
};
struct Events {
  int paid{}, persistent{}, immediate{}, delayed{}, returned{}, exited{};
};
struct Cohort {
  int count{}, immediate{}, delayed{}, never{}, last{}, returned{};
};
string family(int kind) {
  switch (kind) {
  case 2:
    return "bridge";
  case 3:
    return "incidence";
  case 4:
    return "shape";
  case 14:
    return "cut";
  default:
    return "other";
  }
}

// A row's violation is not its gain. Account exactly for the difference
// using the new slate and one feasible cover of the inherited rows.
string decimal(Wide x) {
  if (x < 0)
    return "-" + decimal(-x);
  string s;
  do {
    s += char('0' + x % 10);
    x /= 10;
  } while (x);
  reverse(s.begin(), s.end());
  return s;
}
void decompose(const Panel &a, int t, Output &out) {
  const auto &x = a.p[t];
  const auto &old = a.p[t - 1];
  const auto &c = old.cover;
  Wide positive = 0, other = 0, prior = 0, sites = 0, occ = 0;
  int payees = 0;
  vector<Wide> load(a.columns);
  for (auto &[key, w] : x.mass) {
    const auto &row = a.catalog.at(key);
    // verify() already checked exact divisibility and the signed loads.
    const auto z =
        Wide(w.first) * x.original.second / (Wide(w.second) * row.div);
    for (auto [j, k] : row.cells)
      load[j] += z * k;
    const auto margin = z * c.margin(row);
    if (key[0] == 'g' || num(View(key).substr(1)) < old.pre.rows - a.cuts) {
      check(margin >= 0, "old cover infeasible");
      prior += margin;
    } else if (margin < 0) {
      ++payees;
      positive -= margin;
    } else
      other += margin;
  }
  for (int j = 0; j < a.columns; ++j) {
    if (j < a.sites)
      sites += c.x[j] * (x.original.second - load[j]);
    else
      occ -= c.x[j] * load[j];
  }
  auto net = positive - other - prior - sites - occ;
  check(net == Wide(x.original.first) * c.q.second -
                   Wide(c.q.first) * x.original.second,
        "charge decomposition");
  emit(out.balance, a.id, t, decimal(Wide(x.original.second) * c.q.second),
       payees, decimal(positive), decimal(other), decimal(prior),
       decimal(sites), decimal(occ), decimal(net));
}

void report(const Panel &a, Output &out) {
  const auto &id = a.id;
  const auto &p = a.p;
  const int last = int(p.size()) - 1;
  for (int t = 0; t <= last; ++t) {
    auto &x = p[t];
    int changed = 0, delta = 0, deltaMass = 0;
    int material = 0;
    double largest = 0;
    for (int j = 0; j < a.columns; ++j) {
      changed += (x.pre.price[j] != x.frozen.price[j]);
      const auto dist = abs(bit_cast<double>(x.pre.price[j]) -
                            bit_cast<double>(x.frozen.price[j]));
      material += dist > 1e-7;
      largest = max(largest, dist);
      emit(out.bounds, id, t, j, x.cover.x[j], x.cover.q.second);
    }
    for (auto &[key, w] : x.mass) {
      auto i = x.frozen.mass.find(key);
      if (i == x.frozen.mass.end()) {
        ++delta;
        ++deltaMass;
      } else
        deltaMass += difference(w, i->second) != 0;
    }
    for (auto &[key, w] : x.frozen.mass)
      if (!x.mass.contains(key)) {
        ++delta;
        ++deltaMass;
      }
    const bool paired = x.independent && t >= 4;
    emit(out.state, id, t, x.pre.rows, x.pre.q.first, x.pre.q.second,
         x.frozen.q.first, x.frozen.q.second, x.independent,
         paired ? to_string(changed) : "NA", delta, deltaMass, x.cover.q.first,
         x.cover.q.second, x.cover.repairs, difference(x.cover.q, x.original),
         paired ? to_string(material) : "NA", paired ? largest : -1);
    if (t) {
      decompose(a, t, out);
      const auto &prev = p[t - 1];
      const auto cap = prev.cover.q;
      const auto prior = prev.frozen.q;
      // The larger of two checked primal objectives is still feasible.
      const auto best = difference(prev.pre.q, prior) > 0 ? prev.pre.q : prior;
      const auto low = difference(x.original, cap);
      emit(out.prefix, id, t, x.owner, x.pre.rows, x.pre.rows - prev.pre.rows,
           x.mass.size(), x.original.first, x.original.second,
           ceiling(x.original), x.post.pricing, x.post.pivots, prior.first,
           prior.second, prev.frozen.pricing, prev.frozen.pivots,
           prev.independent, cap.first, cap.second, x.cover.q.first,
           x.cover.q.second, difference(x.original, prior), low,
           difference(x.cover.q, best), low > 0);
    }
    for (int u = t + 1; u <= last; ++u) {
      int shared = 0, continuous = 0;
      for (auto &[key, w] : x.mass)
        if (p[u].mass.contains(key)) {
          ++shared;
          bool all = true;
          for (int j = t + 1; j < u; ++j)
            all &= p[j].mass.contains(key);
          continuous += all;
        }
      emit(out.retain, id, t, u, x.mass.size(), p[u].mass.size(), shared,
           continuous, shared - continuous,
           x.mass.size() + p[u].mass.size() - shared);
    }
  }
  map<tuple<int, int, string>, Events> events;
  map<tuple<int, string, int>, Cohort> groups;
  a.each(p.back().pre.rows, [&](const string &key, const Term &row) {
    int birth = 0, first = -1, returns = 0;
    const auto kind = family(row.kind);
    if (key[0] == 'p') {
      const int j = num(View(key).substr(1));
      while (j >= p.at(birth).pre.rows - a.cuts)
        ++birth;
    }
    int violation = -1;
    I margin = 0, den = 0;
    if (birth) {
      const auto &old = p[birth - 1].cover;
      auto m = old.margin(row);
      check(m >= INT64_MIN && m <= INT64_MAX, "margin extent");
      margin = I(m);
      den = as_i64(Wide(old.q.second) * row.div);
      violation = m < 0;
    }
    string mask(birth, '-');
    bool previous = false;
    for (int t = birth; t <= last; ++t) {
      auto &z = events[{t, birth, kind}];
      bool paid = p[t].mass.contains(key);
      mask += paid ? '1' : '0';
      if (paid) {
        ++z.paid;
        if (previous)
          ++z.persistent;
        else if (first >= 0) {
          ++z.returned;
          ++returns;
        } else if (t == birth)
          ++z.immediate;
        else
          ++z.delayed;
        if (first < 0)
          first = t;
      } else if (previous)
        ++z.exited;
      previous = paid;
    }
    if (birth) {
      check(row.kind == 3 || row.kind == 4, "unknown growth family");
      auto &g = groups[{birth, kind, violation}];
      ++g.count;
      g.immediate += first == birth;
      g.delayed += first > birth;
      g.never += first < 0;
      g.last += previous;
      g.returned += returns > 0;
    }
    if (birth || first >= 0)
      emit(out.trace, id, key, kind, birth, first, violation, mask, returns,
           margin, den);
  });
  for (auto &[key, z] : events) {
    auto &[t, birth, kind] = key;
    check(z.paid == z.immediate + z.delayed + z.returned + z.persistent,
          "payment accounting");
    emit(out.classes, id, t, birth, kind, z.paid, z.persistent, z.immediate,
         z.delayed, z.returned, z.exited);
  }
  for (auto &[key, g] : groups) {
    auto &[birth, kind, violation] = key;
    emit(out.batch, id, birth, last, kind, violation, g.count, g.immediate,
         g.delayed, g.never, g.last, g.returned);
  }
}
int main() try {
  Output out;
  for (const string &id : {"d3"s, "d4"s}) {
    Panel panel(id);
    ifstream in("runs.tsv");
    string line;
    check(bool(getline(in, line)), "missing run file");
    while (getline(in, line)) {
      auto t = split(line, '\t');
      if (t.at(0) == id)
        check(panel.runs.emplace(string(t.at(1)), Run(t)).second,
              "duplicate run");
    }
    panel.assemble();
    report(panel, out);
  }
  out.finish();
} catch (const exception &e) {
  cerr << e.what() << '\n';
  return 1;
}
