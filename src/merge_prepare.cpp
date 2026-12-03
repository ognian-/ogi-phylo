#include <ogi/magic/cstddef.hpp>
#include <ogi_phylo/merge_prepare.hpp>
#include "merge_projection.hpp"
#include "merge_selection.hpp"

namespace ogi_phylo {
namespace {
bool fits(const void* pointer, uint64_t bytes) noexcept {
  return pointer && bytes <= __UINTPTR_MAX__ - reinterpret_cast<uintptr_t>(pointer);
}
bool overlap(const void* a, uint64_t size, const void* b, uint64_t other) noexcept {
  if (!size || !other) return false;
  const auto x = reinterpret_cast<uintptr_t>(a), y = reinterpret_cast<uintptr_t>(b);
  return x <= y ? y - x < size : x - y < other;
}
bool finite(float value) noexcept {
  uint32_t bits{}; ogi::magic::memcpy(&bits, &value, sizeof(bits)); return (bits & 0x7f800000U) != 0x7f800000U;
}
bool selected_node_supported(const graph& g, uint64_t id, error& err) noexcept {
  const auto& node = g.nodes[id];
  if (node.outgoing_count == 1)
    return fail(err,errc::unsupported,id,"fragment contexts do not support unary real inner nodes");
  if (node.kind != node_kind::leaf) return true;
  if (node.sample_count > 1 || (node.compat_sample_present && !node.compat_sample.size))
    return fail(err,errc::unsupported,id,"fragment leaves require one nonempty explicit sample identity");
  const auto text = node.compat_sample_present ? node.compat_sample : node.sample_count ? g.samples[node.samples_begin] : text_ref{};
  if (!text.size) return fail(err,errc::invalid_graph,id,"fragment leaves require explicit sample identities");
  if (node.compat_sample_present && node.sample_count) {
    const auto other = g.samples[node.samples_begin];
    if (other.size != text.size) return fail(err,errc::invalid_graph,id,"fragment sample identity aliases disagree");
    for (uint64_t k = 0; k < text.size; ++k)
      if (g.strings[other.offset+k] != g.strings[text.offset+k])
        return fail(err,errc::invalid_graph,id,"fragment sample identity aliases disagree");
  }
  return true;
}
struct report_account {
  merge_preparation_report& out; error& problem; memory_budget* memory;
  uint64_t start{clock_ns()};
  ~report_account() {
    out.total_ns = clock_ns() - start;
    if (memory) { out.budget_current_bytes = memory->current(); out.budget_peak_bytes = memory->peak(); }
    if (!out.prepared) { out.problem = problem.code; out.problem_offset = problem.offset; }
  }
};
struct timer {
  uint64_t& value; uint64_t start{clock_ns()}; ~timer() { value += clock_ns() - start; }
};
}

bool merge_preparation::initialize(const graph& g, const load_options& options,
                                  merge_preparation_report& report, error& err,
                                  ogi::stop_token stop) noexcept {
  return initialize(g, options, merge_preparation_scope::genomes_only, report, err, stop);
}

bool merge_preparation::initialize(const graph& g, const load_options& options,
                                  merge_preparation_scope scope,
                                  merge_preparation_report& report, error& err,
                                  ogi::stop_token stop) noexcept {
  return initialize_impl(g, options, scope, merge_preparation_kind::complete, report, err, stop);
}
bool merge_preparation::initialize_fragment(const graph& g, const load_options& options,
    merge_preparation_report& report, error& err, ogi::stop_token stop) noexcept {
  return initialize_impl(g, options, merge_preparation_scope::structural,
                         merge_preparation_kind::anchored_tree, report, err, stop);
}
bool merge_preparation::initialize_subdag_donor(const graph& g, const load_options& options,
    merge_preparation_report& report, error& err, ogi::stop_token stop) noexcept {
  return initialize_impl(g, options, merge_preparation_scope::genomes_only,
                         merge_preparation_kind::subdag_donor, report, err, stop);
}
bool merge_preparation::initialize_subdag(const merge_preparation& donor, uint64_t source_edge,
    const load_options& options, merge_preparation_report& report, error& err,
    ogi::stop_token stop) noexcept {
  report = {}; report_account account{report,err,options.memory};
  report.scope = merge_preparation_scope::structural;
  if (attempted_) return fail(err,errc::invalid_graph,0,"merge preparation is one-shot");
  attempted_ = true; report.attempted = true;
  kind_ = report.kind = merge_preparation_kind::selected_dag;
  if (&donor == this || !donor.donor_ready() || !donor.source_ || !donor.memory_)
    return fail(err,errc::invalid_graph,0,"selected preparation requires a ready donor-only owner");
  const auto& g = *donor.source_;
  report.source_nodes = g.nodes.size(); report.source_edges = g.edges.size();
  if (!options.memory || !options.workers || !options.max_nodes ||
      options.memory == g.memory || options.memory == donor.memory_)
    return fail(err,errc::invalid_graph,0,"borrowed selected preparation needs distinct private memory");
  if (options.root_boundary.storage || options.root_boundary.genome.id || options.root_boundary.genome.count)
    return fail(err,errc::unsupported,0,"selected preparation uses only the donor edge parent's boundary");
  if (!merge_selection_detail::check_source(g,source_edge,options,report.selection,err)) return false;
  const auto cancelled = [&]() noexcept {
    if (!stop.stop_requested()) return false;
    report.cancelled = true;
    fail(err,errc::unsupported,0,"merge preparation cancelled at a synchronous boundary"); return true;
  };
  if (cancelled()) return false;
  memory_ = options.memory; borrowed_donor_ = &donor;
  report.borrowed_donor = true; report.borrowed_nodes = donor.nodes_.size();
  report.borrowed_genome_current_bytes = donor.memory_->current();
  report.selection.source_validated = true;
  auto* allocation = memory_->allocate(sizeof(merge_selection_detail::subdag_selection),err);
  if (!allocation) return false;
  selected_ = ::new (allocation) merge_selection_detail::subdag_selection{*memory_,false};
  const bool selected = merge_selection_detail::select_subdag(g,source_edge,*selected_,report.selection,err);
  report.selection_payload_bytes = selected_->scratch_bytes();
  if (!selected || cancelled()) return false;
  for (const auto id : selected_->order) {
    if (cancelled() || !selected_node_supported(g,id,err)) return false;
  }
  report.boundary_entries = report.selection.boundary_entries = projected_node(selected_->parent).count;
  if (!pool_.initialize(*memory_,options.storage,err) ||
      !prepare_structure(g,options,report,err,stop) || cancelled()) return false;
  source_ = &g; ready_ = report.prepared = true; return true;
}
bool merge_preparation::initialize_subdag(const graph& g, uint64_t source_edge,
    const load_options& options, merge_preparation_report& report, error& err,
    ogi::stop_token stop) noexcept {
  report = {}; report_account account{report,err,options.memory};
  report.scope = merge_preparation_scope::structural;
  if (attempted_) return fail(err,errc::invalid_graph,0,"merge preparation is one-shot");
  attempted_ = true; report.attempted = true;
  kind_ = report.kind = merge_preparation_kind::selected_dag;
  report.source_nodes = g.nodes.size(); report.source_edges = g.edges.size();
  if (!options.memory || !options.workers || !options.max_nodes || options.memory == g.memory)
    return fail(err,errc::invalid_graph,0,"merge preparation needs private memory and a valid graph plan");
  if (options.root_boundary.storage || options.root_boundary.genome.id || options.root_boundary.genome.count)
    return fail(err,errc::unsupported,0,"selected preparation uses only the donor edge parent's boundary");
  if (!merge_selection_detail::check_source(g,source_edge,options,report.selection,err)) return false;
  const auto cancelled = [&]() noexcept {
    if (!stop.stop_requested()) return false;
    report.cancelled = true;
    fail(err,errc::unsupported,0,"merge preparation cancelled at a synchronous boundary"); return true;
  };
  if (cancelled()) return false;
  {
    timer elapsed{report.validation_ns};
    // Strict ALL-donor validation precedes trust in cached parent genomes,
    // including nonfirst incoming paths outside the selected descendant mask.
    if (!validate_semantics(g,options,err,&report.validation)) return false;
    for (uint64_t i = 0; i < g.edges.size(); ++i)
      if (!finite(g.edges[i].weight)) return fail(err,errc::invalid_graph,i,"subdag contexts require finite donor edge weights");
    report.selection.source_validated = true;
  }
  if (cancelled()) return false;
  memory_ = options.memory;
  auto* allocation = memory_->allocate(sizeof(merge_selection_detail::subdag_selection),err);
  if (!allocation) return false;
  selected_ = ::new (allocation) merge_selection_detail::subdag_selection{*memory_,false};
  const bool selected = merge_selection_detail::select_subdag(g,source_edge,*selected_,report.selection,err);
  report.selection_payload_bytes = selected_->scratch_bytes();
  if (!selected || cancelled()) return false;
  if (!pool_.initialize(*memory_,options.storage,err) ||
      !genomes_.initialize(*memory_,pool_,options.genomes,err,options.force_hash_collisions)) return false;
  nodes_ = buffer<genome_handle>{*memory_};
  if (!nodes_.resize(size_t(g.nodes.size()),err)) return false;
  report.payload_bytes = nodes_.capacity()*sizeof(genome_handle);
  {
    timer elapsed{report.projection_ns};
    const auto boundary = g.nodes[selected_->parent].genome;
    if (boundary.count > __SIZE_MAX__) return fail(err,errc::overflow,0,"fragment boundary import workspace overflow");
    buffer<genome_entry> entries{*memory_,true};
    if (!entries.reserve(size_t(boundary.count),err)) return false;
    auto cursor = g.genome_storage.begin(boundary); genome_entry entry{};
    while (g.genome_storage.next(cursor,entry)) if (!entries.push(entry,err)) return false;
    if (!genomes_.from_entries(entries.data(),entries.size(),nodes_[size_t(selected_->parent)],err)) return false;
    report.boundary_entries = report.selection.boundary_entries = entries.size();
    for (const auto id : selected_->order) {
      if (cancelled()) return false;
      if (!selected_node_supported(g,id,err)) return false;
      const auto& edge = g.edges[selected_->incoming[size_t(id)]];
      if (!merge_projection_detail::apply_source_edge(*memory_,genomes_,options.genomes,g,edge,
            nodes_[size_t(edge.parent)],nodes_[size_t(id)],report.projection_work,g.reference_sequence.size,
            [&](uint64_t position) { return g.strings[g.reference_sequence.offset+position]; },err)) return false;
    }
  }
  {
    timer elapsed{report.alternative_ns};
    for (const auto edge_id : selected_->edges) {
      if (cancelled()) return false;
      ++report.alternative_scanned_edges;
      const auto& edge = g.edges[edge_id];
      if (selected_->incoming[size_t(edge.child)] == edge_id) continue;
      genome_handle candidate{};
      if (!merge_projection_detail::apply_source_edge(*memory_,genomes_,options.genomes,g,edge,
            nodes_[size_t(edge.parent)],candidate,report.alternative_work,g.reference_sequence.size,
            [&](uint64_t position) { return g.strings[g.reference_sequence.offset+position]; },err)) return false;
      ++report.alternative_checks;
      if (!genomes_.exact_equal(candidate,nodes_[size_t(edge.child)]))
        return fail(err,errc::invalid_graph,edge_id,"inconsistent genome across selected DAG incoming paths");
    }
  }
  if (!prepare_structure(g,options,report,err,stop) || cancelled()) return false;
  source_ = &g; ready_ = report.prepared = true; return true;
}
bool merge_preparation::initialize_impl(const graph& g, const load_options& options,
    merge_preparation_scope scope, merge_preparation_kind kind,
    merge_preparation_report& report, error& err, ogi::stop_token stop) noexcept {
  if ((scope != merge_preparation_scope::genomes_only && scope != merge_preparation_scope::structural) ||
      (kind != merge_preparation_kind::complete && kind != merge_preparation_kind::anchored_tree &&
       kind != merge_preparation_kind::subdag_donor) ||
      (kind == merge_preparation_kind::anchored_tree && scope != merge_preparation_scope::structural) ||
      (kind == merge_preparation_kind::subdag_donor && scope != merge_preparation_scope::genomes_only))
    return fail(err, errc::invalid_graph, 0, "invalid merge preparation scope");
  report = {}; report_account account{report, err, options.memory};
  report.scope = scope;
  if (attempted_) return fail(err, errc::invalid_graph, 0, "merge preparation is one-shot");
  attempted_ = true; report.attempted = true;
  kind_ = report.kind = kind;
  report.source_nodes = g.nodes.size(); report.source_edges = g.edges.size();
  if (!options.memory || !options.workers || !options.max_nodes || options.memory == g.memory)
    return fail(err, errc::invalid_graph, 0, "merge preparation needs private memory and a valid graph plan");
  if (options.root_boundary.storage || options.root_boundary.genome.id || options.root_boundary.genome.count)
    return fail(err, errc::unsupported, 0, kind != merge_preparation_kind::anchored_tree
      ? "merge preparation requires an ordinary reference UA"
      : "fragment preparation uses only its source-owned UA boundary");
  if (!g.finalized || !g.memory || !g.nodes.size() || g.root >= g.nodes.size() ||
      g.nodes[g.root].kind != node_kind::ua || !g.reference_sequence.size ||
      g.reference_sequence.offset > g.strings.size() ||
      g.reference_sequence.size > g.strings.size() - g.reference_sequence.offset ||
      g.topological.size() != g.nodes.size())
    return fail(err, errc::invalid_graph, 0, "merge requires a finalized complete graph");
  if (g.nodes.size() > options.max_nodes || g.edges.size() > options.max_edges || g.nodes.size() > __SIZE_MAX__)
    return fail(err, errc::resource_limit, 0, "merge preparation input exceeds graph limits");
  if (kind != merge_preparation_kind::anchored_tree && (g.nodes[g.root].genome.id || g.nodes[g.root].genome.count)) {
    genome_difference_cursor probe{}; error ignored{};
    if (g.genome_storage.begin_difference(g.nodes[g.root].genome, g.nodes[g.root].genome, probe, ignored))
      return fail(err, errc::unsupported, g.root, "ordinary merge input requires a reference UA; use anchored ingestion for fixed boundaries");
  }
  const auto cancelled = [&]() noexcept {
    if (!stop.stop_requested()) return false;
    report.cancelled = true;
    fail(err, errc::unsupported, 0, "merge preparation cancelled at a synchronous boundary");
    return true;
  };
  if (cancelled()) return false;
  if (kind == merge_preparation_kind::subdag_donor) {
    timer elapsed{report.validation_ns};
    if (!validate_semantics(g,options,err,&report.validation) || cancelled()) return false;
  }
  if (kind == merge_preparation_kind::anchored_tree) {
    timer elapsed{report.validation_ns};
    if (g.root != 0 || g.nodes.size() < 2 || g.edges.size() != g.nodes.size() - 1)
      return fail(err, errc::invalid_graph, 0, "fragment preparation requires a compact finalized TREE with UA node0");
    auto checked_options = options;
    checked_options.root_boundary = {&g.genome_storage, g.nodes[0].genome};
    if (!validate_semantics(g, checked_options, err, &report.validation)) return false;
    if (!report.validation.tree_fast_path || g.nodes[0].outgoing_count != 1)
      return fail(err, errc::unsupported, 0, "fragment preparation requires one synthetic-UA attachment and no alternatives");
    for (uint64_t i = 1; i < g.nodes.size(); ++i) {
      const auto& n = g.nodes[i];
      if (n.outgoing_count == 1)
        return fail(err, errc::unsupported, i, "fragment contexts do not support unary real inner nodes");
      if (n.kind != node_kind::leaf) continue;
      if (n.sample_count > 1 || (n.compat_sample_present && !n.compat_sample.size))
        return fail(err, errc::unsupported, i, "fragment leaves require one nonempty explicit sample identity");
      const auto text = n.compat_sample_present ? n.compat_sample : n.sample_count ? g.samples[n.samples_begin] : text_ref{};
      if (!text.size) return fail(err, errc::invalid_graph, i, "fragment leaves require explicit sample identities");
      if (n.compat_sample_present && n.sample_count) {
        const auto other = g.samples[n.samples_begin];
        if (other.size != text.size)
          return fail(err, errc::invalid_graph, i, "fragment sample identity aliases disagree");
        for (uint64_t j = 0; j < other.size; ++j)
          if (g.strings[other.offset + j] != g.strings[text.offset + j])
            return fail(err, errc::invalid_graph, i, "fragment sample identity aliases disagree");
      }
    }
    if (cancelled()) return false;
  }
  for (uint64_t i = 0; i < g.edges.size(); ++i) {
    const auto& edge = g.edges[i];
    if (!finite(edge.weight)) return fail(err, errc::invalid_graph, i, "merge requires finite edge weights");
    if (edge.parent >= g.nodes.size() || edge.child >= g.nodes.size())
      return fail(err, errc::invalid_graph, i, "merge preparation edge endpoint is out of range");
  }
  memory_ = options.memory;
  if (!pool_.initialize(*memory_, options.storage, err) ||
      !genomes_.initialize(*memory_, pool_, options.genomes, err, options.force_hash_collisions)) return false;
  nodes_ = buffer<genome_handle>{*memory_};
  buffer<uint8_t> seen{*memory_, true};
  if (!nodes_.resize(size_t(g.nodes.size()), err) || !seen.resize(size_t(g.nodes.size()), err)) return false;
  report.payload_bytes = nodes_.capacity() * sizeof(genome_handle);
  {
    timer elapsed{report.projection_ns};
    if (kind == merge_preparation_kind::anchored_tree) {
      const auto boundary = g.nodes[0].genome;
      if (boundary.count > __SIZE_MAX__)
        return fail(err, errc::overflow, 0, "fragment boundary import workspace overflow");
      buffer<genome_entry> entries{*memory_, true};
      if (!entries.reserve(size_t(boundary.count), err)) return false;
      auto cursor = g.genome_storage.begin(boundary); genome_entry entry{};
      while (g.genome_storage.next(cursor, entry)) if (!entries.push(entry, err)) return false;
      if (!genomes_.from_entries(entries.data(), entries.size(), nodes_[0], err)) return false;
      report.boundary_entries = entries.size();
    }
    for (uint64_t order = 0; order < g.topological.size(); ++order) {
      if (cancelled()) return false;
      const auto id = g.topological[order];
      if (id >= g.nodes.size() || seen[size_t(id)])
        return fail(err, errc::invalid_graph, order, "merge preparation topological order is invalid");
      const auto& n = g.nodes[id];
      if (n.incoming_begin > g.incoming.size() || n.incoming_count > g.incoming.size() - n.incoming_begin ||
          n.outgoing_begin > g.outgoing.size() || n.outgoing_count > g.outgoing.size() - n.outgoing_begin ||
          n.samples_begin > g.samples.size() || n.sample_count > g.samples.size() - n.samples_begin)
        return fail(err, errc::invalid_graph, id, "merge preparation node adjacency/sample range is invalid");
      const auto text = n.compat_sample_present ? n.compat_sample : n.sample_count ? g.samples[n.samples_begin] : text_ref{};
      if (text.offset > g.strings.size() || text.size > g.strings.size() - text.offset)
        return fail(err, errc::invalid_graph, id, "merge preparation sample text range is invalid");
      for (uint64_t k = 0; k < n.outgoing_count; ++k) {
        const auto e = g.outgoing[n.outgoing_begin + k];
        if (e >= g.edges.size() || g.edges[e].parent != id)
          return fail(err, errc::invalid_graph, id, "merge preparation outgoing adjacency is invalid");
      }
      if (id != g.root) {
        if (!n.incoming_count) return fail(err, errc::invalid_graph, id, "merge input has an unattached non-UA node");
        const auto first = g.incoming[n.incoming_begin];
        if (first >= g.edges.size() || g.edges[first].child != id || !seen[size_t(g.edges[first].parent)])
          return fail(err, errc::invalid_graph, id, "merge preparation incoming order is invalid");
        const auto& edge = g.edges[first];
        if (!merge_projection_detail::apply_source_edge(*memory_, genomes_, options.genomes,
              g, edge, nodes_[size_t(edge.parent)], nodes_[size_t(id)], report.projection_work,
              g.reference_sequence.size,
              [&](uint64_t position) { return g.strings[g.reference_sequence.offset + position]; }, err)) return false;
      }
      seen[size_t(id)] = 1;
    }
  }
  {
    timer elapsed{report.alternative_ns};
    for (uint64_t i = 0; i < g.edges.size(); ++i) {
      if (cancelled()) return false;
      ++report.alternative_scanned_edges;
      const auto& edge = g.edges[i]; const auto& child = g.nodes[edge.child];
      if (!child.incoming_count) return fail(err, errc::invalid_graph, i, "merge preparation incoming adjacency is invalid");
      if (g.incoming[child.incoming_begin] == i) continue;
      genome_handle candidate{};
      if (!merge_projection_detail::apply_source_edge(*memory_, genomes_, options.genomes,
            g, edge, nodes_[size_t(edge.parent)], candidate, report.alternative_work,
            g.reference_sequence.size,
            [&](uint64_t position) { return g.strings[g.reference_sequence.offset + position]; }, err)) return false;
      ++report.alternative_checks;
      if (!genomes_.exact_equal(candidate, nodes_[size_t(edge.child)]))
        return fail(err, errc::invalid_graph, i, "inconsistent genome across merge input incoming edges");
    }
  }
  if (scope == merge_preparation_scope::structural && !prepare_structure(g, options, report, err, stop)) return false;
  if (cancelled()) return false;
  source_ = &g; ready_ = report.prepared = true;
  return true;
}

bool merge_preparation_detail::check_jobs(merge_preparation_job* jobs, size_t count,
                                        memory_budget* controller, uint64_t aggregate,
                                        uint64_t& admission, error& err) noexcept {
  uint64_t span{};
  if (!count || !checked_mul(count, sizeof(merge_preparation_job), span) ||
      !fits(jobs, span) || reinterpret_cast<uintptr_t>(jobs) % alignof(merge_preparation_job) ||
      (controller && (!fits(controller, sizeof(memory_budget)) || reinterpret_cast<uintptr_t>(controller) % alignof(memory_budget))))
    return fail(err, errc::invalid_graph, 0, "invalid merge preparation job span/controller");
  if (controller && overlap(jobs, span, controller, sizeof(memory_budget)))
    return fail(err, errc::invalid_graph, 0, "merge preparation jobs overlap controller");
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i];
    if (job.scope != merge_preparation_scope::genomes_only && job.scope != merge_preparation_scope::structural)
      return fail(err, errc::invalid_graph, i, "invalid merge preparation scope");
    if ((job.kind != merge_preparation_kind::complete && job.kind != merge_preparation_kind::anchored_tree &&
         job.kind != merge_preparation_kind::selected_dag && job.kind != merge_preparation_kind::subdag_donor) ||
        ((job.kind == merge_preparation_kind::anchored_tree || job.kind == merge_preparation_kind::selected_dag) &&
          job.scope != merge_preparation_scope::structural) ||
        (job.kind == merge_preparation_kind::subdag_donor && job.scope != merge_preparation_scope::genomes_only) ||
        (job.borrowed_donor && job.kind != merge_preparation_kind::selected_dag))
      return fail(err, errc::invalid_graph, i, "invalid merge preparation kind/scope combination");
    if (!fits(job.source, sizeof(graph)) || reinterpret_cast<uintptr_t>(job.source) % alignof(graph) ||
        !fits(job.output, sizeof(merge_preparation)) || reinterpret_cast<uintptr_t>(job.output) % alignof(merge_preparation) ||
        !fits(job.options.memory, sizeof(memory_budget)) || reinterpret_cast<uintptr_t>(job.options.memory) % alignof(memory_budget))
      return fail(err, errc::invalid_graph, i, "invalid merge preparation owner/budget");
    // Reject raw source aliases BEFORE interpreting source fields or output
    // state. In particular an aligned pointer into jobs is not a graph.
    if (overlap(job.source, sizeof(graph), jobs, span) ||
        (controller && overlap(job.source, sizeof(graph), controller, sizeof(memory_budget))))
      return fail(err, errc::invalid_graph, i, "merge preparation source overlaps records/controller");
    for (size_t k = 0; k < i; ++k)
      if (job.source != jobs[k].source && overlap(job.source, sizeof(graph), jobs[k].source, sizeof(graph)))
        return fail(err, errc::invalid_graph, i, "merge preparation source graph spans partially overlap");
    if (!job.options.workers || !job.options.max_nodes ||
        job.options.root_boundary.storage || job.options.root_boundary.genome.id || job.options.root_boundary.genome.count)
      return fail(err, errc::invalid_graph, i, "invalid ordinary merge preparation options");
    if (job.borrowed_donor) {
      const auto* donor = job.borrowed_donor;
      if (!fits(donor,sizeof(merge_preparation)) ||
          reinterpret_cast<uintptr_t>(donor) % alignof(merge_preparation) ||
          overlap(donor,sizeof(merge_preparation),jobs,span) ||
          (controller && overlap(donor,sizeof(merge_preparation),controller,sizeof(memory_budget))))
        return fail(err,errc::invalid_graph,i,"invalid borrowed merge donor span");
      // All raw object overlaps are rejected before reading donor state.
      for (size_t k = 0; k < count; ++k) {
        const auto& other = jobs[k];
        if (overlap(donor,sizeof(merge_preparation),other.output,sizeof(merge_preparation)) ||
            overlap(donor,sizeof(merge_preparation),other.options.memory,sizeof(memory_budget)) ||
            overlap(donor,sizeof(merge_preparation),other.source,sizeof(graph)) ||
            (other.borrowed_donor && donor != other.borrowed_donor &&
             overlap(donor,sizeof(merge_preparation),other.borrowed_donor,sizeof(merge_preparation))))
          return fail(err,errc::invalid_graph,i,"borrowed merge donor overlaps batch storage");
      }
    }
    const void* writable[]{job.output, job.options.memory};
    const uint64_t sizes[]{sizeof(merge_preparation), sizeof(memory_budget)};
    for (size_t a = 0; a < 2; ++a) {
      if (overlap(writable[a], sizes[a], jobs, span) || overlap(writable[a], sizes[a], job.source, sizeof(graph)) ||
          (controller && overlap(writable[a], sizes[a], controller, sizeof(memory_budget))))
        return fail(err, errc::invalid_graph, i, "merge preparation private owner overlaps records/source/controller");
      for (size_t k = 0; k < count; ++k) {
        const auto& other = jobs[k];
        if (overlap(writable[a], sizes[a], other.output, sizeof(merge_preparation)) && !(i == k && a == 0))
          return fail(err, errc::invalid_graph, i, "merge preparation private owners overlap");
        if (overlap(writable[a], sizes[a], other.options.memory, sizeof(memory_budget)) && !(i == k && a == 1))
          return fail(err, errc::invalid_graph, i, "merge preparation private budgets overlap");
        if (overlap(writable[a], sizes[a], other.source, sizeof(graph)))
          return fail(err, errc::invalid_graph, i, "merge preparation private storage overlaps a source");
      }
    }
  }
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i];
    if (!job.source->memory ||
        !fits(job.source->memory, sizeof(memory_budget)) ||
        reinterpret_cast<uintptr_t>(job.source->memory) % alignof(memory_budget))
      return fail(err, errc::invalid_graph, i, "merge preparation requires budgeted sources");
    const auto* source_memory = job.source->memory;
    if (overlap(source_memory, sizeof(memory_budget), jobs, span) ||
        (controller && source_memory != controller &&
         overlap(source_memory, sizeof(memory_budget), controller, sizeof(memory_budget))))
      return fail(err, errc::invalid_graph, i, "merge preparation source budget overlaps records/controller");
    for (size_t k = 0; k < count; ++k) {
      if (overlap(job.source->memory, sizeof(memory_budget), jobs[k].output, sizeof(merge_preparation)) ||
          overlap(job.source->memory, sizeof(memory_budget), jobs[k].options.memory, sizeof(memory_budget)) ||
          overlap(source_memory, sizeof(memory_budget), jobs[k].source, sizeof(graph)))
        return fail(err, errc::invalid_graph, i, "merge preparation source budget overlaps private storage");
      const auto* other_memory = jobs[k].source->memory;
      if (source_memory != other_memory && overlap(source_memory, sizeof(memory_budget), other_memory, sizeof(memory_budget)))
        return fail(err, errc::invalid_graph, i, "merge preparation source budgets partially overlap");
    }
  }
  for (size_t i = 0; i < count; ++i) {
    const auto* donor = jobs[i].borrowed_donor;
    if (!donor) continue;
    if (!donor->donor_ready() || donor->source() != jobs[i].source ||
        !fits(donor->memory(),sizeof(memory_budget)) ||
        reinterpret_cast<uintptr_t>(donor->memory()) % alignof(memory_budget))
      return fail(err,errc::invalid_graph,i,"borrowed merge donor is not ready or graph-bound");
    const auto* memory = donor->memory();
    if (overlap(memory,sizeof(memory_budget),jobs,span) ||
        (controller && memory != controller && overlap(memory,sizeof(memory_budget),controller,sizeof(memory_budget))))
      return fail(err,errc::invalid_graph,i,"borrowed merge donor budget overlaps batch/controller");
    for (size_t k = 0; k < count; ++k) {
      const auto& other = jobs[k];
      if (overlap(donor,sizeof(merge_preparation),other.source->memory,sizeof(memory_budget)) ||
          overlap(memory,sizeof(memory_budget),other.output,sizeof(merge_preparation)) ||
          overlap(memory,sizeof(memory_budget),other.options.memory,sizeof(memory_budget)) ||
          overlap(memory,sizeof(memory_budget),other.source,sizeof(graph)) ||
          (memory != other.source->memory &&
           overlap(memory,sizeof(memory_budget),other.source->memory,sizeof(memory_budget))) ||
          (other.borrowed_donor &&
           (overlap(memory,sizeof(memory_budget),other.borrowed_donor,sizeof(merge_preparation)) ||
            (memory != other.borrowed_donor->memory() &&
             overlap(memory,sizeof(memory_budget),other.borrowed_donor->memory(),sizeof(memory_budget))))))
        return fail(err,errc::invalid_graph,i,"borrowed merge donor budget overlaps owners/private storage");
    }
  }
  for (size_t i = 0; i < count; ++i)
    if (!jobs[i].output->fresh())
      return fail(err, errc::invalid_graph, i, "merge preparation requires fresh owners");
  admission = controller ? controller->current() : 0;
  for (size_t i = 0; i < count; ++i) {
    bool first = !controller || jobs[i].source->memory != controller;
    for (size_t k = 0; k < i; ++k) if (jobs[k].source->memory == jobs[i].source->memory) first = false;
    if ((first && !checked_add(admission, jobs[i].source->memory->current(), admission)) ||
        !checked_add(admission, jobs[i].options.memory->limit(), admission))
      return fail(err, errc::overflow, i, "merge preparation aggregate reservation overflow");
  }
  for (size_t i = 0; i < count; ++i) {
    const auto* donor = jobs[i].borrowed_donor;
    if (!donor) continue;
    const auto* memory = donor->memory(); bool first = memory != controller;
    for (size_t k = 0; k < count; ++k) if (memory == jobs[k].source->memory) first = false;
    for (size_t k = 0; k < i; ++k)
      if (jobs[k].borrowed_donor && memory == jobs[k].borrowed_donor->memory()) first = false;
    if (first && !checked_add(admission,memory->current(),admission))
      return fail(err,errc::overflow,i,"borrowed merge donor CURRENT reservation overflow");
  }
  return !controller || admission <= aggregate || fail(err, errc::resource_limit, 0, "merge preparation aggregate reservation exceeded");
}
} // namespace ogi_phylo
