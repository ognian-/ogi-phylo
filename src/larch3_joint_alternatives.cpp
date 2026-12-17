#include "larch3_joint_alternatives.hpp"
#include "larch3_joint_profile.hpp"
#include "larch3_joint_recover.hpp"
#include "topology_certify_intake.hpp"

#include <ogi/fallible_sort_u64.hpp>
#include <ogi/io/text_output.hpp>
#include <ogi/parse_decimal_u64.hpp>

namespace matsen::larch3::alternatives {
namespace {

uint64_t mix(uint64_t x) noexcept {
  x += 0x9e3779b97f4a7c15ULL;
  x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
  x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
  return x ^ (x >> 31);
}

// A missing column has the singleton reference mask. Scores of changes
// already made below a subtree are accounted for even on missing columns.
struct entry {
  uint32_t site;
  uint8_t mask;
};
struct profile {
  size_t child[2]{}, first{}, length{}, minimum{}, translated{}, leaves{1};
  uint64_t inside{}, ua{};
  bool visited{}, improving{};
  uint64_t price() const noexcept { return inside + ua; }
};

struct bank {
  topology_bound_meter& work;
  error& err;
  report& stats;
  const buffer<topology_bound_column>& columns;
  buffer<profile> nodes;
  buffer<entry> data;
  buffer<size_t> table;
  size_t tips{};

  bool initialize(size_t leaves, size_t count) noexcept {
    tips = leaves;
    if (!work.take(leaves) || !work.take(count) || !work.take(columns.size()) || !nodes.resize(leaves, err) ||
        !data.resize(count, err))
      return false;
    for (const auto& c : columns) {
      if (!work.take(c.size)) return false;
      for (size_t j = 0; j < c.size; ++j) ++nodes[c.deviations[j].leaf].length;
    }
    size_t cursor{};
    for (size_t i = 0; i < leaves; ++i) {
      auto& p = nodes[i];
      p.first = cursor;
      p.minimum = p.translated = i;
      cursor += p.length;
      p.length = 0;
    }
    if (cursor != count) return fail(err, errc::invalid_graph, cursor, "inconsistent sparse alignment");
    for (size_t i = 0; i < columns.size(); ++i) {
      const auto& c = columns[i];
      if (!work.take(1 + c.size)) return false;
      for (size_t j = 0; j < c.size; ++j) {
        const auto d = c.deviations[j];
        auto& p = nodes[d.leaf];
        data[p.first + p.length++] = {uint32_t(i), d.mask};
        p.ua += !(d.mask & c.reference_mask);
      }
    }
    return true;
  }

  // Open addressing only locates a candidate. Compare both exact child IDs.
  bool locate(size_t a, size_t b, size_t& pos) noexcept {
    pos = mix(mix(a) ^ b) & (table.size() - 1);
    for (;;) {
      if (!work.take()) return false;
      if (!table[pos]) return true;
      const auto& p = nodes[table[pos]];
      if (p.child[0] == a && p.child[1] == b) return true;
      pos = (pos + 1) & (table.size() - 1);
    }
  }

  bool join(size_t a, size_t b, size_t& id) noexcept {
    if (nodes[a].minimum > nodes[b].minimum) {
      const auto tmp = a;
      a = b;
      b = tmp;
    }
    if (nodes.size() - tips >= table.size() / 2) {
      const auto n = table.size() ? 2 * table.size() : 64;
      if (!work.take(n) || !table.resize(n, err)) return false;
      for (auto& i : table) i = 0;
      for (size_t i = tips; i < nodes.size(); ++i) {
        size_t slot{};
        if (!locate(nodes[i].child[0], nodes[i].child[1], slot)) return false;
        table[slot] = i;
      }
    }
    size_t slot{};
    if (!locate(a, b, slot)) return false;
    if (table[slot]) {
      id = table[slot];
      ++stats.hits;
      return true;
    }
    const auto& x = nodes[a];
    const auto& y = nodes[b];
    profile p{};
    p.minimum = x.minimum;
    p.leaves = x.leaves + y.leaves;
    p.child[0] = a;
    p.child[1] = b;
    p.first = data.size();
    p.inside = x.inside + y.inside;
    size_t i = x.first, j = y.first;
    const auto end_x = i + x.length, end_y = j + y.length;
    while (i < end_x || j < end_y) {
      if (!work.take()) return false;
      const auto u = i < end_x ? data[i].site : UINT32_MAX;
      const auto v = j < end_y ? data[j].site : UINT32_MAX;
      const auto s = u < v ? u : v;
      const auto ref = columns[s].reference_mask;
      const auto l = u == s ? data[i++].mask : ref;
      const auto r = v == s ? data[j++].mask : ref;
      const auto mask = uint8_t(l & r ? l & r : l | r);
      p.inside += !(l & r);
      p.ua += !(mask & ref);
      if (mask != ref && !data.push({s, mask}, err)) return false;
      ++stats.sites;
    }
    p.length = data.size() - p.first;
    id = nodes.size();
    table[slot] = id;
    ++stats.misses;
    return nodes.push(p, err);
  }

  // Assign child-before-parent ranks with bounded explicit storage. Any named binary
  // tree uses each of its nonempty child profiles at most once.
  bool traceback(size_t id, buffer<joint_recovery_join>& joins) noexcept {
    table.clear();
    if (!table.push(id, err)) return false;
    for (size_t i = 0; i < table.size(); ++i) {
      if (!work.take()) return false;
      const auto& p = nodes[table[i]];
      for (auto c : p.child)
        if (c >= tips && !table.push(c, err)) return false;
    }
    for (size_t i = table.size(); i; --i) {
      if (!work.take()) return false;
      auto& p = nodes[table[i - 1]];
      p.translated = tips + joins.size();
      if (!joins.push({nodes[p.child[0]].translated, nodes[p.child[1]].translated}, err)) return false;
    }
    return true;
  }
};

// Precompute viable arcs for binary derivations or their refinements. Each
// executed slot will take exactly one child. Unvisited nodes have no digit.
struct group {
  size_t first{}, end{};
};
struct production {
  group slots[2]{};
  size_t rank{SIZE_MAX};
  bool valid{};
};
struct request {
  group slot;
  size_t parent, side;
};
struct occurrence {
  size_t cursor{}, end{}, parent{}, child[2]{}, id{};
  bool inner{};
};
struct menu {
  buffer<production> rules;
  buffer<size_t> edges;
  buffer<occurrence> tree;
  buffer<request> pending;
  topology_bound_meter& work;
  error& err;
  buffer<group> fan;
  size_t root{};

  // Each added rule groups two disjoint physical slots. No child
  // alternative is discarded and the original clade survives the resolution.
  bool resolve() noexcept {
    size_t n = fan.size();
    while (n > 2) {
      size_t reads{}, writes{};
      if (!work.take(n)) return false;
      while (reads + 1 < n) {
        const auto id = rules.size();
        if (!rules.push({{fan[reads], fan[reads + 1]}, SIZE_MAX, true}, err) || !edges.push(id, err))
          return false;
        fan[writes++] = {edges.size() - 1, edges.size()};
        reads += 2;
      }
      if (reads < n) fan[writes++] = fan[reads];
      n = writes;
    }
    return true;
  }

  bool prepare(const graph& g, const buffer<uint64_t>& names, bool refine) noexcept {
    root = g.root;
    rules.clear();
    edges.clear();
    if (!work.take(g.nodes.size()) || !work.take(names.size()) || !rules.resize(g.nodes.size(), err))
      return false;
    for (size_t i = 0; i < names.size(); ++i) rules[names[i]].rank = i;
    for (size_t i = g.nodes.size(); i; --i) {
      if (!work.take()) return false;
      const auto u = g.topological[i - 1];
      const auto& n = g.nodes[u];
      if (rules[u].rank != SIZE_MAX) {
        rules[u].valid = true;
        continue;
      }
      fan.clear();
      size_t k{};
      bool viable = true;
      while (k < n.outgoing_count) {
        const auto side = g.edges[g.outgoing[n.outgoing_begin + k]].clade;
        if (side != fan.size()) return fail(err, errc::invalid_graph, u, "invalid physical slots");
        const auto first = edges.size();
        do {
          if (!work.take()) return false;
          const auto& e = g.edges[g.outgoing[n.outgoing_begin + k]];
          if (rules[e.child].valid && !edges.push(e.child, err)) return false;
          ++k;
        } while (k < n.outgoing_count && g.edges[g.outgoing[n.outgoing_begin + k]].clade == side);
        if (!fan.push({first, edges.size()}, err)) return false;
        viable &= first != edges.size();
      }
      if (!viable) continue;
      if (u == root) {
        if (fan.size() != 1) continue;
      } else {
        if (fan.size() < 2 || (!refine && fan.size() > 2)) continue;
        if (!resolve()) return false;
        rules[u].slots[1] = fan[1];
      }
      rules[u].slots[0] = fan[0];
      rules[u].valid = true;
    }
    tree.clear();
    return true;
  }

  // Rebuild preorder while retaining the unchanged prefix. A scan in
  // reverse chooses a successor without enumerating any bypassed subtrees.
  bool next(size_t& change) noexcept {
    change = tree.size();
    while (change) {
      if (!work.take()) return false;
      const auto& o = tree[--change];
      if (o.cursor + 1 < o.end) return true;
    }
    change = SIZE_MAX;
    return true;
  }

  bool derive(size_t change, bank& cache) noexcept {
    pending.clear();
    if (!pending.push({rules[root].slots[0], SIZE_MAX, 0}, err)) return false;
    size_t index{};
    while (!pending.empty()) {
      if (!work.take()) return false;
      const auto r = pending[pending.size() - 1];
      pending.pop();
      const auto cur = change == SIZE_MAX ? r.slot.first
                       : index < change   ? tree[index].cursor
                       : index == change  ? tree[index].cursor + 1
                                          : r.slot.first;
      if (index == tree.size() && !tree.push({}, err)) return false;
      auto& o = tree[index];
      o = {};
      o.cursor = cur;
      o.end = r.slot.end;
      o.parent = r.parent;
      if (r.parent != SIZE_MAX) tree[r.parent].child[r.side] = index;
      const auto& rule = rules[edges[cur]];
      o.inner = rule.rank == SIZE_MAX;
      if (!o.inner)
        o.id = rule.rank;
      else if (!pending.push({rule.slots[1], index, 1}, err) || !pending.push({rule.slots[0], index, 0}, err))
        return false;
      ++index;
    }
    if (index != 2 * cache.tips - 1 || index != tree.size())
      return fail(err, errc::invalid_graph, index, "binary derivation changed leaf count");
    for (size_t i = index; i; --i) {
      auto& o = tree[i - 1];
      if (o.inner && !cache.join(tree[o.child[0]].id, tree[o.child[1]].id, o.id)) return false;
    }
    return true;
  }
};

struct search {
  bank& cache;
  menu& choices;
  const options& plan;
  buffer<uint64_t> priorities, order;
  buffer<uint8_t> selected;
  buffer<size_t> traversal;
  size_t winner{};

  static bool compare(void* ptr, uint64_t a, uint64_t b, int& cmp) noexcept {
    auto& run = *static_cast<search*>(ptr);
    if (!run.cache.work.take()) return false;
    const auto x = run.priorities[a], y = run.priorities[b];
    cmp = x == y ? (a > b) - (a < b) : (x > y) - (x < y);
    return true;
  }

  static bool before_swap(void* ptr, ogi::u64_sort_swap_kind) noexcept {
    return static_cast<search*>(ptr)->cache.work.take();
  }

  // At a binary edge (child, parent), choose one grandchild to stay
  // with the sibling. Reuse every subtree outside the edited path.
  bool exchange(size_t index, size_t side, size_t& output) noexcept {
    const auto& tree = choices.tree;
    const auto& child = tree[index];
    auto at = child.parent;
    const auto sibling = tree[at].child[tree[at].child[0] == index];
    size_t pair{};
    if (!cache.join(tree[child.child[side]].id, tree[sibling].id, pair) ||
        !cache.join(pair, tree[child.child[1 - side]].id, output))
      return false;
    while (tree[at].parent != SIZE_MAX) {
      const auto& p = tree[tree[at].parent];
      const auto other = p.child[p.child[0] == at];
      if (!cache.join(output, tree[other].id, output)) return false;
      at = tree[at].parent;
    }
    return true;
  }

  bool scan(bool first) noexcept {
    auto& stats = cache.stats;
    const auto& tree = choices.tree;
    const auto id = tree[0].id;
    const uint64_t source = cache.nodes[id].price();
    if (cache.nodes[id].visited) return true;
    cache.nodes[id].visited = true;
    ++stats.unique;
    if (first) {
      winner = id;
      stats.source = stats.start = stats.best = source;
    } else if (source > stats.start && source - stats.start > plan.slack)
      return true;
    ++stats.eligible;
    if (plan.refine && source < stats.best) {
      stats.source = stats.best = source;
      stats.position = UINT64_MAX;
      winner = id;
    }
    // A traversal separate from the enumeration digits makes the order
    // invariant under a child permutation. Equal sizes use minimum name.
    traversal.clear();
    if (!traversal.push(0, cache.err)) return false;
    size_t j{};
    while (!traversal.empty()) {
      if (!cache.work.take()) return false;
      const auto i = traversal[traversal.size() - 1];
      traversal.pop();
      if (!tree[i].inner) continue;
      size_t left{};
      if (plan.mode == selection::aligned) {
        const auto& a = cache.nodes[tree[tree[i].child[0]].id];
        const auto& b = cache.nodes[tree[tree[i].child[1]].id];
        left = a.leaves > b.leaves || (a.leaves == b.leaves && a.minimum > b.minimum);
      }
      if (!traversal.push(tree[i].child[1 - left], cache.err) ||
          !traversal.push(tree[i].child[left], cache.err))
        return false;
      if (!i) continue;
      for (size_t side = 0; side < 2; ++side, ++j) {
        if (!first && !selected[j]) continue;
        size_t root{};
        if (!exchange(i, side ^ left, root)) return false;
        ++stats.moves;
        auto& move = cache.nodes[root];
        const auto total = move.price();
        if (first && plan.mode != selection::incumbent) {
          const auto key = plan.mode == selection::random ? mix(plan.seed + j) : total;
          if (!priorities.push(key, cache.err) || !order.push(j, cache.err)) return false;
        }
        if (total >= stats.start) continue;
        if (!move.improving) {
          move.improving = true;
          ++stats.improving;
          if (!first) ++stats.novel;
        }
        if (total < stats.best || (total == stats.best && source < stats.source)) {
          winner = root;
          stats.best = total;
          stats.source = source;
          stats.position = j;
        }
      }
    }
    return true;
  }

  bool alternatives(const graph& grammar, const buffer<uint64_t>& leaves) noexcept {
    if (plan.mode == selection::incumbent || order.empty()) return true;
    if (!cache.work.take(order.size()) || !selected.resize(order.size(), cache.err)) return false;
    if (plan.mode != selection::all && !ogi::controlled_fallible_sort_u64(order.data(), order.size(), compare,
                                                                          this, {this, before_swap, nullptr}))
      return false;
    for (size_t i = 0; i < order.size(); ++i)
      selected[order[i]] = plan.mode == selection::all || i < plan.positions;
    if (!choices.prepare(grammar, leaves, plan.refine)) return false;
    if (!choices.rules[grammar.root].valid) return true;
    size_t change = SIZE_MAX;
    auto& r = cache.stats;
    do {
      if (r.scanned >= plan.sources) {
        r.truncated = true;
        break;
      }
      if (!choices.derive(change, cache) || !scan(false)) return false;
      ++r.scanned;
      if (!choices.next(change)) return false;
    } while (change != SIZE_MAX);
    return true;
  }
};

bool build(const char* grammar, const char* witness, const char* output, const options& plan, bool strict,
           report& r, memory_budget& mem, topology_bound_meter& work, error& err) noexcept {
  using namespace topology_intake;
  graph source, literal;
  buffer<uint64_t> names{mem, true}, alternate{mem, true};
  buffer<topology_bound_column> columns{mem, true};
  buffer<topology_bound_deviation> entries{mem, true};
  topology_bound_report basis{};
  uint64_t count{};
  if (!load_joint_graph(witness, literal, mem, work, err) ||
      !collect_leaves(literal, true, names, work, err) ||
      !check_routes(literal, mem, work, &r.literal, nullptr, err) ||
      !load_joint_graph(grammar, source, mem, work, err) ||
      !collect_leaves(source, false, alternate, work, err) ||
      !check_routes(source, mem, work, nullptr, nullptr, err) ||
      !same_observations(literal, names, source, alternate, work, err))
    return false;
  r.start = r.best = r.source = r.literal;
  if (names.size() < 2) return true;
  if (names.size() > UINT32_MAX)
    return fail(err, errc::resource_limit, names.size(), "too many NNI terminals");
  buffer<joint_recovery_join> joins{mem, true};
  {
    menu choices{buffer<production>{mem, true},
                 buffer<size_t>{mem, true},
                 buffer<occurrence>{mem, true},
                 buffer<request>{mem, true},
                 work,
                 err,
                 buffer<group>{mem, true}};
    if (!choices.prepare(literal, names, plan.refine)) return false;
    if (!choices.rules[literal.root].valid) return true;
    r.available = true;
    r.refined = choices.rules.size() > literal.nodes.size();
    if (!census(literal, names, columns, count, mem, work, basis, err) ||
        !gather_columns(literal, names, columns, count, mem, entries, work, err))
      return false;
    bank cache{work,
               err,
               r,
               columns,
               buffer<profile>{mem, true},
               buffer<entry>{mem, true},
               buffer<size_t>{mem, true}};
    search run{cache,
               choices,
               plan,
               buffer<uint64_t>{mem, true},
               buffer<uint64_t>{mem, true},
               buffer<uint8_t>{mem, true},
               buffer<size_t>{mem, true}};
    if (!cache.initialize(names.size(), count) || !choices.derive(SIZE_MAX, cache) || !run.scan(true) ||
        !run.alternatives(source, alternate))
      return false;
    if (r.start > r.literal)
      return fail(err, errc::invalid_graph, r.start, "NNI price exceeds input literal");
    if (strict && r.best >= (plan.refine ? r.literal : r.start)) return true;
    if (!cache.traceback(run.winner, joins)) return false;
  }
  return save_joint_traceback(literal, names, {columns.data(), columns.size(), names.size()}, joins, r.best,
                              UINT64_MAX, output, mem, work, err);
}
} // namespace

bool propose(const char* grammar, const char* witness, const char* output, const options& plan, bool strict,
             report& r, memory_budget& mem, topology_bound_meter& work, error& err) noexcept {
  r = {};
  if (build(grammar, witness, output, plan, strict, r, mem, work, err)) return true;
  if (work.stop != topology_bound_stop::none && err.code == errc::none)
    return fail(err, errc::resource_limit, work.used, "alternative NNI budget exhausted");
  return false;
}

bool parse_mode(const char* policy, options& plan) noexcept {
  auto& mode = plan.mode;
  const ogi::string_view name{policy};
  if (name == "refine" || name == "refine-incumbent" || name == "refine-all") {
    plan.refine = true;
    mode = name == "refine"       ? selection::aligned
           : name == "refine-all" ? selection::all
                                  : selection::incumbent;
    return true;
  }
  if (name == "aligned") {
    mode = selection::aligned;
    return true;
  }
  if (name == "incumbent")
    mode = selection::incumbent;
  else if (name == "random")
    mode = selection::random;
  else if (name == "all")
    mode = selection::all;
  else if (name == "ranked")
    mode = selection::ranked;
  else
    return false;
  return true;
}

int cli(int argc, char** argv, ogi::io::byte_sink out, ogi::io::byte_sink diagnostics) noexcept {
  const auto bad = [&](const char* reason) noexcept {
    if (diagnostics.write("joint --alternative-nni: ") && diagnostics.write(reason) &&
        diagnostics.write("\n"))
      (void)diagnostics.flush();
    return 2;
  };
  options plan{};
  const auto begin = clock_ns();
  uint64_t units{}, bytes{}, ms{}, deadline{};
  if (argc != 14 || !*argv[5] || !ogi::parse_decimal_u64(argv[7], plan.slack) ||
      !ogi::parse_decimal_u64(argv[8], plan.positions) || !ogi::parse_decimal_u64(argv[9], plan.sources) ||
      !ogi::parse_decimal_u64(argv[10], plan.seed) || !ogi::parse_decimal_u64(argv[11], units) ||
      !ogi::parse_decimal_u64(argv[12], bytes) || !ogi::parse_decimal_u64(argv[13], ms) || !plan.positions ||
      !plan.sources || !units || !bytes || !ms || units == UINT64_MAX || bytes == UINT64_MAX || !begin ||
      ms > UINT64_MAX / 1'000'000 || !checked_add(begin, ms * 1'000'000, deadline))
    return bad("expected GRAMMAR WITNESS OUTPUT MODE SLACK K SOURCES SEED WORK BYTES MILLIS");
  if (!parse_mode(argv[6], plan)) return bad("unknown NNI mode");
  topology_bound_meter work{units};
  work.deadline_ns = deadline;
  memory_budget mem{bytes};
  error err{};
  report r{};
  const bool ok = propose(argv[3], argv[4], argv[5], plan, false, r, mem, work, err);
  if (!ok && err.code != errc::resource_limit) return bad(err.message);
  if (ok && !r.available) return bad("expected binary witness with at least two tips");
  const auto field = [&](const char* key, uint64_t value) noexcept {
    return out.write(key) && ogi::io::decimal_u64(out, value);
  };
  if (!out.write("alternative_nni status=") || !out.write(ok ? "complete" : "limit") ||
      !field(" work=", work.used) || !field(" peak_bytes=", mem.peak()) || !field(" start=", r.start) ||
      !field(" best=", r.best) || !field(" source=", r.source) || !field(" scanned=", r.scanned) ||
      !field(" unique=", r.unique) || !field(" eligible=", r.eligible) || !field(" moves=", r.moves) ||
      !field(" hits=", r.hits) || !field(" misses=", r.misses) || !field(" novel=", r.novel) ||
      !field(" improving=", r.improving) || !field(" position=", r.position) ||
      !field(" truncated=", r.truncated) || !field(" sites=", r.sites) || !field(" refined=", r.refined) ||
      !field(" literal=", r.literal) || !field(" elapsed_ns=", clock_ns() - begin) || !out.write("\n") ||
      !out.flush())
    return 2;
  return ok ? 0 : 2;
}
} // namespace matsen::larch3::alternatives
