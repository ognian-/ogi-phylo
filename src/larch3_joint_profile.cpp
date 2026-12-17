#include "larch3_joint_profile.hpp"
#include "topology_certify_block_witness.hpp"
#include "topology_certify_intake.hpp"

#include <larch3/input.hpp>
#include <ogi/fallible_sort_u64.hpp>

namespace matsen::larch3 {

bool load_joint_graph(const char* path, graph& g, memory_budget& memory,
                      topology_bound_meter& work, error& err) noexcept {
  if (!path || !*path) return fail(err, errc::io, 0, "missing joint profile input path");
  input_source file;
  // Mapped file pages are bounded separately from the graph's owned bytes.
  const input_limits input{.max_input_bytes = memory.limit(), .max_spool_bytes = memory.limit(),
                           .cancellation = work.cancellation};
  if (!work.take(0) || !file.open(path, input, memory, err) || !work.take(file.view().size)) return false;
  const load_options options{.memory = &memory, .max_native_clade_work = work.limit - work.used,
                             .native_clade_cancellation = work.cancellation};
  const bool loaded = load_native(file.view(), options, g, err);
  if (!work.take(g.metrics.native_clade_repair_work) || !loaded || !work.take(0) ||
      !finalize_graph(g, options, err) || !work.take(0)) return false;
  validation_metrics stats{};
  const bool valid = validate_semantics(g, options, err, &stats);
  return work.take(stats.nodes_checked) && work.take(stats.edges_checked) &&
         work.take(stats.leaf_union_visits) && work.take(stats.leaf_multiway_node_visits) &&
         work.take(stats.genome_branch_visits) && work.take(stats.genome_leaf_visits) &&
         work.take(stats.genome_shared_subtrees_skipped) && valid && work.take(0);
}

namespace {
using digest = ogi::sha256_digest;

int compare(const digest& a, const digest& b) noexcept {
  for (size_t i = 0; i < sizeof(a.bytes); ++i)
    if (a.bytes[i] != b.bytes[i]) return a.bytes[i] < b.bytes[i] ? -1 : 1;
  return 0;
}

struct ranking {
  const buffer<digest>& hashes;
  topology_bound_meter& work;
};

bool compare_children(void* context, uint64_t x, uint64_t y, int& order) noexcept {
  auto& rank = *static_cast<ranking*>(context);
  if (!rank.work.take()) return false;
  order = compare(rank.hashes[x], rank.hashes[y]);
  return true;
}

bool before_swap(void* context, ogi::u64_sort_swap_kind) noexcept {
  return static_cast<topology_bound_meter*>(context)->take();
}

// A diversity hint only. Each payload has a one-byte kind followed by
// the exact terminal name or the sorted sequence of fixed-size child
// digests. Node IDs, sibling order and ancestral assignments play no role.
bool named_topology(const graph& g, memory_budget& memory, topology_bound_meter& work,
                    digest& result, error& err) noexcept {
  buffer<digest> hashes{memory, true};
  buffer<uint64_t> children{memory, true};
  buffer<uint8_t> payload{memory, true};
  if (!work.take(g.nodes.size()) || !hashes.resize(g.nodes.size(), err)) return false;
  ranking rank{hashes, work};
  for (size_t n = g.topological.size(); n; --n) {
    const auto id = g.topological[n - 1];
    const auto& node = g.nodes[id];
    if (!work.take()) return false;
    payload.clear();
    if (node.kind == node_kind::leaf) {
      const auto name = node.sample_count ? g.samples[node.samples_begin] : node.compat_sample;
      if (!work.take(name.size) || !payload.push('L', err)) return false;
      for (uint64_t i = 0; i < name.size; ++i)
        if (!payload.push(g.strings[name.offset + i], err)) return false;
    } else {
      children.clear();
      if (!work.take(node.outgoing_count) || !payload.push(id == g.root ? 'U' : 'I', err)) return false;
      for (uint64_t i = 0; i < node.outgoing_count; ++i) {
        const auto child = g.edges[g.outgoing[node.outgoing_begin + i]].child;
        if (!children.push(child, err)) return false;
      }
      if (!ogi::controlled_fallible_sort_u64(children.data(), children.size(), compare_children, &rank,
                                             {&work, before_swap, nullptr})) return false;
      for (auto child : children) {
        if (!work.take(sizeof(hashes[child].bytes))) return false;
        for (auto byte : hashes[child].bytes) if (!payload.push(byte, err)) return false;
      }
    }
    if (!work.take(payload.size())) return false;
    if (!ogi::sha256({payload.data(), payload.size()}, hashes[id]))
      return fail(err, errc::overflow, id, "joint topology hash extent overflows");
  }
  result = hashes[g.root];
  return work.take(0);
}

bool inspect(const char* path, const char* basis, bool allow_dag, memory_budget& memory,
             topology_bound_meter& work, joint_profile& candidate, error& err) noexcept {
  using namespace topology_intake;
  graph input;
  if (!load_joint_graph(path, input, memory, work, err)) return false;
  candidate.tree = input.edges.size() == input.nodes.size() - 1 &&
                   input.nodes[input.root].outgoing_count == 1;
  buffer<uint64_t> names{memory, true};
  if (!collect_leaves(input, !allow_dag || candidate.tree, names, work, err) ||
      !check_routes(input, memory, work, candidate.tree ? &candidate.total : nullptr,
                    candidate.tree ? &candidate.ua : nullptr, err)) return false;
  if (basis) {
    graph source;
    buffer<uint64_t> source_names{memory, true};
    if (!load_joint_graph(basis, source, memory, work, err) ||
        !collect_leaves(source, false, source_names, work, err) ||
        !check_routes(source, memory, work, nullptr, nullptr, err) ||
        !same_observations(source, source_names, input, names, work, err)) return false;
  }
  // Pin the original-coordinate basis even when no source was supplied.
  topology_bound_report bracket{};
  buffer<topology_bound_column> columns{memory, true};
  uint64_t entries{};
  if (!census(input, names, columns, entries, memory, work, bracket, err)) return false;
  candidate.observations = bracket.observations_sha256;
  candidate.reference = bracket.reference_sha256;
  candidate.leaves = names.size();
  if (!candidate.tree) return work.take(0);
  return pin_literal(input, names, memory, work, candidate.literal, err) &&
         score_topology_block_literal(input, candidate.total, memory, work, candidate.scores, err) &&
         named_topology(input, memory, work, candidate.topology, err);
}

bool stopped(topology_bound_meter& work, error& err) noexcept {
  // The input reader can see cancellation before the next meter tick.
  if (err.code == errc::resource_limit && work.take(0))
    work.stop = topology_bound_stop::memory_limit;
  if (work.stop != topology_bound_stop::none && err.code == errc::none)
    return fail(err, errc::resource_limit, work.used, "joint profile meter stopped");
  return false;
}
} // namespace

bool profile_joint_input(const char* path, const char* basis, bool allow_dag, memory_budget& scratch,
                         topology_bound_meter& work, joint_profile& result, error& err) noexcept {
  err = {};
  result.clear();
  joint_profile candidate{scratch};
  if (!inspect(path, basis, allow_dag, scratch, work, candidate, err) ||
      !work.take(candidate.scores.size()) ||
      !result.scores.resize(candidate.scores.size(), err)) return stopped(work, err);
  // score_topology_block_literal transfers a scratch-backed buffer. Its
  // allocator cannot outlive this call. Copy to the caller's own domain.
  for (size_t i = 0; i < candidate.scores.size(); ++i) result.scores[i] = candidate.scores[i];
  if (!work.take(0)) {
    result.clear();
    return stopped(work, err);
  }
  result.observations = candidate.observations;
  result.reference = candidate.reference;
  result.literal = candidate.literal;
  result.topology = candidate.topology;
  result.total = candidate.total;
  result.ua = candidate.ua;
  result.leaves = candidate.leaves;
  result.tree = candidate.tree;
  return true;
}

bool joint_profile_distance(const joint_profile& a, const joint_profile& b,
                            topology_bound_meter& work, uint64_t& distance, error& err) noexcept {
  err = {};
  distance = 0;
  if (!a.tree || !b.tree || a.scores.empty() || a.scores.size() != b.scores.size() ||
      compare(a.observations, b.observations) || compare(a.reference, b.reference))
    return fail(err, errc::invalid_graph, 0, "joint distance requires two literal profiles on one basis");
  uint64_t sum{};
  for (size_t i = 0; i < a.scores.size(); ++i) {
    if (!work.take()) return stopped(work, err);
    const auto x = a.scores[i], y = b.scores[i];
    if (!checked_add(sum, x > y ? x - y : y - x, sum))
      return fail(err, errc::overflow, i + 1, "joint profile distance overflows");
  }
  if (!work.take(0)) return stopped(work, err);
  distance = sum;
  return true;
}

} // namespace matsen::larch3
