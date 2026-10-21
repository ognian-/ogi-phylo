#include <ogi_phylo/sampling.hpp>

namespace ogi_phylo {
namespace {
struct preparation_observer {
  minimum_mutation_report& report;
  const memory_budget* memory;
  const error& problem;
  uint64_t start{clock_ns()};
  ~preparation_observer() {
    report.total_ns = clock_ns() - start;
    report.problem = problem.code;
    report.problem_offset = problem.offset;
    if (memory) {
      report.budget_current_bytes = memory->current();
      report.budget_peak_bytes = memory->peak();
    }
  }
};
struct phase_timer {
  uint64_t& elapsed;
  uint64_t start{clock_ns()};
  ~phase_timer() { elapsed = clock_ns() - start; }
};
} // namespace

bool minimum_mutation_plan::initialize(const graph& source, const load_options& options,
                                       minimum_mutation_report& report, error& err,
                                       ogi::stop_token stop) noexcept {
  report = {}; err = {};
  preparation_observer observed{report, options.memory, err};
  if (source_)
    return fail(err, errc::invalid_graph, 0, "minimum-mutation plan initialized twice");
  if (!options.memory || !options.workers || options.workers > 256)
    return fail(err, errc::resource_limit, 0, "invalid minimum-mutation preparation budget");
  if (source.nodes.size() > uint64_t(__INT64_MAX__) ||
      source.edges.size() > uint64_t(__INT64_MAX__) ||
      source.nodes.size() > __SIZE_MAX__ || source.edges.size() > __SIZE_MAX__)
    return fail(err, errc::overflow, 0, "minimum-mutation source runtime ID range overflow");
  report.source_nodes = source.nodes.size(); report.source_edges = source.edges.size();
  report.attempted = true;
  const auto cancelled = [&]() noexcept {
    if (!stop.stop_requested()) return false;
    report.cancelled = true;
    fail(err, errc::unsupported, 0, "minimum-mutation preparation cancelled at a synchronous boundary");
    return true;
  };
  if (cancelled()) return false;
  {
    phase_timer validation{report.validation_ns};
    if (!validate_semantics(source, options, err)) return false;
  }
  if (cancelled()) return false;

  // Publish neither the borrowed source nor the owned table until complete.
  // This local candidate retires before the final owning-budget observation.
  buffer<uint64_t> candidate{*options.memory};
  uint64_t payload_bytes{};
  {
    phase_timer dynamic_program{report.dp_ns};
    if (!candidate.resize(size_t(source.nodes.size()), err)) return false;
    if (!checked_mul(candidate.capacity(), sizeof(uint64_t), payload_bytes))
      return fail(err, errc::overflow, 0, "minimum-mutation table byte count overflow");
    for (uint64_t remaining = source.topological.size(); remaining; --remaining) {
      if (cancelled()) return false;
      const auto id = source.topological[remaining - 1];
      const auto& node = source.nodes[id];
      ++report.dp_nodes;
      uint64_t total{};
      for (uint64_t begin = 0; begin < node.outgoing_count;) {
        const auto clade = source.edges[source.outgoing[node.outgoing_begin + begin]].clade;
        auto end = begin + 1;
        while (end < node.outgoing_count &&
               source.edges[source.outgoing[node.outgoing_begin + end]].clade == clade) ++end;
        ++report.dp_clades;
        uint64_t minimum{};
        bool first = true;
        for (auto at = begin; at < end; ++at) {
          const auto edge_id = source.outgoing[node.outgoing_begin + at];
          const auto& edge = source.edges[edge_id];
          ++report.dp_edges;
          uint64_t cost{};
          if (!checked_add(edge.mutation_count, candidate[size_t(edge.child)], cost))
            return fail(err, errc::overflow, edge_id, "minimum-mutation edge cost overflow");
          if (first || cost < minimum) { minimum = cost; first = false; }
        }
        if (!checked_add(total, minimum, total))
          return fail(err, errc::overflow, id, "minimum-mutation clade sum overflow");
        begin = end;
      }
      candidate[size_t(id)] = total;
    }
  }
  if (cancelled()) return false;
  report.minimum_mutations = candidate[size_t(source.root)];
  costs_ = static_cast<buffer<uint64_t>&&>(candidate);
  source_ = &source; memory_ = options.memory;
  report.payload_bytes = payload_bytes;
  report.prepared = true;
  return true;
}
} // namespace ogi_phylo
