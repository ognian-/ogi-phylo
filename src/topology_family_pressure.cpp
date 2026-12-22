// Conditional tightening of a signed clade cover at the verified lower endpoint.
// Inputs describe domains. Coverage and disjointness of those domains are
// separate premises. We re-count their mass and never trust an input price.
#include "topology_family_commands.hpp"
#include "topology_certify_intake.hpp"
#include "topology_family_premise.hpp"
#include "topology_family_profiles.hpp"
#include "topology_family_math.hpp"
#include "larch3_certificate_cli.hpp"
#include <ogi/sha256.hpp>

namespace matsen::larch3::family_commands {
namespace {

constexpr size_t vertex_limit = 128, edge_limit = 512, site_limit = 32;
constexpr size_t tree_limit = 5000;
using extent = symbolic_region;
struct block {
  size_t sites[site_limit]{}, size{};
  uint64_t weight{};
  extent options{};
  bool paid{}, impossible{};
};

bool same(const uint64_t* x, const uint64_t* y, size_t words) noexcept {
  return !__builtin_memcmp(x, y, words * sizeof(uint64_t));
}

bool crosses(const uint64_t* x, const uint64_t* y, size_t words) noexcept {
  uint64_t common{}, left{}, right{};
  for (size_t j = 0; j < words; ++j) {
    common |= x[j] & y[j];
    left |= x[j] & ~y[j];
    right |= y[j] & ~x[j];
  }
  return common && left && right;
}

struct projection_bank {
  run& job;
  const topology_bound_input input;
  const slack_rows& rows;
  const buffer<uint64_t>& residual;
  uint64_t gap;
  string_view arm;
  size_t words{(input.leaves + 63) / 64};
  topology_bound_meter& work{job.work};
  memory_budget& mem{job.memory};
  error& err{job.err};
  buffer<block> blocks{mem, true};
  buffer<extent> singles{mem, true}, options{mem, true};
  buffer<size_t> by_row{mem, true}, cuts{mem, true}, index{mem, true};
  buffer<uint64_t> masks{mem, true};
  size_t enumerated{}, guaranteed{};

  bool bad(const char* msg) noexcept { return fail(err, errc::invalid_graph, 0, msg); }
  bool limit(const char* msg) noexcept { return fail(err, errc::resource_limit, 0, msg); }
  template <class T>
  bool push(buffer<T>& out, const T& v) noexcept {
    return work.take() && (out.size() < out.capacity() || work.take(out.size())) && out.push(v, err);
  }
  size_t count() const noexcept { return masks.size() / words; }
  const uint64_t* mask(size_t i) const noexcept { return masks.data() + words * i; }
  size_t slot(const uint64_t* x) const noexcept {
    uint64_t h = 14695981039346656037ull;
    for (size_t k = 0; k < words; ++k) h = (h ^ x[k]) * 1099511628211ull;
    h ^= h >> 32;
    return h & (index.size() - 1);
  }
  bool intern(const uint64_t* x) noexcept {
    if (!work.take(words)) return false;
    size_t bits{};
    for (size_t i = 0; i < words; ++i) bits += __builtin_popcountll(x[i]);
    if (bits < 2 || bits == input.leaves) return true;
    if (index.size() <= 2 * count()) {
      if (index.size() > SIZE_MAX / 2) return limit("projection index too large");
      size_t n = index.empty() ? 128 : index.size() * 2;
      if (!work.take(n) || !index.resize(n, err)) return false;
      for (auto& i : index) i = 0;
      for (size_t i = 0; i < count(); ++i) {
        if (!work.take(words)) return false;
        size_t p = slot(mask(i));
        while (index[p]) {
          if (!work.take()) return false;
          p = (p + 1) & (n - 1);
        }
        index[p] = i + 1;
      }
    }
    size_t p = slot(x);
    while (index[p]) {
      if (!work.take(words)) return false;
      if (same(x, mask(index[p] - 1), words)) return push(cuts, index[p] - 1);
      p = (p + 1) & (index.size() - 1);
    }
    size_t id = count();
    index[p] = id + 1;
    for (size_t j = 0; j < words; ++j)
      if (!push(masks, x[j])) return false;
    return push(cuts, id);
  }

  bool build(byte_sink) noexcept;
};

// Vertex zero contains the reference, which is not an extra named tip.
// For each graph first count up to limit+1. Only a *complete* enumeration
// can replace the bridge relaxation. All graphs use unit Hamming edges.
struct graph_search {
  projection_bank& bank;
  struct edge {
    unsigned a, b;
  };
  unsigned n{}, m{};
  uint64_t values[vertex_limit]{};
  edge edges[edge_limit]{};
  bool must[edge_limit]{}, ban[edge_limit]{};
  size_t seen{};
  topology_bound_meter& work{bank.work};
  buffer<uint64_t> labels{bank.mem, true}, tips{bank.mem, true}, below{bank.mem, true};

  bool prepare(const size_t* sites, size_t k) noexcept {
    n = m = 0;
    const auto leaves = bank.input.leaves;
    if (!work.take(leaves + 1) || !labels.resize(leaves + 1, bank.err)) return false;
    for (auto& v : labels) v = 0;
    for (size_t j = 0; j < k; ++j) {
      const auto& c = bank.input.columns[sites[j]];
      if (!work.take(leaves + 1 + c.size)) return false;
      const auto base = uint64_t(__builtin_ctz(c.reference_mask));
      for (auto& x : labels) x = (x << 2) | base;
      for (size_t i = 0; i < c.size; ++i)
        labels[1 + c.deviations[i].leaf] ^= base ^ __builtin_ctz(c.deviations[i].mask);
    }
    const size_t words = bank.words;
    if (!work.take(vertex_limit * words) || !tips.resize(vertex_limit * words, bank.err)) return false;
    for (auto& v : tips) v = 0;
    for (size_t i = 0; i <= leaves; ++i) {
      if (!work.take(n + 1)) return false;
      unsigned v{};
      while (v < n && values[v] != labels[i]) ++v;
      if (v == n) {
        if (n == vertex_limit) return bank.limit("too many projected vertices");
        values[n++] = labels[i];
      }
      if (i) tips[v * words + (i - 1) / 64] |= uint64_t{1} << ((i - 1) % 64);
    }
    return true;
  }
  bool connect() noexcept {
    if (!work.take(n * n)) return false;
    for (unsigned i = 0; i < n; ++i)
      for (unsigned j = 0; j < i; ++j) {
        uint64_t x = values[i] ^ values[j];
        x = (x | (x >> 1)) & 0x5555555555555555ull;
        if (x & (x - 1)) continue;
        if (m == edge_limit) return bank.limit("too many projected edges");
        edges[m] = {i, j};
        must[m] = ban[m] = false;
        ++m;
      }
    return true;
  }
  // The chosen edges form a tree. Emit only its bridges for a relaxed
  // option, or all its proper derived clades for a completed option.
  bool emit(const unsigned* tree, bool bridges) noexcept {
    size_t first = bank.cuts.size(), w = bank.words;
    if (!work.take(n * w) || !below.resize(n * w, bank.err)) return false;
    for (size_t i = 0; i < n * w; ++i) below[i] = tips[i];
    unsigned vertex[vertex_limit]{}, parent[vertex_limit]{}, link[vertex_limit]{};
    bool reached[vertex_limit]{true};
    unsigned length = 1;
    for (unsigned j = 0; j < length; ++j) {
      if (!work.take(n)) return false;
      for (unsigned k = 1; k < n; ++k) {
        auto [x, y] = edges[tree[k - 1]];
        if (y == vertex[j]) {
          y = x;
          x = vertex[j];
        }
        if (x != vertex[j] || reached[y]) continue;
        reached[y] = true;
        vertex[length++] = y;
        parent[y] = x;
        link[y] = tree[k - 1];
      }
    }
    if (length != n) return bank.bad("missing projected vertex");
    for (unsigned k = n; k-- > 1;) {
      const unsigned u = vertex[k];
      uint64_t* x = below.data() + u * w;
      if (!work.take(w)) return false;
      if (!bridges || must[link[u]])
        if (!bank.intern(x)) return false;
      for (size_t j = 0; j < w; ++j) below[parent[u] * w + j] |= x[j];
    }
    return bank.push(bank.options, extent{first, bank.cuts.size() - first});
  }

  // Kruskal with compulsory edges first. The mandatory set is always
  // a subset of a known spanning tree.
  bool complete(unsigned* tree, bool& ok) noexcept {
    if (!work.take(1 + n + 2 * m)) return false;
    unsigned sets[vertex_limit];
    for (unsigned i = 0; i < n; ++i) sets[i] = i;
    auto find = [&](unsigned x) noexcept {
      while (sets[x] != x) {
        sets[x] = sets[sets[x]];
        x = sets[x];
      }
      return x;
    };
    unsigned length{};
    for (int pass = 1; pass >= 0; --pass) {
      for (unsigned j = 0; j < m; ++j)
        if (must[j] == pass && !ban[j]) {
          unsigned a = find(edges[j].a), b = find(edges[j].b);
          if (a == b) continue;
          sets[a] = b;
          tree[length++] = j;
        }
    }
    ok = length + 1 == n;
    return true;
  }
  // The other trees are partitioned by their first missing free edge
  // in this completion. A failed completion prunes an entire branch.
  bool enumerate(bool write, unsigned depth = 0) noexcept {
    if (depth > vertex_limit) return bank.limit("projection branching depth exceeded");
    unsigned tree[vertex_limit];
    bool ok{};
    if (!complete(tree, ok)) return false;
    if (!ok) return true;
    if (++seen > tree_limit) return true;
    if (write && !emit(tree, false)) return false;
    unsigned begin{};
    while (begin + 1 < n && must[tree[begin]]) ++begin;
    unsigned k = begin;
    for (; k + 1 < n && seen <= tree_limit; ++k) {
      auto id = tree[k];
      ban[id] = true;
      if (!enumerate(write, depth + 1)) return false;
      ban[id] = false;
      must[id] = true;
    }
    while (k > begin) must[tree[--k]] = false;
    return true;
  }
  bool generate(bool single, extent& result, uint64_t& trees, bool& full) noexcept {
    if (!connect()) return false;
    result = {bank.options.size(), 0};
    trees = 0;
    full = single || bank.arm != "bridge";
    unsigned tree[vertex_limit], spare[vertex_limit];
    bool ok{};
    if (!complete(tree, ok)) return false;
    if (!ok) {
      full = true;
      return true;
    }
    if (!single && (bank.arm == "once-subsets" || bank.arm == "fixed-subsets")) {
      uint64_t choose = 1;
      // Use the smaller side before capping. C(m,j) can exceed the
      // threshold on the way to a perfectly small C(m,n-1).
      const unsigned k = n - 1 < m + 1 - n ? n - 1 : m + 1 - n;
      for (unsigned j = 1; j <= k && choose <= tree_limit; ++j) choose = choose * (m + 1 - j) / j;
      full = choose <= tree_limit;
    }
    if (full) {
      seen = 0;
      if (!enumerate(false)) return false;
      trees = seen;
      full = seen <= tree_limit;
    }
    if (full) {
      seen = 0;
      if (!enumerate(true)) return false;
      if (seen != trees) return bank.bad("changed projected tree count");
    } else {
      // Only a bridge of the original graph can be promoted here.
      for (unsigned j = 1; j < n; ++j) {
        auto id = tree[j - 1];
        ban[id] = true;
        if (!complete(spare, ok)) return false;
        ban[id] = false;
        must[id] = !ok;
      }
      if (!emit(tree, true)) return false;
    }
    result.count = bank.options.size() - result.begin;
    return true;
  }
};

bool tab(byte_sink s, uint64_t n) noexcept { return s.write("\t") && write_uint(s, n); }

bool projection_bank::build(byte_sink sink) noexcept {
  buffer<unsigned> floor{mem, true};
  graph_search g{*this};
  if (!sink.write("block\tsites\tweight\tvertices\tedges\tmode\ttrees_seen\toptions\n")) return false;
  for (size_t i = 0; i < input.sites; ++i) {
    extent choices{};
    uint64_t trees{};
    bool full{};
    if (!g.prepare(&i, 1) || !push(floor, g.n - 1) || !g.generate(true, choices, trees, full) ||
        !push(singles, choices))
      return false;
    if (!full || !trees) return bad("incomplete single-site graph");
  }
  for (auto r : rows.rows) {
    if (!push(by_row, SIZE_MAX)) return false;
    if (!r.price || r.count < 2 || r.count > site_limit) continue;
    block b{};
    uint64_t min_cost{};
    bool unit = true;
    if (!work.take(r.count * r.count)) return false;
    for (size_t j = 0; j < r.count; ++j) {
      auto [site, c] = rows.terms[r.first + j];
      if (c != 1) {
        unit = false;
        break;
      }
      min_cost += floor[site];
      size_t k = b.size++;
      while (k && b.sites[k - 1] > site) {
        b.sites[k] = b.sites[k - 1];
        --k;
      }
      if (k && b.sites[k - 1] == site) {
        unit = false;
        break;
      }
      b.sites[k] = site;
    }
    if (!unit) continue;
    if (!g.prepare(b.sites, b.size)) return false;
    if (g.n - 1 < min_cost || g.n - 1 - min_cost != r.rhs) continue;
    size_t i{};
    for (; i < blocks.size(); ++i) {
      if (!work.take(b.size)) return false;
      if (blocks[i].size == b.size && !__builtin_memcmp(blocks[i].sites, b.sites, b.size * sizeof(size_t)))
        break;
    }
    if (i == blocks.size() && !push(blocks, b)) return false;
    by_row[by_row.size() - 1] = i;
    auto& w = blocks[i].weight;
    if (!checked_add(w, r.price, w)) return limit("block weight overflow");
  }
  buffer<uint64_t> weights{mem, true};
  for (size_t i = 0; i < blocks.size(); ++i) {
    auto& b = blocks[i];
    uint64_t seen{};
    bool full{};
    if (!g.prepare(b.sites, b.size) || !g.generate(false, b.options, seen, full)) return false;
    enumerated += full;
    if (!write_uint(sink, i) || !sink.write("\t")) return false;
    for (size_t j = 0; j < b.size; ++j)
      if ((j && !sink.write(",")) || !write_uint(sink, b.sites[j] + 1)) return false;
    if (!tab(sink, b.weight) || !tab(sink, g.n) || !tab(sink, g.m) ||
        !sink.write(full ? "\tcomplete" : "\tbridges") || !tab(sink, seen) || !tab(sink, b.options.count) ||
        !sink.write("\n"))
      return false;
    if (!push(weights, b.weight) || !work.take(i)) return false;
    size_t j = i;
    while (j && weights[j - 1] > b.weight) {
      weights[j] = weights[j - 1];
      --j;
    }
    weights[j] = b.weight;
  }
  // With k non-tight blocks even the k cheapest unit slacks must fit.
  auto left = gap;
  guaranteed = weights.size();
  for (auto w : weights) {
    if (w > left) break;
    left -= w;
    --guaranteed;
  }
  return sink.flush();
}

struct signed_screen {
  projection_bank& bank;
  byte_sink results, steps;
  memory_budget& mem{bank.mem};
  topology_bound_meter& work{bank.work};
  error& err{bank.err};
  size_t words{bank.words};
  buffer<uint64_t> need{mem, true}, avoid{mem, true};
  buffer<uint8_t> blocked{mem, true}, present{mem, true}, extra{mem, true}, add{mem, true};
  buffer<size_t> intersection{mem, true}, fresh{mem, true};
  size_t pieces{}, rejected{}, conflicts{}, narrowed{}, rounds{}, longest{};
  uint64_t box{}, piece{};

  bool update(size_t start) noexcept {
    for (size_t c = 0; c < bank.count(); ++c) {
      const auto* x = bank.mask(c);
      if (blocked[c] || present[c]) continue;
      if (!work.take(need.size() - start)) return false;
      for (size_t k = start; k < need.size(); k += words) {
        const auto* y = need.data() + k;
        if (crosses(x, y, words)) {
          blocked[c] = 1;
          break;
        }
        if (same(x, y, words)) {
          present[c] = 1;
          break;
        }
      }
      if (!start) {
        if (!work.take(avoid.size())) return false;
        for (size_t k = 0; k < avoid.size(); k += words)
          if (same(x, avoid.data() + k, words)) {
            blocked[c] = 1;
            break;
          }
      }
    }
    return true;
  }
  // Intersection is over every surviving option of a forced block only.
  bool live(extent choices, bool intersect, bool& any) noexcept {
    any = false;
    intersection.clear();
    if (!work.take(choices.count)) return false;
    for (size_t i = choices.begin; i < choices.begin + choices.count; ++i) {
      auto [first, n] = bank.options[i];
      if (!work.take(n)) return false;
      bool feasible = true;
      for (size_t j = 0; j < n; ++j)
        if (blocked[bank.cuts[first + j]]) {
          feasible = false;
          break;
        }
      if (!feasible) continue;
      if (!intersect) {
        any = true;
        break;
      }
      if (!any) {
        for (size_t j = 0; j < n; ++j) {
          size_t c = bank.cuts[first + j];
          if (!present[c] && !bank.push(intersection, c)) return false;
        }
      } else {
        if (!work.take(n * intersection.size())) return false;
        size_t kept{};
        for (auto c : intersection)
          for (size_t j = 0; j < n; ++j)
            if (c == bank.cuts[first + j]) {
              intersection[kept++] = c;
              break;
            }
        if (!intersection.resize(kept, err)) return false;
      }
      any = true;
      if (intersection.empty()) break;
    }
    for (size_t c : intersection) add[c] = 1;
    return true;
  }

  bool assess(uint64_t& base, uint64_t& graph) noexcept {
    for (size_t i = 0; i < bank.singles.size(); ++i) {
      bool any{};
      if (!live(bank.singles[i], false, any)) return false;
      extra[i] = !any;
      if (!any && !checked_add(base, bank.residual[i], base)) return bank.limit("site debit overflow");
    }
    for (auto& b : bank.blocks) {
      bool any{};
      if (!live(b.options, false, any)) return false;
      b.paid = false;
      b.impossible = !any;
    }
    const auto& rows = bank.rows;
    if (!work.take(rows.rows.size() + rows.terms.size())) return false;
    for (size_t i = 0; i < rows.rows.size(); ++i) {
      auto r = rows.rows[i];
      if (!r.price) continue;
      uint64_t lhs{}, v{};
      for (size_t j = 0; j < r.count; ++j) {
        auto [site, c] = rows.terms[r.first + j];
        if (extra[site] && !checked_add(lhs, c, lhs)) return bank.limit("site sum overflow");
      }
      size_t k = bank.by_row[i];
      if (lhs > r.rhs) {
        if (!checked_mul(lhs - r.rhs, r.price, v) || !checked_add(base, v, base))
          return bank.limit("row debit overflow");
        if (k != SIZE_MAX) bank.blocks[k].paid = true;
      } else if (k != SIZE_MAX && bank.blocks[k].impossible) {
        // Within each paid row take the stronger of its two slacks, never their sum.
        if (!checked_add(graph, r.price, graph)) return bank.limit("graph debit overflow");
      }
    }
    return true;
  }
  bool measure(string_view expected_mass = {}, string_view expected_cells = {}) noexcept {
    family_math math{mem, work, bank.job.opts.max_limbs, 0, err};
    symbolic_result tree{mem};
    profile_report p{mem};
    symbolic_masks required{need.data(), need.size() / words}, banned{avoid.data(), avoid.size() / words};
    buffer<char> mass{mem, true}, cells{mem, true};
    if (!symbolic(bank.input.leaves, &required, 1, {}, math, mem, work, tree, err)) return false;
    if (!tree.total.count) return bank.bad("inconsistent signed hierarchy");
    if (!profile_hierarchy(bank.input, tree, banned, math, mem, work, p, err) ||
        !math.decimal(p.residual, mass) || !math.decimal(p.max_cells, cells))
      return false;
    string_view a{mass.data(), mass.size()}, b{cells.data(), cells.size()};
    if (!expected_mass.empty())
      return (p.residual.count && a == expected_mass && b == expected_cells) ||
             bank.bad("signed domain count or profile mismatch");
    return results.write(a) && results.write("\t") && results.write(b);
  }

  bool remainder(byte_sink out, uint64_t debit) const noexcept {
    if (debit > bank.gap) return out.write("\t-") && write_uint(out, debit - bank.gap);
    return tab(out, bank.gap - debit);
  }
  bool list(byte_sink out, size_t start) noexcept {
    if (start == need.size()) return out.write("-");
    for (size_t j = start; j < need.size(); j += words)
      if ((j != start && !out.write(",")) || !write_mask(out, need.data() + j, words)) return false;
    return true;
  }

  bool solve(string_view mass, string_view cells) noexcept {
    const auto old = need.size();
    if (!work.take(bank.count() * 2) || !measure(mass, cells)) return false;
    for (auto& i : blocked) i = 0;
    for (auto& i : present) i = 0;
    size_t start{}, depth{};
    string_view outcome{};
    uint64_t debit{};
    while (true) {
      ++depth;
      ++rounds;
      if (depth > longest) longest = depth;
      uint64_t base{}, graph{};
      if (!update(start) || !assess(base, graph)) return false;
      if (!checked_add(base, graph, debit)) return bank.limit("combined debit overflow");
      if (!work.take(2 * bank.count())) return false;
      for (auto& i : add) i = 0;
      if (!write_uint(steps, box) || !tab(steps, piece) || !tab(steps, depth) || !tab(steps, base) ||
          !tab(steps, graph) || !remainder(steps, debit) || !steps.write("\t"))
        return false;
      size_t forced{};
      if (debit <= bank.gap) {
        for (size_t i = 0; i < bank.blocks.size(); ++i) {
          const auto& b = bank.blocks[i];
          if (b.impossible || b.paid || b.weight <= bank.gap - debit) continue;
          bool any{};
          if (!live(b.options, true, any) || !any || (forced++ && !steps.write(",")) || !write_uint(steps, i))
            return false;
        }
      }
      if ((!forced && !steps.write("-")) || !steps.write("\t")) return false;
      bool conflict = false;
      fresh.clear();
      for (size_t i = 0; i < bank.count(); ++i)
        if (add[i]) {
          if (!work.take(fresh.size() * words) || (!fresh.empty() && !steps.write(",")) ||
              !write_mask(steps, bank.mask(i), words))
            return false;
          for (auto j : fresh)
            if (crosses(bank.mask(i), bank.mask(j), words)) conflict = true;
          if (!bank.push(fresh, i)) return false;
        }
      if ((fresh.empty() && !steps.write("-")) || !tab(steps, conflict) || !steps.write("\n")) return false;
      if (debit > bank.gap) {
        ++rejected;
        outcome = "debit";
        break;
      }
      if (conflict) {
        ++conflicts;
        outcome = "cross";
        break;
      }
      if (fresh.empty()) {
        outcome = old == need.size() ? "same" : "narrow";
        break;
      }
      start = need.size();
      for (auto i : fresh)
        for (size_t j = 0; j < words; ++j)
          if (!bank.push(need, bank.mask(i)[j])) return false;
      if (bank.arm != "fixed" && bank.arm != "fixed-subsets") {
        outcome = "narrow";
        break;
      }
    }
    if (!write_uint(results, box) || !tab(results, piece) || !tab(results, depth) || !results.write("\t") ||
        !results.write(outcome) || !results.write("\t"))
      return false;
    if (outcome == "same") {
      if (!results.write(mass) || !results.write("\t") || !results.write(cells)) return false;
    } else if (outcome == "narrow") {
      ++narrowed;
      if (!measure()) return false;
    } else if (!results.write("0\t0"))
      return false;
    return results.write("\t") && list(results, old) && remainder(results, debit) && results.write("\n");
  }

  bool process(string_view text) noexcept {
    premise::tables t{bank.job, bank.input.leaves, words, {}, {}, {}, {}};
    if (!t.header(text, "box\tpiece\trequired\tforbidden\tmass\tmax_cells\n") ||
        !results.write("box\tpiece\trounds\toutcome\tmass\tmax_cells\tadditions\tleft\n") ||
        !steps.write(
            "box\tpiece\tround\tsite_debit\tgraph_debit\tleft\tforced_blocks\tnew_clades\tcross\n") ||
        !blocked.resize(bank.count(), err) || !present.resize(bank.count(), err) ||
        !add.resize(bank.count(), err) || !extra.resize(bank.input.sites, err))
      return false;
    if (text.empty()) return bank.bad("empty signed cover");
    uint64_t previous_box{}, previous_piece{};
    while (!text.empty()) {
      string_view f[6]{};
      if (!t.row(text, f)) return false;
      if (!premise::number(f[0], box) || !premise::number(f[1], piece) || !box || !piece ||
          box < previous_box || (box == previous_box && piece <= previous_piece))
        return bank.bad("expected increasing positive signed addresses");
      previous_box = box;
      previous_piece = piece;
      ++pieces;
      if (f[4].empty() || f[5].empty()) return bank.bad("missing signed domain counts");
      if (!t.list(f[2])) return false;
      need.clear();
      for (auto x : t.scratch)
        if (!bank.push(need, x)) return false;
      if (!t.list(f[3])) return false;
      avoid.clear();
      for (auto x : t.scratch)
        if (!bank.push(avoid, x)) return false;
      if (!solve(f[4], f[5])) return false;
    }
    return results.flush() && steps.flush();
  }
};
}  // namespace

bool run::projection_pressure() noexcept {
  buffer<uint64_t> tips{memory, true};
  buffer<topology_bound_column> columns{memory, true};
  buffer<topology_bound_deviation> entries{memory, true};
  uint64_t upper{}, deviations{};
  topology_bound_report basis{};
  if (!topology_intake::collect_leaves(source, true, tips, work, err) ||
      !topology_intake::check_routes(source, memory, work, &upper, nullptr, err) ||
      !topology_intake::census(source, tips, columns, deviations, memory, work, basis, err) ||
      !topology_intake::gather_columns(source, tips, columns, deviations, memory, entries, work, err))
    return false;
  const topology_bound_input input{columns.data(), columns.size(), tips.size()};
  dual_report evidence{memory};
  buffer<uint64_t> prices{memory, true};
  slack_rows rows{memory, 1ULL << 20};
  if (!reprice(input, upper, basis, evidence, prices, &rows)) return false;
  uint64_t bound{};
  if (!checked_mul(certificate_lower, evidence.denominator, bound) || evidence.numerator > bound)
    return fail(err, errc::overflow, 0, "invalid scaled lower endpoint");
  const auto arm = opts.pressure_census ? "bridge" : (opts.pressure_arm ? opts.pressure_arm : "fixed");
  projection_bank bank{*this, input, rows, prices, bound - evidence.numerator, string_view{arm}};
  if (!artifact("/pressure-families.tsv", [&](byte_sink sink) noexcept { return bank.build(sink); }))
    return false;
  hash_text ledger{};
  signed_screen screen{bank, {}, {}};
  if (opts.pressure) {
    buffer<uint8_t> raw{memory, true};
    ogi::sha256_digest hash{};
    if (!topology_receipt_detail::load_bytes(opts.pressure, raw, work, err) || !work.take(raw.size()) ||
        !ogi::sha256({raw.data(), raw.size()}, hash))
      return false;
    format_hash(hash, ledger);
    if (!artifact("/pressure.tsv", [&](byte_sink s) noexcept {
          screen.results = s;
          return artifact("/pressure-steps.tsv", [&](byte_sink t) noexcept {
            screen.steps = t;
            return screen.process({reinterpret_cast<const char*>(raw.data()), raw.size()});
          });
        }))
      return false;
  }
  size_t forced{};
  for (const auto& b : bank.blocks) forced += b.weight > bank.gap;
  return artifact("/RESULT.json", [&](byte_sink sink) noexcept {
    json_writer j{sink};
    j.object()
        .field("schema", "larch3.projection-pressure.v1")
        .field("source_sha256", pin)
        .field("proof_sha256", proof_pin)
        .field("ceiling", certificate_lower)
        .field("numerator", evidence.numerator)
        .field("denominator", evidence.denominator)
        .field("scaled_gap", bank.gap)
        .field("blocks", bank.blocks.size())
        .field("guaranteed_tight", bank.guaranteed)
        .field("individual", forced)
        .field("complete_graphs", bank.enumerated)
        .field("arm", bank.arm);
    if (opts.pressure)
      j.field("conditional", true)
          .field("domains_sha256", ledger)
          .field("pieces", screen.pieces)
          .field("debit", screen.rejected)
          .field("cross", screen.conflicts)
          .field("narrow", screen.narrowed)
          .field("rounds", screen.rounds)
          .field("longest", screen.longest);
    return j.end().finish_line();
  });
}
}  // namespace matsen::larch3::family_commands
