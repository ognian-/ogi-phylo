#include "topology_certify_block_witness.hpp"

#include "topology_certify_attainment.hpp"
#include <larch3/graph.hpp>

namespace matsen {
namespace {

bool count_edge_differences(const graph& tree, const edge& branch, topology_bound_meter& work,
                            buffer<uint64_t>& columns, uint64_t& total, error& err) noexcept {
  if (!work.take()) return false;
  if (branch.parent >= tree.nodes.size() || branch.child >= tree.nodes.size() || branch.child == tree.root)
    return fail(err, errc::invalid_graph, branch.child, "invalid literal witness edge in block scoring");
  const auto parent = tree.nodes[branch.parent].genome;
  const auto child = tree.nodes[branch.child].genome;
  genome_difference_cursor cursor{};
  if (!tree.genome_storage.begin_difference(parent, child, cursor, err)) return false;
  if (parent.id == child.id && parent.count == child.count) return true;

  // The iterator can cross reference-identical subtrees before returning a
  // difference. Admit its worst traversal cost, then charge actual visits.
  uint64_t positions{}, admitted{};
  if (!checked_add(parent.count, child.count, positions) || !checked_mul(positions, 4, admitted) ||
      !checked_add(admitted, 2, admitted))
    return fail(err, errc::overflow, branch.child, "literal witness comparison work overflows");
  if (!work.take(0)) return false;
  if (admitted > work.limit - work.used) return work.take(admitted);

  for (;;) {
    if (!work.take()) return false;
    genome_work visits{};
    genome_difference difference{};
    const bool found = tree.genome_storage.next_difference(cursor, difference, &visits);
    uint64_t paid{};
    if (!checked_add(visits.branch_visits, visits.leaf_visits, paid) ||
        !checked_add(paid, visits.shared_subtrees_skipped, paid))
      return fail(err, errc::overflow, branch.child, "literal witness comparison visits overflow");
    if (!work.take(paid)) return false;
    if (!found) return true;
    if (difference.position <= 0 || uint64_t(difference.position) > columns.size())
      return fail(err, errc::invalid_graph, branch.child, "literal witness difference outside original columns");
    auto& column = columns[size_t(difference.position - 1)];
    if (!checked_add(column, 1, column) || !checked_add(total, 1, total))
      return fail(err, errc::overflow, uint64_t(difference.position), "literal witness column score overflows");
  }
}

} // namespace

bool score_topology_block_literal(const graph& tree, uint64_t expected_total, memory_budget& memory,
                                  topology_bound_meter& work, buffer<uint64_t>& scores, error& err) noexcept {
  if (!tree.finalized || !tree.memory || tree.nodes.size() < 2 || tree.root >= tree.nodes.size() ||
      tree.nodes[tree.root].kind != node_kind::ua || tree.nodes[tree.root].outgoing_count != 1 ||
      tree.edges.size() != tree.nodes.size() - 1 || !tree.reference_sequence.size ||
      tree.reference_sequence.size > __SIZE_MAX__)
    return fail(err, errc::invalid_graph, 0, "block scoring requires a checked whole literal witness");
  buffer<uint64_t> checked{memory};
  const auto sites = size_t(tree.reference_sequence.size);
  if (!work.take(sites) || !checked.resize(sites, err)) return false;
  uint64_t total{};
  for (const auto& branch : tree.edges)
    if (!count_edge_differences(tree, branch, work, checked, total, err)) return false;
  if (total != expected_total)
    return fail(err, errc::invalid_graph, total, "literal witness column scores differ from certified TOTAL");
  if (!work.take(0)) return false;
  scores = static_cast<buffer<uint64_t>&&>(checked);
  return true;
}

bool score_topology_block_selection(const graph& source, topology_bound_input input, const uint64_t* named_ids,
                                    const topology_attainment_choice* choices, size_t count,
                                    const topology_attainment& attainment, memory_budget& memory,
                                    topology_bound_meter& work, buffer<uint64_t>& scores, error& err) noexcept {
  if (!attainment.available || !attainment.source_pin_available)
    return fail(err, errc::invalid_graph, 0, "block scoring requires a checked Source derivation");
  buffer<uint64_t> checked{memory};
  uint64_t total{}, ua{};
  if (!work.take(input.sites) || !checked.resize(input.sites, err) ||
      !replay_topology_attainment(source, input, named_ids, choices, count, attainment.source_sha256,
                                  memory, work, total, ua, err, checked.data())) return false;
  if (total != attainment.total || (attainment.ua_available && ua != attainment.actual_ua))
    return fail(err, errc::invalid_graph, total, "Source column scores differ from certified TOTAL or UA");
  scores = static_cast<buffer<uint64_t>&&>(checked);
  return true;
}

} // namespace matsen
