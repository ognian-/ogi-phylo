#pragma once
// Literal neutral enrichment, independently derived from topology/Sankoff math.
// The old strict K4 happens to have the same N/E but DIFFERENT roles and 25M.
#include "final_context_fixture.hpp"
#include "spr_min_collect_fixture.hpp"
namespace neutral_collect_test {
using namespace ogi_phylo;
namespace ct = collect_test;
namespace ft = feedback_test;
namespace rt = radius_test;
namespace tiny = final_context_test;
constexpr uint64_t mib = ct::mib, none = ct::none;
constexpr ct::witness ties[4]{{2, 2, 4, 1, 1}, {2, 2, 5, 4, 1}, {2, 4, 2, 7, 1}, {2, 5, 2, 13, 1}};
// CURRENT-min2 selected tree, not the raw original minimum5 input. All clades
// are canonical lexical leaf order. In particular BCDE->BDE retains weight6.
inline bool selected_tree(graph &g, const load_options &options, error &err) {
  tiny::model m{};
  m.nodes = 10;
  m.name[2] = 'a';
  m.name[5] = 'c';
  m.name[7] = 'd';
  m.name[8] = 'b';
  m.name[9] = 'e';
  m.state[4][1] = 1;
  m.state[6][0] = m.state[6][1] = 1;
  m.state[7][1] = 1;
  m.state[8][0] = m.state[8][1] = m.state[9][0] = m.state[9][1] = 1;
  constexpr uint64_t parents[9]{0, 1, 1, 3, 3, 4, 4, 6, 6};
  constexpr float weights[9]{-0.0f, 2, 1, 6, 7, 1, 8, 1, 1};
  for (unsigned e = 0; e < 9; ++e) tiny::add(m, parents[e], e + 1, e ? (e - 1) % 2 : 0, weights[e]);
  return tiny::emit(m, g, options, err);
}
// Reuse only the old independent literal current-DAG projection and emitter.
// NO production merger generates the oracle or the incoming CURRENT fixture.
inline tiny::model expected(unsigned k) {
  tiny::model m{};
  const auto old = ct::expected(3, 2);
  m.nodes = k > 1 ? 23 : k ? 21 : 19;
  for (unsigned n = 0; n < 19; ++n)
    for (unsigned p = 0; p < 3; ++p) m.state[n][p] = uint8_t(ct::state(n, p));
  for (unsigned i = 0; i < 5; ++i) m.name[ft::leaves[i]] = uint8_t('a' + i);
  for (uint64_t e = 0; e < old.count; ++e) {
    const auto &a = old.edges[e];
    tiny::add(m, a.parent, a.child, a.clade, a.weight);
  }
  if (k) {
    // c|(a|(d|(b,e))): root19, ABDE20, both AAA. Reverse rank2
    // recreates it with UA -0 and the new root->c weight lowered7->1.
    tiny::add(m, 0, 19, 0, k >= 3 ? -0.0f : 1.0f);
    tiny::add(m, 19, 20, 0, 1);
    tiny::add(m, 19, 7, 1, k >= 3 ? 1.0f : 7.0f);
    tiny::add(m, 20, 2, 0, 1);
    tiny::add(m, 20, 15, 1, 1);
  }
  if (k > 1) {
    // (a,c)|(d|(b,e)): root21, AC22, both AAA. Reverse rank3
    // recreates it with UA -0 and root->BDE weight lowered6->1.
    tiny::add(m, 0, 21, 0, k >= 4 ? -0.0f : 1.0f);
    tiny::add(m, 21, 22, 0, 1);
    tiny::add(m, 21, 15, 1, k >= 4 ? 1.0f : 6.0f);
    tiny::add(m, 22, 2, 0, 1);
    tiny::add(m, 22, 7, 1, 1);
  }
  return m;
}
inline bool emit_current(graph &g, const load_options &options, error &err) {
  return tiny::emit(expected(0), g, options, err);
}
inline bool literal_scan(const rt::model &m) {
  rt::pair pairs[rt::pair_capacity]{};
  size_t count{};
  if (!m.enumerate(3, pairs, count) || count != 28) return false;
  unsigned equal{}, worse{};
  for (unsigned i = 0; i < 28; ++i)
    if (pairs[i].valid) {
      if (pairs[i].score < 2 || pairs[i].ua) return false;
      if (pairs[i].score == 2) {
        if (equal == 4 || i != ties[equal].index || pairs[i].src != ties[equal].src ||
            pairs[i].dst != ties[equal].dst || pairs[i].lca != 1)
          return false;
        ++equal;
      } else
        ++worse;
    }
  return equal == 4 && worse == 16;
}
inline uint64_t mutations(const tiny::model &m) {
  uint64_t result{};
  for (size_t e = 0; e < m.edges; ++e)
    for (unsigned p = 0; p < 3; ++p) result += m.state[m.arcs[e].parent][p] != m.state[m.arcs[e].child][p];
  return result;
}
inline bool science(const graph &g, unsigned k) {
  const auto want = expected(k);
  if (!g.finalized || g.nodes.size() != want.nodes || g.edges.size() != want.edges ||
      g.mutations.size() != mutations(want) || g.alleles.size() != g.mutations.size() ||
      g.samples.size() != 5 || g.topological.size() != want.nodes || g.reference_sequence.size != 3)
    return false;
  for (unsigned p = 0; p < 3; ++p)
    if (g.strings[g.reference_sequence.offset + p] != 'A') return false;
  uint32_t masks[32]{}, parts[32][2]{}, wanted_masks[32]{}, wanted_parts[32][2]{};
  for (size_t n = 0; n < want.nodes; ++n)
    if (want.name[n]) wanted_masks[n] = uint32_t{1} << (want.name[n] - 'a');
  for (size_t pass = 0; pass < want.nodes; ++pass)
    for (size_t e = 0; e < want.edges; ++e)
      wanted_masks[want.arcs[e].parent] |= wanted_masks[want.arcs[e].child];
  for (size_t e = 0; e < want.edges; ++e)
    wanted_parts[want.arcs[e].parent][want.arcs[e].clade] = wanted_masks[want.arcs[e].child];
  uint64_t roles[32]{}, inverse[32]{};
  for (auto &n : roles) n = none;
  for (auto &n : inverse) n = none;
  for (uint64_t at = want.nodes; at-- > 0;) {
    const auto id = g.topological[at];
    if (id >= want.nodes) return false;
    const auto &n = g.nodes[id];
    if (n.kind == node_kind::leaf) {
      const auto name = tiny::name(g, id);
      if (n.sample_count != 1 || name < 'a' || name > 'e') return false;
      masks[id] = uint32_t{1} << (name - 'a');
    } else {
      uint64_t degree{}, prior = none;
      uint32_t current{};
      for (uint64_t e = 0; e < n.outgoing_count; ++e) {
        const auto &a = g.edges[g.outgoing[n.outgoing_begin + e]];
        if (a.child >= want.nodes) return false;
        if (a.clade != prior) {
          if (degree == 2 || (masks[id] & masks[a.child])) return false;
          parts[id][degree++] = current = masks[a.child];
          masks[id] |= current;
          prior = a.clade;
        } else if (current != masks[a.child])
          return false;
      }
      if (degree != (n.kind == node_kind::ua ? 1u : 2u)) return false;
    }
    for (uint64_t role = 0; role < want.nodes; ++role) {
      const bool leaf = want.name[role];
      if ((n.kind == node_kind::ua) != (role == 0) || (n.kind == node_kind::leaf) != leaf ||
          masks[id] != wanted_masks[role])
        continue;
      bool equal = true;
      for (unsigned p = 0; p < 3; ++p)
        equal &= fitch_test::base(g, id, int32_t(p + 1)) == want.state[role][p];
      if (!equal) continue;
      if (!leaf && (parts[id][0] != wanted_parts[role][0] || parts[id][1] != wanted_parts[role][1])) continue;
      if (roles[role] != none) return false;
      roles[role] = id;
      inverse[id] = role;
      break;
    }
    if (inverse[id] == none) return false;
  }
  bool seen[64]{};
  for (uint64_t e = 0; e < g.edges.size(); ++e) {
    const auto &a = g.edges[e];
    if (a.parent >= want.nodes || a.child >= want.nodes) return false;
    const auto p = inverse[a.parent], c = inverse[a.child];
    uint64_t match = none;
    for (uint64_t j = 0; j < want.edges; ++j)
      if (want.arcs[j].parent == p && want.arcs[j].child == c) match = j;
    if (match == none || seen[match] || a.clade != want.arcs[match].clade ||
        tiny::bits(a.weight) != tiny::bits(want.arcs[match].weight))
      return false;
    seen[match] = true;
    uint64_t cursor{};
    for (unsigned site = 0; site < 3; ++site)
      if (want.state[p][site] != want.state[c][site]) {
        if (cursor >= a.mutation_count) return false;
        const auto &m = g.mutations[a.mutation_begin + cursor++];
        if (m.position != int32_t(site + 1) || m.parent != want.state[p][site] || m.has_reference ||
            m.reference || m.allele_count != 1 || m.chromosome.size ||
            g.alleles[m.alleles_begin] != want.state[c][site])
          return false;
      }
    if (cursor != a.mutation_count) return false;
  }
  for (uint64_t j = 0; j < want.edges; ++j)
    if (!seen[j]) return false;
  return true;
}
} // namespace neutral_collect_test
