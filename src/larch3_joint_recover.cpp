#include "larch3_joint_recover.hpp"

#include "larch3_joint_profile.hpp"
#include "topology_certify_connector.hpp"
#include "topology_certify_intake.hpp"

#include <larch3/graph.hpp>
#include <larch3/save_native.hpp>

namespace matsen::larch3 {
namespace {

// Edge i enters postorder vertex i. On disk, UA is node 0 and postorder
// vertex i is node i+1. The source supplies only names and observations.
struct materializer {
  const graph& source;
  const buffer<uint64_t>& names;
  topology_bound_input input;
  const buffer<joint_recovery_join>& joins;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  graph tree{};
  buffer<uint8_t> states{memory, true};

  text_ref sample(size_t rank) const noexcept {
    const auto& leaf = source.nodes[names[rank]];
    return leaf.sample_count ? source.samples[leaf.samples_begin] : leaf.compat_sample;
  }

  bool prepare(uint64_t target, const load_options& options) noexcept {
    const auto leaves = names.size();
    if (!leaves || leaves > SIZE_MAX / 2 || joins.size() != leaves - 1)
      return fail(err, errc::invalid_graph, leaves, "joint traceback has the wrong number of joins");
    uint64_t bytes{};
    if (!checked_add(source.reference_id.size, source.reference_sequence.size, bytes))
      return fail(err, errc::overflow, leaves, "joint traceback reference size overflows");
    for (size_t i = 0; i < leaves; ++i) {
      if (!work.take()) return false;
      if (!checked_add(bytes, sample(i).size, bytes))
        return fail(err, errc::overflow, i, "joint traceback sample bytes overflow");
    }
    const size_t nodes = 2 * leaves;
    const graph_plan plan{nodes, nodes - 1, target, target, bytes, leaves};
    if (!work.take(nodes) || !work.take(nodes - 1) || !work.take(target) || !work.take(bytes) ||
        !tree.initialize(plan, options, err) || !states.resize(nodes, err)) return false;
    uint64_t cursor{};
    const auto copy = [&](text_ref from, text_ref& into) noexcept {
      into = {cursor, from.size};
      for (uint64_t j = 0; j < from.size; ++j) {
        if (!work.take()) return false;
        tree.strings[cursor++] = source.strings[from.offset + j];
      }
      return true;
    };
    if (!copy(source.reference_id, tree.reference_id) ||
        !copy(source.reference_sequence, tree.reference_sequence)) return false;
    for (size_t i = 0; i < nodes - 1; ++i) {
      if (!work.take()) return false;
      tree.edges[i] = {.source_id = int64_t(i), .parent = UINT64_MAX, .child = i + 1};
      auto& node = tree.nodes[i + 1];
      node.source_id = int64_t(i + 1);
      if (i < leaves) {
        node.samples_begin = i;
        node.sample_count = 1;
        if (!copy(sample(i), tree.samples[i])) return false;
      }
    }
    for (size_t i = 0; i < joins.size(); ++i) {
      if (!work.take()) return false;
      const auto parent = leaves + i;
      const size_t children[]{joins[i].left, joins[i].right};
      for (size_t side = 0; side < 2; ++side) {
        const auto child = children[side];
        if (child >= parent || tree.edges[child].parent != UINT64_MAX)
          return fail(err, errc::invalid_graph, child, "joint traceback repeats or misorders a child");
        auto& branch = tree.edges[child];
        branch.parent = parent + 1;
        branch.clade = side;
      }
    }
    // All nonroot vertices have now been used exactly once.
    tree.edges[nodes - 2].parent = 0;
    return true;
  }

  // Recompute ordinary binary Fitch on each active original column. The
  // postorder pass retains masks and the reverse pass fixes the UA first,
  // inheriting the parent state on ties. Inactive columns are all reference.
  bool assign(bool emit) noexcept {
    for (size_t s = 0; s < input.sites; ++s) {
      if (!work.take()) return false;
      const auto& column = input.columns[s];
      if (!column.size) continue;
      if (!work.take(names.size()) || !work.take(column.size)) return false;
      for (size_t i = 0; i < names.size(); ++i) states[i + 1] = column.reference_mask;
      for (size_t i = 0; i < column.size; ++i) {
        const auto d = column.deviations[i];
        states[d.leaf + 1] = d.mask;
      }
      for (size_t j = 0; j < joins.size(); ++j) {
        if (!work.take()) return false;
        const auto a = states[joins[j].left + 1], b = states[joins[j].right + 1];
        states[names.size() + j + 1] = uint8_t((a & b) ? (a & b) : (a | b));
      }
      states[0] = column.reference_mask;
      for (size_t j = states.size() - 1; j; --j) {
        if (!work.take()) return false;
        auto& edge = tree.edges[j - 1];
        const auto parent = states[edge.parent];
        auto& child = states[j];
        if (child & parent) { child = parent; continue; }
        child = uint8_t(child & -child);
        if (emit) {
          const auto at = edge.mutation_begin + edge.mutation_count;
          const auto limit = j < tree.edges.size() ? tree.edges[j].mutation_begin : tree.mutations.size();
          if (at >= limit)
            return fail(err, errc::invalid_graph, j, "joint traceback mutation count changed on emission");
          tree.mutations[at] = {.position = int32_t(s + 1), .parent = __builtin_ctz(parent),
                                .reference = __builtin_ctz(column.reference_mask), .has_reference = true,
                                .alleles_begin = at, .allele_count = 1};
          tree.alleles[at] = __builtin_ctz(child);
        }
        ++edge.mutation_count;
      }
    }
    return true;
  }

  bool save(uint64_t target, const char* path, bool& recovered, uint64_t actual_ua = UINT64_MAX) noexcept {
    const load_options options{.memory = &memory};
    if (!prepare(target, options) || !assign(false)) return false;
    uint64_t total{};
    for (auto& edge : tree.edges) {
      if (!work.take()) return false;
      edge.mutation_begin = total;
      if (!checked_add(total, edge.mutation_count, total))
        return fail(err, errc::overflow, total, "joint traceback TOTAL overflows");
      edge.mutation_count = 0;
    }
    if (total != target) return true;
    if (!assign(true) || !work.take(tree.nodes.size()) || !work.take(total) ||
        !finalize_graph(tree, options, err) || !work.take(0)) return false;

    validation_metrics stats{};
    const bool valid = validate_semantics(tree, options, err, &stats);
    if (!work.take(stats.nodes_checked) || !work.take(stats.edges_checked) ||
        !work.take(stats.genome_branch_visits) || !work.take(stats.genome_leaf_visits) ||
        !work.take(stats.genome_shared_subtrees_skipped) || !valid || !work.take(0)) return false;
    buffer<uint64_t> output_names{memory, true};
    uint64_t checked{}, ua{};
    if (!topology_intake::collect_leaves(tree, true, output_names, work, err) ||
        !topology_intake::same_observations(source, names, tree, output_names, work, err) ||
        !topology_intake::check_routes(tree, memory, work, &checked, &ua, err)) return false;
    if (checked != target || (actual_ua != UINT64_MAX && ua != actual_ua))
      return fail(err, errc::invalid_graph, checked, "joint traceback edge differences changed on validation");

    // Prepay publication so a failed budget check never leaves an output.
    uint64_t bytes{};
    native_save_metrics metrics{};
    if (!work.take(tree.nodes.size()) || !work.take(total) ||
        !measure_native(tree, UINT64_MAX, bytes, err) || !work.take(bytes) || !work.take(0) ||
        !save_native_bounded_atomic(tree, path, bytes, memory, err, metrics)) return false;
    recovered = true;
    return true;
  }
};

bool recover(const char* source_path, uint64_t target, const char* output_path, const char* receipt,
             memory_budget& memory, topology_bound_meter& work, bool& recovered, error& err) noexcept {
  recovered = false;
  err = {};
  if (!output_path || !*output_path || target == UINT64_MAX)
    return fail(err, errc::malformed, target, "joint recovery requires a finite score and an output path");
  graph source{};
  buffer<uint64_t> names{memory, true};
  buffer<topology_bound_column> columns{memory, true};
  buffer<topology_bound_deviation> entries{memory, true};
  topology_bound_report basis{};
  uint64_t count{};
  using namespace topology_intake;
  if (!load_joint_graph(source_path, source, memory, work, err) ||
      !collect_leaves(source, false, names, work, err) ||
      !check_routes(source, memory, work, nullptr, nullptr, err) ||
      !census(source, names, columns, count, memory, work, basis, err) ||
      !gather_columns(source, names, columns, count, memory, entries, work, err)) return false;
  const topology_bound_input input{columns.data(), columns.size(), names.size()};
  buffer<joint_recovery_join> joins{memory, true};
  bool traced{};
  const bool okay = receipt ? trace_joint_refinement(input, target, receipt, memory, work, joins, traced, err) :
      topology_certify_detail::trace_topology_connector(input, target, memory, work, joins, traced, err);
  if (!okay || !traced) return okay;
  materializer build{source, names, input, joins, memory, work, err};
  return build.save(target, output_path, recovered);
}

} // namespace

bool save_joint_traceback(const graph& source, const buffer<uint64_t>& names, topology_bound_input input,
                          const buffer<joint_recovery_join>& joins, uint64_t target, uint64_t actual_ua,
                          const char* path, memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  materializer build{source, names, input, joins, memory, work, err};
  bool recovered{};
  if (!build.save(target, path, recovered, actual_ua)) return false;
  return recovered || fail(err, errc::invalid_graph, target, "traceback disagrees with proposed score");
}

bool recover_joint_connector(const char* source_path, uint64_t target, const char* output_path,
                             memory_budget& memory, topology_bound_meter& work,
                             bool& recovered, error& err) noexcept {
  return recover(source_path, target, output_path, nullptr, memory, work, recovered, err);
}

bool recover_joint_refinement(const char* source_path, uint64_t target, const char* output_path,
                              const char* receipt, memory_budget& memory, topology_bound_meter& work,
                              bool& recovered, error& err) noexcept {
  if (!receipt || !*receipt) {
    recovered = false;
    return fail(err, errc::malformed, 0, "joint refinement recovery requires a receipt");
  }
  return recover(source_path, target, output_path, receipt, memory, work, recovered, err);
}

} // namespace matsen::larch3
