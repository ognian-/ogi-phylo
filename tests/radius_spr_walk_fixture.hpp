#pragma once
// Independent test-only ordered-parent/Sankoff model. The existing small
// radius oracle is extended locally, not by enlarging any production/old cap.
// Three rich CURRENT scans really consume77 stable slots;160N/640E bound
// this fixture's history, with16 children and128 lateral pairs.
#include "spr_min_collect_neutral_fixture.hpp"
namespace radius_walk_test {
using namespace ogi_phylo;
namespace rt = radius_test;
namespace ct = collect_test;
namespace nt = neutral_collect_test;
namespace tiny = final_context_test;
constexpr uint64_t none = __UINT64_MAX__, mib = uint64_t{1} << 20,
                   capacity = 160, pair_capacity = 128;
struct node {
  uint64_t parent{none}, incoming{none}, children[16]{}, degree{};
  int32_t bases[3]{};
  node_kind kind{};
  bool active{};
};
struct edge {
  uint64_t parent{}, child{};
  float weight{};
  bool active{};
};
struct pair {
  uint64_t src{}, dst{}, lca{}, score{}, ua{};
  bool valid{};
};
struct model {
  node nodes[capacity]{};
  edge edges[4 * capacity]{};
  uint64_t active[capacity]{}, count{}, slots{}, edge_slots{}, root{},
      source_nodes{};
  bool initialize(const graph &source) {
    if (source.nodes.size() > 24 ||
        source.edges.size() + 1 != source.nodes.size() ||
        source.reference_sequence.size != 3)
      return false;
    root = source.root;
    slots = count = source_nodes = source.nodes.size();
    edge_slots = source.edges.size();
    for (uint64_t n = 0; n < slots; ++n) {
      auto &out = nodes[n];
      out.active = true;
      out.kind = source.nodes[n].kind;
      active[n] = n;
      for (unsigned p = 0; p < 3; ++p)
        out.bases[p] = fitch_test::base(source, n, int32_t(p + 1));
      if (n != root) {
        if (source.nodes[n].incoming_count != 1)
          return false;
        out.incoming = source.incoming[source.nodes[n].incoming_begin];
        out.parent = source.edges[out.incoming].parent;
      }
      for (uint64_t c = 0; c < source.nodes[n].outgoing_count; ++c)
        out.children[out.degree++] =
            source.edges[source.outgoing[source.nodes[n].outgoing_begin + c]]
                .child;
    }
    for (uint64_t e = 0; e < edge_slots; ++e)
      edges[e] = {source.edges[e].parent, source.edges[e].child,
                  source.edges[e].weight, true};
    return true;
  }
  bool valid(uint64_t src, uint64_t dst) const {
    if (src >= slots || dst >= slots || !nodes[src].active ||
        !nodes[dst].active || src == root || dst == root || src == dst ||
        src == nodes[root].children[0])
      return false;
    const auto p = nodes[src].parent;
    if (nodes[p].degree == 2 && (dst == p || nodes[dst].parent == p))
      return false;
    for (auto n = dst; n != root; n = nodes[n].parent)
      if (n == src)
        return false;
    return true;
  }
  void remove(uint64_t p, uint64_t child) {
    auto &n = nodes[p];
    uint64_t at{};
    while (at < n.degree && n.children[at] != child)
      ++at;
    for (uint64_t k = at + 1; k < n.degree; ++k)
      n.children[k - 1] = n.children[k];
    --n.degree;
  }
  uint64_t add(uint64_t p, uint64_t child) {
    const auto e = edge_slots++;
    edges[e] = {p, child, 1.0f, true};
    nodes[p].children[nodes[p].degree++] = child;
    nodes[child].parent = p;
    nodes[child].incoming = e;
    return e;
  }
  spr_result apply(uint64_t src, uint64_t dst) {
    const auto p = nodes[src].parent, dp = nodes[dst].parent, graft = slots++;
    const bool suppress = nodes[p].degree == 2;
    spr_result move{.src = src,
                    .dst = dst,
                    .old_parent = p,
                    .old_destination_parent = dp,
                    .new_parent = graft,
                    .suppressed = suppress};
    move.removed_edges[move.removed_count++] = nodes[src].incoming;
    uint64_t grand = none;
    if (suppress) {
      grand = nodes[p].parent;
      move.bridge_child =
          nodes[p].children[nodes[p].children[0] == src ? 1 : 0];
      move.removed_edges[move.removed_count++] = nodes[p].incoming;
      move.removed_edges[move.removed_count++] =
          nodes[move.bridge_child].incoming;
    }
    move.removed_edges[move.removed_count++] = nodes[dst].incoming;
    nodes[graft] = {};
    nodes[graft].active = true;
    nodes[graft].kind = node_kind::inner;
    for (unsigned site = 0; site < 3; ++site)
      nodes[graft].bases[site] = nodes[dp].bases[site];
    remove(p, src);
    remove(dp, dst);
    for (unsigned k = 0; k < move.removed_count; ++k)
      edges[move.removed_edges[k]].active = false;
    if (suppress) {
      remove(grand, p);
      nodes[p].active = false;
      uint64_t at{};
      while (active[at] != p)
        ++at;
      active[at] = active[--count];
      move.new_edges[move.new_count++] = add(grand, move.bridge_child);
    }
    active[count++] = graft;
    move.new_edges[move.new_count++] = add(dp, graft);
    move.new_edges[move.new_count++] = add(graft, dst);
    move.new_edges[move.new_count++] = add(graft, src);
    return move;
  }
  bool score(uint64_t &score, uint64_t &ua,
             int32_t (&assigned)[capacity][3]) const {
    uint64_t order[capacity]{root}, n = 1;
    for (uint64_t at = 0; at < n; ++at)
      for (uint64_t c = 0; c < nodes[order[at]].degree; ++c) {
        if (n == capacity)
          return false;
        order[n++] = nodes[order[at]].children[c];
      }
    if (n != count)
      return false;
    score = ua = 0;
    uint64_t costs[capacity][4]{};
    uint8_t masks[capacity]{};
    for (unsigned site = 0; site < 3; ++site) {
      for (uint64_t at = n; at-- > 0;) {
        const auto id = order[at];
        uint64_t best = none;
        uint8_t mask{};
        for (int32_t b = 0; b < 4; ++b) {
          uint64_t cost{};
          if (nodes[id].kind == node_kind::leaf)
            cost = nodes[id].bases[site] == b ? 0 : 1000000;
          else
            for (uint64_t c = 0; c < nodes[id].degree; ++c) {
              const auto child = nodes[id].children[c];
              uint64_t low = none;
              for (int32_t d = 0; d < 4; ++d) {
                const auto value = costs[child][d] + uint64_t(b != d);
                if (value < low)
                  low = value;
              }
              cost += low;
            }
          costs[id][b] = cost;
          if (cost < best) {
            best = cost;
            mask = uint8_t(1u << b);
          } else if (cost == best)
            mask |= uint8_t(1u << b);
        }
        masks[id] = mask;
      }
      const auto fixed = nodes[root].bases[site];
      score += costs[root][fixed];
      for (uint64_t at = 0; at < n; ++at) {
        const auto id = order[at];
        int32_t chosen = fixed;
        if (id != root) {
          chosen = assigned[nodes[id].parent][site];
          if (!(masks[id] & (1u << chosen))) {
            chosen = 0;
            while (!(masks[id] & (1u << chosen)))
              ++chosen;
          }
        }
        assigned[id][site] = chosen;
      }
      for (uint64_t c = 0; c < nodes[root].degree; ++c)
        ua += assigned[root][site] != assigned[nodes[root].children[c]][site];
    }
    return true;
  }
  uint64_t endpoint() const {
    uint64_t out{};
    for (uint64_t e = 0; e < edge_slots; ++e)
      if (edges[e].active)
        for (unsigned p = 0; p < 3; ++p)
          out +=
              nodes[edges[e].parent].bases[p] != nodes[edges[e].child].bases[p];
    return out;
  }
  bool descend(uint64_t src, uint64_t dst, uint64_t lca, uint64_t remaining,
               pair *output, size_t &size) const {
    if (size == pair_capacity)
      return false;
    auto &value = output[size++];
    value = {.src = src, .dst = dst, .lca = lca, .valid = valid(src, dst)};
    if (value.valid) {
      auto candidate = *this;
      candidate.apply(src, dst);
      int32_t assigned[capacity][3]{};
      if (!candidate.score(value.score, value.ua, assigned))
        return false;
    }
    if (remaining)
      for (uint64_t c = 0; c < nodes[dst].degree; ++c)
        if (!descend(src, nodes[dst].children[c], lca, remaining - 1, output,
                     size))
          return false;
    return true;
  }
  bool enumerate(uint64_t radius, pair *output, size_t &size) const {
    size = 0;
    for (uint64_t src = 0; src < slots; ++src)
      if (nodes[src].active && src != root && src != nodes[root].children[0]) {
        auto current = nodes[src].parent, prev = src;
        for (uint64_t up = 1; up <= radius; ++up) {
          for (uint64_t c = 0; c < nodes[current].degree; ++c) {
            const auto sibling = nodes[current].children[c];
            if (sibling != prev &&
                !descend(src, sibling, current, radius - up, output, size))
              return false;
          }
          if (current == nodes[root].children[0])
            break;
          prev = current;
          current = nodes[current].parent;
        }
      }
    return true;
  }
};
inline bool exact_output(const graph &source, const model &m,
                         const graph &output) {
  uint64_t score{}, ua{};
  int32_t assigned[capacity][3]{};
  if (!m.score(score, ua, assigned) || output.nodes.size() != m.count ||
      output.edges.size() + 1 != m.count || output.mutations.size() != score ||
      output.alleles.size() != score || output.newick.size)
    return false;
  if (!fitch_test::same_text(source, source.reference_sequence, output,
                             output.reference_sequence) ||
      !fitch_test::same_text(source, source.reference_id, output,
                             output.reference_id))
    return false;
  uint64_t remap[capacity]{}, at{};
  for (uint64_t n = 0; n < m.slots; ++n)
    if (m.nodes[n].active) {
      remap[n] = at;
      const auto &out = output.nodes[at++];
      if (out.source_id != int64_t(n) || out.kind != m.nodes[n].kind)
        return false;
      if (n < m.source_nodes) {
        const auto &old = source.nodes[n];
        if (out.sample_count != old.sample_count ||
            out.annotation_count != old.annotation_count ||
            out.compat_sample_present != old.compat_sample_present ||
            !fitch_test::same_text(source, old.label, output, out.label) ||
            !fitch_test::same_text(source, old.compat_sample, output,
                                   out.compat_sample))
          return false;
        for (uint64_t k = 0; k < old.sample_count; ++k)
          if (!fitch_test::same_text(
                  source, source.samples[old.samples_begin + k], output,
                  output.samples[out.samples_begin + k]))
            return false;
        for (uint64_t k = 0; k < old.annotation_count; ++k)
          if (!fitch_test::same_text(
                  source, source.annotations[old.annotations_begin + k], output,
                  output.annotations[out.annotations_begin + k]))
            return false;
      } else if (out.label.size || out.compat_sample_present ||
                 out.sample_count || out.annotation_count)
        return false;
      for (unsigned p = 0; p < 3; ++p)
        if (fitch_test::base(output, at - 1, int32_t(p + 1)) != assigned[n][p])
          return false;
    }
  if (output.root != remap[m.root])
    return false;
  uint64_t ecount{};
  for (uint64_t n = 0; n < m.slots; ++n)
    if (m.nodes[n].active)
      for (uint64_t c = 0; c < m.nodes[n].degree; ++c) {
        const auto child = m.nodes[n].children[c], id = m.nodes[child].incoming;
        const auto &edge = output.edges[ecount++];
        uint32_t actual{}, wanted{};
        memcpy(&actual, &edge.weight, 4);
        memcpy(&wanted, &m.edges[id].weight, 4);
        if (edge.parent != remap[n] || edge.child != remap[child] ||
            edge.source_id != int64_t(id) || edge.clade != c ||
            actual != wanted)
          return false;
        uint64_t cursor{};
        for (unsigned p = 0; p < 3; ++p)
          if (assigned[n][p] != assigned[child][p]) {
            if (cursor >= edge.mutation_count)
              return false;
            const auto &mutation =
                output.mutations[edge.mutation_begin + cursor++];
            if (mutation.position != int32_t(p + 1) ||
                mutation.parent != assigned[n][p] || !mutation.has_reference ||
                mutation.reference || mutation.allele_count != 1 ||
                mutation.chromosome.size ||
                output.alleles[mutation.alleles_begin] != assigned[child][p])
              return false;
          }
        if (cursor != edge.mutation_count)
          return false;
      }
  return ecount == output.edges.size();
}

inline uint64_t mix(uint64_t x) {
  x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
  x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
  return x ^ (x >> 31);
}
inline uint64_t keyed(uint64_t seed, uint64_t id) {
  return mix(seed + 0x9e3779b97f4a7c15ULL * (id + 1));
}
inline uint64_t choose(uint64_t &state, uint64_t bound, uint64_t &draws) {
  if (bound == 1)
    return 0;
  const uint64_t threshold = (uint64_t{0} - bound) % bound;
  for (;;) {
    state += 0x9e3779b97f4a7c15ULL;
    ++draws;
    const auto raw = mix(state);
    if (raw >= threshold)
      return raw % bound;
  }
}
struct step {
  pair pairs[pair_capacity]{};
  uint64_t baseline{}, ua{}, count{}, invalid{}, scored{}, improving{}, ties{},
      worse{}, eligible{};
  uint64_t chosen{none}, ordinal{none}, best{none}, best_score{}, best_ua{};
  uint64_t initial_rng{}, final_rng{}, draws{}, initial_nodes{},
      initial_edges{}, scan_nodes{}, scan_edges{};
  uint64_t final_nodes{}, final_edges{};
  bool complete{}, committed{};
  spr_result move{};
};
struct transcript {
  step steps[4]{};
  uint64_t attempted{}, completed{}, accepted{}, profitable{}, neutral{},
      pairs{}, invalid{}, scored{}, queries{};
  uint64_t improving{}, ties{}, worse{}, initial_rng{}, final_rng{}, draws{},
      initial_score{}, initial_ua{}, score{}, ua{};
  bool complete{}, no_eligible{};
};
// False models only committed MAIN edits; enumeration and independent scores
// still cover every candidate in the unchanged current topology.
inline bool scan(model &m, uint64_t radius, uint64_t cap, uint64_t &state,
                 step &s, bool keep_history = true) {
  s = {};
  int32_t assigned[capacity][3]{};
  if (!m.score(s.baseline, s.ua, assigned))
    return false;
  s.initial_rng = state;
  s.initial_nodes = m.slots;
  s.initial_edges = m.edge_slots;
  s.best_score = s.baseline;
  s.best_ua = s.ua;
  size_t count{};
  if (!m.enumerate(radius, s.pairs, count))
    return false;
  s.complete = count <= cap;
  s.count = count < cap ? count : cap;
  uint64_t eligible[pair_capacity]{};
  for (uint64_t i = 0; i < s.count; ++i) {
    const auto &p = s.pairs[i];
    if (!p.valid) {
      ++s.invalid;
      continue;
    }
    auto before = m;
    if (keep_history) m.apply(p.src, p.dst);
    ++s.scored;
    if (p.score < s.baseline)
      ++s.improving;
    else if (p.score == s.baseline)
      ++s.ties;
    else
      ++s.worse;
    if (p.score <= s.baseline)
      eligible[s.eligible++] = i;
    if (p.score < s.best_score ||
        (s.best != none && p.score == s.best_score &&
         (p.src < s.pairs[s.best].src ||
          (p.src == s.pairs[s.best].src && p.dst < s.pairs[s.best].dst)))) {
      s.best = i;
      s.best_score = p.score;
      s.best_ua = p.ua;
    }
    const auto n = m.slots, e = m.edge_slots;
    m = before;
    m.slots = n;
    m.edge_slots = e;
  }
  s.scan_nodes = m.slots;
  s.scan_edges = m.edge_slots;
  if (s.complete && s.eligible) {
    s.ordinal = choose(state, s.eligible, s.draws);
    s.chosen = eligible[s.ordinal];
    const auto &p = s.pairs[s.chosen];
    s.move = m.apply(p.src, p.dst);
    s.committed = true;
  }
  s.final_rng = state;
  s.final_nodes = m.slots;
  s.final_edges = m.edge_slots;
  return true;
}
inline bool predict(model &m, uint64_t seed, uint64_t id, uint64_t radius,
                    uint64_t cap, uint64_t steps, transcript &t, bool keep_history = true) {
  if (!steps || steps > 4)
    return false;
  t = {};
  uint64_t state = keyed(seed, id);
  t.initial_rng = state;
  for (uint64_t i = 0; i < steps; ++i) {
    auto &s = t.steps[i];
    if (!scan(m, radius, cap, state, s, keep_history))
      return false;
    ++t.attempted;
    if (!i) {
      t.initial_score = s.baseline;
      t.initial_ua = s.ua;
    }
    t.pairs += s.count;
    t.invalid += s.invalid;
    t.scored += s.scored;
    t.queries += 1 + s.scored;
    t.improving += s.improving;
    t.ties += s.ties;
    t.worse += s.worse;
    t.draws += s.draws;
    t.score = s.committed ? s.pairs[s.chosen].score : s.baseline;
    t.ua = s.committed ? s.pairs[s.chosen].ua : s.ua;
    if (!s.complete) {
      t.final_rng = state;
      return true;
    }
    ++t.completed;
    if (s.committed) {
      ++t.accepted;
      if (s.pairs[s.chosen].score < s.baseline)
        ++t.profitable;
      else
        ++t.neutral;
    } else {
      t.no_eligible = true;
      break;
    }
  }
  t.complete = true;
  t.final_rng = state;
  return true;
}
// Literal transcripts precomputed by standalone topology/fourstate math,
// not by the selector, its RNG or its scoring kernel.
inline bool tiny_literal(const transcript &t, bool positive = false) {
  constexpr uint64_t indexes[3]{3, 1, 5}, src[3]{3, 3, 5}, dst[3]{5, 4, 4},
      lca[3]{1, 2, 2};
  constexpr uint64_t states[3]{5102300842184318010ULL, 16503015661507516495ULL,
                               9456986407121163364ULL};
  if (!t.complete || t.attempted != 3 || t.accepted != 3 || t.pairs != 24 ||
      t.invalid != 12 || t.scored != 12 || t.queries != 15 ||
      t.initial_rng != 12148330096570671141ULL || t.final_rng != states[2] ||
      t.draws != 3 || t.profitable || t.neutral != 3)
    return false;
  for (unsigned i = 0; i < 3; ++i) {
    const auto &s = t.steps[i];
    const auto &p = s.pairs[s.chosen];
    if (s.count != 8 || s.invalid != 4 || s.scored != 4 || s.eligible != 4 ||
        s.chosen != indexes[i] || p.src != src[i] || p.dst != dst[i] ||
        p.lca != lca[i] || p.score != uint64_t(positive) ||
        p.ua != uint64_t(positive) || s.final_nodes != 11 + 5 * i ||
        s.final_edges != 25 + 20 * i || s.move.new_parent != 10 + 5 * i ||
        s.final_rng != states[i])
      return false;
  }
  return true;
}
inline bool rich_literal(const transcript &t, uint64_t id, uint64_t count,
                         uint64_t cap) {
  if (id < 3 || id > 5 || !count || count > 3)
    return false;
  if (t.steps[0].count != 28 || t.steps[0].scored != 20 ||
      t.steps[0].invalid != 8 || t.steps[0].eligible != 4 ||
      t.steps[0].chosen != 1 || t.steps[0].pairs[1].src != 2 ||
      t.steps[0].pairs[1].dst != 4 || t.steps[0].move.new_parent != 30 ||
      t.steps[0].final_nodes != 31 || t.steps[0].final_edges != 93)
    return false;
  if (count >= 2) {
    constexpr uint64_t indexes[]{7, 5, 9}, src[]{4, 2, 5}, dst[]{5, 5, 4};
    const auto &s = t.steps[1];
    const auto at = id - 3;
    if (s.count != 28 || s.scored != 20 || s.eligible != 4 ||
        s.chosen != indexes[at] || s.pairs[s.chosen].src != src[at] ||
        s.pairs[s.chosen].dst != dst[at] || s.pairs[s.chosen].lca != 3 ||
        s.move.new_parent != 51 || s.final_nodes != 52 || s.final_edges != 177)
      return false;
  }
  if (count == 3) {
    if (id != 4)
      return false;
    const auto &s = t.steps[2];
    if (s.complete != (cap >= 32) || s.count != (cap >= 32 ? 32u : 28u) ||
        s.scored != (cap >= 32 ? 24u : 20u) || s.invalid != 8 ||
        s.eligible != 4)
      return false;
    if (cap >= 32) {
      if (s.chosen != 1 || s.pairs[1].src != 2 || s.pairs[1].dst != 4 ||
          s.move.new_parent != 76 || s.final_nodes != 77 ||
          s.final_edges != 277)
        return false;
    } else if (s.chosen != none || s.draws || s.final_nodes != 72 ||
               s.final_edges != 257)
      return false;
  }
  return t.initial_score == 2 && !t.initial_ua && t.score == 2 && !t.ua;
}
// Final-only sink: intermediate c|abde is deliberately NOT ingested. Compared
// with the old CURRENT19-role DAG, only new AC root19/AC20 are introduced.
inline final_context_test::model final_union() {
  auto m = nt::expected(0);
  m.nodes = 21;
  for (size_t e = 0; e < m.edges; ++e) {
    auto &a = m.arcs[e];
    if ((a.parent == 1 && a.child == 2) ||
        (a.parent == 14 && (a.child == 7 || a.child == 15)))
      a.weight = 1;
  }
  final_context_test::add(m, 0, 19, 0, 1);
  final_context_test::add(m, 19, 20, 0, 1);
  final_context_test::add(m, 19, 15, 1, 1);
  final_context_test::add(m, 20, 2, 0, 1);
  final_context_test::add(m, 20, 7, 1, 1);
  return m;
}
inline bool science(const graph &g) {
  const auto want = final_union();
  if (!g.finalized || g.nodes.size() != want.nodes ||
      g.edges.size() != want.edges || g.mutations.size() != nt::mutations(want) ||
      g.alleles.size() != g.mutations.size() || g.samples.size() != 5 ||
      g.topological.size() != want.nodes || g.reference_sequence.size != 3)
    return false;
  for (unsigned p = 0; p < 3; ++p)
    if (g.strings[g.reference_sequence.offset + p] != 'A')
      return false;
  uint32_t masks[32]{}, parts[32][2]{}, wanted_masks[32]{},
      wanted_parts[32][2]{};
  for (size_t n = 0; n < want.nodes; ++n)
    if (want.name[n])
      wanted_masks[n] = uint32_t{1} << (want.name[n] - 'a');
  for (size_t pass = 0; pass < want.nodes; ++pass)
    for (size_t e = 0; e < want.edges; ++e)
      wanted_masks[want.arcs[e].parent] |= wanted_masks[want.arcs[e].child];
  for (size_t e = 0; e < want.edges; ++e)
    wanted_parts[want.arcs[e].parent][want.arcs[e].clade] =
        wanted_masks[want.arcs[e].child];
  uint64_t roles[32]{}, inverse[32]{};
  for (auto &n : roles)
    n = none;
  for (auto &n : inverse)
    n = none;
  for (uint64_t at = want.nodes; at-- > 0;) {
    const auto id = g.topological[at];
    if (id >= want.nodes)
      return false;
    const auto &n = g.nodes[id];
    if (n.kind == node_kind::leaf) {
      const auto name = tiny::name(g, id);
      if (n.sample_count != 1 || name < 'a' || name > 'e')
        return false;
      masks[id] = uint32_t{1} << (name - 'a');
    } else {
      uint64_t degree{}, prior = none;
      uint32_t current{};
      for (uint64_t e = 0; e < n.outgoing_count; ++e) {
        const auto &a = g.edges[g.outgoing[n.outgoing_begin + e]];
        if (a.child >= want.nodes)
          return false;
        if (a.clade != prior) {
          if (degree == 2 || (masks[id] & masks[a.child]))
            return false;
          parts[id][degree++] = current = masks[a.child];
          masks[id] |= current;
          prior = a.clade;
        } else if (current != masks[a.child])
          return false;
      }
      if (degree != (n.kind == node_kind::ua ? 1u : 2u))
        return false;
    }
    for (uint64_t role = 0; role < want.nodes; ++role) {
      const bool leaf = want.name[role];
      if ((n.kind == node_kind::ua) != (role == 0) ||
          (n.kind == node_kind::leaf) != leaf ||
          masks[id] != wanted_masks[role])
        continue;
      bool equal = true;
      for (unsigned p = 0; p < 3; ++p)
        equal &= fitch_test::base(g, id, int32_t(p + 1)) == want.state[role][p];
      if (!equal)
        continue;
      if (!leaf && (parts[id][0] != wanted_parts[role][0] ||
                    parts[id][1] != wanted_parts[role][1]))
        continue;
      if (roles[role] != none)
        return false;
      roles[role] = id;
      inverse[id] = role;
      break;
    }
    if (inverse[id] == none)
      return false;
  }
  bool seen[64]{};
  for (uint64_t e = 0; e < g.edges.size(); ++e) {
    const auto &a = g.edges[e];
    if (a.parent >= want.nodes || a.child >= want.nodes)
      return false;
    const auto p = inverse[a.parent], c = inverse[a.child];
    uint64_t match = none;
    for (uint64_t j = 0; j < want.edges; ++j)
      if (want.arcs[j].parent == p && want.arcs[j].child == c)
        match = j;
    if (match == none || seen[match] || a.clade != want.arcs[match].clade ||
        tiny::bits(a.weight) != tiny::bits(want.arcs[match].weight))
      return false;
    seen[match] = true;
    uint64_t cursor{};
    for (unsigned site = 0; site < 3; ++site)
      if (want.state[p][site] != want.state[c][site]) {
        if (cursor >= a.mutation_count)
          return false;
        const auto &m = g.mutations[a.mutation_begin + cursor++];
        if (m.position != int32_t(site + 1) ||
            m.parent != want.state[p][site] || m.has_reference || m.reference ||
            m.allele_count != 1 || m.chromosome.size ||
            g.alleles[m.alleles_begin] != want.state[c][site])
          return false;
      }
    if (cursor != a.mutation_count)
      return false;
  }
  for (uint64_t j = 0; j < want.edges; ++j)
    if (!seen[j])
      return false;
  return true;
}

} // namespace radius_walk_test
