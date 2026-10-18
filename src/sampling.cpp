#include <ogi_phylo/sampling.hpp>
#include "genome_transfer.hpp"
#include "graph_internal.hpp"

namespace ogi_phylo {
namespace {
constexpr uint64_t no_id = __UINT64_MAX__;
constexpr uint64_t splitmix_increment = 0x9e3779b97f4a7c15ULL;
constexpr uint64_t signature_offset = 0xcbf29ce484222325ULL;
constexpr uint64_t signature_prime = 0x100000001b3ULL;

void add(uint64_t& value, uint64_t amount = 1) noexcept {
  value = amount > __UINT64_MAX__ - value ? __UINT64_MAX__ : value + amount;
}
struct timer {
  uint64_t& elapsed;
  uint64_t start{clock_ns()};
  ~timer() { add(elapsed, clock_ns() - start); }
};

// The reproducibility contract is deliberately independent of libstdc++ RNGs.
// mix is the SplitMix64 output permutation, using modulo-2^64 arithmetic.
// state starts at seed ^ mix(logical_id + increment). Each raw draw first adds
// increment and then applies mix. For bound>1, values below (-bound)%bound are
// rejected before taking value%bound; singleton groups consume NO raw draw.
// Every raw draw, including rejections, contributes to rng_draws.
uint64_t mix(uint64_t value) noexcept {
  value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
  value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
  return value ^ (value >> 31);
}
uint64_t choice(uint64_t& state, uint64_t bound, sampling_metrics& metrics) noexcept {
  if (bound == 1) return 0;
  const auto threshold = (uint64_t{0} - bound) % bound;
  for (;;) {
    state += splitmix_increment;
    const auto value = mix(state);
    add(metrics.rng_draws);
    if (value >= threshold) return value % bound;
  }
}
void signature(uint64_t& value, uint64_t id) noexcept {
  value = (value ^ id) * signature_prime;
}
bool add_payload(uint64_t count, uint64_t size, uint64_t& bytes, error& err) noexcept {
  uint64_t amount{};
  if (!checked_mul(count, size, amount) || !checked_add(bytes, amount, bytes))
    return fail(err, errc::overflow, 0, "sampling payload size overflow");
  return true;
}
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

// Release even an unsuccessful transfer's temporary map before returning.
// The session remains alive through seeded finalization, but no borrowed map
// or store pointer is retained by the independently owned output.
struct transfer_cleanup {
  snapshot_detail::shared_genome_transfer& transfer;
  sampling_metrics& metrics;
  ~transfer_cleanup() {
    timer timed{metrics.genome_ns};
    transfer.release_workspace();
  }
};
}  // namespace

bool tree_sampler::initialize(const graph& source, const load_options& options, error& err) noexcept {
  if (source_) return fail(err, errc::invalid_graph, 0, "tree sampler initialized twice");
  if (!options.memory || !options.workers || options.workers > 256)
    return fail(err, errc::resource_limit, 0, "invalid sampling memory or worker budget");
  if (source.nodes.size() > uint64_t(__INT64_MAX__) || source.edges.size() > uint64_t(__INT64_MAX__) ||
      source.nodes.size() > __SIZE_MAX__ || source.edges.size() > __SIZE_MAX__)
    return fail(err, errc::overflow, 0, "sampling source runtime ID range overflow");
  // finalized alone proves neither leaf-set semantics nor genome consistency.
  // This exact check is serial and happens once, before publishing the sampler.
  if (!validate_semantics(source, options, err)) return false;
  source_ = &source;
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
  uint64_t payload_bytes{};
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
    for (auto& id : remap) id = no_id;
    if (source.root >= source.nodes.size())
      return fail(err, errc::invalid_graph, source.root, "sampling source root changed");
    if (!selected_nodes.push(source.root, err)) return false;
    remap[size_t(source.root)] = 0;
    metrics.selected_nodes = 1;
    metrics.selection_signature = signature_offset;
    signature(metrics.selection_signature, source.root);
    auto state = seed ^ mix(logical_sample_id + splitmix_increment);
    // Breadth-first node visitation; each parent scans finalized ascending
    // clade groups and appends its chosen children in that same order.
    for (size_t head = 0; head < selected_nodes.size(); ++head) {
      const auto parent = selected_nodes[head];
      const auto& n = source.nodes[parent];
      for (uint64_t begin = 0; begin < n.outgoing_count;) {
        const auto clade = source.edges[source.outgoing[n.outgoing_begin + begin]].clade;
        auto end = begin + 1;
        while (end < n.outgoing_count && source.edges[source.outgoing[n.outgoing_begin + end]].clade == clade) ++end;
        const auto count = end - begin;
        add(metrics.clades); add(metrics.source_edges_examined, count);
        if (count > 1) add(metrics.choice_groups);
        const auto edge_id = source.outgoing[n.outgoing_begin + begin + choice(state, count, metrics)];
        const auto& e = source.edges[edge_id];
        if (e.parent != parent || e.child >= source.nodes.size() || remap[size_t(e.child)] != no_id)
          return fail(err, errc::invalid_graph, edge_id, "sampling selected a repeated or invalid source child");
        if (selected_nodes.size() == source_nodes || selected_edges.size() >= source_nodes - 1)
          return fail(err, errc::invalid_graph, edge_id, "sampling selection exceeds source node bound");
        remap[size_t(e.child)] = uint64_t(selected_nodes.size());
        if (!selected_nodes.push(e.child, err) || !selected_edges.push(edge_id, err)) return false;
        metrics.selected_nodes = uint64_t(selected_nodes.size());
        metrics.selected_edges = uint64_t(selected_edges.size());
        signature(metrics.selection_signature, edge_id);
        if (!checked_add(metrics.selected_mutations, e.mutation_count, metrics.selected_mutations))
          return fail(err, errc::overflow, edge_id, "sampling mutation count overflow");
        for (uint64_t j = 0; j < e.mutation_count; ++j)
          if (!checked_add(metrics.selected_alleles, source.mutations[e.mutation_begin + j].allele_count,
                           metrics.selected_alleles))
            return fail(err, errc::overflow, edge_id, "sampling allele count overflow");
        begin = end;
      }
    }
    plan = {.nodes = metrics.selected_nodes, .edges = metrics.selected_edges,
      .mutations = metrics.selected_mutations, .alleles = metrics.selected_alleles,
      .strings = source.strings.size(), .samples = source.samples.size(), .annotations = source.annotations.size()};
    if (!add_payload(plan.nodes, sizeof(node), payload_bytes, err) ||
        !add_payload(plan.edges, sizeof(edge), payload_bytes, err) ||
        !add_payload(plan.mutations, sizeof(mutation), payload_bytes, err) ||
        !add_payload(plan.alleles, sizeof(int32_t), payload_bytes, err) ||
        !add_payload(plan.strings, sizeof(uint8_t), payload_bytes, err) ||
        !add_payload(plan.samples, sizeof(text_ref), payload_bytes, err) ||
        !add_payload(plan.annotations, sizeof(text_ref), payload_bytes, err)) return false;
  }
  {
    timer emitted{metrics.emit_ns};
    if (!result.initialize(plan, options, err)) return false;
    result.format = source.format;
    result.reference_id = source.reference_id;
    result.reference_sequence = source.reference_sequence;
    result.newick = {}; // A retained source tree string cannot describe this selection.
    for (uint64_t i = 0; i < plan.strings; ++i) result.strings[i] = source.strings[i];
    for (uint64_t i = 0; i < plan.samples; ++i) result.samples[i] = source.samples[i];
    for (uint64_t i = 0; i < plan.annotations; ++i) result.annotations[i] = source.annotations[i];
    for (uint64_t i = 0; i < plan.nodes; ++i) {
      auto& target = result.nodes[i];
      target = source.nodes[selected_nodes[size_t(i)]];
      target.source_id = int64_t(selected_nodes[size_t(i)]);
      target.genome = {};
      target.incoming_begin = target.incoming_count = target.outgoing_begin = target.outgoing_count = 0;
    }
    uint64_t mutation_offset{}, allele_offset{};
    for (uint64_t i = 0; i < plan.edges; ++i) {
      const auto source_id = selected_edges[size_t(i)];
      const auto& old = source.edges[source_id];
      auto& target = result.edges[i];
      target = old;
      target.source_id = int64_t(source_id);
      target.parent = remap[size_t(old.parent)]; target.child = remap[size_t(old.child)];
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
    // No selection array is needed by transfer or finalization. In particular,
    // the dense genome-transfer map does not overlap this selection workspace.
    remap = buffer<uint64_t>{*options.memory, true};
    selected_nodes = buffer<uint64_t>{*options.memory, true};
    selected_edges = buffer<uint64_t>{*options.memory, true};
  }
  if (source.genome_storage.mode() == genome_mode::shared && result.genome_storage.mode() == genome_mode::shared) {
    snapshot_detail::shared_genome_transfer transfer{};
    transfer_cleanup cleanup{transfer, metrics};
    {
      timer imported{metrics.genome_ns};
      const auto prepared = transfer.prepare(source.genome_storage, result.genome_storage, err);
      if (transfer.metrics().map_bytes > metrics.workspace_bytes) metrics.workspace_bytes = transfer.metrics().map_bytes;
      if (!prepared) return false;
      for (uint64_t i = 0; i < result.nodes.size(); ++i) {
        const auto source_id = uint64_t(result.nodes[i].source_id);
        if (!transfer.import(source.nodes[source_id].genome, result.nodes[i].genome, err)) return false;
      }
    }
    timer finalized{metrics.finalize_ns};
    if (!snapshot_detail::finalize_shared_snapshot(result, options, transfer, err)) return false;
  } else {
    timer finalized{metrics.finalize_ns};
    if (!finalize_graph(result, options, err)) return false;
  }
  return true;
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
  return true;
}

}  // namespace ogi_phylo
