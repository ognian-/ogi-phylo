#pragma once

#include <ogi_phylo/sampling.hpp>
#include <ogi/ranges.hpp>
#include "genome_transfer.hpp"
#include "graph_internal.hpp"

namespace ogi_phylo::sampling_detail {
inline constexpr uint64_t no_id = __UINT64_MAX__;
inline constexpr uint64_t increment = 0x9e3779b97f4a7c15ULL;
inline constexpr uint64_t signature_offset = 0xcbf29ce484222325ULL;
inline constexpr uint64_t signature_prime = 0x100000001b3ULL;
inline void add(uint64_t& value, uint64_t amount = 1) noexcept {
  value = amount > __UINT64_MAX__ - value ? __UINT64_MAX__ : value + amount;
}
struct timer {
  uint64_t& elapsed;
  uint64_t start{clock_ns()};
  ~timer() { add(elapsed, clock_ns() - start); }
};
// SplitMix64, all arithmetic modulo2^64. Initial state is seed XOR
// mix(logical_id+increment); each raw draw adds increment before mixing.
// Rejection below (-bound)%bound removes modulo bias. Singleton clades consume
// no draw; rejected draws still count. No hosted-library RNG is involved.
inline uint64_t mix(uint64_t value) noexcept {
  value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
  value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
  return value ^ (value >> 31);
}
inline uint64_t choice(uint64_t& state, uint64_t bound, sampling_metrics& metrics) noexcept {
  if (bound == 1) return 0;
  const auto threshold = (uint64_t{0} - bound) % bound;
  for (;;) {
    state += increment;
    const auto value = mix(state);
    add(metrics.rng_draws);
    if (value >= threshold) return value % bound;
  }
}
inline void signature(uint64_t& value, uint64_t id) noexcept {
  value = (value ^ id) * signature_prime;
}
inline bool minimum_weight_tie(double value, double best) noexcept {
  const auto magnitude = best < 0 ? -best : best;
  return value <= best + (1e-10 + 1e-10*(magnitude > 1 ? magnitude : 1));
}
inline bool rf_add(int64_t a, int64_t b, int64_t& out) noexcept {
  if ((b > 0 && a > __INT64_MAX__-b) || (b < 0 && a < (-__INT64_MAX__-1)-b)) return false;
  out = a+b; return true;
}
// A selected tree has at most INT64_MAX nodes, each with an int64
// contribution. Two words therefore accumulate exactly regardless of BFS
// cancellation order; only the final observation must fit the public int64.
struct rf_sum {
  uint64_t low{}, high{};
  explicit rf_sum(int64_t initial) noexcept : low{uint64_t(initial)}, high{initial < 0 ? __UINT64_MAX__ : 0} {}
  void add(int64_t value) noexcept {
    const auto old = low; low += uint64_t(value);
    high += value < 0 ? __UINT64_MAX__ : 0;
    if (low < old) ++high;
  }
  bool result(int64_t& out) const noexcept {
    if (!high && low <= uint64_t(__INT64_MAX__)) { out = int64_t(low); return true; }
    if (high == __UINT64_MAX__ && low >= (uint64_t{1} << 63)) {
      out = low == (uint64_t{1} << 63) ? -__INT64_MAX__-1 : -int64_t(uint64_t{0}-low); return true;
    }
    return false;
  }
};
struct discard_offsets {
  uint64_t ignored{};
  uint64_t& operator[](uint64_t) noexcept { return ignored; }
};
inline uint64_t record_cost(const graph& source, const edge& value, bool exclude_ua) noexcept {
  return exclude_ua && value.parent == source.root ? 0 : value.mutation_count;
}

// The ONE production choice walk. Owned buffers and view-owned planned tables
// implement the same bounded append interface; neither changes stream order.
template<class Remap, class Nodes, class Edges, class Offsets>
bool select(const graph& source, uint64_t seed, uint64_t logical_id,
            Remap& remap, Nodes& selected_nodes, Edges& selected_edges,
            Offsets& offsets, sampling_metrics& metrics, error& err,
            const uint64_t* minimum_costs = nullptr,
            const uint64_t* minimum_counts = nullptr,
            const double* minimum_weights = nullptr,
            const int64_t* rf_contributions = nullptr, const int64_t* rf_costs = nullptr,
            bool rf_maximum = false, int64_t rf_shift = 0, bool exclude_ua = false,
            bool records_maximum = false) noexcept {
  const auto source_nodes = source.nodes.size();
  for (uint64_t i = 0; i < source_nodes; ++i) remap[i] = no_id;
  if (source.root >= source_nodes)
    return fail(err, errc::invalid_graph, source.root, "sampling source root changed");
  if (!selected_nodes.push(source.root, err)) return false;
  remap[source.root] = 0;
  metrics.selected_nodes = 1;
  rf_sum rf_observation{rf_shift};
  metrics.selection_signature = signature_offset;
  signature(metrics.selection_signature, source.root);
  auto state = seed ^ mix(logical_id + increment);
  // BFS nodes, ascending finalized clade groups, no raw draw for singleton.
  for (uint64_t head = 0; head < selected_nodes.size(); ++head) {
    offsets[head] = uint64_t(selected_edges.size());
    const auto parent = selected_nodes[head];
    const auto& n = source.nodes[parent];
    for (uint64_t begin = 0; begin < n.outgoing_count;) {
      const auto clade = source.edges[source.outgoing[n.outgoing_begin + begin]].clade;
      auto end = begin + 1;
      while (end < n.outgoing_count && source.edges[source.outgoing[n.outgoing_begin + end]].clade == clade) ++end;
      const auto count = end - begin;
      add(metrics.clades); add(metrics.source_edges_examined, count);
      auto eligible = count;
      uint64_t minimum{};
      double minimum_weight{};
      int64_t rf_best{};
      if (minimum_costs) {
        eligible = 0;
        for (auto at = begin; at < end; ++at) {
          const auto edge_id = source.outgoing[n.outgoing_begin + at];
          const auto& edge = source.edges[edge_id];
          uint64_t cost{};
          if (!checked_add(record_cost(source,edge,exclude_ua), minimum_costs[edge.child], cost))
            return fail(err, errc::overflow, edge_id, "mutation-record choice cost overflow");
          if (!eligible || (records_maximum ? cost > minimum : cost < minimum)) { minimum = cost; eligible = 1; }
          else if (cost == minimum) ++eligible;
        }
      }
      if (minimum_weights) {
        // Establish the STRICT minimum before applying its local tolerance;
        // counting tentative ties while the minimum changes is order-sensitive.
        bool first = true;
        for (auto at = begin; at < end; ++at) {
          const auto edge_id = source.outgoing[n.outgoing_begin+at]; const auto& edge = source.edges[edge_id];
          const auto cost = double(edge.weight)+minimum_weights[edge.child];
          if (!__builtin_isfinite(cost)) return fail(err,errc::overflow,edge_id,"minimum edge-weight choice cost overflow");
          if (first || cost < minimum_weight) { minimum_weight = cost; first = false; }
        }
        eligible = 0;
        for (auto at = begin; at < end; ++at) {
          const auto& edge = source.edges[source.outgoing[n.outgoing_begin+at]];
          if (minimum_weight_tie(double(edge.weight)+minimum_weights[edge.child],minimum_weight)) ++eligible;
        }
      }
      if (rf_costs) {
        eligible = 0;
        for (auto at = begin; at < end; ++at) {
          const auto edge_id = source.outgoing[n.outgoing_begin+at]; const auto child = source.edges[edge_id].child;
          int64_t cost{};
          if (!rf_add(rf_contributions[child],rf_costs[child],cost))
            return fail(err,errc::overflow,edge_id,"RF choice signed range overflow");
          if (!eligible || (rf_maximum ? cost > rf_best : cost < rf_best)) { rf_best = cost; eligible = 1; }
          else if (cost == rf_best) ++eligible;
        }
      }
      if (eligible > 1) add(metrics.choice_groups);
      auto choices = eligible;
      if (minimum_counts && eligible > 1) {
        choices = 0;
        for (auto at = begin; at < end; ++at) {
          const auto candidate_id = source.outgoing[n.outgoing_begin+at];
          const auto& candidate = source.edges[candidate_id]; uint64_t cost{};
          if (minimum_costs) {
            if (!checked_add(record_cost(source,candidate,exclude_ua),minimum_costs[candidate.child],cost))
              return fail(err,errc::overflow,candidate_id,"optimal-tree weighted choice cost overflow");
            if (cost != minimum) continue;
          }
          if (minimum_weights &&
              !minimum_weight_tie(double(candidate.weight)+minimum_weights[candidate.child],minimum_weight)) continue;
          if (rf_costs) {
            int64_t rf_cost{};
            if (!rf_add(rf_contributions[candidate.child],rf_costs[candidate.child],rf_cost))
              return fail(err,errc::overflow,candidate_id,"RF counted choice signed range overflow");
            if (rf_cost != rf_best) continue;
          }
          const auto weight = minimum_counts[candidate.child];
          if (!weight) return fail(err,errc::invalid_graph,candidate_id,"optimal-tree weighted choice has zero count");
          if (!checked_add(choices,weight,choices))
            return fail(err,errc::overflow,candidate_id,"optimal-tree weighted choice sum overflow");
        }
      }
      // A single eligible edge never draws, even with many completions below
      // that edge. Every descendant makes its own conditional choice later.
      auto picked = choice(state, choices, metrics);
      uint64_t edge_id{};
      if (!minimum_costs && !minimum_counts && !minimum_weights && !rf_costs) edge_id = source.outgoing[n.outgoing_begin + begin + picked];
      else {
        for (auto at = begin; at < end; ++at) {
          const auto candidate_id = source.outgoing[n.outgoing_begin + at];
          const auto& candidate = source.edges[candidate_id];
          uint64_t cost{};
          if (minimum_costs && !checked_add(record_cost(source,candidate,exclude_ua), minimum_costs[candidate.child], cost))
            return fail(err, errc::overflow, candidate_id, "mutation-record choice cost overflow");
          if (rf_costs) {
            int64_t rf_cost{};
            if (!rf_add(rf_contributions[candidate.child],rf_costs[candidate.child],rf_cost))
              return fail(err,errc::overflow,candidate_id,"RF selected choice signed range overflow");
            if (rf_cost != rf_best) continue;
          }
          if ((!minimum_costs || cost == minimum) && (!minimum_weights ||
              minimum_weight_tie(double(candidate.weight)+minimum_weights[candidate.child],minimum_weight))) {
            const auto weight = minimum_counts ? minimum_counts[candidate.child] : uint64_t{1};
            if (!weight) return fail(err,errc::invalid_graph,candidate_id,"optimal-tree weighted choice has zero count");
            if (picked < weight) { edge_id = candidate_id; break; }
            picked -= weight;
          }
        }
      }
      const auto& e = source.edges[edge_id];
      if (e.parent != parent || e.child >= source_nodes || remap[e.child] != no_id)
        return fail(err, errc::invalid_graph, edge_id, "sampling selected a repeated or invalid source child");
      if (selected_nodes.size() == source_nodes || selected_edges.size() >= source_nodes - 1)
        return fail(err, errc::invalid_graph, edge_id, "sampling selection exceeds source node bound");
      remap[e.child] = uint64_t(selected_nodes.size());
      if (!selected_nodes.push(e.child, err) || !selected_edges.push(edge_id, err)) return false;
      metrics.selected_nodes = uint64_t(selected_nodes.size());
      metrics.selected_edges = uint64_t(selected_edges.size());
      signature(metrics.selection_signature, edge_id);
      if (!checked_add(metrics.selected_mutations, e.mutation_count, metrics.selected_mutations))
        return fail(err, errc::overflow, edge_id, "sampling mutation count overflow");
      if (minimum_weights) {
        metrics.selected_edge_weight += double(e.weight);
        if (!__builtin_isfinite(metrics.selected_edge_weight))
          return fail(err,errc::overflow,edge_id,"sampled edge-weight sum overflow");
      }
      if (rf_costs) rf_observation.add(rf_contributions[e.child]);
      for (uint64_t j = 0; j < e.mutation_count; ++j)
        if (!checked_add(metrics.selected_alleles, source.mutations[e.mutation_begin + j].allele_count,
                         metrics.selected_alleles))
          return fail(err, errc::overflow, edge_id, "sampling allele count overflow");
      begin = end;
    }
  }
  offsets[uint64_t(selected_nodes.size())] = uint64_t(selected_edges.size());
  if (rf_costs && !rf_observation.result(metrics.selected_rf_sum))
    return fail(err,errc::overflow,source.root,"sampled natural RF sum signed range overflow");
  return true;
}
inline graph_plan graph_shape(const graph& source, const sampling_metrics& metrics) noexcept {
  return {.nodes=metrics.selected_nodes, .edges=metrics.selected_edges,
    .mutations=metrics.selected_mutations, .alleles=metrics.selected_alleles,
    .strings=source.strings.size(), .samples=source.samples.size(), .annotations=source.annotations.size()};
}
inline bool payload_size(const graph_plan& plan, uint64_t& bytes, error& err) noexcept {
  bytes = 0;
  auto charge = [&](uint64_t count, uint64_t width) noexcept {
    uint64_t amount{};
    return checked_mul(count, width, amount) && checked_add(bytes, amount, bytes);
  };
  return (charge(plan.nodes, sizeof(node)) && charge(plan.edges, sizeof(edge)) &&
          charge(plan.mutations, sizeof(mutation)) && charge(plan.alleles, sizeof(int32_t)) &&
          charge(plan.strings, sizeof(uint8_t)) && charge(plan.samples, sizeof(text_ref)) &&
          charge(plan.annotations, sizeof(text_ref))) ||
    fail(err, errc::overflow, 0, "sampling payload size overflow");
}

template<class Nodes, class Edges, class Remap>
bool emit(const graph& source, const Nodes& selected_nodes, const Edges& selected_edges,
          const Remap& remap, const graph_plan& plan, graph& result,
          const load_options& options, sampling_metrics& metrics, error& err) noexcept {
  uint64_t payload_bytes{};
  if (!payload_size(plan, payload_bytes, err) || !result.initialize(plan, options, err)) return false;
  result.format = source.format;
  result.reference_id = source.reference_id;
  result.reference_sequence = source.reference_sequence;
  result.newick = {};
  ogi::copy(ogi::range{source.strings.begin(), source.strings.iter_at(plan.strings)}, result.strings.begin());
  ogi::copy(ogi::range{source.samples.begin(), source.samples.iter_at(plan.samples)}, result.samples.begin());
  ogi::copy(ogi::range{source.annotations.begin(), source.annotations.iter_at(plan.annotations)}, result.annotations.begin());
  for (uint64_t i = 0; i < plan.nodes; ++i) {
    auto& target = result.nodes[i];
    target = source.nodes[selected_nodes[i]];
    target.source_id = int64_t(selected_nodes[i]);
    target.genome = {};
    target.incoming_begin = target.incoming_count = target.outgoing_begin = target.outgoing_count = 0;
  }
  uint64_t mutation_offset{}, allele_offset{};
  for (uint64_t i = 0; i < plan.edges; ++i) {
    const auto source_id = selected_edges[i];
    const auto& old = source.edges[source_id];
    auto& target = result.edges[i];
    target = old;
    target.source_id = int64_t(source_id);
    target.parent = remap[old.parent]; target.child = remap[old.child];
    target.mutation_begin = mutation_offset;
    for (uint64_t j = 0; j < old.mutation_count; ++j) {
      const auto& original = source.mutations[old.mutation_begin + j];
      auto& copied = result.mutations[mutation_offset++];
      copied = original; copied.alleles_begin = allele_offset;
      for (uint64_t k = 0; k < original.allele_count; ++k)
        result.alleles[allele_offset++] = source.alleles[original.alleles_begin + k];
    }
  }
  if (mutation_offset != plan.mutations || allele_offset != plan.alleles)
    return fail(err, errc::invalid_graph, 0, "sampling emitted payload differs from plan");
  metrics.payload_copied_bytes = payload_bytes;
  result.metrics.copied_bytes = payload_bytes;
  options.memory->note_copy(payload_bytes);
  return true;
}
struct transfer_cleanup {
  snapshot_detail::shared_genome_transfer& transfer;
  sampling_metrics& metrics;
  ~transfer_cleanup() { timer timed{metrics.genome_ns}; transfer.release_workspace(); }
};
inline bool finalize(const graph& source, graph& result, const load_options& options,
                     sampling_metrics& metrics, error& err) noexcept {
  if (source.genome_storage.mode() == genome_mode::shared && result.genome_storage.mode() == genome_mode::shared) {
    snapshot_detail::shared_genome_transfer transfer{};
    transfer_cleanup cleanup{transfer, metrics};
    {
      timer imported{metrics.genome_ns};
      const auto prepared = transfer.prepare(source.genome_storage, result.genome_storage, err);
      if (transfer.metrics().map_bytes > metrics.workspace_bytes) metrics.workspace_bytes = transfer.metrics().map_bytes;
      if (!prepared) return false;
      for (uint64_t i = 0; i < result.nodes.size(); ++i)
        if (!transfer.import(source.nodes[uint64_t(result.nodes[i].source_id)].genome, result.nodes[i].genome, err)) return false;
    }
    timer finalized{metrics.finalize_ns};
    return snapshot_detail::finalize_shared_snapshot(result, options, transfer, err);
  }
  timer finalized{metrics.finalize_ns};
  return finalize_graph(result, options, err);
}
}  // namespace ogi_phylo::sampling_detail
