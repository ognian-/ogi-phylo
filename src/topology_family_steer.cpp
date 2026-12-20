#include "topology_family_steer.hpp"

#include "topology_certify_intake.hpp"
#include "topology_family_priority.hpp"

#include <ogi/fnv1a.hpp>

namespace matsen::family {

// Keep the descendant set on each internal edge carrying a change. Every
// remaining binary refinement can copy the common state within each region.
// Retaining an edge with a redundant mutation is conservative.
bool contract(const graph& g, const buffer<uint64_t>& tips, size_t words, buffer<uint64_t>& masks,
              memory_budget& memory, topology_bound_meter& work, error& err, buffer<uint64_t>* nodes) noexcept {
  buffer<uint64_t> rows{memory, true};
  uint64_t extent{};
  if (!g.finalized || !words || tips.size() < 2 || words != (tips.size() - 1) / 64 + 1)
    return fail(err, errc::invalid_graph, 0, "expected a checked tree with at least two tips");
  if (!checked_mul(g.nodes.size(), words, extent) || extent > SIZE_MAX)
    return fail(err, errc::overflow, 0, "contracted masks overflow");
  if (!work.take(extent) || !rows.resize(extent, err)) return false;
  for (size_t i = 0; i < tips.size(); ++i) rows[tips[i] * words + i / 64] = uint64_t{1} << (i % 64);
  for (size_t i = g.topological.size(); i > 1; --i) {
    const auto v = g.topological[i - 1];
    const auto& node = g.nodes[v];
    if (node.incoming_count != 1 || node.outgoing_count == 1)
      return fail(err, errc::invalid_graph, v,
                  "symbolic input needs a rooted tree without internal unary nodes");
    const auto& edge = g.edges[g.incoming[node.incoming_begin]];
    if (!work.take(words)) return false;
    const bool retain = node.outgoing_count && edge.parent != g.root && edge.mutation_count;
    if (retain && nodes && !nodes->push(v, err)) return false;
    for (size_t w = 0; w < words; ++w) {
      auto part = rows[v * words + w];
      rows[edge.parent * words + w] |= part;
      if (retain && !masks.push(part, err)) return false;
    }
  }
  return true;
}

bool steer(const graph& g, probe_policy policy, buffer<uint32_t>& ranks, probe_report& report,
           memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  buffer<uint64_t> tips{memory, true}, masks{memory, true}, nodes{memory, true};
  if (!larch3::topology_intake::collect_leaves(g, true, tips, work, err)) return false;
  const size_t words = (tips.size() + 63) / 64;
  if (!contract(g, tips, words, masks, memory, work, err, &nodes)) return false;
  const symbolic_masks required{masks.data(), nodes.size()};
  family_math math{memory, work, 65536, 0, err};
  symbolic_result hierarchy{memory};
  priority_result priority{};
  if (!symbolic(tips.size(), &required, 1, {}, math, memory, work, hierarchy, err) ||
      !prioritize(hierarchy, 8, math, memory, work, priority, err)) return false;
  report = {priority.candidates, priority.probes};

  // Only sites with at least two mutation events can pay for a repair by
  // eliminating a recurrence. Include the UA edge in this original ledger.
  const auto sites = g.reference_sequence.size;
  buffer<uint8_t> changes{memory, true};
  if (!work.take(sites) || !changes.resize(sites, err) || !work.take(sites) || !ranks.resize(sites, err))
    return false;
  for (uint64_t i = 0; i < g.mutations.size(); ++i) {
    if (!work.take()) return false;
    const auto site = g.mutations[i].position;
    if (site <= 0 || uint64_t(site) > sites)
      return fail(err, errc::invalid_graph, i, "probe mutation outside reference");
    if (changes[site - 1] < 2) ++changes[site - 1];
  }

  // A probe concerns two blocks attached to the same contracted region.
  // Nominate sites on their incoming edges. Probe order is lexicographic
  // in the priority bits, so a later repeat breaks a tie in earlier votes.
  const auto nominate = [&](size_t block, uint32_t vote) noexcept {
    uint64_t node{};
    if (block < tips.size()) {
      node = tips[block];
    } else {
      const auto* key = hierarchy.masks.data() + (block - tips.size()) * words;
      size_t row{};
      for (; row < nodes.size(); ++row) {
        if (!work.take(words)) return false;
        size_t w{};
        while (w < words && masks[row * words + w] == key[w]) ++w;
        if (w == words) break;
      }
      if (row == nodes.size())
        return fail(err, errc::invalid_graph, block, "missing probe block in source tree");
      node = nodes[row];
    }
    const auto& edge = g.edges[g.incoming[g.nodes[node].incoming_begin]];
    for (uint64_t i = 0; i < edge.mutation_count; ++i) {
      if (!work.take()) return false;
      const auto site = g.mutations[edge.mutation_begin + i].position;
      if (changes[site - 1] >= 2) ranks[site - 1] |= vote;
    }
    return true;
  };
  const size_t mode = policy == probe_policy::lexical ? 0 : policy == probe_policy::marginal ? 1 : 2;
  for (size_t i = 0; i < priority.probes; ++i) {
    const auto& probe = priority.runs[mode][i];
    const uint32_t vote = 1u << (7 - i);
    if (!nominate(probe.left, vote) || !nominate(probe.right, vote)) return false;
  }
  report.fingerprint = ogi::fnv1a_init();
  for (auto& rank : ranks) {
    if (!work.take()) return false;
    report.sites += rank != 0;
    report.fingerprint = ogi::fnv1a_fold(report.fingerprint, uint8_t(rank));
    if (policy == probe_policy::shadow) rank = 0;
  }
  return true;
}

}  // namespace matsen::family
