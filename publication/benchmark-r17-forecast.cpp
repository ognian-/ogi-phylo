// Offline projected operand retention. "plan" reads only preceding
// snapshots. "score" opens a target after the output has been sealed.
#define main r15_unused
#include "benchmark-r15-forecast.cpp"
#undef main
namespace operand {
using namespace discover;
using Key = array<uint16_t, 32>;
struct Entry {
  Key support{};
  uint32_t debit{}, uses{}, paid{}, last{};
};
static_assert(sizeof(Entry) == 80);
struct Info {
  unsigned debit{}, used{}, order{};
  bool paid{}, interaction{};
  Vec best;
  int width{};
};
struct Ref {
  int i{-1};
  unsigned debit{};
};
struct Primitive {
  vector<Ref> ids;
  unsigned bonus{};
};
using Cell = pair<I, I>;
using Index = map<Key, int>;
string encode(const Key &key) {
  string r;
  for (auto j : key)
    if (j)
      r += (r.empty() ? "" : ",") + to_string(j);
  return r;
}
int width(const Key &key) {
  return count_if(key.begin(), key.end(), [](auto n) { return n != 0; });
}
Key decode(string_view text) {
  Key k{};
  int i = 0;
  for (auto v : split(text, ',')) {
    auto n = num(v);
    check(n > 0 && n <= 667 && i < 32 && (!i || n > k[i - 1]), "bad support");
    k[i++] = n;
  }
  check(i >= 2, "short support");
  return k;
}
struct Stream {
  ifstream f;
  explicit Stream(string p) : f(p, ios::binary) {
    f.exceptions(ios::badbit | ios::failbit);
  }
  I word() {
    I v;
    static_assert(endian::native == endian::little);
    f.read(reinterpret_cast<char *>(&v), 8);
    return v;
  }
};
struct Frame {
  I pass{}, columns{}, base{}, priors{}, n{}, d{}, lower{}, weights{}, work{};
  Index idx;
  vector<Key> keys;
  vector<Info> cells;
  vector<Primitive> terms;
  vector<Vec> price;
  string obs, reference;
  Ref add(const Key &k, I debit) {
    check(debit && debit <= INT32_MAX, "invalid projection debit");
    auto [it, inserted] = idx.emplace(k, int(idx.size()));
    if (inserted) {
      keys.push_back(k);
      Info info;
      info.order = cells.size();
      info.width = width(k);
      cells.push_back(info);
    }
    auto &info = cells[it->second];
    info.debit = max(info.debit, unsigned(debit));
    return {it->second, unsigned(debit)};
  }
  // The proof may contain weights newly appended by a crossing.
  // Never import a suffix beyond the immutable prefix into features.
  vector<Ref> catalog(const string &path) {
    ifstream in(path + "/proof.txt");
    string s;
    check(bool(getline(in, s)), "missing proof");
    map<View, View> meta;
    for (auto z : split(s, ' ')) {
      auto p = z.find('=');
      if (p != View::npos)
        meta[z.substr(0, p)] = z.substr(p + 1);
    }
    check(meta.at("proof_version") == "5" && meta.at("upper_bound") == "629",
          "not d10 v5");
    obs = meta.at("observations_sha256");
    reference = meta.at("reference_sha256");
    lower = num<I>(meta.at("lower_bound"));
    auto count = num<I>(meta.at("weight_rows"));
    check(priors <= count, "missing prefix");
    vector<Ref> refs(priors);
    auto field = [](const auto &t, int j, View name) {
      View a = t.at(j);
      check(pop(a, '=') == name, "unexpected weight field");
      return num<I>(a);
    };
    I read = 0;
    while (read < priors && getline(in, s))
      if (s.starts_with("topology_certify_weight_row ")) {
        auto t = split(s, ' ');
        auto id = field(t, 2, "ordinal"), len = field(t, 3, "count"),
             kind = field(t, 4, "kind"), a = field(t, 8, "numerator"),
             b = field(t, 9, "denominator");
        check(id == read++ && len <= 667 && b, "weight row");
        bool ok = kind == 0 && len >= 2 && len <= 32 && a > 0 && a % b == 0;
        Key k{};
        for (I j = 0; j < len; ++j) {
          check(bool(getline(in, s)) &&
                    s.starts_with("topology_certify_weight_site "),
                "weight site");
          auto u = split(s, ' ');
          auto site = field(u, 4, "site");
          check(site && site <= 667 && field(u, 2, "row") == id &&
                    field(u, 3, "ordinal") == j,
                "weight coordinate");
          ok &= field(u, 5, "numerator") == field(u, 6, "denominator");
          if (ok) {
            check(!j || k[j - 1] < site, "unsorted sites");
            k[j] = site;
          }
        }
        if (ok)
          refs[id] = add(k, a / b);
      }
    check(read == priors, "short catalog");
    return refs;
  }
  explicit Frame(const string &path) {
    Stream stream(path + "/discovery.bin");
    char head[104];
    stream.f.read(head, sizeof head);
    const auto magic = View(head, 8);
    check(magic == "L3DISC01" || magic == "L3DISC02", "magic");
    array<I, 24> a{};
    for (auto &v : a)
      v = stream.word();
    check(a[0] == 297 && a[1] == 667 && a[3] == 375 && a[4] <= 100000,
          "state identity");
    columns = a[2];
    base = a[3];
    priors = a[4];
    pass = a[5];
    n = a[10];
    d = a[11];
    I np = a[12], nc = a[14], ns = a[16], count = a[19], cursor = a[20];
    check(np && np < 1000000 && nc < 1000000 && ns <= np + nc && count <= 6 &&
              count % 2 == 0 && cursor < 6 && cursor % 2 == 0 &&
              (count == 6 || count == cursor),
          "extents");
    auto ref = catalog(path);
    ref.resize(priors + np);
    terms.resize(np);
    I labels = 0;
    for (I i = 0; i < np; ++i) {
      auto &row = terms[i];
      auto type = stream.word(), index = stream.word(), len = stream.word();
      check(type <= 13 && len <= a[13] - labels, "invalid primitive");
      labels += len;
      if (type >= 5 && type <= 7) {
        check(len >= 2 && len <= 32, "invalid width");
        Key k{};
        for (I j = 0; j < len; ++j) {
          auto x = stream.word();
          check(x && x <= 667 && (!j || x > k[j - 1]) && stream.word() == 1,
                "nonunit projection");
          k[j] = x;
        }
        ref[priors + i] = add(k, index);
        row.ids.push_back(ref[priors + i]);
      } else if (type == 8 || type == 9) {
        check(len == type - 7 && index <= 297, "malformed interaction");
        set<I> ids;
        for (I j = 0; j < len; ++j) {
          auto p = stream.word(), q = stream.word();
          check(p < q && q < priors + i, "forward operand");
          ids.insert(p);
          ids.insert(q);
        }
        check(ids.size() == len + 1, "operand multiplicity");
        for (I operand : ids) {
          auto z = ref.at(operand);
          check(z.i >= 0, "ineligible interaction");
          row.ids.push_back(z);
        }
        row.bonus = index;
        set<int> seen;
        for (auto z : row.ids)
          if (seen.insert(z.i).second)
            ++cells[z.i].used;
      } else {
        if (type == 0) {
          check(index < priors, "original weight");
          if (ref[index].i >= 0)
            row.ids.push_back(ref[index]);
        }
        stream.f.seekg(len * 16, ios::cur);
      }
    }
    check(labels == a[13], "label count");
    vector<Ids> cuts(nc);
    I inputs = 0;
    for (auto &v : cuts) {
      auto den = stream.word(), k = stream.word();
      check(k > 0 && den >= 2 && k <= a[15] - inputs, "cut extent");
      inputs += k;
      while (k--) {
        auto p = stream.word(), z = stream.word();
        check(p < np && z && z < den, "cut input");
        v.push_back(p);
      }
    }
    check(inputs == a[15], "cut count");
    auto mark = [&](I j) {
      const auto &r = terms.at(j);
      for (auto x : r.ids) {
        cells[x.i].paid = true;
        cells[x.i].interaction |= r.ids.size() > 1;
      }
    };
    set<I> paid;
    for (I i = 0; i < ns; ++i) {
      auto j = stream.word(), u = stream.word(), v = stream.word();
      check(j < np + nc && u && v && paid.insert(j).second, "selection");
      if (j < np)
        mark(j);
      else
        for (int h : cuts[j - np])
          mark(h);
    }
    stream.f.seekg(a[17] + 16 * a[18], ios::cur);
    price.assign(count, Vec(668));
    for (I i = 0; i < count; ++i)
      for (int j = 1; j <= 667; ++j) {
        double p = bit_cast<double>(stream.word());
        check(isfinite(p) && p >= -1.e-4 && p <= 1000, "advisory price");
        price[(i + count - cursor) % count][j] = p;
      }
    auto pos = stream.f.tellg();
    stream.f.seekg(0, ios::end);
    check(I(stream.f.tellg() - pos) ==
              32 + 4 * a[21] * (a[22] ? columns : 667) + a[23] +
                  (magic == "L3DISC02" ? 40 : 0),
          "state tail");
    // Score the support itself and every actual pairing containing it.
    // Repeated sites across operands contribute once per occurrence.
    for (size_t j = 0; j < price.size(); ++j) {
      Vec cost;
      for (size_t i = 0; i < keys.size(); ++i) {
        double z = 0;
        for (auto k : keys[i])
          if (k)
            z += price[j][k];
        cost.push_back(z);
        cells[i].best.push_back(cells[i].debit - z);
      }
      for (auto &r : terms)
        if (r.ids.size() > 1) {
          double margin = r.bonus;
          for (auto x : r.ids)
            margin += x.debit - cost[x.i];
          for (auto x : r.ids)
            cells[x.i].best[j] = max(cells[x.i].best[j], margin);
        }
    }
  }
  void follows(const Frame &b) const {
    check(pass > b.pass && obs == b.obs && reference == b.reference &&
              columns == b.columns && base == b.base && lower >= b.lower,
          "identity or chronology");
    for (auto &key : b.keys)
      check(idx.contains(key), "dropped old operand");
  }
};
struct Method {
  string label;
  int cap{};
  vector<Entry> retained;
};
struct Features {
  Ids paid, dormant;
  Vec direct, lift;
  int rank{};
  double energy{};
  explicit Features(const Frame &f) {
    for (int i = 0; i < int(f.cells.size()); ++i)
      (f.cells[i].paid ? paid : dormant).push_back(i);
    direct.resize(f.cells.size());
    lift = direct;
    if (f.price.empty() || dormant.empty())
      return;
    Mat v, controls(6, Vec(dormant.size()));
    for (size_t j = 0; j < dormant.size(); ++j) {
      int i = dormant[j];
      auto &z = f.cells[i];
      Vec h;
      for (double d : z.best)
        h.push_back(clamp(d, -1., 1.));
      v.push_back(h);
      direct[i] = clamp(z.best[z.best.size() - 2], -8., 1.);
      controls[0][j] = 1;
      controls[1][j] = direct[i];
      controls[2][j] = z.width;
      controls[3][j] = z.debit;
      controls[4][j] = log1p(z.used);
      controls[5][j] = h[h.size() - 2];
    }
    Spectrum sp(v, controls);
    for (size_t j = 0; j < dormant.size(); ++j)
      lift[dormant[j]] = sp.lift[j];
    rank = sp.rank;
    energy = sp.energy;
  }
};
const vector<string> names = {"paid",     "order",    "history", "direct",
                              "spectral", "combined", "joint",   "stable"};
void plan(int argc, char **argv) {
  vector<Method> policy;
  for (int cap : {256, 384})
    for (auto &name : names)
      policy.push_back({name, cap, {}});
  unique_ptr<Frame> before;
  set<Key> ever;
  for (int t = 2; t < argc; ++t) {
    auto f = make_unique<Frame>(argv[t]);
    if (before)
      f->follows(*before);
    Features w(*f);
    cout << "prefix\t" << f->pass << '\t' << f->keys.size() << '\t'
         << w.paid.size() << '\t' << f->price.size() << '\t' << w.rank << '\t'
         << setprecision(12) << w.energy << '\n';
    for (auto &m : policy) {
      check(w.paid.size() <= size_t(m.cap),
            "budget below current paid closure");
      map<Key, const Entry *> old;
      for (auto &e : m.retained)
        old.emplace(e.support, &e);
      vector<Entry> cur;
      Vec score;
      for (size_t j = 0; j < f->keys.size(); ++j) {
        auto &c = f->cells[j];
        const Key &k = f->keys[j];
        auto prev = old.find(k);
        Entry e = prev == old.end() ? Entry{k} : *prev->second;
        e.debit = c.debit;
        e.paid += unsigned(c.paid);
        e.last = f->pass;
        e.uses += c.used > 0;
        cur.push_back(e);
        double h = double(e.paid > 0) + .5 * e.uses / (1. + e.uses) +
                   .5 * c.used / (1. + c.used);
        double d = w.direct[j], u = .25 * w.lift[j];
        const auto &p = m.label;
        double z = p == "history"    ? h
                   : p == "direct"   ? d
                   : p == "spectral" ? d + u
                   : p == "combined" ? d + .25 * h
                   : p == "joint"    ? d + .25 * h + u
                   : p == "stable"   ? d + .25 * h - u
                                     : 0.;
        score.push_back(round(z * 1.e8));
      }
      auto order = w.dormant;
      stable_sort(order.begin(), order.end(),
                  [&](int i, int j) { return score[i] > score[j]; });
      auto keep = w.paid;
      if (m.label != "paid") {
        for (int i : order)
          if (int(keep.size()) < m.cap)
            keep.push_back(i);
          else
            break;
      }
      m.retained.clear();
      m.retained.reserve(m.cap);
      check(m.retained.capacity() == size_t(m.cap), "reserve capacity");
      for (int i : keep)
        m.retained.push_back(cur[i]);
      if (t == argc - 1) {
        ofstream out(to_string(m.cap) + "-" + m.label + ".tsv");
        out.exceptions(ios::badbit | ios::failbit);
        for (auto &e : m.retained)
          out << encode(e.support) << '\t' << e.debit << '\t' << e.paid << '\t'
              << e.uses << '\n';
      }
    }
    for (int i : w.paid)
      ever.insert(f->keys[i]);
    if (t == argc - 1) {
      ofstream out("before.tsv");
      out.exceptions(ios::badbit | ios::failbit);
      for (size_t i = 0; i < f->keys.size(); ++i) {
        auto &k = f->keys[i];
        auto &c = f->cells[i];
        out << encode(k) << '\t' << c.debit << '\t' << c.paid << '\t'
            << ever.contains(k) << '\t' << c.used << '\t' << w.direct[i] << '\t'
            << w.lift[i] << '\n';
      }
    }
    before = move(f);
  }
}
void score(const string &name, const string &parent, const string &target) {
  Frame a(parent), b(target);
  b.follows(a);
  set<Key> prior;
  ifstream in("before.tsv");
  string line;
  int n = 0;
  for (; getline(in, line); ++n) {
    auto t = split(line, '\t');
    check(t.size() == 7, "before");
    Key k = decode(t[0]);
    check(a.keys.at(n) == k && num<unsigned>(t[1]) == a.cells[n].debit &&
              num(t[2]) == int(a.cells[n].paid),
          "wrong prefix");
    if (num(t[3]))
      prior.insert(k);
  }
  check(in.eof() && n == int(a.keys.size()), "short prefix");
  for (int cap : {256, 384})
    for (auto &label : names) {
      set<Key> kept;
      ifstream select(to_string(cap) + "-" + label + ".tsv");
      while (getline(select, line)) {
        auto t = split(line, '\t');
        auto key = decode(t[0]);
        check(t.size() == 4 && a.idx.contains(key) && kept.insert(key).second,
              "invalid slate");
      }
      check(select.eof() && int(kept.size()) <= cap, "memory budget");
      for (size_t i = 0; i < a.keys.size(); ++i)
        if (a.cells[i].paid)
          check(kept.contains(a.keys[i]), "forgot active support");
      int paid = 0, eligible = 0, fresh = 0, hit = 0, first = 0, first_hit = 0,
          joins = 0, join_hit = 0, up = 0;
      for (size_t i = 0; i < b.keys.size(); ++i)
        if (b.cells[i].paid) {
          ++paid;
          auto &k = b.keys[i];
          auto j = a.idx.find(k);
          if (j == a.idx.end()) {
            ++fresh;
            continue;
          }
          auto &c = a.cells[j->second];
          if (c.paid)
            continue;
          bool retained = kept.contains(k);
          ++eligible;
          hit += retained;
          first += !prior.contains(k);
          first_hit += retained && !prior.contains(k);
          joins += b.cells[i].interaction;
          join_hit += retained && b.cells[i].interaction;
          up += b.cells[i].debit > c.debit;
        }
      cout << name << '\t' << label << '\t' << cap << '\t' << kept.size()
           << '\t' << kept.size() * sizeof(Entry) << '\t' << a.pass << '\t'
           << b.pass << '\t' << a.lower << '\t' << b.lower << '\t'
           << a.keys.size() << '\t' << b.keys.size() << '\t' << paid << '\t'
           << fresh << '\t' << eligible << '\t' << hit << '\t' << first << '\t'
           << first_hit << '\t' << joins << '\t' << join_hit << '\t' << up
           << '\n';
    }
}
} // namespace operand
int main(int argc, char **argv) try {
  using namespace operand;
  if (argc >= 3 && string(argv[1]) == "plan")
    plan(argc, argv);
  else if (argc == 5 && string(argv[1]) == "score")
    score(argv[2], argv[3], argv[4]);
  else
    check(false,
          "usage: reserve plan PREFIX... | reserve score NAME PARENT TARGET");
  return 0;
} catch (const std::exception &e) {
  std::cerr << "reserve: " << e.what() << '\n';
  return 1;
}
