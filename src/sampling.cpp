#include <ogi_phylo/sampling.hpp>
#include <ogi/ranges.hpp>
#include <ogi/type_traits.hpp>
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
  if (!a.size) return true;
  const auto left_text = ogi::range{left.strings.iter_at(a.offset), left.strings.iter_at(a.offset + a.size)};
  const auto right_text = ogi::range{right.strings.iter_at(b.offset), right.strings.iter_at(b.offset + b.size)};
  return ogi::equal(left_text, right_text);
}
bool same_weight(float left, float right) noexcept {
  return ogi::bit_cast<uint32_t>(left) == ogi::bit_cast<uint32_t>(right);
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
template<class Report>
struct trim_observer {
  Report& report;
  const error& problem;
  uint64_t& nested_total;
  const memory_budget* memory{};
  uint64_t started{clock_ns()};
  ~trim_observer() {
    report.total_ns = nested_total = clock_ns()-started;
    if (memory) {
      report.budget_current_bytes = memory->current(); report.budget_peak_bytes = memory->peak();
    }
    if (!report.complete) { report.problem = problem.code; report.problem_offset = problem.offset; }
  }
};
bool trim_options(const graph& source, const memory_budget* preparation, const load_options& requested,
                  load_options& effective, error& err) noexcept {
  if (!requested.memory || requested.memory == source.memory || requested.memory == preparation ||
      !requested.workers || requested.workers > 256 || !requested.max_nodes || !requested.max_edges ||
      (requested.storage != storage_backend::chain && requested.storage != storage_backend::cdra) ||
      (requested.genomes != genome_mode::copied && requested.genomes != genome_mode::shared))
    return fail(err,errc::invalid_graph,0,"optimal DAG trim needs a distinct private budget and valid graph options");
  const auto boundary = requested.root_boundary;
  if (boundary.storage || boundary.genome.id || boundary.genome.count) {
    if (!boundary.storage) return fail(err,errc::invalid_graph,0,"optimal DAG trim boundary needs its owning store");
    int order{};
    if (!source.genome_storage.compare(source.nodes[source.root].genome,*boundary.storage,boundary.genome,order,err)) return false;
    if (order) return fail(err,errc::unsupported,0,"optimal DAG trim cannot replace the source UA boundary");
  }
  effective = requested;
  effective.root_boundary = {&source.genome_storage,source.nodes[source.root].genome};
  return true;
}

template<class Cost,class Report,class Calculate,class Metadata>
bool trim_impl(const graph* source_,const memory_budget* memory_,size_t cost_count,
    graph& result,const load_options& requested,Report& report,error& err,ogi::stop_token stop,
    bool maximize,Calculate calculate,Metadata metadata) noexcept {
  const auto copied = requested; report = {}; err = {};
  trim_observer observed{report,err,report.projection.total_ns};
  if (!source_ || !source_->finalized || !source_->memory || !memory_ ||
      source_->root >= source_->nodes.size() || cost_count != source_->nodes.size())
    return fail(err,errc::invalid_graph,0,"optimal DAG trim needs a prepared immutable cost plan");
  if (&result == source_ || result.memory || result.finalized || result.nodes.size() || result.edges.size() ||
      result.mutations.size() || result.alleles.size() || result.strings.size() || result.samples.size() || result.annotations.size())
    return fail(err,errc::invalid_graph,0,"optimal DAG trim needs a fresh output graph");
  const auto& source = *source_; load_options options{};
  if (!trim_options(source,memory_,copied,options,err)) return false;
  uint64_t slots{}, bytes{};
  if (source.nodes.size() > uint64_t(__INT64_MAX__) || source.edges.size() > uint64_t(__INT64_MAX__) ||
      source.nodes.size() > __SIZE_MAX__ || source.edges.size() > __SIZE_MAX__ ||
      !checked_mul(source.nodes.size(),2,slots) || !checked_add(slots,source.edges.size(),slots) ||
      !checked_mul(slots,sizeof(uint64_t),bytes) || bytes > __SIZE_MAX__)
    return fail(err,errc::overflow,0,"optimal DAG trim source/index plan overflows");
  report.attempted = true; report.source_nodes = source.nodes.size(); report.source_edges = source.edges.size();
  metadata(report); observed.memory = options.memory;
  const auto cancelled = [&]() noexcept {
    if (!stop.stop_requested()) return false;
    report.cancelled = true; fail(err,errc::unsupported,0,"optimal DAG trim cancelled at a synchronous boundary"); return true;
  };
  if (cancelled()) return false;
  return [&]() noexcept {
    auto& metrics = report.projection;
    buffer<uint64_t> remap{*options.memory,true}, nodes{*options.memory,true}, edges{*options.memory,true};
    graph_plan shape{};
    {
      timer planning{metrics.plan_ns};
      const bool reserved = remap.resize(size_t(source.nodes.size()),err) &&
        nodes.reserve(size_t(source.nodes.size()),err) && edges.reserve(size_t(source.edges.size()),err);
      if (!checked_add(remap.capacity(),nodes.capacity(),slots) || !checked_add(slots,edges.capacity(),slots) ||
          !checked_mul(slots,sizeof(uint64_t),metrics.workspace_bytes))
        return fail(err,errc::overflow,0,"optimal DAG trim workspace overflows");
      if (!reserved) return false;
      for (auto& id : remap) id = no_id;
      if (!nodes.push(source.root,err)) return false;
      remap[size_t(source.root)] = 0; metrics.selected_nodes = 1;
      for (size_t head = 0; head < nodes.size(); ++head) {
        if (cancelled()) return false;
        const auto id = nodes[head]; const auto& node = source.nodes[id];
        for (uint64_t begin = 0; begin < node.outgoing_count;) {
          const auto clade = source.edges[source.outgoing[node.outgoing_begin+begin]].clade;
          auto end = begin+1;
          while (end < node.outgoing_count && source.edges[source.outgoing[node.outgoing_begin+end]].clade == clade) ++end;
          add(metrics.clades); add(metrics.source_edges_examined,end-begin);
          Cost best{}; bool first = true;
          for (auto at = begin; at < end; ++at) {
            const auto edge_id = source.outgoing[node.outgoing_begin+at];
            Cost cost{};
            if (!calculate(edge_id,cost,err)) return false;
            if (first || (maximize ? cost > best : cost < best)) { best = cost; first = false; }
          }
          for (auto at = begin; at < end; ++at) {
            const auto edge_id = source.outgoing[node.outgoing_begin+at]; const auto& edge = source.edges[edge_id];
            Cost cost{};
            if (!calculate(edge_id,cost,err)) return false;
            if (cost != best) continue;
            if (remap[size_t(edge.child)] == no_id) {
              remap[size_t(edge.child)] = nodes.size();
              if (!nodes.push(edge.child,err)) return false;
              metrics.selected_nodes = nodes.size();
            }
            if (!edges.push(edge_id,err)) return false;
            metrics.selected_edges = edges.size();
            if (!checked_add(metrics.selected_mutations,edge.mutation_count,metrics.selected_mutations))
              return fail(err,errc::overflow,edge_id,"optimal DAG trim retained record sum overflows");
            for (uint64_t k = 0; k < edge.mutation_count; ++k)
              if (!checked_add(metrics.selected_alleles,source.mutations[edge.mutation_begin+k].allele_count,metrics.selected_alleles))
                return fail(err,errc::overflow,edge_id,"optimal DAG trim retained allele sum overflows");
          }
          begin = end;
        }
      }
      if (metrics.selected_nodes > options.max_nodes || metrics.selected_edges > options.max_edges)
        return fail(err,errc::resource_limit,0,"optimal DAG trim exceeds output node/edge caps");
      shape = sampling_detail::graph_shape(source,metrics);
      if (!sampling_detail::payload_size(shape,bytes,err) || cancelled()) return false;
    }
    {
      timer emission{metrics.emit_ns};
      if (!sampling_detail::emit(source,nodes,edges,remap,shape,result,options,metrics,err)) return false;
      remap = buffer<uint64_t>{*options.memory,true}; nodes = buffer<uint64_t>{*options.memory,true};
      edges = buffer<uint64_t>{*options.memory,true};
    }
    if (cancelled() || !sampling_detail::finalize(source,result,options,metrics,err) || cancelled()) return false;
    report.complete = true; return true;
  }();
}

template<class Cost,class Report,class Calculate,class Metadata>
bool verify_trim_impl(const graph* source_,const memory_budget* memory_,size_t cost_count,
    const graph& candidate,const load_options& requested,Report& report,error& err,ogi::stop_token stop,
    bool maximize,Calculate calculate,Metadata metadata) noexcept {
  const auto copied = requested; report = {}; err = {};
  trim_observer observed{report,err,report.validation.total_ns};
  if (!source_ || !source_->finalized || !source_->memory || !memory_ ||
      source_->root >= source_->nodes.size() || cost_count != source_->nodes.size())
    return fail(err,errc::invalid_graph,0,"optimal DAG verification needs a prepared immutable cost plan");
  const auto& source = *source_; load_options options{};
  if (!trim_options(source,memory_,copied,options,err)) return false;
  if (!candidate.finalized || !candidate.memory || options.memory == candidate.memory ||
      candidate.root >= candidate.nodes.size())
    return fail(err,errc::invalid_graph,0,"optimal DAG verification needs a finalized candidate and distinct scratch budget");
  if (candidate.nodes.size() > options.max_nodes || candidate.edges.size() > options.max_edges)
    return fail(err,errc::resource_limit,0,"optimal DAG verification candidate exceeds node/edge caps");
  uint64_t bytes{};
  if (source.nodes.size() > uint64_t(__INT64_MAX__) || source.edges.size() > uint64_t(__INT64_MAX__) ||
      source.nodes.size() > __SIZE_MAX__ || source.edges.size() > __SIZE_MAX__ ||
      !checked_mul(source.nodes.size(),sizeof(uint64_t)+sizeof(uint8_t),bytes) ||
      !checked_add(bytes,source.edges.size(),bytes) || bytes > __SIZE_MAX__)
    return fail(err,errc::overflow,0,"optimal DAG verification source/index plan overflows");
  report.attempted = true; report.source_nodes = source.nodes.size(); report.source_edges = source.edges.size();
  metadata(report); observed.memory = options.memory;
  const auto cancelled = [&]() noexcept {
    if (!stop.stop_requested()) return false;
    report.cancelled = true; fail(err,errc::unsupported,0,"optimal DAG verification cancelled at a synchronous boundary"); return true;
  };
  if (cancelled()) return false;
  return [&]() noexcept {
    auto& metrics = report.validation;
    {
      timer semantic_checks{metrics.semantics_ns};
      if (!validate_semantics(candidate,options,err)) return false;
    }
    if (cancelled()) return false;
    timer embedding{metrics.embedding_ns};
    if (candidate.nodes[candidate.root].source_id != int64_t(source.root) || candidate.format != source.format ||
        candidate.newick.size || candidate.strings.size() != source.strings.size() ||
        candidate.samples.size() != source.samples.size() || candidate.annotations.size() != source.annotations.size() ||
        !same_text(source,source.reference_id,candidate,candidate.reference_id) ||
        !same_text(source,source.reference_sequence,candidate,candidate.reference_sequence))
      return fail(err,errc::invalid_graph,0,"optimal DAG changes source reference/text tables or root provenance");
    for (uint64_t i = 0; i < source.strings.size(); ++i)
      if (source.strings[i] != candidate.strings[i])
        return fail(err,errc::invalid_graph,i,"optimal DAG changes copied source text bytes");
    for (uint64_t i = 0; i < source.samples.size(); ++i)
      if (!same_text(source,source.samples[i],candidate,candidate.samples[i]))
        return fail(err,errc::invalid_graph,i,"optimal DAG changes copied source sample entries");
    for (uint64_t i = 0; i < source.annotations.size(); ++i)
      if (!same_text(source,source.annotations[i],candidate,candidate.annotations[i]))
        return fail(err,errc::invalid_graph,i,"optimal DAG changes copied source annotations");
    buffer<uint64_t> remap{*options.memory,true};
    buffer<uint8_t> seen_edges{*options.memory,true}, reached{*options.memory,true};
    const bool reserved = remap.resize(size_t(source.nodes.size()),err) &&
      seen_edges.resize(size_t(source.edges.size()),err) && reached.resize(size_t(source.nodes.size()),err);
    if (!checked_mul(remap.capacity(),sizeof(uint64_t),report.workspace_bytes) ||
        !checked_add(report.workspace_bytes,seen_edges.capacity(),report.workspace_bytes) ||
        !checked_add(report.workspace_bytes,reached.capacity(),report.workspace_bytes))
      return fail(err,errc::overflow,0,"optimal DAG verification workspace overflows");
    if (!reserved) return false;
    for (auto& id : remap) id = no_id;
    for (auto& flag : seen_edges) flag = 0;
    for (auto& flag : reached) flag = 0;
    for (uint64_t i = 0; i < candidate.nodes.size(); ++i) {
      if (cancelled()) return false;
      const auto& actual = candidate.nodes[i];
      if (actual.source_id < 0 || uint64_t(actual.source_id) >= source.nodes.size())
        return fail(err,errc::invalid_graph,i,"optimal DAG node provenance is outside the source");
      const auto id = uint64_t(actual.source_id); const auto& expected = source.nodes[id];
      if (remap[size_t(id)] != no_id || !same_node_payload(source,expected,candidate,actual))
        return fail(err,errc::invalid_graph,id,"optimal DAG repeats a source node or changes its payload");
      remap[size_t(id)] = i; int order{};
      if (!source.genome_storage.compare(expected.genome,candidate.genome_storage,actual.genome,order,err,&metrics.genome)) return false;
      if (order) return fail(err,errc::invalid_graph,id,"optimal DAG changes a source node genome");
      add(metrics.nodes); if (actual.kind == node_kind::leaf) add(metrics.leaves);
    }
    uint64_t mutation_offset{}, allele_offset{};
    for (uint64_t i = 0; i < candidate.edges.size(); ++i) {
      if (cancelled()) return false;
      const auto& actual = candidate.edges[i];
      if (actual.source_id < 0 || uint64_t(actual.source_id) >= source.edges.size())
        return fail(err,errc::invalid_graph,i,"optimal DAG edge provenance is outside the source");
      const auto id = uint64_t(actual.source_id); const auto& expected = source.edges[id];
      if (seen_edges[size_t(id)] || remap[size_t(expected.parent)] != actual.parent ||
          remap[size_t(expected.child)] != actual.child || actual.clade != expected.clade ||
          !same_weight(expected.weight,actual.weight) || actual.mutation_count != expected.mutation_count ||
          actual.mutation_begin != mutation_offset)
        return fail(err,errc::invalid_graph,id,"optimal DAG changes source edge identity, endpoints, clade, weight or record layout");
      seen_edges[size_t(id)] = 1;
      for (uint64_t k = 0; k < actual.mutation_count; ++k) {
        const auto& original = source.mutations[expected.mutation_begin+k];
        const auto& copied_mutation = candidate.mutations[actual.mutation_begin+k];
        if (copied_mutation.alleles_begin != allele_offset || !same_mutation_payload(source,original,candidate,copied_mutation))
          return fail(err,errc::invalid_graph,id,"optimal DAG changes source mutation/allele payload or layout");
        if (!checked_add(allele_offset,original.allele_count,allele_offset))
          return fail(err,errc::overflow,id,"optimal DAG verification allele sum overflows");
      }
      if (!checked_add(mutation_offset,expected.mutation_count,mutation_offset))
        return fail(err,errc::overflow,id,"optimal DAG verification record sum overflows");
      add(metrics.edges);
    }
    if (mutation_offset != candidate.mutations.size() || allele_offset != candidate.alleles.size())
      return fail(err,errc::invalid_graph,0,"optimal DAG has extra or missing union mutation/allele records");
    // Independently propagate reachability in SOURCE topological order. Every
    // reached clade must contain ALL and ONLY edges attaining its exact minimum.
    reached[size_t(source.root)] = 1;
    for (uint64_t order = 0; order < source.topological.size(); ++order) {
      if (cancelled()) return false;
      const auto id = source.topological[order]; const auto& node = source.nodes[id];
      if (!reached[size_t(id)]) {
        if (remap[size_t(id)] != no_id)
          return fail(err,errc::invalid_graph,id,"optimal DAG includes a root-unreachable source node");
        continue;
      }
      if (remap[size_t(id)] == no_id) return fail(err,errc::invalid_graph,id,"optimal DAG omits a root-reachable optimal node");
      for (uint64_t begin = 0; begin < node.outgoing_count;) {
        const auto clade = source.edges[source.outgoing[node.outgoing_begin+begin]].clade;
        auto end = begin+1;
        while (end < node.outgoing_count && source.edges[source.outgoing[node.outgoing_begin+end]].clade == clade) ++end;
        add(metrics.clades); add(report.source_edges_examined,end-begin);
        Cost best{}; bool first = true;
        for (auto at = begin; at < end; ++at) {
          const auto edge_id = source.outgoing[node.outgoing_begin+at]; Cost cost{};
          if (!calculate(edge_id,cost,err)) return false;
          if (first || (maximize ? cost > best : cost < best)) { best = cost; first = false; }
        }
        for (auto at = begin; at < end; ++at) {
          const auto edge_id = source.outgoing[node.outgoing_begin+at]; const auto& edge = source.edges[edge_id]; Cost cost{};
          if (!calculate(edge_id,cost,err)) return false;
          const bool eligible = cost == best;
          if (bool(seen_edges[size_t(edge_id)]) != eligible)
            return fail(err,errc::invalid_graph,edge_id,"optimal DAG omits a tied optimal edge or retains a nonoptimal edge");
          if (eligible) reached[size_t(edge.child)] = 1;
        }
        begin = end;
      }
    }
    if (cancelled()) return false;
    report.complete = true; return true;
  }();
}

} // namespace

bool mutation_record_plan::trim(graph& result,const load_options& requested,
    minimum_trim_report& report,error& err,ogi::stop_token stop) const noexcept {
  const auto calculate=[&](uint64_t id,uint64_t& cost,error& problem) noexcept {
    const auto& edge=source_->edges[id];
    return checked_add(sampling_detail::record_cost(*source_,edge,root_policy_==mutation_record_root_policy::exclude_ua),costs_[size_t(edge.child)],cost)
      || fail(problem,errc::overflow,id,"optimal DAG record edge cost overflow");
  };
  const auto metadata=[&](minimum_trim_report& r) noexcept {
    r.minimum_mutations=minimum_mutations();r.root_policy=root_policy_;r.objective=objective_;r.optimal_mutations=optimal_mutations();
  };
  return trim_impl<uint64_t>(source_,memory_,costs_.size(),result,requested,report,err,stop,
    objective_==mutation_record_objective::maximum,calculate,metadata);
}
bool mutation_record_plan::verify_trim(const graph& result,const load_options& requested,
    minimum_trim_validation_report& report,error& err,ogi::stop_token stop) const noexcept {
  const auto calculate=[&](uint64_t id,uint64_t& cost,error& problem) noexcept {
    const auto& edge=source_->edges[id];
    return checked_add(sampling_detail::record_cost(*source_,edge,root_policy_==mutation_record_root_policy::exclude_ua),costs_[size_t(edge.child)],cost)
      || fail(problem,errc::overflow,id,"optimal DAG record edge cost overflow");
  };
  const auto metadata=[&](minimum_trim_validation_report& r) noexcept {
    r.minimum_mutations=minimum_mutations();r.root_policy=root_policy_;r.objective=objective_;r.optimal_mutations=optimal_mutations();
  };
  return verify_trim_impl<uint64_t>(source_,memory_,costs_.size(),result,requested,report,err,stop,
    objective_==mutation_record_objective::maximum,calculate,metadata);
}
bool rf_sampling_plan::trim(graph& result,const load_options& requested,
    rf_trim_report& report,error& err,ogi::stop_token stop) const noexcept {
  const auto calculate=[&](uint64_t id,int64_t& cost,error& problem) noexcept {
    const auto child=source_->edges[id].child;
    return sampling_detail::rf_add(contributions_[size_t(child)],costs_[size_t(child)],cost)
      || fail(problem,errc::overflow,id,"optimal DAG RF edge cost overflow");
  };
  const auto metadata=[&](rf_trim_report& r) noexcept {r.objective=objective_;r.optimal_rf_sum=optimal_sum();};
  return trim_impl<int64_t>(source_,memory_,contributions_.size()==costs_.size()?costs_.size():0,
    result,requested,report,err,stop,objective_==rf_sampling_objective::maximum_sum,calculate,metadata);
}
bool rf_sampling_plan::verify_trim(const graph& result,const load_options& requested,
    rf_trim_validation_report& report,error& err,ogi::stop_token stop) const noexcept {
  const auto calculate=[&](uint64_t id,int64_t& cost,error& problem) noexcept {
    const auto child=source_->edges[id].child;
    return sampling_detail::rf_add(contributions_[size_t(child)],costs_[size_t(child)],cost)
      || fail(problem,errc::overflow,id,"optimal DAG RF edge cost overflow");
  };
  const auto metadata=[&](rf_trim_validation_report& r) noexcept {r.objective=objective_;r.optimal_rf_sum=optimal_sum();};
  return verify_trim_impl<int64_t>(source_,memory_,contributions_.size()==costs_.size()?costs_.size():0,
    result,requested,report,err,stop,objective_==rf_sampling_objective::maximum_sum,calculate,metadata);
}

bool tree_sampler::initialize(const graph& source, const load_options& options, error& err) noexcept {
  if (source_) return fail(err, errc::invalid_graph, 0, "tree sampler initialized twice");
  minimum_ = nullptr; all_counts_ = nullptr; weight_minimum_ = nullptr; rf_ = nullptr;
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
  return initialize(plan,plan.objective() == mutation_record_objective::maximum
    ? tree_sampling_domain::maximum_records : tree_sampling_domain::minimum_records,err);
}
bool tree_sampler::initialize(const minimum_mutation_plan& plan, tree_sampling_domain domain, error& err) noexcept {
  if (domain != tree_sampling_domain::minimum_records && domain != tree_sampling_domain::all_local &&
      domain != tree_sampling_domain::all_uniform && domain != tree_sampling_domain::maximum_records)
    return fail(err,errc::invalid_graph,0,"invalid tree sampling domain");
  const bool records = domain == tree_sampling_domain::minimum_records || domain == tree_sampling_domain::maximum_records;
  if (records && ((domain == tree_sampling_domain::maximum_records) != (plan.objective() == mutation_record_objective::maximum)))
    return fail(err,errc::invalid_graph,0,"mutation-record plan objective does not match sampling domain");
  if (plan.root_policy_ == mutation_record_root_policy::exclude_ua && !records)
    return fail(err,errc::invalid_graph,0,"exclude-UA record costs require an optimal-record sampling domain");
  err = {};
  if (source_) return fail(err, errc::invalid_graph, 0, "tree sampler initialized twice");
  minimum_ = nullptr; all_counts_ = nullptr; weight_minimum_ = nullptr; rf_ = nullptr;
  if (!plan.source_ || !plan.source_->finalized || !plan.memory_ ||
      plan.costs_.size() != plan.source_->nodes.size() ||
      (plan.count_scope_ != tree_count_scope::none &&
        (plan.counts_.size() != plan.source_->nodes.size() || !plan.counts_[size_t(plan.source_->root)])))
    return fail(err, errc::invalid_graph, 0, "tree sampler needs a prepared mutation-record plan");
  if (domain == tree_sampling_domain::all_uniform && plan.count_scope_ != tree_count_scope::all)
    return fail(err,errc::invalid_graph,0,"ALL-uniform sampling requires a prepared ALL count table");
  source_ = plan.source_; minimum_ = records ? &plan : nullptr;
  all_counts_ = domain == tree_sampling_domain::all_uniform ? &plan : nullptr;
  return true;
}

bool tree_sampler::initialize(const minimum_edge_weight_plan& plan, error& err) noexcept {
  err = {};
  if (source_) return fail(err,errc::invalid_graph,0,"tree sampler initialized twice");
  if (!plan.source_ || !plan.source_->finalized || !plan.memory_ ||
      plan.source_->root >= plan.source_->nodes.size() ||
      plan.costs_.size() != plan.source_->nodes.size() ||
      (plan.policy_ != minimum_sampling_policy::local_edges && plan.policy_ != minimum_sampling_policy::full_minimum_trees) ||
      (plan.policy_ == minimum_sampling_policy::full_minimum_trees &&
       (plan.counts_.size() != plan.source_->nodes.size() || !plan.counts_[size_t(plan.source_->root)])))
    return fail(err,errc::invalid_graph,0,"tree sampler needs a prepared minimum edge-weight plan");
  source_ = plan.source_; minimum_ = nullptr; all_counts_ = nullptr; weight_minimum_ = &plan; rf_ = nullptr;
  return true;
}

bool tree_sampler::initialize(const rf_sampling_plan& plan, error& err) noexcept {
  err = {};
  if (source_) return fail(err,errc::invalid_graph,0,"tree sampler initialized twice");
  if (!plan.source_ || !plan.source_->finalized || !plan.memory_ ||
      plan.source_->root >= plan.source_->nodes.size() || !plan.reference_trees_ ||
      (plan.separate_reference_ ? plan.represented_trees_ != 0 : plan.represented_trees_ != plan.reference_trees_) ||
      plan.costs_.size() != plan.source_->nodes.size() || plan.contributions_.size() != plan.source_->nodes.size() ||
      (plan.objective_ != rf_sampling_objective::minimum_sum && plan.objective_ != rf_sampling_objective::maximum_sum) ||
      (plan.policy_ != minimum_sampling_policy::local_edges && plan.policy_ != minimum_sampling_policy::full_minimum_trees) ||
      (plan.policy_ == minimum_sampling_policy::full_minimum_trees &&
       (plan.counts_.size() != plan.source_->nodes.size() || !plan.counts_[size_t(plan.source_->root)])))
    return fail(err,errc::invalid_graph,0,"tree sampler needs a prepared RF sampling plan");
  source_ = plan.source_; minimum_ = nullptr; all_counts_ = nullptr; weight_minimum_ = nullptr; rf_ = &plan;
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
                                 all_counts_ ? all_counts_->counts_.data() :
                                   minimum_ && sampling_policy() == minimum_sampling_policy::full_minimum_trees
                                     ? minimum_->counts_.data() :
                                   weight_minimum_ && sampling_policy() == minimum_sampling_policy::full_minimum_trees
                                     ? weight_minimum_->counts_.data() :
                                   rf_ && sampling_policy() == minimum_sampling_policy::full_minimum_trees
                                     ? rf_->counts_.data() : nullptr,
                                 weight_minimum_ ? weight_minimum_->costs_.data() : nullptr,
                                 rf_ ? rf_->contributions_.data() : nullptr, rf_ ? rf_->costs_.data() : nullptr,
                                 rf_ && rf_->objective() == rf_sampling_objective::maximum_sum,
                                 rf_ ? rf_->shift_sum() : 0,root_policy() == mutation_record_root_policy::exclude_ua,
                                 minimum_ && minimum_->objective() == mutation_record_objective::maximum)) return false;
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
  sampling_detail::rf_sum rf_observation{rf_ ? rf_->shift_sum() : 0};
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
    if (minimum_ && !checked_add(selected_mutations,
        sampling_detail::record_cost(source,expected,root_policy() == mutation_record_root_policy::exclude_ua),selected_mutations))
      return fail(err, errc::overflow, id, "mutation-record selected record sum overflow");
    if (weight_minimum_) {
      metrics.selected_edge_weight += double(actual.weight);
      if (!__builtin_isfinite(metrics.selected_edge_weight))
        return fail(err,errc::overflow,id,"sampled edge-weight verification sum overflow");
    }
    if (rf_) rf_observation.add(rf_->contributions_[size_t(expected.child)]);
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
      if (weight_minimum_) {
        double best{}; bool first = true;
        for (auto e = begin; e < end; ++e) {
          const auto& edge = source.edges[source.outgoing[expected.outgoing_begin+e]];
          const auto cost = double(edge.weight)+weight_minimum_->costs_[size_t(edge.child)];
          if (first || cost < best) { best = cost; first = false; }
        }
        const auto& chosen = candidate.edges[candidate.outgoing[actual.outgoing_begin+groups]];
        const auto& edge = source.edges[uint64_t(chosen.source_id)];
        if (!sampling_detail::minimum_weight_tie(double(edge.weight)+weight_minimum_->costs_[size_t(edge.child)],best))
          return fail(err,errc::invalid_graph,uint64_t(chosen.source_id),"sample edge is outside its local minimum edge-weight tie set");
      }
      if (rf_) {
        int64_t best{}; bool first = true;
        for (auto at = begin; at < end; ++at) {
          const auto edge_id = source.outgoing[expected.outgoing_begin+at]; const auto child = source.edges[edge_id].child;
          int64_t cost{};
          if (!sampling_detail::rf_add(rf_->contributions_[size_t(child)],rf_->costs_[size_t(child)],cost))
            return fail(err,errc::overflow,edge_id,"RF verification edge cost signed range overflow");
          if (first || (rf_->objective() == rf_sampling_objective::maximum_sum ? cost > best : cost < best)) { best = cost; first = false; }
        }
        const auto& chosen = candidate.edges[candidate.outgoing[actual.outgoing_begin+groups]];
        const auto child = source.edges[uint64_t(chosen.source_id)].child; int64_t cost{};
        if (!sampling_detail::rf_add(rf_->contributions_[size_t(child)],rf_->costs_[size_t(child)],cost))
          return fail(err,errc::overflow,uint64_t(chosen.source_id),"RF selected verification signed range overflow");
        if (cost != best) return fail(err,errc::invalid_graph,uint64_t(chosen.source_id),"sample edge is outside its exact RF optimum set");
      }
      ++groups; add(metrics.clades); begin = end;
    }
    if (groups != actual.outgoing_count)
      return fail(err, errc::invalid_graph, id, "sample does not choose exactly one source edge per clade");
  }
  if (minimum_ && selected_mutations != minimum_->optimal_mutations())
    return fail(err, errc::invalid_graph, 0, "sample is not an optimal mutation-record source tree");
  if (rf_ && (!rf_observation.result(metrics.selected_rf_sum) || metrics.selected_rf_sum != rf_->optimal_sum()))
    return fail(err,errc::invalid_graph,0,"sample is not an exact RF optimum source tree");
  return true;
}

}  // namespace ogi_phylo
