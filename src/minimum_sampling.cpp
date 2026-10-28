#include <ogi_phylo/sampling.hpp>

namespace ogi_phylo {
namespace {
uint64_t record_cost(const graph& source, const edge& value, mutation_record_root_policy policy) noexcept {
  return policy == mutation_record_root_policy::exclude_ua && value.parent == source.root ? 0 : value.mutation_count;
}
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
struct weight_preparation_observer {
  minimum_edge_weight_report& report;
  const memory_budget* memory;
  const error& problem;
  uint64_t start{clock_ns()};
  ~weight_preparation_observer() {
    report.total_ns = clock_ns()-start; report.problem = problem.code;
    report.problem_offset = problem.offset;
    if (memory) {
      report.budget_current_bytes = memory->current(); report.budget_peak_bytes = memory->peak();
    }
  }
};
bool weight_tie(double value, double best) noexcept {
  const auto magnitude = best < 0 ? -best : best;
  return value <= best + (1e-10 + 1e-10*(magnitude > 1 ? magnitude : 1));
}
} // namespace

bool mutation_record_plan::initialize(const graph& source, const load_options& options,
                                       minimum_mutation_report& report, error& err,
                                       ogi::stop_token stop) noexcept {
  return initialize(source,options,minimum_sampling_policy::local_edges,report,err,stop);
}
bool mutation_record_plan::initialize(const graph& source, const load_options& options,
                                       minimum_sampling_policy policy, minimum_mutation_report& report,
                                       error& err, ogi::stop_token stop) noexcept {
  return initialize(source,options,policy,
      policy==minimum_sampling_policy::full_minimum_trees
        ?tree_count_scope::minimum:tree_count_scope::none,report,err,stop);
}
bool mutation_record_plan::initialize(const graph& source, const load_options& options,
                                       minimum_sampling_policy policy, tree_count_scope scope,
                                       minimum_mutation_report& report, error& err,
                                       ogi::stop_token stop) noexcept {
  return initialize(source,options,mutation_record_root_policy::include_ua,policy,scope,report,err,stop);
}
bool mutation_record_plan::initialize(const graph& source, const load_options& options,
    mutation_record_root_policy root_policy, minimum_mutation_report& report, error& err,
    ogi::stop_token stop) noexcept {
  return initialize(source,options,root_policy,minimum_sampling_policy::local_edges,report,err,stop);
}
bool mutation_record_plan::initialize(const graph& source, const load_options& options,
    mutation_record_root_policy root_policy, minimum_sampling_policy policy,
    minimum_mutation_report& report, error& err, ogi::stop_token stop) noexcept {
  return initialize(source,options,root_policy,policy,policy == minimum_sampling_policy::full_minimum_trees
    ? tree_count_scope::minimum : tree_count_scope::none,report,err,stop);
}
bool mutation_record_plan::initialize(const graph& source, const load_options& options,
    mutation_record_root_policy root_policy, minimum_sampling_policy policy, tree_count_scope scope,
    minimum_mutation_report& report, error& err, ogi::stop_token stop) noexcept {
  return initialize(source,options,mutation_record_objective::minimum,root_policy,policy,scope,report,err,stop);
}
bool mutation_record_plan::initialize(const graph& source, const load_options& options,
    mutation_record_objective objective, mutation_record_root_policy root_policy,
    minimum_sampling_policy policy, tree_count_scope scope,
    mutation_record_report& report, error& err, ogi::stop_token stop) noexcept {
  if (objective != mutation_record_objective::minimum && objective != mutation_record_objective::maximum)
    return fail(err,errc::invalid_graph,0,"invalid mutation-record objective");
  if (objective == mutation_record_objective::maximum && scope == tree_count_scope::all)
    return fail(err,errc::invalid_graph,0,"maximum record costs do not support ALL tree counts");
  if (root_policy != mutation_record_root_policy::include_ua && root_policy != mutation_record_root_policy::exclude_ua)
    return fail(err,errc::invalid_graph,0,"invalid mutation-record root policy");
  if (root_policy == mutation_record_root_policy::exclude_ua && scope == tree_count_scope::all)
    return fail(err,errc::invalid_graph,0,"exclude-UA record costs do not support ALL tree counts");
  if (policy != minimum_sampling_policy::local_edges && policy != minimum_sampling_policy::full_minimum_trees)
    return fail(err,errc::invalid_graph,0,"invalid record sampling policy");
  if (!((scope==tree_count_scope::none&&policy==minimum_sampling_policy::local_edges)||
        (scope==tree_count_scope::minimum&&policy==minimum_sampling_policy::full_minimum_trees)||
        (scope==tree_count_scope::all&&policy==minimum_sampling_policy::local_edges)))
    return fail(err,errc::invalid_graph,0,"tree count scope does not match record sampling policy");
  report = {}; err = {};
  report.policy = policy;
  report.count_scope = scope;
  report.root_policy = root_policy;
  report.objective = objective;
  const auto better = [objective](uint64_t a, uint64_t b) noexcept {
    return objective == mutation_record_objective::maximum ? a > b : a < b;
  };
  preparation_observer observed{report, options.memory, err};
  if (source_)
    return fail(err, errc::invalid_graph, 0, "mutation-record plan initialized twice");
  if (!options.memory || !options.workers || options.workers > 256)
    return fail(err, errc::resource_limit, 0, "invalid mutation-record preparation budget");
  if (source.nodes.size() > uint64_t(__INT64_MAX__) ||
      source.edges.size() > uint64_t(__INT64_MAX__) ||
      source.nodes.size() > __SIZE_MAX__ || source.edges.size() > __SIZE_MAX__)
    return fail(err, errc::overflow, 0, "mutation-record source runtime ID range overflow");
  report.source_nodes = source.nodes.size(); report.source_edges = source.edges.size();
  report.attempted = true;
  const auto cancelled = [&]() noexcept {
    if (!stop.stop_requested()) return false;
    report.cancelled = true;
    fail(err, errc::unsupported, 0, "mutation-record preparation cancelled at a synchronous boundary");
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
      return fail(err, errc::overflow, 0, "mutation-record table byte count overflow");
    for (uint64_t remaining = source.topological.size(); remaining; --remaining) {
      if (cancelled()) return false;
      const auto id = source.topological[remaining - 1];
      const auto& node = source.nodes[id];
      ++report.dp_nodes;
      uint64_t total{}, including_ua{};
      for (uint64_t begin = 0; begin < node.outgoing_count;) {
        const auto clade = source.edges[source.outgoing[node.outgoing_begin + begin]].clade;
        auto end = begin + 1;
        while (end < node.outgoing_count &&
               source.edges[source.outgoing[node.outgoing_begin + end]].clade == clade) ++end;
        ++report.dp_clades;
        uint64_t minimum{}, full_minimum{};
        bool first = true;
        for (auto at = begin; at < end; ++at) {
          const auto edge_id = source.outgoing[node.outgoing_begin + at];
          const auto& edge = source.edges[edge_id];
          ++report.dp_edges;
          uint64_t cost{};
          if (!checked_add(record_cost(source,edge,root_policy), candidate[size_t(edge.child)], cost))
            return fail(err, errc::overflow, edge_id, "mutation-record edge cost overflow");
          if (id == source.root) {
            uint64_t full_cost{};
            if (!checked_add(edge.mutation_count,candidate[size_t(edge.child)],full_cost))
              return fail(err,errc::overflow,edge_id,"full-UA optimal-record edge cost overflow");
            if (first || better(full_cost,full_minimum)) full_minimum = full_cost;
          }
          if (first || better(cost,minimum)) minimum = cost;
          first = false;
        }
        if (!checked_add(total, minimum, total))
          return fail(err, errc::overflow, id, "mutation-record clade sum overflow");
        if (id == source.root && !checked_add(including_ua,full_minimum,including_ua))
          return fail(err,errc::overflow,id,"full-UA optimal-record clade sum overflow");
        begin = end;
      }
      candidate[size_t(id)] = total;
      if (id == source.root) {
        report.optimal_mutations_including_ua = including_ua;
        if (objective == mutation_record_objective::minimum) report.minimum_mutations_including_ua = including_ua;
      }
    }
  }
  if (cancelled()) return false;
  buffer<uint64_t> counted{*options.memory};
  if (scope == tree_count_scope::minimum) {
    phase_timer counting{report.count_ns};
    if (!counted.resize(size_t(source.nodes.size()),err) ||
        !checked_mul(counted.capacity(),sizeof(uint64_t),report.count_payload_bytes)) {
      if (err.code == errc::none) fail(err,errc::overflow,0,"optimal-tree count table byte count overflow");
      return false;
    }
    for (auto& count : counted) count = 0;
    counted[size_t(source.root)] = 1;
    // The count table itself holds temporary marks. Never count a subtree
    // excluded by every root-optimal selection: its multiplicity is irrelevant.
    for (uint64_t at = 0; at < source.topological.size(); ++at) {
      if (cancelled()) return false;
      const auto id = source.topological[at];
      if (!counted[size_t(id)]) continue;
      ++report.count_mark_nodes;
      const auto& node = source.nodes[id];
      for (uint64_t begin = 0; begin < node.outgoing_count;) {
        const auto clade = source.edges[source.outgoing[node.outgoing_begin+begin]].clade;
        auto end = begin+1;
        while (end < node.outgoing_count && source.edges[source.outgoing[node.outgoing_begin+end]].clade == clade) ++end;
        uint64_t minimum{}; bool first = true;
        for (auto edge_at = begin; edge_at < end; ++edge_at) {
          const auto edge_id = source.outgoing[node.outgoing_begin+edge_at];
          const auto& edge = source.edges[edge_id]; uint64_t cost{};
          ++report.count_mark_edges;
          if (!checked_add(record_cost(source,edge,root_policy),candidate[size_t(edge.child)],cost))
            return fail(err,errc::overflow,edge_id,"optimal-tree mark edge cost overflow");
          if (first || better(cost,minimum)) { minimum = cost; first = false; }
        }
        for (auto edge_at = begin; edge_at < end; ++edge_at) {
          const auto edge_id = source.outgoing[node.outgoing_begin+edge_at];
          const auto& edge = source.edges[edge_id]; uint64_t cost{};
          ++report.count_mark_edges;
          if (!checked_add(record_cost(source,edge,root_policy),candidate[size_t(edge.child)],cost))
            return fail(err,errc::overflow,edge_id,"optimal-tree mark edge cost overflow");
          if (cost == minimum) counted[size_t(edge.child)] = 1;
        }
        begin = end;
      }
    }
    for (uint64_t remaining = source.topological.size(); remaining; --remaining) {
      if (cancelled()) return false;
      const auto id = source.topological[remaining-1];
      if (!counted[size_t(id)]) continue;
      ++report.count_nodes;
      const auto& node = source.nodes[id]; uint64_t product{1};
      for (uint64_t begin = 0; begin < node.outgoing_count;) {
        const auto clade = source.edges[source.outgoing[node.outgoing_begin+begin]].clade;
        auto end = begin+1;
        while (end < node.outgoing_count && source.edges[source.outgoing[node.outgoing_begin+end]].clade == clade) ++end;
        ++report.count_clades;
        uint64_t minimum{}, sum{}; bool first = true;
        for (auto edge_at = begin; edge_at < end; ++edge_at) {
          const auto edge_id = source.outgoing[node.outgoing_begin+edge_at];
          const auto& edge = source.edges[edge_id]; uint64_t cost{};
          ++report.count_edges;
          if (!checked_add(record_cost(source,edge,root_policy),candidate[size_t(edge.child)],cost))
            return fail(err,errc::overflow,edge_id,"optimal-tree count edge cost overflow");
          if (first || better(cost,minimum)) { minimum = cost; first = false; }
        }
        for (auto edge_at = begin; edge_at < end; ++edge_at) {
          const auto edge_id = source.outgoing[node.outgoing_begin+edge_at];
          const auto& edge = source.edges[edge_id]; uint64_t cost{};
          ++report.count_edges;
          if (!checked_add(record_cost(source,edge,root_policy),candidate[size_t(edge.child)],cost))
            return fail(err,errc::overflow,edge_id,"optimal-tree count edge cost overflow");
          if (cost != minimum) continue;
          const auto weight = counted[size_t(edge.child)];
          if (!weight) return fail(err,errc::invalid_graph,edge_id,"optimal-tree count missed an optimal child");
          if (!checked_add(sum,weight,sum))
            return fail(err,errc::overflow,edge_id,"optimal-tree clade count overflow");
        }
        if (!checked_mul(product,sum,product))
          return fail(err,errc::overflow,id,"optimal-tree product count overflow");
        begin = end;
      }
      counted[size_t(id)] = product;
    }
    if (cancelled()) return false;
    report.optimal_trees = counted[size_t(source.root)];
  } else if (scope == tree_count_scope::all) {
    phase_timer counting{report.count_ns};
    if (!counted.resize(size_t(source.nodes.size()),err) ||
        !checked_mul(counted.capacity(),sizeof(uint64_t),report.count_payload_bytes)) {
      if (err.code == errc::none) fail(err,errc::overflow,0,"all-tree count table byte count overflow");
      return false;
    }
    for (auto& count : counted) count = 0;
    counted[size_t(source.root)] = 1;
    // Reuse the count table as marks, including every root-reachable physical
    // family regardless of cost. Unreachable multiplicities are not sampled.
    for (uint64_t at = 0; at < source.topological.size(); ++at) {
      if (cancelled()) return false;
      const auto id = source.topological[at];
      if (!counted[size_t(id)]) continue;
      ++report.count_mark_nodes;
      const auto& node = source.nodes[id];
      for (uint64_t edge_at = 0; edge_at < node.outgoing_count; ++edge_at) {
        const auto edge_id = source.outgoing[node.outgoing_begin+edge_at];
        ++report.count_mark_edges;
        counted[size_t(source.edges[edge_id].child)] = 1;
      }
    }
    for (uint64_t remaining = source.topological.size(); remaining; --remaining) {
      if (cancelled()) return false;
      const auto id = source.topological[remaining-1];
      if (!counted[size_t(id)]) continue;
      ++report.count_nodes;
      const auto& node = source.nodes[id];
      uint64_t product{1};
      for (uint64_t begin = 0; begin < node.outgoing_count;) {
        const auto clade = source.edges[source.outgoing[node.outgoing_begin+begin]].clade;
        auto end = begin+1;
        while (end < node.outgoing_count &&
               source.edges[source.outgoing[node.outgoing_begin+end]].clade == clade) ++end;
        ++report.count_clades;
        uint64_t sum{};
        for (auto edge_at = begin; edge_at < end; ++edge_at) {
          const auto edge_id = source.outgoing[node.outgoing_begin+edge_at];
          const auto weight = counted[size_t(source.edges[edge_id].child)];
          ++report.count_edges;
          if (!weight)
            return fail(err,errc::invalid_graph,edge_id,"all-tree count missed a reachable child");
          if (!checked_add(sum,weight,sum))
            return fail(err,errc::overflow,edge_id,"all-tree clade count overflow");
        }
        if (!checked_mul(product,sum,product))
          return fail(err,errc::overflow,id,"all-tree product count overflow");
        begin = end;
      }
      counted[size_t(id)] = product;
    }
    if (cancelled()) return false;
    report.all_trees = counted[size_t(source.root)];
  }
  report.optimal_mutations = candidate[size_t(source.root)];
  if (objective == mutation_record_objective::minimum) {
    report.minimum_mutations = report.optimal_mutations;
    report.minimum_mutations_including_ua = report.optimal_mutations_including_ua;
    report.minimum_trees = report.optimal_trees;
  }
  costs_ = static_cast<buffer<uint64_t>&&>(candidate);
  counts_ = static_cast<buffer<uint64_t>&&>(counted); policy_ = policy; count_scope_ = scope; root_policy_ = root_policy;
  optimal_including_ua_ = report.optimal_mutations_including_ua; objective_ = objective;
  source_ = &source; memory_ = options.memory;
  report.payload_bytes = payload_bytes;
  report.prepared = true;
  return true;
}

bool minimum_edge_weight_plan::initialize(const graph& source, const load_options& options,
    minimum_edge_weight_report& report, error& err, ogi::stop_token stop) noexcept {
  return initialize(source,options,minimum_sampling_policy::local_edges,report,err,stop);
}
bool minimum_edge_weight_plan::initialize(const graph& source, const load_options& options,
    minimum_sampling_policy policy, minimum_edge_weight_report& report, error& err,
    ogi::stop_token stop) noexcept {
  if (policy != minimum_sampling_policy::local_edges && policy != minimum_sampling_policy::full_minimum_trees)
    return fail(err,errc::invalid_graph,0,"invalid minimum edge-weight sampling policy");
  report = {}; err = {}; report.policy = policy;
  weight_preparation_observer observed{report,options.memory,err};
  if (source_) return fail(err,errc::invalid_graph,0,"minimum edge-weight plan initialized twice");
  if (!options.memory || !options.workers || options.workers > 256)
    return fail(err,errc::resource_limit,0,"invalid minimum edge-weight preparation budget");
  if (source.nodes.size() > uint64_t(__INT64_MAX__) || source.edges.size() > uint64_t(__INT64_MAX__) ||
      source.nodes.size() > __SIZE_MAX__ || source.edges.size() > __SIZE_MAX__)
    return fail(err,errc::overflow,0,"minimum edge-weight source runtime ID range overflow");
  report.source_nodes = source.nodes.size(); report.source_edges = source.edges.size();
  report.attempted = true;
  const auto cancelled = [&]() noexcept {
    if (!stop.stop_requested()) return false;
    report.cancelled = true;
    fail(err,errc::unsupported,0,"minimum edge-weight preparation cancelled at a synchronous boundary");
    return true;
  };
  if (cancelled()) return false;
  {
    phase_timer validation{report.validation_ns};
    if (!validate_semantics(source,options,err)) return false;
  }
  if (cancelled()) return false;
  // Validate ALL physical weights before allocating/publishing a cost table.
  // Even irrelevant alternatives must have defined finite objective values.
  for (uint64_t e = 0; e < source.edges.size(); ++e) {
    if (cancelled()) return false;
    if (!__builtin_isfinite(source.edges[e].weight))
      return fail(err,errc::invalid_graph,e,"minimum edge-weight source has a nonfinite weight");
  }
  buffer<double> candidate{*options.memory};
  buffer<uint64_t> counted{*options.memory};
  {
    phase_timer dynamic_program{report.dp_ns};
    if (!candidate.resize(size_t(source.nodes.size()),err) ||
        !checked_mul(candidate.capacity(),sizeof(double),report.payload_bytes)) {
      if (err.code == errc::none) fail(err,errc::overflow,0,"minimum edge-weight table byte count overflow");
      return false;
    }
    for (uint64_t remaining = source.topological.size(); remaining; --remaining) {
      if (cancelled()) return false;
      const auto id = source.topological[remaining-1]; const auto& node = source.nodes[id];
      ++report.dp_nodes; double total{};
      for (uint64_t begin = 0; begin < node.outgoing_count;) {
        const auto clade = source.edges[source.outgoing[node.outgoing_begin+begin]].clade;
        auto end = begin+1;
        while (end < node.outgoing_count && source.edges[source.outgoing[node.outgoing_begin+end]].clade == clade) ++end;
        ++report.dp_clades; double best{}; bool first = true;
        for (auto at = begin; at < end; ++at) {
          const auto edge_id = source.outgoing[node.outgoing_begin+at]; const auto& edge = source.edges[edge_id];
          const auto cost = double(edge.weight)+candidate[size_t(edge.child)]; ++report.dp_edges;
          if (!__builtin_isfinite(cost)) return fail(err,errc::overflow,edge_id,"minimum edge-weight edge cost overflow");
          if (first || cost < best) { best = cost; first = false; }
        }
        total += best;
        if (!__builtin_isfinite(total)) return fail(err,errc::overflow,id,"minimum edge-weight clade sum overflow");
        begin = end;
      }
      candidate[size_t(id)] = total;
    }
  }
  if (cancelled()) return false;
  if (policy == minimum_sampling_policy::full_minimum_trees) {
    phase_timer counting{report.count_ns};
    if (!counted.resize(size_t(source.nodes.size()),err) ||
        !checked_mul(counted.capacity(),sizeof(uint64_t),report.count_payload_bytes)) {
      if (err.code == errc::none) fail(err,errc::overflow,0,"minimum edge-weight count table byte count overflow");
      return false;
    }
    counted[size_t(source.root)] = 1;
    // Reuse counts as root-reachable marks, following LOCAL tolerance ties.
    for (uint64_t at = 0; at < source.topological.size(); ++at) {
      if (cancelled()) return false;
      const auto id = source.topological[at]; if (!counted[size_t(id)]) continue;
      ++report.count_mark_nodes; const auto& node = source.nodes[id];
      for (uint64_t begin = 0; begin < node.outgoing_count;) {
        const auto clade = source.edges[source.outgoing[node.outgoing_begin+begin]].clade;
        auto end = begin+1;
        while (end < node.outgoing_count && source.edges[source.outgoing[node.outgoing_begin+end]].clade == clade) ++end;
        double best{}; bool first = true;
        for (auto e = begin; e < end; ++e) {
          const auto& edge = source.edges[source.outgoing[node.outgoing_begin+e]];
          const auto cost = double(edge.weight)+candidate[size_t(edge.child)]; ++report.count_mark_edges;
          if (first || cost < best) { best = cost; first = false; }
        }
        for (auto e = begin; e < end; ++e) {
          const auto& edge = source.edges[source.outgoing[node.outgoing_begin+e]]; ++report.count_mark_edges;
          if (weight_tie(double(edge.weight)+candidate[size_t(edge.child)],best)) counted[size_t(edge.child)] = 1;
        }
        begin = end;
      }
    }
    for (uint64_t remaining = source.topological.size(); remaining; --remaining) {
      if (cancelled()) return false;
      const auto id = source.topological[remaining-1]; if (!counted[size_t(id)]) continue;
      ++report.count_nodes; const auto& node = source.nodes[id]; uint64_t product{1};
      for (uint64_t begin = 0; begin < node.outgoing_count;) {
        const auto clade = source.edges[source.outgoing[node.outgoing_begin+begin]].clade;
        auto end = begin+1;
        while (end < node.outgoing_count && source.edges[source.outgoing[node.outgoing_begin+end]].clade == clade) ++end;
        ++report.count_clades; double best{}; bool first = true;
        for (auto e = begin; e < end; ++e) {
          const auto& edge = source.edges[source.outgoing[node.outgoing_begin+e]];
          const auto cost = double(edge.weight)+candidate[size_t(edge.child)]; ++report.count_edges;
          if (first || cost < best) { best = cost; first = false; }
        }
        uint64_t sum{};
        for (auto e = begin; e < end; ++e) {
          const auto edge_id = source.outgoing[node.outgoing_begin+e]; const auto& edge = source.edges[edge_id];
          ++report.count_edges;
          if (!weight_tie(double(edge.weight)+candidate[size_t(edge.child)],best)) continue;
          const auto count = counted[size_t(edge.child)];
          if (!count) return fail(err,errc::invalid_graph,edge_id,"minimum edge-weight count missed an eligible child");
          if (!checked_add(sum,count,sum)) return fail(err,errc::overflow,edge_id,"minimum edge-weight clade count overflow");
        }
        if (!checked_mul(product,sum,product)) return fail(err,errc::overflow,id,"minimum edge-weight product count overflow");
        begin = end;
      }
      counted[size_t(id)] = product;
    }
    if (cancelled()) return false;
    report.minimum_trees = counted[size_t(source.root)];
  }
  report.minimum_weight = candidate[size_t(source.root)];
  costs_ = static_cast<buffer<double>&&>(candidate); counts_ = static_cast<buffer<uint64_t>&&>(counted);
  policy_ = policy; source_ = &source; memory_ = options.memory;
  report.prepared = true; return true;
}
} // namespace ogi_phylo
