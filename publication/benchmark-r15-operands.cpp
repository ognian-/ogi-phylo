// Retrospective comparison of independently verified d10 ledgers. This
// program neither proposes constraints nor produces a certificate.
#include <algorithm>
#include <array>
#include <bit>
#include <bitset>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <unordered_map>
using namespace std;

namespace {
using Sites = vector<int>;
using Partition = array<uint16_t, 298>;
using Mask = bitset<667>;
using Term = pair<int, int64_t>;
using Normal = vector<Term>;

void require(bool ok, const string &msg) {
  if (!ok) throw runtime_error(msg);
}
template <class... T> void line(ostream &os, const T &...fields) {
  int n = 0;
  ((os << (n++ ? "\t" : "") << fields), ...);
  os << '\n';
  require(os.good(), "write failed");
}
struct Geometry {
  int base{}, groups{}, contact{}, metric{};
  int components{}, chart{}, chart_capped{}, network{}, network_capped{};
  uint64_t chart_work{}, network_work{};
  int floor() const { return max(contact, metric) - base; }
};
struct Operand {
  Sites sites;
  int64_t debit{};
  Geometry geo{};
};
struct Row {
  int kind{};
  int64_t index{}, rhs{}, divisor{};
  Normal terms;
  Sites operands;
  bool paid{};
  int leaves{};
};
struct Bank {
  int lower{}, nweight{}, nprim{}, columns{};
  vector<Partition> states;
  vector<Sites> blocks;
  map<int, Operand> operands;
  vector<Row> rows;
};

Bank read_bank(const string &path) {
  ifstream f(path);
  int nsites, nrows, upper, blocks;
  Bank b;
  string tag;
  f >> tag >> nsites >> b.columns >> nrows >> b.nweight >> blocks >> b.nprim >> b.lower >> upper;
  require(f && tag == "H" && nsites == 667 && upper == 629 && nrows > 0 && nrows < 100000,
          "bad header " + path);
  for (int i = 0; i < nsites; ++i) {
    int j, mask, n;
    f >> tag >> j >> mask >> n;
    require(f && tag == "S" && i == j && n >= 0 && n <= 297, "bad site");
    Partition col;
    col.fill(mask);
    for (int k = 0; k < n; ++k) {
      int leaf, value;
      f >> leaf >> value;
      col.at(leaf) = value;
    }
    for (auto v : col) require(v && v < 16 && has_single_bit(v), "ambiguous d10 column");
    b.states.push_back(col);
  }
  int extent = nsites;
  for (int i = 0; i < blocks; ++i) {
    int distinct, width;
    f >> tag >> distinct >> width;
    require(f && tag == "B" && width >= 1 && width <= 32, "bad block");
    Sites key(width);
    for (auto &s : key) f >> s;
    sort(key.begin(), key.end());
    extent += distinct;
    b.blocks.push_back(key);
  }
  require(extent == b.columns, "block coordinates");
  for (int i = 0; i < b.nweight; ++i) {
    int kind, width;
    uint64_t n, d;
    f >> tag >> kind >> n >> d >> width;
    require(f && tag == "W" && width > 0 && width <= 667 && d, "bad weight");
    bool eligible = kind == 0 && n && n % d == 0 && width >= 2 && width <= 32;
    Sites sites(width);
    for (auto &site : sites) {
      uint64_t a, c;
      f >> site >> a >> c;
      eligible &= c && a == c;
    }
    if (eligible) b.operands[i] = {sites, int64_t(n / d)};
  }
  for (int i = 0; i < nrows; ++i) {
    Row r;
    int j, n, labels;
    f >> tag >> j >> r.rhs >> r.divisor >> n;
    require(f && tag == "R" && j == i && r.divisor > 0 && n > 0 && n <= b.columns, "bad row");
    for (int k = 0; k < n; ++k) {
      Term t;
      f >> t.first >> t.second;
      require(t.first >= 0 && t.first < b.columns && t.second, "bad coefficient");
      r.terms.push_back(t);
    }
    sort(r.terms.begin(), r.terms.end());
    f >> r.kind >> r.index >> labels;
    require(f && r.kind >= 0 && r.kind <= 14 && labels >= 0 && labels <= 100000, "bad recipe");
    Sites sites;
    for (int k = 0; k < labels; ++k) {
      uint64_t a, c;
      f >> a >> c;
      if (r.kind >= 5 && r.kind <= 7) {
        require(a && a <= 667 && c == 1, "bad projection");
        sites.push_back(int(a) - 1);
      }
      if (r.kind == 8 || r.kind == 9) {
        if (!k) r.operands.push_back(int(a));
        require(a == uint64_t(r.operands.front()), "different first operand");
        r.operands.push_back(int(c));
      }
    }
    if (!sites.empty()) b.operands[b.nweight + i] = {sites, r.index};
    if (r.kind == 8 || r.kind == 9) {
      require(r.operands.size() == size_t(r.kind - 6), "wrong arity");
      int64_t rhs = r.index;
      map<int, int64_t> sum;
      for (auto id : r.operands) {
        const auto &op = b.operands.at(id);
        rhs += op.debit;
        for (auto site : op.sites) ++sum[site];
      }
      require(r.divisor == 1 && rhs == r.rhs && Normal(sum.begin(), sum.end()) == r.terms,
              "interaction does not equal charged supports plus bonus");
    }
    b.rows.push_back(move(r));
  }
  int paid = 0;
  while (f >> tag && tag == "M") {
    int i;
    uint64_t n, d;
    f >> i >> n >> d;
    require(n && d && !b.rows.at(i).paid, "bad direct payment");
    b.rows[i].paid = true;
    ++paid;
  }
  while (f && tag == "G") {
    int i;
    f >> i;
    auto &g = b.operands.at(i).geo;
    f >> g.base >> g.groups >> g.contact >> g.metric >> g.components >> g.chart >> g.chart_capped >>
        g.chart_work >> g.network >> g.network_capped >> g.network_work >> tag;
    require(f && g.groups >= g.components && g.components > 0 && g.network >= g.base + g.floor(),
            "bad projection pricing diagnostic");
  }
  int count;
  f >> count;
  require(f && tag == "E" && paid == count && !(f >> tag), "bad ledger end " + path);
  for (const auto &[id, o] : b.operands)
    require(!o.sites.empty() && o.sites.size() <= 32 && o.debit > 0 &&
                is_sorted(o.sites.begin(), o.sites.end()) &&
                adjacent_find(o.sites.begin(), o.sites.end()) == o.sites.end(),
            "bad operand");
  return b;
}

void leaves(Bank &b, const string &proof) {
  ifstream f(proof);
  int leaves = 0;
  string s;
  while (getline(f, s)) {
    if (!s.starts_with("topology_certify_hybrid ") || s.find(" kind=leaf ") == string::npos) continue;
    auto at = s.find(" terms=");
    require(at != string::npos, "leaf without terms");
    istringstream terms(s.substr(at + 7));
    int row, last = -1;
    uint64_t weight;
    char sep;
    while (terms >> row >> sep >> weight) {
      require(row > last && sep == ':' && weight, "bad historical leaf");
      ++b.rows.at(row).leaves;
      last = row;
      if (!(terms >> sep)) break;
      require(sep == ',', "leaf delimiter");
    }
    require(last >= 0 && terms.eof(), "bad leaf end");
    ++leaves;
  }
  require(leaves == 467, "wrong historical split tree");
}

// Join the observed partitions on these sites. Number genotypes by first
// appearance in named tip order, then UA, so equality ignores allele names.
Partition partition_of(const Bank &b, const Sites &sites) {
  Partition p{};
  for (int site : sites) {
    const auto &col = b.states.at(site);
    array<uint16_t, 4 * 298> key{};
    uint16_t n = 0;
    for (size_t t = 0; t < p.size(); ++t) {
      auto &id = key[4 * p[t] + countr_zero(col[t])];
      if (!id) id = ++n;
      p[t] = id - 1;
    }
  }
  return p;
}

struct Label {
  Sites key;
  int64_t debit{};
  Geometry geo;
  int uses{}, root{}, leaf{}, pairs{}, triples{};
  int last{}, core{};

  // A coordinate can come last iff two terminals disagree only there.
  // Removing it never invalidates another surviving coordinate's witness.
  // Peel all such coordinates until we have the minimal compulsory seed.
  // Pack 32 literal bases into 64 bits, with UA in the last terminal slot.
  void analyze_order(const Bank &b) {
    array<uint64_t, 298> code{};
    uint64_t positions = 0;
    for (int site : key) {
      const auto &col = b.states.at(site);
      positions = (positions << 2) | 1;
      for (size_t j = 0; j < code.size(); ++j) code[j] = (code[j] << 2) | countr_zero(col[j]);
    }
    bool initial = true;
    while (positions) {
      uint64_t remove = 0;
      for (size_t j = 0; j < code.size(); ++j)
        for (size_t k = 0; k < j; ++k) {
          auto delta = code[k] ^ code[j];
          auto sites = (delta | (delta >> 1)) & positions;
          if (has_single_bit(sites)) remove |= sites;
        }
      if (initial) last = popcount(remove);
      initial = false;
      if (!remove) break;
      positions &= ~remove;
    }
    core = popcount(positions);
  }
};
struct Shapes {
  map<int, int> alias;
  size_t classes{};
  explicit Shapes(const Bank &b) {
    map<Partition, Sites> groups;
    for (int i = 0; i < 667; ++i) groups[partition_of(b, {i})].push_back(i);
    int base = 0;
    for (const auto &[p, ids] : groups) {
      for (int s : ids) alias[s] = base;
      base += int(ids.size());
    }
    classes = groups.size();
  }
  // Multisets, so two equivalent sites still consume two slots.
  Mask mask(const Sites &sites, bool folded = false) const {
    Mask q;
    for (int s : sites) {
      int a = folded ? alias.at(s) : s;
      if (folded)
        while (q.test(a)) ++a;
      q.set(a);
    }
    return q;
  }
};

// Divide numerator and all coefficients by their positive common gcd.
// The stored row divisor scales both sides. Occurrence columns are local
// to their opening and cannot match a historical row on site columns.
Normal normalized(const Row &r) {
  auto key = r.terms;
  int64_t d = r.rhs;
  for (auto [j, v] : key) {
    if (j >= 667) return {};
    d = gcd(d, v);
  }
  for (auto &t : key) t.second /= d;
  key.emplace_back(-1, r.rhs / d);
  return key;
}

struct Pool {
  struct Seed {
    Mask direct, alias;
    int width;
  };
  vector<Seed> seeds;
  map<Sites, int64_t> literal;
  unordered_map<Mask, int64_t> folded;
  set<Partition> partitions;
  set<Normal> inequalities;
  vector<int> widths;
};

Pool catalogue(const Bank &b, const Shapes &shapes) {
  Pool p;
  for (const auto &[id, o] : b.operands) {
    auto &d = p.literal[o.sites];
    d = max(d, o.debit);
  }
  for (const auto &[s, d] : p.literal) {
    auto a = shapes.mask(s, true);
    p.folded[a] = max(p.folded[a], d);
    p.seeds.push_back({shapes.mask(s), a, int(s.size())});
    p.partitions.insert(partition_of(b, s));
    p.widths.push_back(int(s.size()));
  }
  for (const auto &r : b.rows) {
    auto key = normalized(r);
    if (!key.empty()) p.inequalities.insert(move(key));
  }
  require(!p.seeds.empty(), "empty projection pool");
  return p;
}

struct Distance {
  int direct = 33, alias = 33, fragments = 33, prefix = 0;
  bool available{}, adequate{}, parallel{}, genotype{}, first{}, cadence{}, every{};
};

Distance compare(const Label &t, const Shapes &shapes, const Bank &basis, const Pool &pool) {
  Distance r;
  const int width = int(t.key.size());
  const auto x = shapes.mask(t.key), y = shapes.mask(t.key, true);
  auto it = pool.literal.find(t.key);
  r.available = it != pool.literal.end();
  r.adequate = r.available && it->second >= t.debit;
  auto equiv = pool.folded.find(y);
  r.parallel = equiv != pool.folded.end() && equiv->second >= t.debit;
  r.genotype = pool.partitions.contains(partition_of(basis, t.key));
  // Oracle, never a discovery algorithm. Keep 16 distinct intersections
  // with highest cardinality. A splice can freely drop all off-target sites.
  array<Mask, 16> fragments;
  array<int, 16> scores{};
  size_t used = 0;
  bool late = width % 8 == 0 || t.geo.groups == 298;
  for (const auto &q : pool.seeds) {
    auto common = x & q.direct;
    int hits = int(common.count()), cap = max(width, q.width);
    r.direct = min(r.direct, cap - hits);
    r.alias = min(r.alias, cap - int((y & q.alias).count()));
    if (q.width >= 2 && q.width - hits <= 1 && width > hits) {
      r.every = true;
      r.prefix = max(r.prefix, hits);
      if (width - hits == 1) r.first = true;
      if (width - hits == 1 || late) r.cadence = true;
    }
    if (!hits || hits <= scores.back()) continue;
    size_t i = 0;
    while (i < used && scores[i] >= hits && fragments[i] != common) ++i;
    if (i < used && fragments[i] == common) continue;
    if (used < scores.size()) ++used;
    for (size_t j = used - 1; j > i; --j) {
      scores[j] = scores[j - 1];
      fragments[j] = fragments[j - 1];
    }
    scores[i] = hits;
    fragments[i] = common;
  }
  r.fragments = width;
  for (size_t i = 0; i < used; ++i)
    for (size_t j = i; j < used; ++j)
      r.fragments = min(r.fragments, width - int((fragments[i] | fragments[j]).count()));
  require((r.direct == 0) == r.available && r.alias <= r.direct && r.fragments <= r.direct,
          "inconsistent overlap geometry");
  return r;
}

int percentile(vector<int> a, int q) {
  require(!a.empty(), "empty distribution");
  sort(a.begin(), a.end());
  return a[(q * a.size() + 99) / 100 - 1];
}

struct Components {
  vector<int> p;
  explicit Components(size_t n) : p(n) { iota(p.begin(), p.end(), 0); }
  int root(int i) { return p[i] == i ? i : p[i] = root(p[i]); }
  void join(int i, int j) { p[root(i)] = root(j); }
};

struct Report {
  ofstream banks{"banks.tsv"}, stats{"coverage.tsv"}, gaps{"distances.tsv"}, edits{"edits.tsv"},
      groups{"components.tsv"}, audit{"operands.tsv"}, shapes{"rows.tsv"}, histogram{"widths.tsv"},
      rescue{"rescue.tsv"};
  Report() {
    line(banks, "case", "lower", "rows", "columns", "shared_blocks", "eligible_ids", "supports", "width50",
         "width90", "width_ge_28", "pairs", "triples", "operands", "interaction_width50",
         "interaction_width90", "operand_width_ge_28", "normalized_site_rows");
    line(stats, "case", "role", "targets", "same_sites", "same_or_higher", "alias_same_or_higher",
         "same_partition", "within_one", "within_four", "one_call", "every_width", "mutation_debit",
         "one_call_priced", "edit50", "edit90", "alias50", "splice50", "prefix50", "prefix90");
    line(gaps, "case", "k", "site", "alias", "splice", "pairs", "triples", "pair_splice", "triple_splice");
    line(edits, "width", "targets", "uses", "paid627", "leaf_references", "diversity", "contact",
         "metric_or_contact", "late_probe", "any_last", "split_order");
    line(groups, "case", "max_step", "components", "largest", "native_reachable", "native_reached_components",
         "missing_components", "pairs_reachable", "triples_reachable");
    line(audit, "case", "site_ids_one_based", "width", "uses", "paid627", "leaf_references", "distinct",
         "base", "debit", "contact", "metric", "same_sites", "same_or_higher", "same_partition", "edits",
         "alias_edits", "splice_missing", "first", "one_call", "every_width", "prefix", "possible_last",
         "core_size", "components", "chart_absolute", "chart_capped", "chart_work", "network_absolute",
         "network_capped", "network_work");
    line(rescue, "subset", "targets", "short", "gap_1", "gap_2", "gap_3_plus", "needs_11", "chart_calls",
         "chart_caps", "chart_recovers", "chart_work", "network_calls", "network_caps", "network_recovers",
         "network_work", "network_gt_2M", "chart_misses_network_recovers", "network_work_after_chart");
    line(histogram, "case", "width", "eligible_supports", "used_supports", "uses");
    line(shapes, "case", "family", "targets", "same_normalized", "paid627", "same_normalized_paid627",
         "leaf_references", "all_operands_present", "all_operands_priced", "all_same_partition",
         "all_one_call", "all_every_width", "same_normalized_leaf_references");
  }
};

struct Target {
  vector<Label> labels;
  vector<vector<int>> refs;
  vector<Mask> sets;
  explicit Target(Bank &b, const Bank &lp, const Shapes &shapes) {
    require(b.states == lp.states && b.lower == 628 && lp.lower == 627 && b.rows.size() == 2835 &&
                b.rows.size() == lp.rows.size(),
            "historical anchor");
    map<Sites, int> keys;
    for (size_t i = 0; i < b.rows.size(); ++i) {
      auto &r = b.rows[i];
      const auto &s = lp.rows[i];
      require(!normalized(r).empty() && r.kind == s.kind && r.terms == s.terms && r.rhs == s.rhs &&
                  r.divisor == s.divisor && r.index == s.index && r.operands == s.operands,
              "627 and 628 banks disagree at row " + to_string(i));
      r.paid = s.paid;
      refs.emplace_back();
      for (int id : r.operands) {
        const auto &op = b.operands.at(id);
        const auto &twin = lp.operands.at(id);
        require(op.sites == twin.sites && op.debit == twin.debit, "changed operand");
        auto [it, added] = keys.emplace(op.sites, int(labels.size()));
        if (added) {
          auto names = partition_of(b, op.sites);
          require(1 + *max_element(names.begin(), names.end()) == op.geo.groups, "wrong partition size");
          labels.push_back({op.sites, op.debit, op.geo});
          labels.back().analyze_order(b);
          sets.push_back(shapes.mask(op.sites));
        }
        auto &t = labels[it->second];
        require(t.debit == op.debit, "different debits on identical supports");
        refs.back().push_back(it->second);
        t.uses++;
        t.root += r.paid;
        t.leaf += r.leaves;
        t.pairs += r.kind == 8;
        t.triples += r.kind == 9;
      }
    }
    require(keys.size() == 1620 && shapes.classes == 264, "unexpected reference population");
  }

  void geometry(Report &out) const {
    // The full network path starts from its original floor (no chart
    // credit). For the hypothetical chart-first schedule only count its
    // entire cost when the chart alone does not reach the requested goal.
    for (string subset : {"all", "paid627", "leaf_only", "width_le_16", "width_17_26", "width_27_30",
                          "width_31_32", "pair", "triple"}) {
      int n = 0, shorts = 0, one = 0, two = 0, eleven = 0, charts = 0, chart_caps = 0, chart_hits = 0,
          networks = 0, network_caps = 0, network_hits = 0, expensive = 0, additional = 0;
      uint64_t chart_work = 0, network_work = 0, after = 0;
      for (const auto &t : labels) {
        size_t w = t.key.size();
        if ((subset == "paid627" && !t.root) || (subset == "leaf_only" && (t.root || !t.leaf)) ||
            (subset == "pair" && !t.pairs) || (subset == "triple" && !t.triples) ||
            (subset == "width_le_16" && w > 16) || (subset == "width_17_26" && (w < 17 || w > 26)) ||
            (subset == "width_27_30" && (w < 27 || w > 30)) || (subset == "width_31_32" && w < 31))
          continue;
        ++n;
        auto &g = t.geo;
        const auto missing = t.debit - g.floor();
        if (missing <= 0) continue;
        ++shorts;
        const auto goal = g.base + t.debit;
        one += missing == 1;
        two += missing == 2;
        eleven += goal - (g.groups - 1) == 11;
        charts += g.chart_work > 0;
        chart_caps += g.chart_capped;
        chart_hits += g.chart >= goal;
        chart_work += g.chart_work;
        networks += g.network_work > 0;
        network_caps += g.network_capped;
        network_hits += g.network >= goal;
        network_work += g.network_work;
        expensive += g.network_work > 2'000'000;
        if (g.chart < goal) {
          additional += g.network >= goal;
          after += g.network_work;
        }
      }
      line(out.rescue, subset, n, shorts, one, two, shorts - one - two, eleven, charts, chart_caps,
           chart_hits, chart_work, networks, network_caps, network_hits, network_work, expensive, additional,
           after);
    }
    for (int w = 1; w <= 32; ++w) {
      int n = 0, uses = 0, paid = 0, leaves = 0, diverse = 0, contact = 0, metric = 0, late = 0, last = 0,
          split = 0;
      for (const auto &t : labels)
        if (int(t.key.size()) == w) {
          ++n;
          uses += t.uses;
          paid += t.root;
          leaves += t.leaf;
          diverse += t.geo.groups - 1 - t.geo.base >= t.debit;
          contact += t.geo.contact - t.geo.base >= t.debit;
          metric += t.geo.floor() >= t.debit;
          late += w % 8 == 0 || t.geo.groups == 298;
          last += t.last > 0;
          split += t.core == 0;
        }
      if (n) line(out.edits, w, n, uses, paid, leaves, diverse, contact, metric, late, last, split);
    }
  }

  void summarize(const string &id, const Bank &b, const Bank &target, const Shapes &shapes,
                 Report &out) const {
    require(b.states == target.states, "observations or UA differed");
    const auto p = catalogue(b, shapes);
    const set<Sites> blocks(b.blocks.begin(), b.blocks.end());
    int shared = 0, pairs = 0, triples = 0;
    for (const auto &block : target.blocks) shared += blocks.contains(block);
    set<Sites> used;
    vector<int> widths;
    for (const auto &r : b.rows) {
      pairs += r.kind == 8;
      triples += r.kind == 9;
      for (int operand : r.operands) {
        const auto &o = b.operands.at(operand);
        used.insert(o.sites);
        widths.push_back(int(o.sites.size()));
      }
    }
    auto wide = [](int width) { return width >= 28; };
    for (int w = 1; w <= 32; ++w)
      line(out.histogram, id, w, count(p.widths.begin(), p.widths.end(), w),
           count_if(used.begin(), used.end(), [&](const Sites &s) { return int(s.size()) == w; }),
           count(widths.begin(), widths.end(), w));
    line(out.banks, id, b.lower, b.rows.size(), b.columns, shared, b.operands.size(), p.literal.size(),
         percentile(p.widths, 50), percentile(p.widths, 90), count_if(p.widths.begin(), p.widths.end(), wide),
         pairs, triples, used.size(), widths.empty() ? 0 : percentile(widths, 50),
         widths.empty() ? 0 : percentile(widths, 90),
         count_if(used.begin(), used.end(), [&](const Sites &s) { return wide(int(s.size())); }),
         p.inequalities.size());
    vector<Distance> ds;
    for (const auto &t : labels) {
      auto r = compare(t, shapes, target, p);
      ds.push_back(r);
      string sites;
      for (int s : t.key) sites += (sites.empty() ? "" : ",") + to_string(s + 1);
      line(out.audit, id, sites, t.key.size(), t.uses, t.root, t.leaf, t.geo.groups, t.geo.base, t.debit,
           t.geo.contact - t.geo.base, t.geo.metric - t.geo.base, r.available, r.adequate, r.genotype,
           r.direct, r.alias, r.fragments, r.first, r.available || r.cadence, r.available || r.every,
           r.prefix, t.last, t.core, t.geo.components, t.geo.chart, t.geo.chart_capped, t.geo.chart_work,
           t.geo.network, t.geo.network_capped, t.geo.network_work);
    }
    for (string role : {"all", "paid627", "leaf_only", "pair", "triple"}) {
      int literal = 0, strong = 0, alias = 0, terminal = 0, one = 0, four = 0, cadence = 0, every = 0,
          price = 0, both = 0;
      vector<int> direct, a, s, prefix;
      for (size_t j = 0; j < labels.size(); ++j) {
        const auto &t = labels[j];
        const auto &d = ds[j];
        if ((role == "paid627" && !t.root) || (role == "leaf_only" && (t.root || !t.leaf)) ||
            (role == "pair" && !t.pairs) || (role == "triple" && !t.triples))
          continue;
        direct.push_back(d.direct);
        a.push_back(d.alias);
        s.push_back(d.fragments);
        prefix.push_back(d.prefix);
        literal += d.available;
        strong += d.adequate;
        alias += d.parallel;
        terminal += d.genotype;
        one += d.direct <= 1;
        four += d.direct <= 4;
        cadence += d.available || d.cadence;
        every += d.available || d.every;
        price += t.geo.floor() >= t.debit;
        both += d.adequate || (d.cadence && t.geo.floor() >= t.debit);
      }
      line(out.stats, id, role, direct.size(), literal, strong, alias, terminal, one, four, cadence, every,
           price, both, percentile(direct, 50), percentile(direct, 90), percentile(a, 50), percentile(s, 50),
           percentile(prefix, 50), percentile(prefix, 90));
    }
    for (int k : {0, 4, 8, 9, 14}) {
      int n = 0, matches = 0, root = 0, matched_root = 0, leaf = 0, sites = 0, priced = 0, terminal = 0,
          one = 0, every = 0, seats = 0;
      for (size_t i = 0; i < refs.size(); ++i) {
        const auto &r = target.rows[i];
        if (r.kind != k) continue;
        ++n;
        bool hit = p.inequalities.contains(normalized(r));
        matches += hit;
        root += r.paid;
        matched_root += hit && r.paid;
        leaf += r.leaves;
        seats += hit * r.leaves;
        if (refs[i].empty()) continue;
        bool ok = true, enough = true, same = true, visible = true, could = true;
        for (auto v : refs[i]) {
          const auto &d = ds[v];
          ok &= d.available;
          enough &= d.adequate;
          same &= d.genotype;
          visible &= d.available || d.cadence;
          could &= d.available || d.every;
        }
        sites += ok;
        priced += enough;
        terminal += same;
        one += visible;
        every += could;
      }
      require(n > 0, "unexpected historical family");
      line(out.shapes, id, k, n, matches, root, matched_root, leaf, sites, priced, terminal, one, every,
           seats);
    }
    for (int k : {0, 1, 2, 4, 6, 8, 10, 12, 16, 20, 24, 28, 32}) {
      int raw = 0, alias = 0, splice = 0, both[2]{}, spliced[2]{};
      for (const auto &d : ds) {
        raw += d.direct <= k;
        alias += d.alias <= k;
        splice += d.fragments <= k;
      }
      for (const auto &v : refs)
        if (!v.empty()) {
          both[v.size() - 2] += all_of(v.begin(), v.end(), [&](int i) { return ds[i].direct <= k; });
          spliced[v.size() - 2] += all_of(v.begin(), v.end(), [&](int i) { return ds[i].fragments <= k; });
        }
      line(out.gaps, id, k, raw, alias, splice, both[0], both[1], spliced[0], spliced[1]);
    }
    for (int k : {1, 2, 4, 8}) {
      Components cc(sets.size());
      for (size_t i = 0; i < sets.size(); ++i)
        for (size_t j = 0; j < i; ++j)
          if (max(labels[i].key.size(), labels[j].key.size()) - (sets[i] & sets[j]).count() <= size_t(k))
            cc.join(int(i), int(j));
      map<int, int> size;
      set<int> reached;
      int largest = 0, n = 0, both[2]{};
      for (size_t i = 0; i < ds.size(); ++i) {
        int rep = cc.root(int(i));
        largest = max(largest, ++size[rep]);
        if (ds[i].direct <= k) reached.insert(rep);
      }
      for (int c : reached) n += size[c];
      for (const auto &r : refs)
        if (!r.empty())
          both[r.size() - 2] +=
              all_of(r.begin(), r.end(), [&](int i) { return reached.contains(cc.root(i)); });
      line(out.groups, id, k, size.size(), largest, n, reached.size(), size.size() - reached.size(), both[0],
           both[1]);
    }
  }
};
// One cold opening, no historical ledger. Retain every interaction
// participant and directly paid projection, plus a systematic sample
// of the other supports in lexicographic order.
void native_menu(const Bank &b) {
  require(b.lower == 615 && b.rows.size() == 61574, "expected compact-new");
  struct Use {
    int uses{}, paid{};
    int64_t prior{};
  };
  map<Sites, Use> support;
  for (const auto &[id, o] : b.operands) {
    auto &p = support[o.sites];
    p.prior = max(p.prior, o.debit);
  }
  for (size_t j = 0; j < b.rows.size(); ++j) {
    const auto &r = b.rows[j];
    if (r.paid && (r.kind == 0 || (r.kind >= 5 && r.kind <= 7))) {
      int id = r.kind == 0 ? int(r.index) : b.nweight + int(j);
      auto at = b.operands.find(id);
      if (at != b.operands.end()) ++support.at(at->second.sites).paid;
    }
    for (auto id : r.operands) {
      auto &p = support.at(b.operands.at(id).sites);
      ++p.uses;
      p.paid += r.paid;
    }
  }
  size_t ordinal = 0, spare = 0;
  for (const auto &[sites, p] : support) {
    ++ordinal;
    if (!p.uses && !p.paid && spare++ % 32) continue;
    cout << ordinal << ' ' << p.uses << ' ' << p.paid << ' ' << p.prior << ' ' << sites.size();
    for (auto s : sites) cout << ' ' << s + 1;
    cout << '\n';
  }
  require(cout.good(), "native menu write failed");
}
} // namespace

int main(int argc, char **argv) try {
  if (argc != 3) return 2;
  if (string(argv[1]) == "--native-menu") {
    native_menu(read_bank(argv[2]));
    return 0;
  }
  string dir = string(argv[1]) + "/";
  auto target = read_bank(dir + "retained.dat");
  auto lp = read_bank(dir + "historical.dat");
  leaves(target, argv[2]);
  const Shapes shapes(target);
  Target test(target, lp, shapes);
  Report report;
  test.geometry(report);
  for (string id : {"held", "prefix", "compact-repeat", "compact-new", "historical"}) {
    cerr << "comparing " << id << '\n';
    test.summarize(id, id == "historical" ? target : read_bank(dir + id + ".dat"), target, shapes, report);
  }
} catch (const exception &e) {
  cerr << e.what() << '\n';
  return 1;
}
