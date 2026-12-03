#include <ogi/magic/cstddef.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <ogi/fnv1a.hpp>
#include "sampling_plan.hpp"

namespace ogi_phylo {
namespace {
struct planned_ids {
  table<uint64_t>& values;
  uint64_t& count;
  uint64_t size() const noexcept { return count; }
  uint64_t operator[](uint64_t i) const noexcept { return values[i]; }
  bool push(uint64_t id, error& err) noexcept {
    if (count == values.size()) return fail(err, errc::invalid_graph, id, "sampling view plan exhausted");
    values[count++] = id; return true;
  }
};

// Kept independent of the production selection walk: verification replays the
// specified raw stream and checks each chosen edge against the frozen source.
uint64_t replay_mix(uint64_t word) noexcept {
  word ^= word >> 30; word *= 0xbf58476d1ce4e5b9ULL;
  word ^= word >> 27; word *= 0x94d049bb133111ebULL;
  return word ^ (word >> 31);
}
uint64_t replay_choice(uint64_t& state, uint64_t alternatives, uint64_t& draws) noexcept {
  if (alternatives == 1) return 0;
  const auto reject_below = (uint64_t{0} - alternatives) % alternatives;
  uint64_t word{};
  do { state += 0x9e3779b97f4a7c15ULL; word = replay_mix(state); ++draws; }
  while (word < reject_below);
  return word % alternatives;
}
bool replay_weight_tie(double cost,double best) noexcept {
  const double magnitude=best<0?-best:best;
  const double tolerance=1e-10+1e-10*(magnitude>1?magnitude:1);
  return cost<=best+tolerance;
}
uint64_t replay_record_cost(const graph& source, const edge& value, mutation_record_root_policy policy) noexcept {
  return policy == mutation_record_root_policy::exclude_ua && value.parent == source.root ? 0 : value.mutation_count;
}
bool replay_rf_add(int64_t left, int64_t right, int64_t& result) noexcept {
  constexpr int64_t lower = -__INT64_MAX__ - 1;
  if ((right > 0 && left > __INT64_MAX__ - right) ||
      (right < 0 && left < lower - right)) return false;
  result = left + right;
  return true;
}
// Keep the observation exact through cancellation in BFS order. The source
// node bound and signed contributions keep the true sum within signed128;
// only the completed natural observation must fit the public signed64 field.
struct replay_rf_sum {
  uint64_t low, high;
  explicit replay_rf_sum(int64_t value) noexcept
      : low{uint64_t(value)}, high{value < 0 ? __UINT64_MAX__ : uint64_t{0}} {}
  void add(int64_t value) noexcept {
    const auto previous = low;
    low += uint64_t(value);
    high += value < 0 ? __UINT64_MAX__ : uint64_t{0};
    if (low < previous) ++high;
  }
  bool result(int64_t& value) const noexcept {
    if (!high && low <= uint64_t(__INT64_MAX__)) { value = int64_t(low); return true; }
    if (high == __UINT64_MAX__ && low > uint64_t(__INT64_MAX__)) {
      value = -1 - int64_t(__UINT64_MAX__ - low);
      return true;
    }
    return false;
  }
};

struct owned_reader {
  const graph& value;
  const graph& payload() const noexcept { return value; }
  uint64_t nodes() const noexcept { return value.nodes.size(); }
  uint64_t edges() const noexcept { return value.edges.size(); }
  bool node_valid(uint64_t i) const noexcept { return value.nodes[i].source_id >= 0; }
  bool edge_valid(uint64_t i) const noexcept { return value.edges[i].source_id >= 0; }
  uint64_t node_id(uint64_t i) const noexcept { return uint64_t(value.nodes[i].source_id); }
  uint64_t edge_id(uint64_t i) const noexcept { return uint64_t(value.edges[i].source_id); }
  const node& node_at(uint64_t i) const noexcept { return value.nodes[i]; }
  const edge& edge_at(uint64_t i) const noexcept { return value.edges[i]; }
  uint64_t out_count(uint64_t i) const noexcept { return value.nodes[i].outgoing_count; }
  uint64_t out_edge(uint64_t i, uint64_t k) const noexcept {
    return value.outgoing[value.nodes[i].outgoing_begin + k];
  }
  bool adjacency_valid(uint64_t i) const noexcept {
    const auto& n = value.nodes[i];
    return n.outgoing_begin <= value.outgoing.size() && n.outgoing_count <= value.outgoing.size() - n.outgoing_begin;
  }
  uint64_t parent(uint64_t i) const noexcept { return value.edges[i].parent; }
  uint64_t child(uint64_t i) const noexcept { return value.edges[i].child; }
};
struct view_reader {
  const sampled_tree_view& value;
  const graph& payload() const noexcept { return *value.source(); }
  uint64_t nodes() const noexcept { return value.node_count(); }
  uint64_t edges() const noexcept { return value.edge_count(); }
  bool node_valid(uint64_t i) const noexcept { return value.source_node_id(i) < payload().nodes.size(); }
  bool edge_valid(uint64_t i) const noexcept { return value.source_edge_id(i) < payload().edges.size(); }
  uint64_t node_id(uint64_t i) const noexcept { return value.source_node_id(i); }
  uint64_t edge_id(uint64_t i) const noexcept { return value.source_edge_id(i); }
  const node& node_at(uint64_t i) const noexcept { return value.node_payload(i); }
  const edge& edge_at(uint64_t i) const noexcept { return value.edge_payload(i); }
  uint64_t out_count(uint64_t i) const noexcept { return value.outgoing_count(i); }
  uint64_t out_edge(uint64_t i, uint64_t k) const noexcept { return value.outgoing_begin(i) + k; }
  bool adjacency_valid(uint64_t i) const noexcept {
    return value.outgoing_begin(i) <= edges() && value.outgoing_count(i) <= edges() - value.outgoing_begin(i);
  }
  uint64_t parent(uint64_t i) const noexcept { return value.edge_parent(i); }
  uint64_t child(uint64_t i) const noexcept { return value.edge_child(i); }
};
struct consumer {
  sampling_consumer_metrics& metrics;
  error& problem;
  void byte(uint8_t value) noexcept { metrics.signature = (metrics.signature ^ value) * 0x100000001b3ULL; }
  void word(uint64_t value) noexcept {
    metrics.signature = ogi::fnv1a_fold(metrics.signature, value);
  }
  bool count(uint64_t& value, uint64_t amount = 1) noexcept {
    return checked_add(value, amount, value) || fail(problem, errc::overflow, 0, "sampling consumer counter overflow");
  }
  bool text(const graph& source, text_ref span) noexcept {
    if (span.offset > source.strings.size() || span.size > source.strings.size() - span.offset)
      return fail(problem, errc::invalid_graph, span.offset, "sampling consumer text outside payload owner");
    if (!count(metrics.text_bytes, span.size)) return false;
    word(span.size);
    for (uint64_t i = 0; i < span.size; ++i) byte(source.strings[span.offset + i]);
    return true;
  }
};
template<class Reader>
bool consume(const Reader& selected, sampling_consumer_metrics& metrics, error& err) noexcept {
  const auto& payload = selected.payload();
  consumer visit{metrics, err};
  metrics.signature = 0xcbf29ce484222325ULL;
  visit.word(selected.nodes()); visit.word(selected.edges());
  if (!visit.text(payload, payload.reference_id) || !visit.text(payload, payload.reference_sequence)) return false;
  for (uint64_t i = 0; i < selected.nodes(); ++i) {
    if (!selected.node_valid(i) || !selected.adjacency_valid(i))
      return fail(err, errc::invalid_graph, i, "sampling consumer node outside projection");
    const auto& n = selected.node_at(i);
    if (n.samples_begin > payload.samples.size() || n.sample_count > payload.samples.size() - n.samples_begin ||
        n.annotations_begin > payload.annotations.size() || n.annotation_count > payload.annotations.size() - n.annotations_begin)
      return fail(err, errc::invalid_graph, i, "sampling consumer node text ranges changed");
    if (!visit.count(metrics.nodes) || !visit.count(metrics.samples, n.sample_count) ||
        !visit.count(metrics.annotations, n.annotation_count)) return false;
    if (n.kind == node_kind::leaf && !visit.count(metrics.leaves)) return false;
    visit.word(selected.node_id(i)); visit.word(uint64_t(n.kind));
    visit.word(n.compat_sample_present); visit.word(n.sample_count); visit.word(n.annotation_count);
    if (!visit.text(payload, n.label) || !visit.text(payload, n.compat_sample)) return false;
    for (uint64_t j = 0; j < n.sample_count; ++j)
      if (!visit.text(payload, payload.samples[n.samples_begin + j])) return false;
    for (uint64_t j = 0; j < n.annotation_count; ++j)
      if (!visit.text(payload, payload.annotations[n.annotations_begin + j])) return false;
    visit.word(selected.out_count(i));
    for (uint64_t j = 0; j < selected.out_count(i); ++j) {
      const auto edge_id = selected.out_edge(i, j);
      if (edge_id >= selected.edges() || !selected.edge_valid(edge_id) || selected.parent(edge_id) != i)
        return fail(err, errc::invalid_graph, i, "sampling consumer adjacency changed");
      visit.word(edge_id); visit.word(selected.child(edge_id));
    }
    auto cursor = payload.genome_storage.begin(n.genome); genome_entry entry{}; uint64_t entries{};
    visit.word(n.genome.count);
    while (payload.genome_storage.next(cursor, entry)) {
      if (!visit.count(metrics.genome_entries) || !visit.count(entries)) return false;
      visit.word(uint64_t(uint32_t(entry.position))); visit.word(uint64_t(uint32_t(entry.base)));
    }
    if (entries != n.genome.count)
      return fail(err, errc::invalid_graph, i, "sampling consumer genome entry count changed");
  }
  for (uint64_t i = 0; i < selected.edges(); ++i) {
    if (!selected.edge_valid(i)) return fail(err, errc::invalid_graph, i, "sampling consumer edge outside projection");
    const auto& e = selected.edge_at(i);
    if (selected.parent(i) >= selected.nodes() || selected.child(i) >= selected.nodes() ||
        e.mutation_begin > payload.mutations.size() || e.mutation_count > payload.mutations.size() - e.mutation_begin)
      return fail(err, errc::invalid_graph, i, "sampling consumer edge ranges changed");
    if (!visit.count(metrics.edges) || !visit.count(metrics.mutations, e.mutation_count)) return false;
    uint32_t weight{}; ogi::magic::memcpy(&weight, &e.weight, sizeof(weight));
    visit.word(selected.edge_id(i)); visit.word(selected.parent(i)); visit.word(selected.child(i));
    visit.word(e.clade); visit.word(weight); visit.word(e.mutation_count);
    for (uint64_t j = 0; j < e.mutation_count; ++j) {
      const auto& m = payload.mutations[e.mutation_begin + j];
      if (m.alleles_begin > payload.alleles.size() || m.allele_count > payload.alleles.size() - m.alleles_begin)
        return fail(err, errc::invalid_graph, i, "sampling consumer allele range changed");
      if (!visit.count(metrics.alleles, m.allele_count)) return false;
      visit.word(uint64_t(uint32_t(m.position))); visit.word(uint64_t(uint32_t(m.parent)));
      visit.word(uint64_t(uint32_t(m.reference))); visit.word(m.has_reference); visit.word(m.allele_count);
      if (!visit.text(payload, m.chromosome)) return false;
      for (uint64_t k = 0; k < m.allele_count; ++k)
        visit.word(uint64_t(uint32_t(payload.alleles[m.alleles_begin + k])));
    }
  }
  return true;
}
}  // namespace

bool tree_sampler::sample_view(uint64_t seed, uint64_t id, sampled_tree_view& result,
                               const load_options& options, sampling_metrics& metrics,
                               error& err) const noexcept {
  metrics = {}; sampling_detail::timer total{metrics.total_ns};
  if (!source_ || !source_->finalized || !options.memory || !options.workers || options.workers > 256 ||
      result.memory_ || result.source_ || result.ready_ ||
      (options.storage != storage_backend::chain && options.storage != storage_backend::cdra) ||
      (options.genomes != genome_mode::copied && options.genomes != genome_mode::shared))
    return fail(err, errc::invalid_graph, 0, "sampling view requires a usable source, budget and fresh owner");
  sampling_detail::timer planning{metrics.plan_ns};
  const auto& source = *source_;
  const auto count = source.nodes.size(); uint64_t offsets{};
  if (!count || !checked_add(count, 1, offsets) ||
      !checked_mul(count, uint64_t{4} * sizeof(uint64_t), metrics.workspace_bytes))
    return fail(err, errc::overflow, 0, "sampling view topology bound overflow");
  result.memory_ = options.memory; result.source_ = &source;
  result.source_edges_ = source.edges.size(); result.seed_ = seed; result.logical_id_ = id;
  result.minimum_policy_ = minimum_policy(); result.policy_ = sampling_policy(); result.domain_ = sampling_domain();
  result.root_policy_ = root_policy();
  if (!result.pool_.initialize(*options.memory, options.storage, err) ||
      !result.nodes_.initialize(count, result.pool_, err) ||
      !result.edges_.initialize(count - 1, result.pool_, err) ||
      !result.remap_.initialize(count, result.pool_, err) ||
      !result.outgoing_.initialize(offsets, result.pool_, err)) return false;
  planned_ids nodes{result.nodes_, result.node_count_}, edges{result.edges_, result.edge_count_};
  if (!sampling_detail::select(source, seed, id, result.remap_, nodes, edges,
                               result.outgoing_, metrics, err,
                               minimum_ ? minimum_->costs_.data() : nullptr,
                               all_counts_ ? all_counts_->counts_.data() :
                                 minimum_ && sampling_policy() == minimum_sampling_policy::full_minimum_trees
                                   ? minimum_->counts_.data() :
                                 weight_minimum_ && sampling_policy() == minimum_sampling_policy::full_minimum_trees
                                   ? weight_minimum_->counts_.data() :
                                 rf_ && sampling_policy() == minimum_sampling_policy::full_minimum_trees
                                   ? rf_->counts_.data() : nullptr,
                               weight_minimum_ ? weight_minimum_->costs_.data() : nullptr,
                               rf_ ? rf_->contributions_.data() : nullptr,
                               rf_ ? rf_->costs_.data() : nullptr,
                               rf_ && rf_->objective_ == rf_sampling_objective::maximum_sum,
                               rf_ ? rf_->shift_sum_ : 0,root_policy() == mutation_record_root_policy::exclude_ua,
                               minimum_ && minimum_->objective() == mutation_record_objective::maximum)) return false;
  if (result.node_count_ > options.max_nodes || result.edge_count_ > options.max_edges)
    return fail(err, errc::resource_limit, 0, "sampling view selected node or edge limit exceeded");
  result.plan_ = sampling_detail::graph_shape(source, metrics);
  result.selection_ = metrics;
  result.ready_ = true;
  return true;
}

bool tree_sampler::verify_view(const sampled_tree_view& value, const load_options& options,
                               error& err, sampling_validation_metrics* statistics) const noexcept {
  sampling_validation_metrics local{};
  if (statistics) *statistics = {};
  auto& metrics = statistics ? *statistics : local;
  sampling_detail::timer total{metrics.total_ns};
  if (!source_ || !source_->finalized || !options.memory || !options.workers || options.workers > 256 ||
      !value.ready_ || value.source_ != source_ || value.remap_.size() != source_->nodes.size() ||
      value.source_edges_ != source_->edges.size() || !value.node_count_ ||
      value.node_count_ > value.nodes_.size() || value.edge_count_ != value.node_count_ - 1 ||
      value.edge_count_ > value.edges_.size() || value.outgoing_.size() != source_->nodes.size() + 1 ||
      value.nodes_[0] != source_->root)
    return fail(err, errc::invalid_graph, 0, "sampling view does not bind this frozen source");
  if (value.minimum_policy_ != minimum_policy() || value.policy_ != sampling_policy() ||
      value.domain_ != sampling_domain() || value.root_policy_ != root_policy())
    return fail(err, errc::invalid_graph, 0, "sampling view policy does not match this sampler");
  sampling_detail::timer embedding{metrics.embedding_ns};
  const auto& source = *source_;
  uint64_t source_leaves{};
  // Check BOTH directions of the map, including every omitted source leaf.
  for (uint64_t i = 0; i < source.nodes.size(); ++i) {
    const auto mapped = value.remap_[i];
    if (mapped != __UINT64_MAX__ && (mapped >= value.node_count_ || value.nodes_[mapped] != i))
      return fail(err, errc::invalid_graph, i, "sampling view inverse map changed");
    if (source.nodes[i].kind == node_kind::leaf) {
      ++source_leaves;
      if (mapped == __UINT64_MAX__) return fail(err, errc::invalid_graph, i, "sampling view omits a source runtime leaf");
    }
  }
  uint64_t state = value.seed_ ^ replay_mix(value.logical_id_ + 0x9e3779b97f4a7c15ULL);
  uint64_t next_edge{}, draws{}, examined{}, choice_groups{}, mutations{}, alleles{}, objective_mutations{};
  const bool counted = all_counts_ || sampling_policy() == minimum_sampling_policy::full_minimum_trees;
  const auto* counts = all_counts_ ? all_counts_->counts_.data() : weight_minimum_ ? weight_minimum_->counts_.data()
    : rf_ ? rf_->counts_.data() : minimum_ ? minimum_->counts_.data() : nullptr;
  replay_rf_sum selected_rf{rf_ ? rf_->shift_sum_ : 0};
  uint64_t signature = 0xcbf29ce484222325ULL;
  signature = (signature ^ source.root) * 0x100000001b3ULL;
  for (uint64_t i = 0; i < value.node_count_; ++i) {
    const auto source_id = value.nodes_[i];
    if (source_id >= source.nodes.size() || value.remap_[source_id] != i || value.outgoing_[i] != next_edge)
      return fail(err, errc::invalid_graph, i, "sampling view node/BFS adjacency changed");
    const auto& n = source.nodes[source_id];
    ++metrics.nodes;
    if (n.kind == node_kind::leaf) ++metrics.leaves;
    for (uint64_t begin = 0; begin < n.outgoing_count;) {
      const auto clade = source.edges[source.outgoing[n.outgoing_begin + begin]].clade;
      auto end = begin + 1;
      while (end < n.outgoing_count && source.edges[source.outgoing[n.outgoing_begin + end]].clade == clade) ++end;
      const auto alternatives = end - begin;
      examined += alternatives;
      uint64_t eligible = alternatives, best{};
      double weight_best{};
      int64_t rf_best{};
      // Independently replay the specified domain/count policy, rather than call
      // the production selector or treat a stored policy bit as its proof.
      if (minimum_) {
        eligible = 0;
        for (auto at = begin; at < end; ++at) {
          const auto edge_id = source.outgoing[n.outgoing_begin + at];
          const auto& edge = source.edges[edge_id];
          uint64_t candidate{};
          if (!checked_add(replay_record_cost(source,edge,root_policy()), minimum_->costs_[size_t(edge.child)], candidate))
            return fail(err, errc::overflow, edge_id, "sampling view record replay cost overflow");
          if (!eligible || (minimum_->objective() == mutation_record_objective::maximum ? candidate > best : candidate < best)) { best = candidate; eligible = 1; }
          else if (candidate == best) ++eligible;
        }
      } else if (weight_minimum_) {
        // Find the STRICT clade minimum before classifying tolerance ties;
        // updating an approximate best while counting would be order-dependent.
        for (auto at = begin; at < end; ++at) {
          const auto edge_id = source.outgoing[n.outgoing_begin + at];
          const auto& edge = source.edges[edge_id];
          const double candidate = double(edge.weight) + weight_minimum_->costs_[size_t(edge.child)];
          if (!__builtin_isfinite(candidate))
            return fail(err,errc::overflow,edge_id,"sampling view edge-weight replay cost is nonfinite");
          if (at == begin || candidate < weight_best) weight_best = candidate;
        }
        eligible = 0;
        for (auto at = begin; at < end; ++at) {
          const auto& edge = source.edges[source.outgoing[n.outgoing_begin + at]];
          const double candidate = double(edge.weight) + weight_minimum_->costs_[size_t(edge.child)];
          if (replay_weight_tie(candidate,weight_best)) ++eligible;
        }
      } else if (rf_) {
        eligible = 0;
        for (auto at = begin; at < end; ++at) {
          const auto edge_id = source.outgoing[n.outgoing_begin + at];
          const auto& edge = source.edges[edge_id];
          int64_t candidate{};
          if (!replay_rf_add(rf_->contributions_[size_t(edge.child)], rf_->costs_[size_t(edge.child)], candidate))
            return fail(err,errc::overflow,edge_id,"sampling view RF replay cost overflow");
          const bool better = rf_->objective_ == rf_sampling_objective::maximum_sum
            ? candidate > rf_best : candidate < rf_best;
          if (!eligible || better) { rf_best = candidate; eligible = 1; }
          else if (candidate == rf_best) ++eligible;
        }
      }
      if (eligible > 1) ++choice_groups;
      auto bound = eligible;
      if (counted && eligible > 1) {
        bound = 0;
        for (auto at = begin; at < end; ++at) {
          const auto edge_id = source.outgoing[n.outgoing_begin+at];
          const auto& edge = source.edges[edge_id]; uint64_t candidate{};
          if (minimum_) {
            if (!checked_add(replay_record_cost(source,edge,root_policy()),minimum_->costs_[size_t(edge.child)],candidate))
              return fail(err,errc::overflow,edge_id,"sampling view count replay cost overflow");
            if (candidate != best) continue;
          } else if (weight_minimum_) {
            const double cost = double(edge.weight) + weight_minimum_->costs_[size_t(edge.child)];
            if (!replay_weight_tie(cost,weight_best)) continue;
          } else if (rf_) {
            int64_t cost{};
            if (!replay_rf_add(rf_->contributions_[size_t(edge.child)], rf_->costs_[size_t(edge.child)], cost))
              return fail(err,errc::overflow,edge_id,"sampling view RF count replay cost overflow");
            if (cost != rf_best) continue;
          }
          const auto count = counts[size_t(edge.child)];
          if (!count) return fail(err,errc::invalid_graph,edge_id,"sampling view count replay has zero weight");
          if (!checked_add(bound,count,bound))
            return fail(err,errc::overflow,edge_id,"sampling view count replay sum overflow");
        }
      }
      auto rank = replay_choice(state, bound, draws);
      uint64_t expected_edge{};
      if (!minimum_ && !weight_minimum_ && !rf_ && !counted) expected_edge = source.outgoing[n.outgoing_begin + begin + rank];
      else {
        for (auto at = begin; at < end; ++at) {
          const auto edge_id = source.outgoing[n.outgoing_begin + at];
          const auto& edge = source.edges[edge_id];
          uint64_t candidate{};
          if (minimum_ && !checked_add(replay_record_cost(source,edge,root_policy()), minimum_->costs_[size_t(edge.child)], candidate))
            return fail(err, errc::overflow, edge_id, "sampling view record replay cost overflow");
          if (minimum_ && candidate != best) continue;
          if (weight_minimum_) {
            const double cost = double(edge.weight) + weight_minimum_->costs_[size_t(edge.child)];
            if (!replay_weight_tie(cost,weight_best)) continue;
          }
          if (rf_) {
            int64_t cost{};
            if (!replay_rf_add(rf_->contributions_[size_t(edge.child)], rf_->costs_[size_t(edge.child)], cost))
              return fail(err,errc::overflow,edge_id,"sampling view RF replay cost overflow");
            if (cost != rf_best) continue;
          }
          const auto width = counted ? counts[size_t(edge.child)] : uint64_t{1};
          if (!width) return fail(err,errc::invalid_graph,edge_id,"sampling view count replay has zero weight");
          if (rank < width) { expected_edge = edge_id; break; }
          rank -= width;
        }
      }
      if (next_edge >= value.edge_count_ || value.edges_[next_edge] >= source.edges.size() ||
          value.edges_[next_edge] != expected_edge)
        return fail(err, errc::invalid_graph, next_edge, "sampling view does not replay exact keyed clade choice");
      const auto& e = source.edges[value.edges_[next_edge]];
      if (e.parent != source_id || e.child >= source.nodes.size() ||
          value.remap_[e.child] != next_edge + 1 || value.nodes_[next_edge + 1] != e.child)
        return fail(err, errc::invalid_graph, next_edge, "sampling view selected endpoints/BFS child changed");
      if (weight_minimum_) {
        metrics.selected_edge_weight += double(e.weight);
        if (!__builtin_isfinite(metrics.selected_edge_weight))
          return fail(err,errc::overflow,next_edge,"sampling view selected edge-weight sum is nonfinite");
      }
      if (rf_) selected_rf.add(rf_->contributions_[size_t(e.child)]);
      signature = (signature ^ expected_edge) * 0x100000001b3ULL;
      if (!checked_add(mutations, e.mutation_count, mutations))
        return fail(err, errc::overflow, next_edge, "sampling view mutation count overflow");
      if (minimum_ && !checked_add(objective_mutations,replay_record_cost(source,e,root_policy()),objective_mutations))
        return fail(err,errc::overflow,next_edge,"sampling view objective record count overflow");
      for (uint64_t j = 0; j < e.mutation_count; ++j)
        if (!checked_add(alleles, source.mutations[e.mutation_begin + j].allele_count, alleles))
          return fail(err, errc::overflow, next_edge, "sampling view allele count overflow");
      ++next_edge; ++metrics.edges; ++metrics.clades; begin = end;
    }
    if (value.outgoing_[i + 1] != next_edge)
      return fail(err, errc::invalid_graph, i, "sampling view outgoing boundary changed");
  }
  if (rf_ && !selected_rf.result(metrics.selected_rf_sum))
    return fail(err,errc::overflow,0,"sampling view selected RF sum overflow");
  const auto& planned = value.selection_;
  if (next_edge != value.edge_count_ || metrics.leaves != source_leaves ||
      planned.selected_nodes != metrics.nodes || planned.selected_edges != metrics.edges ||
      planned.selected_mutations != mutations || planned.selected_alleles != alleles ||
      planned.selected_edge_weight != metrics.selected_edge_weight ||
      planned.selected_rf_sum != metrics.selected_rf_sum ||
      planned.clades != metrics.clades || planned.rng_draws != draws ||
      planned.choice_groups != choice_groups || planned.source_edges_examined != examined ||
      planned.selection_signature != signature)
    return fail(err, errc::invalid_graph, 0, "sampling view retained plan differs from exact projection");
  if (minimum_ && objective_mutations != minimum_->optimal_mutations())
    return fail(err, errc::invalid_graph, 0, "sampling view is not an optimal mutation-record source tree");
  if (rf_ && metrics.selected_rf_sum != rf_->optimal_sum())
    return fail(err,errc::invalid_graph,0,"sampling view is not an optimal RF source tree");
  return true;
}

bool tree_sampler::materialize_view(const sampled_tree_view& value, graph& result,
                                    const load_options& options, sampling_metrics& metrics,
                                    error& err) const noexcept {
  metrics = {}; sampling_detail::timer total{metrics.total_ns};
  if (!source_ || !source_->finalized || !value.ready_ || value.source_ != source_ ||
      !options.memory || !options.workers || options.workers > 256 || result.memory ||
      result.finalized || result.nodes.size() || result.edges.size())
    return fail(err, errc::invalid_graph, 0, "view materialization requires this source and a fresh graph");
  if (value.minimum_policy_ != minimum_policy() || value.policy_ != sampling_policy() ||
      value.domain_ != sampling_domain() || value.root_policy_ != root_policy())
    return fail(err, errc::invalid_graph, 0, "sampling view policy does not match this sampler");
  const auto& plan = value.selection_;
  metrics.selected_nodes = plan.selected_nodes; metrics.selected_edges = plan.selected_edges;
  metrics.selected_mutations = plan.selected_mutations; metrics.selected_alleles = plan.selected_alleles;
  metrics.clades = plan.clades; metrics.choice_groups = plan.choice_groups; metrics.rng_draws = plan.rng_draws;
  metrics.source_edges_examined = plan.source_edges_examined; metrics.selection_signature = plan.selection_signature;
  metrics.selected_edge_weight = plan.selected_edge_weight;
  metrics.selected_rf_sum = plan.selected_rf_sum;
  {
    sampling_detail::timer emitting{metrics.emit_ns};
    if (!sampling_detail::emit(*source_, value.nodes_, value.edges_, value.remap_,
                               value.plan_, result, options, metrics, err)) return false;
  }
  return sampling_detail::finalize(*source_, result, options, metrics, err);
}

bool consume_sample(const graph& value, sampling_consumer_metrics& metrics, error& err) noexcept {
  metrics = {}; sampling_detail::timer total{metrics.total_ns};
  if (!value.finalized || !value.memory || !value.nodes.size() || value.root != 0 ||
      value.edges.size() != value.nodes.size() - 1)
    return fail(err, errc::invalid_graph, 0, "sampling consumer requires a finalized owned sampled tree");
  return consume(owned_reader{value}, metrics, err);
}
bool consume_graph(const graph& value, sampling_consumer_metrics& metrics, error& err) noexcept {
  metrics = {}; sampling_detail::timer total{metrics.total_ns};
  if (!value.finalized || !value.memory || !value.nodes.size() || value.root >= value.nodes.size())
    return fail(err, errc::invalid_graph, 0, "graph consumer requires a finalized owned graph");
  return consume(owned_reader{value}, metrics, err);
}
bool consume_sample(const sampled_tree_view& value, sampling_consumer_metrics& metrics, error& err) noexcept {
  metrics = {}; sampling_detail::timer total{metrics.total_ns};
  if (!value.usable() || !value.source() || !value.source()->finalized || !value.node_count() ||
      value.edge_count() != value.node_count() - 1)
    return fail(err, errc::invalid_graph, 0, "sampling consumer requires a prepared source-backed view");
  return consume(view_reader{value}, metrics, err);
}
}  // namespace ogi_phylo
