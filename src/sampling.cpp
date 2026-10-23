#include <ogi_phylo/sampling.hpp>
#include "sampling_plan.hpp"

namespace ogi_phylo {
namespace {
constexpr uint64_t no_id = __UINT64_MAX__;

void add(uint64_t& value, uint64_t amount = 1) noexcept {
  value = amount > __UINT64_MAX__ - value ? __UINT64_MAX__ : value + amount;
}
struct timer {
  uint64_t& elapsed;
  uint64_t start{clock_ns()};
  ~timer() { add(elapsed, clock_ns() - start); }
};

bool same_text(const graph& left, text_ref a, const graph& right, text_ref b) noexcept {
  if (a.size != b.size || a.offset > left.strings.size() || a.size > left.strings.size() - a.offset ||
      b.offset > right.strings.size() || b.size > right.strings.size() - b.offset) return false;
  for (uint64_t i = 0; i < a.size; ++i)
    if (left.strings[a.offset + i] != right.strings[b.offset + i]) return false;
  return true;
}
bool same_weight(float left, float right) noexcept {
  uint32_t a{}, b{};
  memcpy(&a, &left, sizeof(a)); memcpy(&b, &right, sizeof(b));
  return a == b;
}
bool same_node_payload(const graph& source, const node& expected,
                       const graph& candidate, const node& actual) noexcept {
  if (expected.kind != actual.kind || expected.compat_sample_present != actual.compat_sample_present ||
      expected.sample_count != actual.sample_count || expected.annotation_count != actual.annotation_count ||
      !same_text(source, expected.label, candidate, actual.label) ||
      !same_text(source, expected.compat_sample, candidate, actual.compat_sample)) return false;
  for (uint64_t i = 0; i < expected.sample_count; ++i)
    if (!same_text(source, source.samples[expected.samples_begin + i],
                   candidate, candidate.samples[actual.samples_begin + i])) return false;
  for (uint64_t i = 0; i < expected.annotation_count; ++i)
    if (!same_text(source, source.annotations[expected.annotations_begin + i],
                   candidate, candidate.annotations[actual.annotations_begin + i])) return false;
  return true;
}
bool same_mutation_payload(const graph& source, const mutation& expected,
                           const graph& candidate, const mutation& actual) noexcept {
  if (expected.position != actual.position || expected.parent != actual.parent ||
      expected.reference != actual.reference || expected.has_reference != actual.has_reference ||
      expected.allele_count != actual.allele_count ||
      !same_text(source, expected.chromosome, candidate, actual.chromosome)) return false;
  for (uint64_t i = 0; i < expected.allele_count; ++i)
    if (source.alleles[expected.alleles_begin + i] != candidate.alleles[actual.alleles_begin + i]) return false;
  return true;
}

}  // namespace

bool tree_sampler::initialize(const graph& source, const load_options& options, error& err) noexcept {
  if (source_) return fail(err, errc::invalid_graph, 0, "tree sampler initialized twice");
  minimum_ = nullptr;
  if (!options.memory || !options.workers || options.workers > 256)
    return fail(err, errc::resource_limit, 0, "invalid sampling memory or worker budget");
  if (source.nodes.size() > uint64_t(__INT64_MAX__) || source.edges.size() > uint64_t(__INT64_MAX__) ||
      source.nodes.size() > __SIZE_MAX__ || source.edges.size() > __SIZE_MAX__)
    return fail(err, errc::overflow, 0, "sampling source runtime ID range overflow");
  // finalized alone proves neither leaf-set semantics nor genome consistency.
  // This exact check is serial and happens once, before publishing the sampler.
  if (!validate_semantics(source, options, err)) return false;
  source_ = &source; minimum_ = nullptr;
  return true;
}

bool tree_sampler::initialize(const minimum_mutation_plan& plan, error& err) noexcept {
  err = {};
  if (source_) return fail(err, errc::invalid_graph, 0, "tree sampler initialized twice");
  minimum_ = nullptr;
  if (!plan.source_ || !plan.source_->finalized || !plan.memory_ ||
      plan.costs_.size() != plan.source_->nodes.size() ||
      (plan.policy_ == minimum_sampling_policy::full_minimum_trees &&
        (plan.counts_.size() != plan.source_->nodes.size() || !plan.counts_[size_t(plan.source_->root)])))
    return fail(err, errc::invalid_graph, 0, "tree sampler needs a prepared minimum-mutation plan");
  source_ = plan.source_; minimum_ = &plan;
  return true;
}

bool tree_sampler::sample(uint64_t seed, uint64_t logical_sample_id, graph& result,
                          const load_options& options, sampling_metrics& metrics,
                          error& err) const noexcept {
  metrics = {};
  timer total{metrics.total_ns};
  if (!source_ || !source_->finalized || !options.memory || !options.workers || options.workers > 256 ||
      result.memory || result.finalized || result.nodes.size() || result.edges.size())
    return fail(err, errc::invalid_graph, 0, "sampling requires a usable source, private budget and fresh graph");
  const auto& source = *source_;
  buffer<uint64_t> remap{*options.memory, true};
  buffer<uint64_t> selected_nodes{*options.memory, true};
  buffer<uint64_t> selected_edges{*options.memory, true};
  graph_plan plan{};
  {
    timer planning{metrics.plan_ns};
    const auto source_nodes = size_t(source.nodes.size());
    // A selected tree can contain no more than the source's runtime nodes and
    // one fewer edge. Reserve these explicit bounds before the first choice.
    const auto prepared = remap.resize(source_nodes, err) && selected_nodes.reserve(source_nodes, err) &&
      selected_edges.reserve(source_nodes ? source_nodes - 1 : 0, err);
    uint64_t slots{};
    if (!checked_add(uint64_t(remap.capacity()), uint64_t(selected_nodes.capacity()), slots) ||
        !checked_add(slots, uint64_t(selected_edges.capacity()), slots) ||
        !checked_mul(slots, sizeof(uint64_t), metrics.workspace_bytes))
      return fail(err, errc::overflow, 0, "sampling workspace size overflow");
    if (!prepared) return false; // Report any successfully acquired prefix too.
    sampling_detail::discard_offsets offsets{};
    if (!sampling_detail::select(source, seed, logical_sample_id, remap,
                                 selected_nodes, selected_edges, offsets, metrics, err,
                                 minimum_ ? minimum_->costs_.data() : nullptr,
                                 minimum_ ? minimum_->counts_.data() : nullptr)) return false;
    plan = sampling_detail::graph_shape(source, metrics);
    uint64_t payload_bytes{};
    if (!sampling_detail::payload_size(plan, payload_bytes, err)) return false;
  }
  {
    timer emitted{metrics.emit_ns};
    if (!sampling_detail::emit(source, selected_nodes, selected_edges, remap,
                               plan, result, options, metrics, err)) return false;
    // No selection array is needed by transfer or finalization. In particular,
    // the dense genome-transfer map does not overlap this selection workspace.
    remap = buffer<uint64_t>{*options.memory, true};
    selected_nodes = buffer<uint64_t>{*options.memory, true};
    selected_edges = buffer<uint64_t>{*options.memory, true};
  }
  return sampling_detail::finalize(source, result, options, metrics, err);
}

bool tree_sampler::verify(const graph& candidate, const load_options& options, error& err,
                          sampling_validation_metrics* statistics) const noexcept {
  sampling_validation_metrics local{};
  if (statistics) *statistics = {};
  auto& metrics = statistics ? *statistics : local;
  timer total{metrics.total_ns};
  if (!source_ || !source_->finalized || !options.memory || !options.workers || options.workers > 256)
    return fail(err, errc::invalid_graph, 0, "sampling verification needs a usable source and private budget");
  const auto& source = *source_;
  validation_metrics semantics{};
  {
    timer semantic_checks{metrics.semantics_ns};
    if (!validate_semantics(candidate, options, err, &semantics)) return false;
  }
  timer embedding{metrics.embedding_ns};
  if (!semantics.tree_fast_path || candidate.edges.size() != candidate.nodes.size() - 1 ||
      candidate.root >= candidate.nodes.size() || candidate.nodes[candidate.root].source_id != int64_t(source.root) ||
      candidate.format != source.format || candidate.newick.size ||
      !same_text(source, source.reference_id, candidate, candidate.reference_id) ||
      !same_text(source, source.reference_sequence, candidate, candidate.reference_sequence))
    return fail(err, errc::invalid_graph, 0, "sample is not an embedded tree with the source reference");
  buffer<uint64_t> remap{*options.memory, true};
  buffer<uint8_t> seen_edges{*options.memory, true};
  if (!remap.resize(size_t(source.nodes.size()), err) || !seen_edges.resize(size_t(source.edges.size()), err)) return false;
  for (auto& id : remap) id = no_id;
  for (uint64_t i = 0; i < candidate.nodes.size(); ++i) {
    const auto& actual = candidate.nodes[i];
    if (actual.source_id < 0 || uint64_t(actual.source_id) >= source.nodes.size())
      return fail(err, errc::invalid_graph, i, "sample node provenance is outside the source");
    const auto id = uint64_t(actual.source_id);
    const auto& expected = source.nodes[id];
    if (remap[size_t(id)] != no_id || !same_node_payload(source, expected, candidate, actual))
      return fail(err, errc::invalid_graph, id, "sample repeats a source node or changes its payload");
    remap[size_t(id)] = i;
    int order{};
    if (!source.genome_storage.compare(expected.genome, candidate.genome_storage, actual.genome, order, err, &metrics.genome)) return false;
    if (order) return fail(err, errc::invalid_graph, id, "sample changes a source node genome");
    add(metrics.nodes);
    if (actual.kind == node_kind::leaf) add(metrics.leaves);
  }
  uint64_t selected_mutations{};
  for (uint64_t i = 0; i < candidate.edges.size(); ++i) {
    const auto& actual = candidate.edges[i];
    if (actual.source_id < 0 || uint64_t(actual.source_id) >= source.edges.size())
      return fail(err, errc::invalid_graph, i, "sample edge provenance is outside the source");
    const auto id = uint64_t(actual.source_id);
    const auto& expected = source.edges[id];
    if (seen_edges[size_t(id)] || remap[size_t(expected.parent)] != actual.parent ||
        remap[size_t(expected.child)] != actual.child || actual.clade != expected.clade ||
        !same_weight(expected.weight, actual.weight) || actual.mutation_count != expected.mutation_count)
      return fail(err, errc::invalid_graph, id, "sample edge changes source identity, endpoints, clade or weight");
    seen_edges[size_t(id)] = 1;
    for (uint64_t j = 0; j < actual.mutation_count; ++j)
      if (!same_mutation_payload(source, source.mutations[expected.mutation_begin + j],
                                 candidate, candidate.mutations[actual.mutation_begin + j]))
        return fail(err, errc::invalid_graph, id, "sample edge changes source mutation payload");
    if (minimum_ && !checked_add(selected_mutations, actual.mutation_count, selected_mutations))
      return fail(err, errc::overflow, id, "minimum-mutation selected record sum overflow");
    add(metrics.edges);
  }
  for (uint64_t id = 0; id < source.nodes.size(); ++id) {
    const auto& expected = source.nodes[id];
    if (expected.kind == node_kind::leaf && remap[size_t(id)] == no_id)
      return fail(err, errc::invalid_graph, id, "sample omits a source runtime leaf");
    if (remap[size_t(id)] == no_id) continue;
    const auto& actual = candidate.nodes[remap[size_t(id)]];
    uint64_t groups{};
    for (uint64_t begin = 0; begin < expected.outgoing_count;) {
      const auto clade = source.edges[source.outgoing[expected.outgoing_begin + begin]].clade;
      if (groups >= actual.outgoing_count ||
          candidate.edges[candidate.outgoing[actual.outgoing_begin + groups]].clade != clade)
        return fail(err, errc::invalid_graph, id, "sample omits a reached source clade");
      auto end = begin + 1;
      while (end < expected.outgoing_count && source.edges[source.outgoing[expected.outgoing_begin + end]].clade == clade) ++end;
      ++groups; add(metrics.clades); begin = end;
    }
    if (groups != actual.outgoing_count)
      return fail(err, errc::invalid_graph, id, "sample does not choose exactly one source edge per clade");
  }
  if (minimum_ && selected_mutations != minimum_->minimum_mutations())
    return fail(err, errc::invalid_graph, 0, "sample is not a minimum-mutation source tree");
  return true;
}

}  // namespace ogi_phylo
