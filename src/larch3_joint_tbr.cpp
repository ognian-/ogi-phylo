#include "larch3_joint_tbr.hpp"
#include "larch3_joint_profile.hpp"
#include "larch3_joint_recover.hpp"
#include "topology_certify_intake.hpp"

#include <ogi/io/text_output.hpp>
#include <ogi/parse_decimal_u64.hpp>

namespace matsen::larch3::tbr {
namespace {

uint64_t gap(const block& x, const block& y) noexcept {
  uint64_t common{};
  for (size_t s = 0; s < 4; ++s) common |= x.plane[s] & y.plane[s];
  return ~common;
}

block merge(const block& x, const block& y, uint64_t changed) noexcept {
  block z;
  for (size_t s = 0; s < 4; ++s)
    z.plane[s] = (x.plane[s] & y.plane[s]) | ((x.plane[s] | y.plane[s]) & changed);
  return z;
}

// Arc 2*i points from parent to child and the next arc points back.
// A message belongs to the component at the destination of that arc.
struct link {
  size_t parent{}, child{};
};
struct vertex {
  size_t edge[3]{}, degree{}, rank{SIZE_MAX}, parent{SIZE_MAX};
};
struct slot {
  const block* masks{};
  size_t arc{};
  uint64_t lower{}, local{};
  bool before(const slot& b) const noexcept {
    if (lower != b.lower) return lower < b.lower;
    return local != b.local ? local < b.local : arc < b.arc;
  }
};

struct scanner {
  const graph& g;
  const buffer<uint64_t>& names;
  const buffer<topology_bound_column>& columns;
  report& r;
  topology_bound_meter& work;
  error& err;
  uint64_t width;
  size_t words{};
  buffer<link> edges;
  buffer<vertex> nodes;
  buffer<size_t> count, queue;
  buffer<block> fitch, possible, exterior, inserts;
  buffer<slot> left, right;
  bool smaller{};
  bank* reuse{};
  bool warm{};

  size_t tip(size_t arc) const noexcept {
    const auto& e = edges[arc / 2];
    return arc & 1 ? e.parent : e.child;
  }
  block* message(size_t arc) noexcept {
    return reuse ? reuse->fitch.data() + reuse->row[arc] * words : fitch.data() + arc * words;
  }
  block* states(size_t arc) noexcept {
    return reuse ? reuse->possible.data() + reuse->row[arc] * words : possible.data() + arc * words;
  }
  void children(size_t arc, size_t& a, size_t& b) const noexcept {
    const auto* edges = nodes[tip(arc)].edge;
    a = edges[edges[0] == (arc ^ 1)];
    b = edges[2 - (edges[2] == (arc ^ 1))];
  }

  size_t bucket(size_t x, size_t y) const noexcept {
    uint64_t h = (x + 1) * 0x9e3779b97f4a7c15ULL ^ (y + 1) * 0xbf58476d1ce4e5b9ULL;
    return (h ^ (h >> 32)) % reuse->table.size();
  }

  // Every child of a live message is another directed arc of that tree.
  // Keep the entire preceding tree and recycle only unreachable IDs.
  bool reclaim(size_t leaves) noexcept {
    auto& p = *reuse;
    if (!work.take(p.row.size() + p.keys.size() + p.table.size())) return false;
    for (auto id : p.row) p.keys[id].live = true;
    for (auto& id : p.table) id = 0;
    p.free = 0;
    for (size_t id = leaves; id < p.keys.size(); ++id) {
      auto& key = p.keys[id];
      if (!key.live) {
        key.a = p.free;
        p.free = id;
        continue;
      }
      key.live = false;
      auto i = bucket(key.a, key.b);
      while (p.table[i]) {
        if (!work.take()) return false;
        if (++i == p.table.size()) i = 0;
      }
      p.table[i] = id;
    }
    return true;
  }

  // The domain is the ordered list of nonconstant columns, including
  // reference and deviations in sorted leaf rank order. Check it exactly
  // before ever consulting a retained row. The terminal reference has its
  // own rank. The lookup table is kept below half full.
  bool prepare_bank(size_t arcs, size_t ua) noexcept {
    auto& p = *reuse;
    warm = !p.keys.empty();
    const auto leaves = names.size() + 1;
    if (!work.take(columns.size())) return false;
    uint64_t length = r.sites;
    for (const auto& c : columns)
      if (!checked_add(length, c.size, length)) return fail(err, errc::overflow, 0, "TBR domain overflow");
    // Reserve room for two full passes. Fall back to the ordinary
    // workspace if the domain is too large.
    const uint64_t budget = p.memory.limit() - 1024;
    if (length > budget / 16 || arcs > budget / 256 ||
        words > (budget - length * 8 - arcs * 128) / (arcs * 4 * sizeof(block))) {
      reuse = nullptr;
      return true;
    }
    if (!work.take(length) || !work.take(leaves)) return false;
    if (!warm) {
      p.capacity = arcs * 2;
      if (!work.take(arcs * 5 + leaves * (1 + 2 * words)) || !p.table.resize(arcs * 4, err) ||
          !p.row.resize(arcs, err) || !p.keys.reserve(p.capacity, err) || !p.keys.resize(leaves, err) ||
          !p.fitch.reserve(p.capacity * words, err) || !p.fitch.resize(leaves * words, err) ||
          !p.possible.reserve(p.capacity * words, err) || !p.possible.resize(leaves * words, err) ||
          !p.observations.resize(length, err))
        return false;
    }
    if (p.row.size() != arcs || p.observations.size() != length)
      return fail(err, errc::invalid_graph, 0, "TBR observation domain changed");
    size_t cursor{};
    const auto match = [&](uint64_t token) noexcept {
      auto& expected = p.observations[cursor++];
      if (!warm) expected = token;
      return token == expected || fail(err, errc::invalid_graph, cursor, "TBR observation changed");
    };
    for (const auto& c : columns)
      if (c.size) {
        if (!match(c.reference_mask)) return false;
        for (size_t j = 0; j < c.size; ++j) {
          const auto d = c.deviations[j];
          if (!match(((d.leaf + 1) << 8) | d.mask)) return false;
        }
      }
    if (warm && p.keys.size() + arcs - leaves > p.capacity && !reclaim(leaves)) return false;
    p.row[ua] = names.size();
    for (size_t i = 0; i < names.size(); ++i) p.row[nodes[names[i]].edge[0] ^ 1] = i;
    return true;
  }

  bool intern(size_t arc, size_t a, size_t b, bool& found) noexcept {
    auto& p = *reuse;
    auto x = p.row[a], y = p.row[b];
    if (y < x) {
      const auto tmp = x;
      x = y;
      y = tmp;
    }
    auto i = bucket(x, y);
    for (;;) {
      if (!work.take()) return false;
      ++r.probes;
      auto& id = p.table[i];
      if (!id) {
        if (p.free) {
          id = p.free;
          p.free = p.keys[id].a;
          p.keys[id] = {x, y, 0, false};
        } else {
          if (!work.take(words * 2 + 1)) return false;
          id = p.keys.size();
          if (id >= p.capacity) return fail(err, errc::overflow, id, "TBR bank capacity exceeded");
          if (!p.keys.push({x, y, 0, false}, err) || !p.fitch.resize((id + 1) * words, err) ||
              !p.possible.resize((id + 1) * words, err))
            return false;
        }
        p.row[arc] = id;
        return true;
      }
      if (p.keys[id].a == x && p.keys[id].b == y) {
        p.row[arc] = id;
        found = true;
        return true;
      }
      if (++i == p.table.size()) i = 0;
    }
  }

  // Compute each directed message and the set of all observed states
  // once. The latter is a superset of every insertion mask on that side.
  bool cache(size_t arc, bool inside) noexcept {
    ++r.messages;
    const auto& v = nodes[tip(arc)];
    if (v.degree == 1) {
      count[arc] = 1;
      if (warm && reuse) {
        ++r.reused;
        return true;
      }
      if (!work.take(words)) return false;
      for (size_t j = 0; j < words; ++j) states(arc)[j] = message(arc)[j];
      return true;
    }
    size_t a{}, b{};
    children(arc, a, b);
    count[arc] = count[a] + count[b];
    if (reuse) {
      bool found{};
      if (!intern(arc, a, b, found)) return false;
      if (found) {
        ++r.reused;
        ++r.hits;
        if (inside) r.start += reuse->keys[reuse->row[arc]].loss;
        return true;
      }
    }
    if (!work.take(words)) return false;
    uint64_t loss{};
    for (size_t j = 0; j < words; ++j) {
      const auto changed = gap(message(a)[j], message(b)[j]);
      message(arc)[j] = merge(message(a)[j], message(b)[j], changed);
      for (size_t i = 0; i < 4; ++i) states(arc)[j].plane[i] = states(a)[j].plane[i] | states(b)[j].plane[i];
      if (inside || reuse) loss += __builtin_popcountll(changed);
    }
    if (reuse) reuse->keys[reuse->row[arc]].loss = loss;
    if (inside) r.start += loss;
    return true;
  }

  bool prepare() noexcept {
    if (!work.take(g.nodes.size()) || !work.take(columns.size())) return false;
    for (const auto& c : columns) r.sites += c.size != 0;
    // The intake bounds nodes and original positions. Use the same
    // limits here to keep every site sum and component count in range.
    if (names.size() < 2 || names.size() > UINT32_MAX || r.sites > INT32_MAX || names.size() > SIZE_MAX / 4 ||
        g.nodes.size() > names.size() * 2 || g.edges.size() != g.nodes.size() - 1)
      return true;
    for (size_t i = 0; i < g.nodes.size(); ++i) {
      const auto& n = g.nodes[i];
      if (i == g.root ? n.outgoing_count != 1 || n.incoming_count
                      : n.incoming_count != 1 || n.outgoing_count == 1)
        return true;
    }
    r.available = true;
    words = r.sites ? (r.sites + 63) / 64 : 1;
    const size_t n = names.size() * 2, arcs = (n - 1) * 2;
    uint64_t all{};
    if (!checked_mul(arcs, words, all) || all > SIZE_MAX)
      return fail(err, errc::overflow, arcs, "TBR message table size overflow");
    if (!work.take(n * 2) || !work.take(arcs) || !nodes.resize(n, err) || !count.resize(arcs, err) ||
        !queue.resize(n, err) || !work.take(n * words) || !exterior.resize(n * words, err) ||
        !work.take(n * words) || !inserts.resize(n * words, err) || !work.take(n * 2) ||
        !left.reserve(n, err) || !right.reserve(n, err))
      return false;
    // Resolve each multifurcation by pairing adjacent physical slots,
    // carrying an odd last child to the next level. Preserve the ordinal
    // of each incoming edge and append edges for synthetic binary nodes.
    if (!work.take(n * 3) || !edges.reserve(n - 1, err)) return false;
    for (size_t i = 0; i < g.edges.size(); ++i)
      if (!edges.push({g.edges[i].parent, g.edges[i].child}, err)) return false;
    for (size_t x = 0; x < g.nodes.size(); ++x) {
      const auto& v = g.nodes[x];
      size_t live = v.outgoing_count;
      if (live <= 2) continue;
      for (size_t k = 0; k < live; ++k) queue[k] = g.outgoing[v.outgoing_begin + k];
      while (live > 2) {
        if (!work.take(live)) return false;
        size_t used{}, made{};
        for (; used + 1 < live; used += 2) {
          const auto id = edges.size() + 1;
          if (id >= n) return fail(err, errc::invalid_graph, x, "too many TBR refinements");
          edges[queue[used]].parent = edges[queue[used + 1]].parent = id;
          queue[made++] = edges.size();
          if (!edges.push({x, id}, err)) return false;
          ++r.refinements;
        }
        if (used < live) queue[made++] = queue[used];
        live = made;
      }
    }
    if (edges.size() != n - 1) return fail(err, errc::invalid_graph, n, "invalid TBR shape");
    for (size_t i = 0; i < edges.size(); ++i) {
      auto& parent = nodes[edges[i].parent];
      auto& child = nodes[edges[i].child];
      if (parent.degree == 3 || child.degree == 3)
        return fail(err, errc::invalid_graph, i, "invalid TBR fan");
      parent.edge[parent.degree++] = 2 * i;
      child.edge[child.degree++] = 2 * i + 1;
    }
    const auto ua = nodes[g.root].edge[0] ^ 1;
    if (reuse && !prepare_bank(arcs, ua)) return false;
    if (!reuse &&
        (!work.take(all) || !fitch.resize(all, err) || !work.take(all) || !possible.resize(all, err)))
      return false;
    for (size_t i = 0; i < names.size(); ++i) nodes[names[i]].rank = i;
    auto* ref = message(ua);
    if (!warm || !reuse) {
      for (size_t i = 0; i < words; ++i) ref[i].plane[0] = UINT64_MAX;
      size_t at{};
      const auto put = [](block* row, size_t j, uint8_t mask) noexcept {
        const auto bit = uint64_t{1} << (j % 64);
        for (unsigned s = 0; s < 4; ++s) {
          auto& m = row[j / 64].plane[s];
          m = mask & (1u << s) ? m | bit : m & ~bit;
        }
      };
      for (const auto& c : columns)
        if (c.size) put(ref, at++, c.reference_mask);
      for (size_t i = 0; i < names.size(); ++i) {
        if (!work.take(words)) return false;
        auto& v = nodes[names[i]];
        auto* dst = message(v.edge[0] ^ 1);
        for (size_t j = 0; j < words; ++j) dst[j] = ref[j];
      }
      at = 0;
      if (!work.take(columns.size())) return false;
      for (const auto& c : columns)
        if (c.size) {
          if (!work.take(c.size)) return false;
          for (size_t i = 0; i < c.size; ++i) {
            const auto d = c.deviations[i];
            put(message(nodes[names[d.leaf]].edge[0] ^ 1), at, d.mask);
          }
          ++at;
        }
    }
    // Queue forward arcs in root order. The reverse pass populates
    // the inward messages, the forward pass populates the outward ones.
    queue[0] = ua ^ 1;
    size_t live = 1;
    for (size_t i = 0; i < live; ++i) {
      const auto& v = nodes[tip(queue[i])];
      for (size_t k = 0; k < v.degree; ++k)
        if (!(v.edge[k] & 1)) {
          if (live >= n - 1) return fail(err, errc::invalid_graph, live, "invalid TBR tree order");
          queue[live++] = v.edge[k];
        }
    }
    if (live != n - 1) return fail(err, errc::invalid_graph, live, "partial TBR tree order");
    for (size_t i = live; i; --i)
      if (!cache(queue[i - 1], true)) return false;
    for (size_t i = 0; i < live; ++i)
      if (!cache(queue[i] ^ 1, false)) return false;
    uint64_t fixed{};
    if (!distance(message(ua ^ 1), ref, UINT64_MAX, fixed)) return false;
    r.start += fixed;
    r.best = r.start;
    return r.start <= r.literal || fail(err, errc::invalid_graph, r.start, "TBR price exceeds literal");
  }

  // A partial mismatch count is a lower bound. Stop at equality because
  // the search only needs a strict improvement over the current winner.
  bool distance(const block* a, const block* b, uint64_t limit, uint64_t& value) noexcept {
    value = 0;
    size_t j{};
    while (j < words) {
      value += __builtin_popcountll(gap(a[j], b[j]));
      ++j;
      if (value >= limit) break;
    }
    return work.take(j);
  }

  // Width is in alternative attachment positions. The original, when
  // potentially useful, has a separate place outside the shortlist.
  bool keep(buffer<slot>& list, size_t begin, slot s, uint64_t cap) noexcept {
    ++r.positions;
    if (!cap) return list.push(s, err);
    size_t end = list.size();
    if (end - begin < cap) {
      if (!list.push(s, err)) return false;
    } else {
      if (!work.take()) return false;
      if (!s.before(list[end - 1])) return true;
      --end;
    }
    while (end > begin && s.before(list[end - 1])) {
      if (!work.take()) return false;
      list[end] = list[end - 1];
      --end;
    }
    list[end] = s;
    return true;
  }

  bool options(size_t root, uint64_t limit, buffer<slot>& list, uint64_t& eligible) noexcept {
    list.clear();
    const auto here = slots(count[root]), other = slots(count[root ^ 1]);
    const auto cap = smaller && (here > other || (here == other && (root & 1))) ? 0 : width;
    const auto* opposite = states(root ^ 1);
    uint64_t lower{};
    if (!distance(message(root), opposite, limit, lower)) return false;
    if (lower < limit && !list.push({message(root), root, lower, 0}, err)) return false;
    const auto begin = list.size();
    const auto previous = r.positions;
    if (count[root] > 1) {
      // Suppress the degree-two endpoint. Its two arms become one
      // edge, accounted for above as the original position.
      size_t a{}, b{};
      children(root, a, b);
      queue[0] = a;
      queue[1] = b;
      size_t end = 2;
      if (!work.take(2 * words)) return false;
      for (size_t i = 0; i < words; ++i) {
        exterior[tip(a) * words + i] = message(b)[i];
        exterior[tip(b) * words + i] = message(a)[i];
      }
      for (size_t k = 0; k < end; ++k) {
        if (!work.take()) return false;
        const auto arc = queue[k];
        if (count[arc] == 1) continue;
        children(arc, a, b);
        const size_t branch[]{a, b};
        const block* outside = exterior.data() + tip(arc) * words;
        // Every deeper insertion is formed from this boundary message
        // and observations below the arc. Fitch cannot introduce another
        // state. A forced mismatch here therefore rules out a whole
        // subtree when the remaining strict-improvement budget runs out.
        uint64_t forced{};
        size_t used{};
        while (used < words && forced < limit) {
          block envelope{};
          for (size_t s = 0; s < 4; ++s)
            envelope.plane[s] = outside[used].plane[s] | states(arc)[used].plane[s];
          forced += __builtin_popcountll(gap(envelope, opposite[used]));
          ++used;
        }
        if (!work.take(used)) return false;
        if (forced >= limit) continue;
        for (size_t side = 0; side < 2; ++side) {
          const size_t e = branch[side];
          queue[end++] = e;
          const block* sibling = message(branch[side ^ 1]);
          block* up = exterior.data() + tip(e) * words;
          block* row = inserts.data() + tip(e) * words;
          if (!work.take(words * 2)) return false;
          slot s{row, e};
          for (size_t j = 0; j < words; ++j) {
            up[j] = merge(outside[j], sibling[j], gap(outside[j], sibling[j]));
            row[j] = merge(up[j], message(e)[j], gap(up[j], message(e)[j]));
            s.lower += __builtin_popcountll(gap(row[j], opposite[j]));
          }
          if (s.lower >= limit) continue;
          if (cap && !distance(row, message(root ^ 1), UINT64_MAX, s.local)) return false;
          if (!keep(list, begin, s, cap)) return false;
        }
      }
    }
    eligible = begin + r.positions - previous;
    return true;
  }

  static uint64_t slots(size_t leaves) noexcept { return leaves == 1 ? 1 : 2 * leaves - 3; }

  bool sweep() noexcept {
    for (size_t i = 0; i < edges.size(); ++i) {
      const auto u = i * 2, v = u + 1;
      ++r.cuts;
      uint64_t total{};
      if (!checked_mul(slots(count[u]), slots(count[v]), total) || !checked_add(r.pairs, total - 1, r.pairs))
        return fail(err, errc::overflow, i, "TBR pair count overflows");
      uint64_t h{}, unavoidable{};
      if (!distance(message(u), message(v), UINT64_MAX, h)) return false;
      const auto gain = r.start - r.best;
      if (h <= gain) continue;
      if (!distance(states(u), states(v), h - gain, unavoidable)) return false;
      if (unavoidable >= h - gain) continue;
      ++r.expanded;
      uint64_t nl{}, nr{};
      if (count[u] <= count[v]) {
        if (!options(u, h - gain, left, nl)) return false;
        if (!nl) continue;
        if (!options(v, h - gain, right, nr)) return false;
      } else {
        if (!options(v, h - gain, right, nr)) return false;
        if (!nr) continue;
        if (!options(u, h - gain, left, nl)) return false;
      }
      r.skipped += nl * nr - left.size() * right.size();
      // The starting score minus h is the sum of the two independently
      // optimized components, invariant under sliding both attachments.
      const auto base = r.start - h;
      for (const auto& a : left)
        for (const auto& b : right) {
          if (!work.take()) return false;
          if ((a.arc == u && b.arc == v) || base + a.lower >= r.best || base + b.lower >= r.best) continue;
          ++r.evaluated;
          uint64_t extra{};
          if (!distance(a.masks, b.masks, r.best - base, extra)) return false;
          if (extra + base >= r.best) continue;
          r.best = extra + base;
          r.both = a.arc != u && b.arc != v;
          r.cut = i;
          r.first = a.arc == u ? UINT64_MAX : a.arc / 2;
          r.second = b.arc == v ? UINT64_MAX : b.arc / 2;
        }
    }
    r.pruned = r.pairs - r.skipped - r.evaluated;
    return true;
  }

  // Convert the selected insertions to a rooted join program. The
  // fixed reference stays a leaf even when its adjacent edge is moved.
  bool traceback(buffer<joint_recovery_join>& joins) noexcept {
    if (!work.take(nodes.size() * 3) || !joins.reserve(names.size() - 1, err)) return false;
    for (auto& v : nodes)
      for (size_t j = 0; j < v.degree; ++j) v.edge[j] = tip(v.edge[j]);
    const auto redirect = [&](size_t at, size_t from, size_t to) noexcept {
      auto& v = nodes[at];
      for (size_t j = 0; j < v.degree; ++j)
        if (v.edge[j] == from) {
          v.edge[j] = to;
          return true;
        }
      return fail(err, errc::invalid_graph, at, "TBR edge missing during traceback");
    };
    const auto slide = [&](size_t x, size_t y, uint64_t edge) noexcept {
      if (edge == UINT64_MAX) return true;
      auto* links = nodes[x].edge;
      auto& p = links[links[0] == y];
      auto& q = links[2 - (links[2] == y)];
      const size_t a = p, b = q;
      p = edges[edge].parent;
      q = edges[edge].child;
      return redirect(a, x, b) && redirect(b, x, a) && redirect(p, q, x) && redirect(q, p, x);
    };
    if (r.cut != UINT64_MAX) {
      const auto& e = edges[r.cut];
      if (!slide(e.child, e.parent, r.first) || !slide(e.parent, e.child, r.second)) return false;
    }
    queue[0] = g.root;
    size_t n = 1;
    for (size_t i = 0; i < n; ++i) {
      const auto x = queue[i];
      const auto& v = nodes[x];
      for (size_t j = 0; j < v.degree; ++j) {
        const auto t = v.edge[j];
        if (t == v.parent) continue;
        if (n == nodes.size() || t == g.root || nodes[t].parent != SIZE_MAX)
          return fail(err, errc::invalid_graph, t, "TBR traceback cycle");
        queue[n++] = t;
        nodes[t].parent = x;
      }
    }
    if (n != nodes.size()) return fail(err, errc::invalid_graph, n, "TBR traceback detached");
    for (size_t i = n; i > 1; --i) {
      auto& v = nodes[queue[i - 1]];
      if (v.degree == 1) continue;
      const auto a = v.edge[v.edge[0] == v.parent], b = v.edge[2 - (v.edge[2] == v.parent)];
      v.rank = names.size() + joins.size();
      if (!joins.push({nodes[a].rank, nodes[b].rank}, err)) return false;
    }
    return true;
  }
};
} // namespace

bool propose(const char* witness, const char* output, uint64_t width, bool strict, report& r,
             memory_budget& mem, topology_bound_meter& work, error& err, bool smaller, bank* reuse) noexcept {
  using namespace topology_intake;
  r = {};
  graph g;
  buffer<uint64_t> names{mem, true};
  buffer<topology_bound_column> columns{mem, true};
  buffer<topology_bound_deviation> entries{mem, true};
  buffer<joint_recovery_join> joins{mem, true};
  topology_bound_report basis{};
  uint64_t n{};
  if (!load_joint_graph(witness, g, mem, work, err) || !collect_leaves(g, true, names, work, err) ||
      !check_routes(g, mem, work, &r.literal, nullptr, err) ||
      !census(g, names, columns, n, mem, work, basis, err) ||
      !gather_columns(g, names, columns, n, mem, entries, work, err))
    return false;
  {
    scanner scan{g,
                 names,
                 columns,
                 r,
                 work,
                 err,
                 width,
                 0,
                 buffer<link>{mem, true},
                 buffer<vertex>{mem, true},
                 buffer<size_t>{mem, true},
                 buffer<size_t>{mem, true},
                 buffer<block>{mem, true},
                 buffer<block>{mem, true},
                 buffer<block>{mem, true},
                 buffer<block>{mem, true},
                 buffer<slot>{mem, true},
                 buffer<slot>{mem, true},
                 smaller,
                 reuse};
    if (!scan.prepare()) return false;
    if (!r.available) return true;
    if (!scan.sweep()) return false;
    if (strict && r.best >= r.literal) return true;
    if (!scan.traceback(joins)) return false;
  }
  return save_joint_traceback(g, names, {columns.data(), columns.size(), names.size()}, joins, r.best,
                              UINT64_MAX, output, mem, work, err);
}

int cli(int argc, char** argv, ogi::io::byte_sink out, ogi::io::byte_sink diagnostics) noexcept {
  const auto bad = [&](const char* reason) noexcept {
    if (diagnostics.write("joint --tbr-donor: ") && diagnostics.write(reason) && diagnostics.write("\n"))
      (void)diagnostics.flush();
    return 2;
  };
  uint64_t width{}, units{}, bytes{}, ms{}, deadline{};
  const auto start = clock_ns();
  if (argc != 9 || !*argv[4] || !ogi::parse_decimal_u64(argv[5], width) ||
      !ogi::parse_decimal_u64(argv[6], units) || !ogi::parse_decimal_u64(argv[7], bytes) ||
      !ogi::parse_decimal_u64(argv[8], ms) || !units || !bytes || !ms || units == UINT64_MAX ||
      bytes == UINT64_MAX || !start || ms > UINT64_MAX / 1'000'000 ||
      !checked_add(start, ms * 1'000'000, deadline))
    return bad("expected TREE OUTPUT K WORK BYTES MILLIS");
  topology_bound_meter work{units};
  work.deadline_ns = deadline;
  memory_budget memory{bytes};
  error err{};
  report r{};
  const bool ok = propose(argv[3], argv[4], width, false, r, memory, work, err);
  if (!ok && err.code != errc::resource_limit && work.stop == topology_bound_stop::none)
    return bad(err.message);
  if (ok && !r.available) return bad("expected witness with at least two tips");
  const auto field = [&](const char* key, uint64_t value) noexcept {
    return out.write(key) && ogi::io::decimal_u64(out, value);
  };
  if (!out.write("tbr status=") || !out.write(ok ? "complete" : "limit") || !field(" literal=", r.literal) ||
      !field(" start=", r.start) || !field(" best=", r.best) || !field(" cuts=", r.cuts) ||
      !field(" expanded=", r.expanded) || !field(" pairs=", r.pairs) || !field(" evaluated=", r.evaluated) ||
      !field(" pruned=", r.pruned) || !field(" skipped=", r.skipped) || !field(" sites=", r.sites) ||
      !field(" messages=", r.messages) || !field(" refinements=", r.refinements) ||
      !field(" positions=", r.positions) || !field(" cut=", r.cut) || !field(" first=", r.first) ||
      !field(" second=", r.second) || !field(" both=", r.both) || !field(" work=", work.used) ||
      !field(" peak_bytes=", memory.peak()) || !field(" elapsed_ns=", clock_ns() - start) ||
      !out.write("\n") || !out.flush())
    return 2;
  return ok ? 0 : 2;
}

} // namespace matsen::larch3::tbr
