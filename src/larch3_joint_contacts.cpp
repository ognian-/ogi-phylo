#include "larch3_joint_contacts.hpp"
#include "larch3_joint_spectral.hpp"

#include <ogi/sort.hpp>

namespace matsen::larch3 {
namespace {
using plateau_detail::none;
using plateau_detail::layout_node;
using plateau_detail::connector;
using key = joint_span;
constexpr size_t capacity = 32;
constexpr size_t menu_cap = 4096;

uint64_t mix(uint64_t x) noexcept {
  x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
  x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
  return x ^ (x >> 31);
}

struct node_key { uint64_t hash{}, next{}, id{}; key cover{}; };
struct event {
  joint_contact contact{};
  uint64_t conflict{}, excess{};
};
struct support { uint64_t mask{}, weight{}, site{}; };
struct fork_event { uint64_t mask{}, parent{}, changes{}, degree{}, path{}; };
struct bundle {
  uint64_t mask{}, credit{}, debit{}, random{}, exposure{}, fanout{};
  uint64_t pilot_total{none}, priority{none};
};

uint64_t saturating_add(uint64_t a, uint64_t b) noexcept {
  return a > UINT64_MAX - b ? UINT64_MAX : a + b;
}
struct piece {
  uint64_t count[4]{};
  uint64_t owner{none}, first{none}, next{none}, result{none};
  bool crossed{}, atom{};
};

struct generator {
  const joint_contact_input& in;
  void* payload;
  joint_contact_consumer consume;
  memory_budget& memory{in.memory};
  topology_bound_meter& work{in.work};
  error& err{in.err};
  const plateau_detail::tree& t{in.initial};
  const joint_bundle_options& policy{in.options};
  const buffer<key>& tree{in.tree};
  buffer<uint64_t>& ranks{in.ranks};
  const size_t n{in.tree_names.size()};
  buffer<uint64_t> buckets{memory, true};
  buffer<node_key> index{memory, true};
  buffer<event> events{memory, true};
  buffer<support> lost{memory, true};
  buffer<fork_event> forks{memory, true};
  buffer<piece> parts{memory, true};
  buffer<uint64_t> walk{memory, true}, visit{memory, true};
  buffer<layout_node> layout{memory, true};
  buffer<uint64_t> links{memory, true}, displaced{memory, true}, donor_edges{memory, true};
  buffer<connector> connectors{memory, true};
  uint64_t base{none}, outer{none}, focus_mask{}, shape_mask{}, satisfies{};
  bool satisfied{}, shape_in_tree{};
  key primary{in.primary};

  bool invalid(const char* reason) noexcept {
    return fail(err, errc::invalid_graph, 0, reason);
  }

  bool equals(key a, key b) const noexcept {
    if (a.count != b.count) return false;
    for (size_t j = 0; j < a.count; ++j)
      if (ranks[a.begin + j] != ranks[b.begin + j]) return false;
    return true;
  }

  size_t overlap(key a, key b) const noexcept {
    size_t i{}, j{}, shared{};
    while (i < a.count && j < b.count) {
      const auto x = ranks[a.begin + i], y = ranks[b.begin + j];
      shared += x == y;
      i += x <= y;
      j += y <= x;
    }
    return shared;
  }

  bool has(key group, uint64_t rank) const noexcept {
    size_t l{}, r = group.count;
    while (l < r) {
      const auto j = l + (r - l) / 2;
      if (ranks[group.begin + j] < rank) l = j + 1;
      else r = j;
    }
    return l < group.count && ranks[group.begin + l] == rank;
  }

  bool shape(key group) const noexcept {
    return policy.triple && has(group, policy.a) && has(group, policy.b) && !has(group, policy.c);
  }

  // Distinguish the three identity domains even if rank lists happen to be
  // equal. A hash hit is only an index into exact sorted key comparisons.
  uint64_t hash(key k, uint64_t domain) const noexcept {
    uint64_t h = 14695981039346656037ULL ^ domain;
    for (size_t i = 0; i < k.count; ++i) h = (h ^ ranks[k.begin + i]) * 1099511628211ULL;
    return h;
  }

  bool remember(key k, uint64_t domain, uint64_t id) noexcept {
    if (!work.take(k.count + 1)) return false;
    const auto h = hash(k, domain);
    auto& head = buckets[h % buckets.size()];
    if (!index.push({h, head, id, k}, err)) return false;
    head = index.size();
    return true;
  }

  bool lookup(key k, uint64_t domain, uint64_t& id) noexcept {
    if (!work.take(k.count + 1)) return false;
    const auto h = hash(k, domain);
    id = none;
    for (auto i = buckets[h % buckets.size()]; i; i = index[i - 1].next) {
      const auto& item = index[i - 1];
      if (!work.take(1 + (h == item.hash ? k.count : 0))) return false;
      if (h == item.hash && equals(item.cover, k)) { id = item.id; break; }
    }
    return true;
  }

  bool initialize() noexcept {
    if (!t.input || !t.input->finalized || !in.source.finalized || !n ||
        tree.size() != t.input->nodes.size() || in.old.size() != in.source.nodes.size() ||
        in.source_names.size() != n || !policy.contacts || policy.contacts > 4)
      return invalid("contact generator needs validated covers, trees and an arity in 1..4");
    if (policy.triple && (policy.a >= n || policy.b >= n || policy.c >= n ||
         policy.a == policy.b || policy.b == policy.c || policy.a == policy.c))
      return invalid("contact triple requires three distinct terminal ranks");
    const auto size = tree.size() + in.old.size() + in.patterns.size();
    if (!work.take(size) || !buckets.resize(size, err) || !index.reserve(size, err)) return false;
    for (size_t u = 0; u < tree.size(); ++u) {
      if (tree[u].count < 2 || tree[u].count == n) continue;
      if (!remember(tree[u], 1, u)) return false;
      if (shape(tree[u])) shape_in_tree = true;
    }
    for (size_t u = 0; u < in.old.size(); ++u)
      if (in.old[u].count >= 2 && in.old[u].count < n && !remember(in.old[u], 2, u)) return false;
    for (size_t i = 0; i < in.patterns.size(); ++i)
      if (!remember(in.patterns[i].key, 3, i)) return false;
    uint64_t existing{};
    if (!lookup(in.requested, 1, existing)) return false;
    satisfied = !in.requested.count || (in.include == (existing != none));
    if (!primary.count && in.include) primary = in.requested;
    if (!primary.count && !in.requested.count && policy.triple) {
      if (!pair(policy.a, policy.b, primary)) return false;
    }
    const auto focus = primary.count ? primary : in.requested;
    if (!focus.count) return true;
    // Smallest enclosing incumbent clade. Admit three further ancestors
    // for moves that change the attachment into the frozen exterior.
    base = in.tree_names[ranks[focus.begin]];
    while (base != t.ua) {
      if (!work.take(1 + tree[base].count + focus.count)) return false;
      if (tree[base].count >= focus.count && overlap(tree[base], focus) == focus.count) break;
      base = t.parents[base];
    }
    if (base == t.ua) return invalid("contact lacks a common incumbent carrier");
    outer = base;
    for (unsigned i = 0; i < 3 && outer != t.root; ++i) outer = t.parents[outer];
    return true;
  }

  bool pair(uint64_t a, uint64_t b, key& out) noexcept {
    out = {ranks.size(), 2};
    return work.take(2) && ranks.push(a < b ? a : b, err) && ranks.push(a < b ? b : a, err);
  }

  bool insert(key k, uint64_t support_node = none, bool anchor = false) noexcept {
    if (k.count < 2 || k.count >= n || events.size() == capacity) return true;
    uint64_t parent{}, donor{}, id{};
    if (!lookup(k, 1, parent)) return false;
    if (parent != none) return true;
    bool realizes{};
    if (in.requested.count) {
      if (!work.take(k.count + in.requested.count)) return false;
      const auto common = overlap(k, in.requested);
      const bool same = common == k.count && common == in.requested.count;
      const bool crosses = common && common < k.count && common < in.requested.count;
      if ((in.include && crosses) || (!in.include && same)) return true;
      realizes = in.include ? same : crosses;
    }
    for (size_t i = 0; i < events.size(); ++i) {
      if (!work.take(1 + (events[i].contact.key.count == k.count ? k.count : 0))) return false;
      if (!equals(k, events[i].contact.key)) continue;
      if (events[i].contact.support_node == none) events[i].contact.support_node = support_node;
      if (anchor) focus_mask |= uint64_t{1} << i;
      return true;
    }
    if (!lookup(k, 2, donor) || !lookup(k, 3, id)) return false;
    event next{};
    auto& c = next.contact;
    c.key = k;
    if (uses_contact_pilot(policy.order)) {
      if (!work.take(k.count)) return false;
      c.key_hash = hash(k, 0);
    }
    c.id = id == none ? in.patterns.size() + events.size() : id;
    c.donor = donor;
    if (id != none) {
      const auto& pattern = in.patterns[id];
      c.site = pattern.first;
      c.weight = pattern.weight;
      next.excess = pattern.excess;
    }
    c.support_node = support_node;
    const auto bit = uint64_t{1} << events.size();
    if (anchor) focus_mask |= bit;
    if (realizes) satisfies |= bit;
    if (shape(k)) shape_mask |= bit;
    return events.push(next, err);
  }

  enum class operation { intersect, subtract, unite };

  bool combine(key a, key b, operation op, uint64_t support_node = none) noexcept {
    if (events.size() == capacity) return true;
    if (!work.take(a.count + b.count + 1)) return false;
    const auto first = ranks.size();
    size_t i{}, j{};
    while (i < a.count || j < b.count) {
      const auto x = i == a.count ? none : ranks[a.begin + i];
      const auto y = j == b.count ? none : ranks[b.begin + j];
      const bool take = op == operation::unite || (op == operation::intersect ? x == y : x < y);
      if (take && !ranks.push(x < y ? x : y, err)) return false;
      i += x <= y;
      j += y <= x;
    }
    const auto before = events.size();
    if (!insert({first, ranks.size() - first}, support_node)) return false;
    return before < events.size() || ranks.resize(first, err);
  }

  // A rooted triple can be realized without turning a and b into a
  // cherry. Also offer the two maximal branches avoiding c, joined.
  bool triples() noexcept {
    if (!policy.triple) return true;
    key ab{};
    if (!pair(policy.a, policy.b, ab) || !insert(ab)) return false;
    uint64_t arms[2]{in.tree_names[policy.a], in.tree_names[policy.b]};
    for (auto& arm : arms) {
      while (arm != t.root) {
        const auto p = t.parents[arm];
        if (!work.take(1 + tree[p].count)) return false;
        if (has(tree[p], policy.c)) break;
        arm = p;
      }
    }
    if (arms[0] != arms[1] && !combine(tree[arms[0]], tree[arms[1]], operation::unite)) return false;
    // When the pair and required cut cross, wrap the entire required
    // side if c stays outside, or nest the pair within the side.
    if (in.requested.count && in.include && !has(in.requested, policy.c) &&
        !combine(ab, in.requested, operation::unite)) return false;
    return true;
  }

  bool openings() noexcept {
    if (!insert(primary, none, true) || !triples()) return false;
    const auto seed = primary.count ? primary : in.requested;
    if (!seed.count) return true;
    if (!combine(tree[base], seed, operation::subtract)) return false;
    // Open the incoming edge, then the next two. A partner at the new
    // level must change the grouping, not merely relabel the old opening.
    for (auto v = base; v != outer && events.size() < 10; v = t.parents[v]) {
      const auto p = t.parents[v];
      if (!work.take(t.degree(p))) return false;
      for (size_t j = 0; j < t.degree(p); ++j) {
        const auto sibling = t.child(p, j);
        if (sibling == v) continue;
        if (!combine(seed, tree[sibling], operation::unite) ||
            !combine(tree[p], seed, operation::subtract)) return false;
        break;
      }
    }
    // Restore fragments of displaced supports. For an old D crossing B
    // each of D intersect B, D minus B and D union B is compatible with B.
    // These are optional production candidates. The signed ranking still
    // charges every lost original, even when a fragment can be restored.
    buffer<uint64_t> shared{memory, true};
    if (!work.take(tree.size() + seed.count) || !shared.resize(tree.size(), err)) return false;
    for (size_t j = 0; j < seed.count; ++j) shared[in.tree_names[ranks[seed.begin + j]]] = 1;
    for (size_t i = t.order.size(); i > 1 && events.size() < 14; --i) {
      const auto v = t.order[i - 1];
      if (!work.take()) return false;
      shared[t.parents[v]] += shared[v];
      if (!shared[v] || shared[v] == tree[v].count || shared[v] == seed.count) continue;
      uint64_t group{};
      if (!lookup(tree[v], 3, group)) return false;
      const auto origin = group == none ? none : v;
      if (!combine(tree[v], seed, operation::subtract, origin) ||
          !combine(tree[v], seed, operation::intersect, origin) ||
          !combine(tree[v], seed, operation::unite, origin)) return false;
    }
    return true;
  }

  // Diversify with supported site carriers and donor covers in the
  // expanded region. Their ordering here precedes the measured ranking.
  bool related() noexcept {
    if (outer == none) return true;
    buffer<uint8_t> region{memory, true};
    buffer<uint64_t> order{memory, true};
    if (!work.take(n + tree[outer].count) || !region.resize(n, err)) return false;
    const auto eligible = [&](key k) noexcept {
      for (size_t i = 0; i < k.count; ++i)
        if (!region[ranks[k.begin + i]]) return false;
      return true;
    };
    for (size_t i = 0; i < tree[outer].count; ++i) region[ranks[tree[outer].begin + i]] = 1;
    for (size_t i = 0; i < in.patterns.size(); ++i) {
      const auto& g = in.patterns[i];
      if (!work.take(1 + g.key.count)) return false;
      if (g.excess && eligible(g.key) && !order.push(i, err)) return false;
    }
    if (!work.take(64 * order.size())) return false;
    if (order.size() > 1) ogi::sort(order.begin(), order.end(), [&](uint64_t x, uint64_t y) {
      const auto& a = in.patterns[x];
      const auto& b = in.patterns[y];
      if (a.weight != b.weight) return a.weight > b.weight;
      if (a.excess != b.excess) return a.excess > b.excess;
      return x < y;
    });
    for (auto i : order) {
      if (events.size() >= 24) break;
      if (!insert(in.patterns[i].key)) return false;
    }
    for (size_t u = 0; u < in.old.size() && events.size() < capacity; ++u) {
      const auto k = in.old[u];
      if (!work.take(1 + k.count)) return false;
      if (k.count >= 2 && k.count < tree[outer].count && eligible(k) && !insert(k)) return false;
    }
    // A donor-poor polytomy still admits complementary joins on distinct
    // intact child groups. This arm does not require an observed singleton.
    for (auto v = base; events.size() < capacity; v = t.parents[v]) {
      if (!work.take(t.degree(v))) return false;
      for (size_t j = 1; j < t.degree(v) && events.size() < capacity; ++j)
        if (!combine(tree[t.child(v, j - 1)], tree[t.child(v, j)], operation::unite)) return false;
      if (v == outer) break;
    }
    return true;
  }

  bool classify() noexcept {
    buffer<uint64_t> incidence{memory, true};
    if (!work.take(n) || !incidence.resize(n, err)) return false;
    for (size_t i = 0; i < events.size(); ++i) {
      auto& a = events[i];
      const auto k = a.contact.key;
      if (!work.take(k.count)) return false;
      for (size_t j = 0; j < k.count; ++j) incidence[ranks[k.begin + j]] |= uint64_t{1} << i;
      for (size_t j = 0; j < i; ++j) {
        const auto other = events[j].contact.key;
        if (!work.take(k.count + other.count)) return false;
        const auto shared = overlap(k, other);
        if (shared && shared < k.count && shared < other.count) {
          a.conflict |= uint64_t{1} << j;
          events[j].conflict |= uint64_t{1} << i;
        }
      }
    }
    // Binary originals currently scoring one are the protected supports.
    // Merge equal conflict masks so a shared loss is debited exactly once.
    for (const auto& pattern : in.patterns) {
      if (!work.take()) return false;
      if (pattern.excess) {
        uint64_t id{};
        if (!lookup(pattern.key, 1, id)) return false;
        if (id == none) continue;
      }
      size_t hits[capacity]{};
      if (!work.take(events.size() + pattern.key.count)) return false;
      for (size_t j = 0; j < pattern.key.count; ++j) {
        auto bits = incidence[ranks[pattern.key.begin + j]];
        if (!work.take(__builtin_popcountll(bits))) return false;
        while (bits) { ++hits[__builtin_ctzll(bits)]; bits &= bits - 1; }
      }
      uint64_t mask{};
      for (size_t i = 0; i < events.size(); ++i)
        if (hits[i] && hits[i] < pattern.key.count && hits[i] < events[i].contact.key.count)
          mask |= uint64_t{1} << i;
      if (!mask) continue;
      if (!work.take(lost.size())) return false;
      size_t j{};
      while (j < lost.size() && lost[j].mask != mask) ++j;
      if (j == lost.size() && !lost.push({mask, 0, pattern.first}, err)) return false;
      lost[j].weight += pattern.weight;
    }
    return true;
  }

  // Every old fork carries a bit for each event that would splice it
  // out. Compute the incoming charge once, from endpoint differences
  // rather than mutation tapes (which can carry observation records).
  bool prepare_exposure() noexcept {
    buffer<uint64_t> mask{memory, true}, hits{memory, true};
    if (!work.take(2 * tree.size()) || !mask.resize(tree.size(), err) ||
        !hits.resize(tree.size(), err)) return false;
    for (size_t j = 0; j < events.size(); ++j) {
      const auto k = events[j].contact.key;
      if (!work.take(tree.size() + k.count)) return false;
      for (auto& h : hits) h = 0;
      for (size_t i = 0; i < k.count; ++i) hits[in.tree_names[ranks[k.begin + i]]] = 1;
      for (size_t i = t.order.size(); i > 1; --i) {
        if (!work.take()) return false;
        const auto v = t.order[i - 1], count = hits[v];
        if (!count) continue;
        if (count < k.count && count < tree[v].count) mask[v] |= uint64_t{1} << j;
        hits[t.parents[v]] += count;
      }
    }
    const auto& g = *t.input;
    // Reuse hits as a one-based index. Zero breaks a displaced chain.
    if (!work.take(tree.size())) return false;
    for (auto& h : hits) h = 0;
    for (auto u : t.order) {
      if (!work.take()) return false;
      if (!mask[u]) continue;
      const auto p = t.parents[u];
      genome_difference_cursor cursor{};
      if (!g.genome_storage.begin_difference(g.nodes[p].genome, g.nodes[u].genome, cursor, err))
        return false;
      uint64_t mass{};
      for (;;) {
        genome_work visits{};
        genome_difference difference{};
        const bool changed = g.genome_storage.next_difference(cursor, difference, &visits);
        if (!work.take(visits.branch_visits) || !work.take(visits.leaf_visits) ||
            !work.take(visits.shared_subtrees_skipped) || !work.take()) return false;
        if (!changed) break;
        ++mass;
      }
      if (!forks.push({mask[u], hits[p], mass, t.degree(u)}, err)) return false;
      hits[u] = forks.size();
    }
    return true;
  }

  // At a spliced d-way fork the incoming changes may have to be
  // replicated onto d children. One copy was already paid. Along a
  // contiguous chain propagate ancestral changes before multiplying
  // by d-1. Retained parents interrupt propagation. A bundle touches
  // each fork once even if several of its contacts displace that fork.
  // This predicts disruption only. It never replaces a whole-tree price.
  bool exposure(bundle& row) noexcept {
    if (!work.take(forks.size())) return false;
    for (auto& f : forks) {
      f.path = 0;
      if (!(row.mask & f.mask)) continue;
      row.exposure = saturating_add(row.exposure, f.changes);
      f.path = saturating_add(f.changes, f.parent ? forks[f.parent - 1].path : 0);
      uint64_t charge{};
      if (!checked_mul(f.degree - 1, f.path, charge)) charge = UINT64_MAX;
      row.fanout = saturating_add(row.fanout, charge);
    }
    return true;
  }

  bool enumerate(buffer<bundle>& menu, size_t count, size_t first, bundle row, uint64_t blocked) noexcept {
    if (!count) {
      if (!satisfied && !(row.mask & satisfies)) return true;
      if (!in.requested.count && policy.triple && !(row.mask & shape_mask) && !shape_in_tree) return true;
      if (!work.take(1 + lost.size())) return false;
      for (auto s : lost) if (s.mask & row.mask) row.debit += s.weight;
      if (policy.order == joint_bundle_order::exposure && !exposure(row)) return false;
      row.random = mix(row.mask ^ mix(policy.seed));
      return menu.push(row, err);
    }
    for (size_t i = first; i + count <= events.size(); ++i) {
      if (!work.take()) return false;
      const uint64_t bit = uint64_t{1} << i;
      if (blocked & bit) continue;
      auto next = row;
      next.mask |= bit;
      if (!checked_add(next.credit, events[i].excess, next.credit))
        return fail(err, errc::overflow, i, "contact credit overflow");
      if (!enumerate(menu, count - 1, i + 1, next, blocked | events[i].conflict)) return false;
    }
    return true;
  }

  bool precedes(const bundle& a, const bundle& b) const noexcept {
    const bool ta = a.mask & shape_mask, tb = b.mask & shape_mask;
    if (ta != tb) return ta;
    if (policy.order == joint_bundle_order::random) return a.random < b.random;
    if (policy.order == joint_bundle_order::exposure) {
      if (a.fanout != b.fanout) return a.fanout < b.fanout;
      if (a.exposure != b.exposure) return a.exposure < b.exposure;
    }
    if (policy.order == joint_bundle_order::signed_rank || uses_contact_pilot(policy.order) ||
        policy.order == joint_bundle_order::exposure) {
      const bool positive = a.credit >= a.debit;
      if (positive != (b.credit >= b.debit)) return positive;
      const auto x = positive ? a.credit - a.debit : a.debit - a.credit;
      const auto y = positive ? b.credit - b.debit : b.debit - b.credit;
      if (x != y) return positive ? x > y : x < y;
      if (a.debit != b.debit) return a.debit < b.debit;
    }
    const bool fa = a.mask & focus_mask, fb = b.mask & focus_mask;
    if (fa != fb) return fa;
    return a.mask < b.mask;
  }

  bool add_child(uint64_t u, uint64_t parent) noexcept {
    if (parent == none || parent == u) return invalid("contact lost its enclosing owner");
    parts[u].owner = parent;
    parts[u].next = parts[parent].first;
    parts[parent].first = u;
    return true;
  }

  bool join(size_t first, uint64_t& index) noexcept {
    const auto count = links.size() - first;
    if (!count) return invalid("contact production has no children");
    if (count == 1) {
      index = links[first];
      links.pop();
      return true;
    }
    index = layout.size();
    return layout.push({none, first, count}, err);
  }

  // A donor can resolve a remaining star. All of its children here are
  // singleton atoms, so no intact obligation or nested contact is lost.
  // Choose one physical edge per visited source slot, including bypasses
  // implicitly by not visiting unselected parents.
  bool fragment(uint64_t root, uint64_t& result) noexcept {
    struct item { uint64_t id{}, first{}, end{}, layout_id{}; };
    buffer<item> queue{memory, true};
    if (!queue.push({root}, err)) return false;
    for (size_t i = 0; i < queue.size(); ++i) {
      const auto& node = in.source.nodes[queue[i].id];
      if (!work.take(node.outgoing_count + 1)) return false;
      queue[i].first = queue.size();
      uint64_t next{};
      for (size_t j = 0; j < node.outgoing_count; ++j) {
        const auto e = in.source.outgoing[node.outgoing_begin + j];
        const auto& edge = in.source.edges[e];
        if (edge.clade < next) continue;
        if (edge.clade != next++) return invalid("noncontiguous donor slots");
        if (!donor_edges.push(e, err) || !queue.push({edge.child}, err)) return false;
      }
      queue[i].end = queue.size();
    }
    for (size_t i = queue.size(); i; --i) {
      auto& node = queue[i - 1];
      if (!work.take(node.end - node.first + 1)) return false;
      if (node.first == node.end) {
        node.layout_id = layout.size();
        if (!layout.push({in.tree_names[ranks[in.old[node.id].begin]]}, err)) return false;
        continue;
      }
      const auto start = links.size();
      for (size_t j = node.first; j < node.end; ++j)
        if (!links.push(queue[j].layout_id, err)) return false;
      if (!join(start, node.layout_id)) return false;
    }
    result = queue[0].layout_id;
    return true;
  }

  bool materialize(joint_contact_trial& trial) noexcept {
    const auto N = tree.size();
    const auto root = trial.carrier;
    if (!visit.push(root, err)) return false;
    for (size_t j = 0; j < visit.size(); ++j) {
      const auto u = visit[j];
      if (!work.take()) return false;
      if (u >= N) {
        auto& c = trial.contacts[u - N];
        if (c.donor != none) {
          bool safe = true;
          for (auto v = parts[u].first; v != none; v = parts[v].next) {
            if (!work.take()) return false;
            if (v >= N || tree[v].count != 1) safe = false;
          }
          if (!in.include && in.requested.count && c.key.count > in.requested.count) {
            if (!work.take(in.requested.count + c.key.count)) return false;
            if (overlap(c.key, in.requested) == in.requested.count) safe = false;
          }
          if (safe) continue;
          c.donor = none;
        }
      }
      for (auto v = parts[u].first; v != none; v = parts[v].next)
        if (!work.take() || !visit.push(v, err)) return false;
    }
    for (size_t j = visit.size(); j; --j) {
      const auto u = visit[j - 1];
      auto& p = parts[u];
      if (!work.take()) return false;
      if (p.atom) {
        p.result = layout.size();
        if (!layout.push({u}, err)) return false;
        continue;
      }
      if (u >= N && trial.contacts[u - N].donor != none) {
        if (!fragment(trial.contacts[u - N].donor, p.result)) return false;
        continue;
      }
      const auto first = links.size();
      for (auto v = p.first; v != none; v = parts[v].next) {
        if (!work.take()) return false;
        if (parts[v].result == none) return invalid("contact child was not constructed");
        if (!links.push(parts[v].result, err)) return false;
      }
      if (!join(first, p.result)) return false;
    }
    return connectors.push({root, parts[root].result}, err);
  }

  // Fuse every selected event into one replacement. A previous clade
  // survives precisely when it is laminar with all selected contacts.
  // Closed subtrees are atoms. Reparent each remaining piece at its
  // smallest retained enclosing clade, including new intermediate clades.
  bool assemble(joint_contact_trial& trial) noexcept {
    const auto N = tree.size(), k = trial.count;
    if (!work.take(N * (1 + k)) || !parts.resize(N + k, err)) return false;
    for (size_t i = 0; i < k; ++i) {
      const auto group = trial.contacts[i].key;
      if (!work.take(group.count)) return false;
      for (size_t j = 0; j < group.count; ++j) {
        const auto rank = ranks[group.begin + j];
        parts[in.tree_names[rank]].count[i] = 1;
      }
    }
    uint64_t root = none;
    for (size_t p = t.order.size(); p > 1; --p) {
      const auto u = t.order[p - 1];
      auto& part = parts[u];
      bool contains_all = true;
      for (size_t i = 0; i < k; ++i) {
        const auto h = part.count[i], size = trial.contacts[i].key.count;
        parts[t.parents[u]].count[i] += h;
        part.crossed |= h && h < size && h < tree[u].count;
        contains_all &= h == size;
      }
      if (contains_all) { root = u; break; }
    }
    if (root == none || t.degree(root) < 2) return invalid("contact carrier is not a branching clade");
    trial.carrier = root;
    trial.exterior_edge = t.input->incoming[t.input->nodes[root].incoming_begin];
    if (base != none) {
      auto u = base;
      while (u != root && u != t.root &&
             (tree[u].count < tree[root].count || !has(tree[u], ranks[tree[root].begin]))) {
        if (!work.take(1 + tree[u].count)) return false;
        u = t.parents[u];
        ++trial.opening;
      }
    }
    if (!walk.push(root, err)) return false;
    for (size_t j = 0; j < walk.size(); ++j) {
      const auto u = walk[j];
      auto& part = parts[u];
      const auto p = t.parents[u];
      if (!work.take(1 + k)) return false;
      if (u != root) part.owner = parts[p].crossed ? parts[p].owner : p;
      if (part.crossed) {
        if (!displaced.push(u, err)) return false;
      } else {
        part.atom = true;
        for (size_t h = 0; h < k; ++h) {
          if (part.count[h] != trial.contacts[h].key.count) continue;
          part.atom = false;
          auto& candidate = parts[N + h].owner;
          if (candidate == none || tree[u].count < tree[candidate].count) candidate = u;
        }
      }
      if (part.atom) continue;
      if (!work.take(t.degree(u))) return false;
      for (size_t i = 0; i < t.degree(u); ++i) if (!walk.push(t.child(u, i), err)) return false;
    }
    for (auto u : walk) {
      if (u == root || parts[u].crossed) continue;
      auto owner = parts[u].owner;
      auto size = tree[owner].count;
      if (!work.take(k)) return false;
      for (size_t i = 0; i < k; ++i) {
        const auto group = trial.contacts[i].key;
        if (parts[u].count[i] != tree[u].count || group.count >= size) continue;
        size = group.count;
        owner = N + i;
      }
      if (!add_child(u, owner)) return false;
    }
    for (size_t i = 0; i < k; ++i) {
      const auto g = trial.contacts[i].key;
      auto owner = parts[N + i].owner;
      if (owner == none) return invalid("contact escaped the replacement");
      size_t prerequisite = k;
      for (size_t j = 0; j < k; ++j) {
        const auto h = trial.contacts[j].key;
        if (h.count <= g.count) continue;
        if (!work.take(h.count + g.count)) return false;
        if (overlap(g, h) == g.count &&
            (prerequisite == k || h.count < trial.contacts[prerequisite].key.count)) prerequisite = j;
      }
      if (prerequisite != k) {
        trial.nested = true;
        trial.contacts[prerequisite].prerequisites |= uint64_t{1} << i;
        if (trial.contacts[prerequisite].key.count < tree[owner].count) owner = N + prerequisite;
      }
      if (!add_child(N + i, owner)) return false;
    }
    trial.displaced = displaced.size();
    return materialize(trial);
  }

  bool prepare_trial(const bundle& row, joint_contact_trial& trial) noexcept {
    parts.clear();
    walk.clear();
    visit.clear();
    layout.clear();
    links.clear();
    displaced.clear();
    donor_edges.clear();
    connectors.clear();
    trial.pilot_total = row.pilot_total;
    if (__builtin_popcountll(row.mask) == 3) trial.mode_rank = row.priority;
    trial.credit = row.credit;
    trial.exposure = row.exposure;
    trial.fanout = row.fanout;
    trial.debit = row.debit;
    trial.method = policy.order == joint_bundle_order::spectral ? "spectral" :
                   policy.order == joint_bundle_order::contraction ? "contraction" :
                   policy.order == joint_bundle_order::pilot ? "pilot" :
                   policy.order == joint_bundle_order::exposure ? "exposure" :
                   policy.order == joint_bundle_order::random ? "random" :
                   policy.order == joint_bundle_order::direct ? "direct" : "signed";
    for (auto bits = row.mask; bits; bits &= bits - 1) {
      const auto& e = events[__builtin_ctzll(bits)];
      trial.contacts[trial.count++] = e.contact;
    }
    if (!assemble(trial) || !work.take(0)) return false;
    for (size_t j = 0; j < trial.count; ++j) {
      auto& origin = trial.contacts[j].support_node;
      if (origin == none) continue;
      if (!work.take(displaced.size())) return false;
      bool found{};
      for (auto v : displaced) found |= v == origin;
      if (found) ++trial.restored;
      else origin = none;
    }
    return true;
  }

  bool emit(const bundle& row, bool& stop) noexcept {
    joint_contact_trial trial{layout, links, connectors, displaced, donor_edges};
    return prepare_trial(row, trial) && consume(payload, trial, stop);
  }

  // Every sampled layout gets the same distinct, unit-weight originals.
  // Protect heavy current supports, cover requested and high-excess events,
  // and add a seeded background coordinate independent of candidate score.
  bool select_sites(joint_pilot_report& info) noexcept {
    auto contains = [&](uint64_t site) {
      for (size_t j = 0; j < info.pilot_sites; ++j)
        if (info.pilot_positions[j] == site) return true;
      return false;
    };
    auto add = [&](uint64_t site) {
      if (site && info.pilot_sites < 8 && !contains(site)) info.pilot_positions[info.pilot_sites++] = site;
    };
    uint64_t id{};
    if (!lookup(in.requested, 3, id)) return false;
    if (id != none) add(in.patterns[id].first);
    if (!lookup(primary, 3, id)) return false;
    if (id != none) add(in.patterns[id].first);
    for (size_t j = 0; j < 2; ++j) {
      if (!work.take(8 * lost.size())) return false;
      support best{};
      for (const auto& s : lost) if (s.weight > best.weight && !contains(s.site)) best = s;
      add(best.site);
    }
    const auto& active = t.original_costs;
    const auto start = active.empty() ? 0 : mix(policy.seed) % active.size();
    if (!active.empty()) add(uint64_t(active[start].site));
    while (info.pilot_sites < 8) {
      if (!work.take(8 * events.size())) return false;
      uint64_t best{}, site{};
      for (const auto& e : events) {
        if (e.excess > best && e.contact.site && !contains(e.contact.site)) {
          best = e.excess;
          site = e.contact.site;
        }
      }
      if (!site) break;
      add(site);
    }
    for (size_t i = 0; i < active.size() && info.pilot_sites < 8; ++i) {
      if (!work.take(8)) return false;
      add(uint64_t(active[(start + i) % active.size()].site));
    }
    return true;
  }

  // Rebuild through the same coherent assembler used by emit(). Keep
  // sampling work separate so a short prefix can safely fall back.
  bool sample(buffer<bundle>& triples, joint_pilot_report& info,
              buffer<joint_cubic_term>& positive) noexcept {
    joint_panel panel{t, info, memory, work, err};
    if (!panel.prepare(info.pilot_base)) return false;
    const size_t count = triples.size() < 256 ? triples.size() : 256;
    const size_t head = count / 2, tail = triples.size() - head;
    const auto start = mix(policy.seed) % tail;
    // Alternate signed leaders with stratified probes across the remainder.
    for (size_t i = 0; i < count; ++i) {
      const auto j = i / 2;
      const auto index = !(i & 1) && j < head ? j :
          head + (start + j * tail / (count - head)) % tail;
      auto& b = triples[index];
      joint_contact_trial trial{layout, links, connectors, displaced, donor_edges};
      if (!prepare_trial(b, trial) || !panel.price(trial, b.pilot_total)) return false;
      if (b.pilot_total < info.pilot_base &&
          !positive.push({b.mask, info.pilot_base - b.pilot_total}, err)) return false;
      ++info.pilot_triples;
    }
    return true;
  }

  bool rank_pilot(buffer<bundle>* menus, joint_pilot_report& info, bool& ranked) noexcept {
    auto& triples = menus[2];
    info.pilot_eligible = triples.size();
    if (triples.empty()) return true;
    if (!select_sites(info)) return false;
    if (!info.pilot_sites) return true;
    buffer<joint_cubic_term> terms{memory, true};
    if (!work.take(events.size())) return false;
    topology_bound_meter child{(work.limit - work.used) / 3, 0, work.cancellation, {}, work.deadline_ns};
    bool sampled{};
    {
      generator tmp{in, payload, consume, memory, child, err};
      tmp.base = base;
      for (const auto& e : events) if (!tmp.events.push(e, err)) return false;
      sampled = tmp.sample(triples, info, terms);
    }
    info.positive_triples = terms.size();
    info.pilot_complete = info.pilot_triples == info.pilot_eligible;
    // child.limit was reserved after the last parent charge. Even a
    // cancelled call or a partially assembled trial incurs its work.
    work.used += child.used;
    if (!work.take(0)) return false;
    if (!sampled && (child.stop != topology_bound_stop::work_limit || err.code != errc::none)) return false;
    const bool direct = policy.order == joint_bundle_order::pilot;
    if (!info.pilot_triples || (!direct && terms.empty())) return true;
    // Leave room for full-site prices. Use identical eligibility for all
    // three controls, billing only the products each order actually runs.
    uint64_t rerank{};
    for (size_t i = 0; i < policy.contacts; ++i) rerank += 72 * menus[i].size();
    if (rerank + 18000 + terms.size() * (500 + terms.size()) > (work.limit - work.used) / 2) return true;
    if (direct) {
      if (!work.take(48 * terms.size())) return false;
      if (terms.size() > 1) ogi::sort(terms.begin(), terms.end(), [](const auto& a, const auto& b) {
        return a.gain != b.gain ? a.gain > b.gain : a.mask < b.mask;
      });
    } else if (!order_joint_cubic(terms, policy.order == joint_bundle_order::spectral,
                                  info.mode_iterations, work, err)) return false;
    // Only measured positive triples get decoder ranks. Their first 16
    // still promote prerequisites and compatible one-contact extensions.
    // The remaining singles, pairs and fours retain the signed fallback.
    for (size_t i = 0; i < policy.contacts; ++i) {
      auto& menu = menus[i];
      if (!work.take(72 * menu.size())) return false;
      for (auto& b : menu) {
        if (i == 2) {
          if (b.pilot_total >= info.pilot_base) continue;
          if (!work.take(terms.size())) return false;
          for (size_t j = 0; j < terms.size(); ++j)
            if (terms[j].mask == b.mask) { b.priority = j + 1; break; }
        } else {
          for (size_t j = 0; j < terms.size() && j < 16; ++j) {
            const auto term = terms[j].mask;
            if ((b.mask & term) == (i < 2 ? b.mask : term)) { b.priority = j + 1; break; }
          }
        }
      }
      if (menu.size() > 1) ogi::sort(menu.begin(), menu.end(), [&](const auto& a, const auto& b) {
        if (i == 2 && direct && a.pilot_total != b.pilot_total) return a.pilot_total < b.pilot_total;
        if (a.priority != b.priority) return a.priority < b.priority;
        return precedes(a, b);
      });
    }
    ranked = true;
    return work.take(0);
  }

  bool run() noexcept {
    if (in.pilot) *in.pilot = {};
    if (!consume) return invalid("contact consumer is absent");
    if (!work.take(0) || !initialize()) return false;
    if (base == none || !policy.trials) return true;
    if (!openings() || !related() || !classify()) return false;
    if (policy.order == joint_bundle_order::exposure && !prepare_exposure()) return false;
    using list = buffer<bundle>;
    list menus[4]{list{memory, true}, list{memory, true}, list{memory, true}, list{memory, true}};
    size_t cursor[4]{};
    for (size_t i = 0; i < policy.contacts; ++i) {
      auto& menu = menus[i];
      if (!enumerate(menu, i + 1, 0, {}, 0) || !work.take(menu.size() * 48)) return false;
      if (menu.size() > 1) ogi::sort(menu.begin(), menu.end(),
          [&](const bundle& a, const bundle& b) { return precedes(a, b); });
    }
    size_t first{};
    if (uses_contact_pilot(policy.order) && policy.contacts >= 3) {
      joint_pilot_report local{};
      auto& info = in.pilot ? *in.pilot : local;
      const auto before = work.used;
      bool ranked{};
      const bool ok = rank_pilot(menus, info, ranked);
      info.pilot_work = work.used - before;
      if (!ok) return false;
      if (ranked) first = 2;
    }
    // A negative singleton never rules out its prerequisites or supersets.
    // Interleave orders before asking the consumer for another of one size.
    const auto limit = policy.trials < menu_cap ? policy.trials : menu_cap;
    size_t produced{};
    for (;;) {
      const auto before = produced;
      for (size_t j = 0; j < policy.contacts && produced < limit; ++j) {
        const auto i = (j + first) % policy.contacts;
        if (cursor[i] == menus[i].size()) continue;
        bool stop{};
        if (!emit(menus[i][cursor[i]++], stop)) return false;
        if (stop) return true;
        ++produced;
      }
      if (before == produced || produced >= limit) return work.take(0);
    }
  }
};
} // namespace

bool generate_joint_contacts(const joint_contact_input& input, void* payload,
                             joint_contact_consumer consume) noexcept {
  generator g{input, payload, consume};
  return g.run();
}

} // namespace matsen::larch3
