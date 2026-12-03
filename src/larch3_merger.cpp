#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/native_witness.hpp>
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
#include <ogi_phylo/larch3_grammar_union_trace.hpp>
#endif
#include "larch3_workspace_detail.hpp"
#include "larch3_merger_owner.hpp"

namespace ogi_phylo::larch3 {
namespace {
using detail::valid_name;
using merger_detail::observe;
using merger_detail::operation_timer;
// These publications share only their real reconciliation/ownership lifecycle.
// Snapshot versus trim/verification records remain in their concrete reports.
struct publication_observation {
  object_handle& result;
  merger_stats& status;
  retained_subdag_reconcile_report& reconciliation;
  bool& published; bool& cancelled;
  uint64_t& output_nodes; uint64_t& output_edges;
  uint64_t& output_mutations; uint64_t& output_alleles; uint64_t& total_ns;
  merge_metrics& merge;
  resident_merge_budget& output;
  template<class Report> explicit publication_observation(Report& r) noexcept
    : result{r.result}, status{r.status}, reconciliation{r.reconciliation},
      published{r.published}, cancelled{r.cancelled}, output_nodes{r.output_nodes},
      output_edges{r.output_edges}, output_mutations{r.output_mutations},
      output_alleles{r.output_alleles}, total_ns{r.total_ns}, merge{r.merge}, output{r.output} {}
};
// A failed publication destroys its graph before observing/destroying its
// budget. The retained native merger is intentionally not part of this owner.
struct staged_merger_output {
  memory_budget* main{};
  memory_budget* memory{};
  graph* value{};
  void discard(resident_merge_budget& observation) noexcept {
    if (value) { value->~graph(); main->deallocate(value); value = nullptr; }
    if (memory) {
      observation = observe(*memory);
      memory->~memory_budget(); main->deallocate(memory); memory = nullptr;
    }
  }
};
}

const char* workspace::merger_name() const noexcept { return merger_ ? merger_->name : nullptr; }
uint64_t workspace::merger_owned_bytes() const noexcept {
#if defined(OGI_PHYLO_PUBLIC_RELEASE)
  return merger_ ? merger_->memory->current() : 0;
#else
  uint64_t total{};return !merger_?0:checked_add(merger_->memory->current(),merger_->checkpoint.owned_bytes(),total)?total:__UINT64_MAX__;
#endif
}
uint64_t workspace::merger_reserved_bytes() const noexcept {
#if defined(OGI_PHYLO_PUBLIC_RELEASE)
  return merger_ ? merger_->memory->limit() : 0;
#else
  uint64_t total{};return !merger_?0:checked_add(merger_->memory->limit(),merger_->checkpoint.reserved_bytes(),total)?total:__UINT64_MAX__;
#endif
}
uint64_t workspace::merger_peak_bytes() const noexcept {
#if defined(OGI_PHYLO_PUBLIC_RELEASE)
  return merger_ ? merger_->memory->peak() : 0;
#else
  uint64_t total{};return !merger_?0:checked_add(merger_->memory->peak(),merger_->checkpoint.peak_bytes(),total)?total:__UINT64_MAX__;
#endif
}
void workspace::clear_merger() noexcept {
  if (merger_) {
    auto* retired = merger_; auto* budget = retired->memory; merger_ = nullptr;
    retired->~merger_owner(); memory_->deallocate(retired);
    budget->~memory_budget(); memory_->deallocate(budget);
  }
  if (merger_generation_ != __UINT64_MAX__) ++merger_generation_;
}
bool workspace::valid_merger(merger_handle handle, error& err) const noexcept {
  return (handle.owner == this && merger_ && handle.generation == merger_generation_) ||
    fail(err, errc::invalid_graph, 0, "invalid, foreign or stale retained-merger handle");
}
bool workspace::lookup_merger(const char* name, merger_handle& result, error& err) const noexcept {
  if (!valid_name(name)) return fail(err, errc::malformed, 0, "invalid merger name (identifier, at most 63 bytes)");
  if (!merger_ || !detail::same_text(name, merger_->name)) return fail(err, errc::invalid_graph, 0, "unknown retained merger or wrong object kind");
  result = {merger_generation_, this}; return true;
}
bool workspace::inspect_merger(merger_handle handle, merger_stats& result, error& err) const noexcept {
  if (!valid_merger(handle, err)) return false;
  merger_stats status{};
  status.handle = handle; status.retained = merger_->native.retained_subdag_status();
  status.phase = !merger_->native.usable() ? merger_phase::failed :
    !status.retained.dirty ? merger_phase::ready :
    merger_->phase == merger_phase::waiting ? merger_phase::waiting : merger_phase::staged;
  status.nodes = merger_->native.node_count(); status.edges = merger_->native.edge_count();
  status.merger = observe(*merger_->memory);
  status.owned_bytes = owned_bytes(); status.reserved_bytes = reserved_bytes();
  status.owned_peak_upper_bound_bytes = owned_peak_bytes();
  status.problem = merger_->problem; status.problem_offset = merger_->problem_offset;
  result = status; return true;
}

bool workspace::begin_merger(const char* name, object_handle base_handle, merger_handle& result,
                             resident_merger_begin_report& report, error& err) noexcept {
  const auto previous_result = result;
  report = {}; result = previous_result; report.source = base_handle;
  operation_timer elapsed{report.total_ns};
  if (!valid_name(name)) return fail(err, errc::malformed, 0, "invalid merger name (identifier, at most 63 bytes)");
  if(native_chart_name_is(name))return fail(err,errc::invalid_graph,0,"merger name is occupied by a native chart session");
  if (merger_) return fail(err, errc::invalid_graph, 0, "one retained merger is already present; retire it before beginning another");
  if (merger_generation_ == __UINT64_MAX__) return fail(err, errc::overflow, 0, "retained-merger generation exhausted");
  for (const auto& object : objects_) if (object.occupied() && detail::same_text(object.name, name))
    return fail(err, errc::invalid_graph, 0, object.kind == object_kind::rs_fold
        ? "merger name is occupied by an RS fold" : "merger name is occupied by a graph");
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  run_handle existing{}; error ignored{};
  if (lookup_run(name, existing, ignored)) return fail(err, errc::invalid_graph, 0, "merger name is occupied by a retained search");
  if (rs_part_bank_name() && detail::same_text(rs_part_bank_name(), name)) return fail(err,errc::invalid_graph,0,"merger name is occupied by an RS part bank");
  if (rs_spr_session_name() && detail::same_text(rs_spr_session_name(), name)) return fail(err,errc::invalid_graph,0,"merger name is occupied by an RS SPR session");
  if (rs_descent_session_name() && detail::same_text(rs_descent_session_name(), name)) return fail(err,errc::invalid_graph,0,"merger name is occupied by an RS descent session");
  if (rs_chart_session_name() && detail::same_text(rs_chart_session_name(), name)) return fail(err,errc::invalid_graph,0,"merger name is occupied by an RS chart session");
  if (rs_local_domain_name() && detail::same_text(rs_local_domain_name(), name)) return fail(err,errc::invalid_graph,0,"merger name is occupied by a local RS domain");
#endif
  const auto* base = graph_view(base_handle, err); if (!base) return false;
  if (objects_[base_handle.slot].kind == object_kind::anchored_fragment || !base->finalized ||
      !base->memory || base->root >= base->nodes.size())
    return fail(err, errc::invalid_graph, 0, "merger begin requires an ordinary finalized BASE");
  if (base->nodes[base->root].genome.id || base->nodes[base->root].genome.count)
    return fail(err, errc::unsupported, base->root, "merger begin requires an ordinary reference-UA BASE");
  if (!options_.workers || options_.workers > 64 || !options_.max_nodes || !options_.max_edges || !options_.merge_bytes ||
      base->nodes.size() > options_.max_nodes || base->edges.size() > options_.max_edges)
    return fail(err, errc::resource_limit, 0, "invalid retained-merger worker/global/private-budget plan or BASE bounds");
  workspace_snapshot snapshot{};
  if (!list_objects(snapshot, err)) return false;
  uint64_t reservation{};
  if (!checked_add(snapshot.reserved_bytes, options_.merge_bytes, reservation))
    return fail(err, errc::overflow, 0, "retained-merger aggregate reservation overflow");
  if (reservation > options_.aggregate_bytes)
    return fail(err, errc::resource_limit, 0, "retained-merger private limit exceeds aggregate capacity");
  auto cancelled = [&]() noexcept {
    if (!options_.cancellation.stop_requested()) return false;
    report.cancelled = true;
    fail(err, errc::unsupported, 0, "retained merger begin cancelled at a synchronous boundary; no builder published");
    return true;
  };
  if (cancelled()) return false;
  auto* allocation = memory_->allocate(sizeof(memory_budget), err); if (!allocation) return false;
  auto* budget = ::new (allocation) memory_budget{options_.merge_bytes};
  allocation = memory_->allocate(sizeof(merger_owner), err);
  if (!allocation) { budget->~memory_budget(); memory_->deallocate(budget); return false; }
  auto* candidate = ::new (allocation) merger_owner{*budget,options_.controller_bytes};
  detail::copy_name(candidate->name, name);
  const load_options native_options{.memory=budget, .storage=options_.storage, .workers=1,
    .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
  bool succeeded = [&]() noexcept {
    auto started = clock_ns();
    report.initialized = candidate->native.initialize(native_options, err);
    report.initialize_ns = clock_ns() - started;
    if (!report.initialized || cancelled()) return false;
    report.base_attempted = true; started = clock_ns();
    report.base_added = candidate->native.add(*base, err);
    report.add_ns = clock_ns() - started;
    if(!report.base_added||cancelled())return false;
    const auto copy_text=[&](text_ref text,buffer<uint8_t>& out) noexcept {
      if(text.offset>base->strings.size()||text.size>base->strings.size()-text.offset||text.size>__SIZE_MAX__)
        return fail(err,errc::invalid_graph,0,"merger reference provenance text range is invalid");
      if(!out.resize(size_t(text.size),err))return false;
      for(uint64_t i=0;i<text.size;++i)out[size_t(i)]=base->strings[text.offset+i];
      budget->note_copy(text.size);return true;
    };
    return copy_text(base->reference_id,candidate->original_reference_id)&&
      copy_text(base->reference_sequence,candidate->original_reference_sequence)&&!cancelled();
  }();
  if (!succeeded) {
    report.status.phase = candidate->native.usable() ? merger_phase::ready : merger_phase::failed;
    report.status.retained = candidate->native.retained_subdag_status();
    report.status.nodes = candidate->native.node_count(); report.status.edges = candidate->native.edge_count();
    report.status.problem = err.code; report.status.problem_offset = err.offset;
    candidate->~merger_owner(); memory_->deallocate(candidate);
    report.status.merger = observe(*budget);
    budget->~memory_budget(); memory_->deallocate(budget);
    report.status.owned_bytes = owned_bytes(); report.status.reserved_bytes = reserved_bytes();
    report.status.owned_peak_upper_bound_bytes = owned_peak_bytes();
    return false;
  }
  merger_ = candidate; result = {merger_generation_, this};
  return inspect_merger(result, report.status, err);
}

bool workspace::add_merger(merger_handle handle, object_handle source_handle,
                           resident_merger_add_report& report, error& err) noexcept {
  report = {}; report.input.source = source_handle;
  operation_timer elapsed{report.total_ns};
  if (!valid_merger(handle, err)) return false;
  auto& owner = *merger_;
  const bool succeeded = [&]() noexcept {
    if (!owner.native.usable()) return fail(err, errc::invalid_graph, 0, "retained merger is poisoned; retire it before further work");
    const auto* source = graph_view(source_handle, err); if (!source) return false;
    if (objects_[source_handle.slot].kind == object_kind::anchored_fragment || !source->finalized ||
        !source->memory || source->root >= source->nodes.size())
      return fail(err, errc::invalid_graph, 0, "merger add requires an ordinary finalized complete source");
    report.source_nodes = source->nodes.size(); report.source_edges = source->edges.size();
    if (source->nodes.size() > options_.max_nodes || source->edges.size() > options_.max_edges)
      return fail(err, errc::resource_limit, 0, "retained-merger source exceeds workspace graph bounds");
    if (source->nodes[source->root].genome.id || source->nodes[source->root].genome.count) {
      // Ordinary native add reconstructs from mutations and ignores stale or
      // invalid caches. Only a VALID nonempty UA proves a fixed boundary. This
      // allocation-free probe deliberately matches that existing policy.
      genome_difference_cursor probe{}; error ignored{};
      const auto boundary = source->nodes[source->root].genome;
      if (source->genome_storage.begin_difference(boundary, boundary, probe, ignored))
        return fail(err, errc::unsupported, source->root, "ordinary merge input requires a reference UA; use anchored ingestion for fixed boundaries");
    }
    // The held source and merger are already counted, even with all graph slots
    // occupied. Ingestion acquires no output/controller quota or new owner.
    workspace_snapshot snapshot{};
    if (!list_objects(snapshot, err)) return false;
    if (snapshot.reserved_bytes > options_.aggregate_bytes)
      return fail(err, errc::resource_limit, 0, "retained-merger held limits exceed aggregate capacity");
    auto cancelled = [&]() noexcept {
      if (!options_.cancellation.stop_requested()) return false;
      report.cancelled = true;
      fail(err, errc::unsupported, 0, "retained merger add cancelled at a synchronous boundary; accepted input prefix is retained");
      return true;
    };
    if (cancelled()) return false;
    report.input.attempted = true;
    const auto started = clock_ns();
    bool captured{};
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
    if (auto* trace=options_.grammar_union_trace) {
      grammar_union_trace_member member{.role=grammar_union_trace_role::explicit_add,
        .merger_generation=merger_generation_,.sample=source_handle.generation};
      const load_options held{.storage=options_.storage,.workers=1,
        .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
      uint64_t receipt{};
      captured=trace->new_donor(member,err)&&trace->add(owner.native,*source,member,held,
        options_.cancellation,report.input.added,receipt,err);
    } else
#endif
    captured=report.input.added=owner.native.add(*source,err);
    report.input.add_ns = clock_ns() - started;
    if (report.input.added)
      owner.phase = owner.native.retained_subdag_status().dirty ? merger_phase::staged : merger_phase::ready;
    if (!captured) {
      report.input.problem = err.code; report.input.problem_offset = err.offset;
      if (!owner.native.usable()) {
        owner.phase = merger_phase::failed; owner.problem = err.code; owner.problem_offset = err.offset;
      }
      return false;
    }
    return !cancelled();
  }();
  error observation{}; inspect_merger(handle, report.status, observation);
  return succeeded;
}

bool workspace::publish_merger_preserving_reference(const char* name, merger_handle handle, object_handle& result,
                                                    resident_merger_publish_report& report, error& err) noexcept {
  return publish_merger_impl(name, handle, result, &report, nullptr, nullptr, 0, err, true);
}
bool workspace::publish_merger_impl(const char* name, merger_handle handle, object_handle& result,
    resident_merger_publish_report* snapshot_report, snapshot_plan_report* plan,
    resident_merger_trimmed_publish_report* trimmed, uint64_t source_bytes, error& err, bool preserve_reference) noexcept {
  // Preserve the caller's output even if it aliases a field in the old report.
  // A report result is a new publication only when published is true.
  const auto previous_result = result;
#if defined(OGI_PHYLO_PUBLIC_RELEASE)
  (void)source_bytes;
  (void)trimmed;
  (void)plan;
  *snapshot_report = {};
  publication_observation report{*snapshot_report};
#else
  if (trimmed) *trimmed = {}; else *snapshot_report = {};
  publication_observation report = trimmed ? publication_observation{*trimmed} :
                                             publication_observation{*snapshot_report};
#endif
  result = previous_result;
  operation_timer elapsed{report.total_ns};
  if (!valid_merger(handle, err)) return false;
  auto& owner = *merger_;
  staged_merger_output output{memory_};
  const bool succeeded = [&]() noexcept {
    if (!owner.native.usable()) return fail(err, errc::invalid_graph, 0, "retained merger is poisoned; retire it before publication");
    uint32_t slot{}; if (!graph_slot(name, slot, err)) return false;
    if (!options_.output_bytes) return fail(err, errc::resource_limit, 0, "retained merger publication needs a positive output limit");
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
    if (trimmed) {
      if (!source_bytes || !options_.controller_bytes || !options_.score_bytes)
        return fail(err,errc::resource_limit,0,"trimmed merger publication needs positive SOURCE/controller/score limits");
      trimmed->source.limit_bytes = source_bytes;
      trimmed->controller.limit_bytes = options_.controller_bytes;
      trimmed->score.limit_bytes = options_.score_bytes;
      trimmed->output.limit_bytes = options_.output_bytes;
    }
#endif
    workspace_snapshot snapshot{};
    if (!list_objects(snapshot, err)) return false;
    uint64_t reservation{};
    if (!checked_add(snapshot.reserved_bytes, options_.output_bytes, reservation))
      return fail(err, errc::overflow, 0, "retained-merger output aggregate reservation overflow");
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
    if (trimmed) {
      if (!checked_add(reservation,source_bytes,reservation) ||
          !checked_add(reservation,options_.controller_bytes,reservation) ||
          !checked_add(reservation,options_.score_bytes,reservation))
        return fail(err,errc::overflow,0,"trimmed merger aggregate reservation overflow");
      trimmed->reserved_bytes = reservation;
    }
#endif
    if (reservation > options_.aggregate_bytes)
      return fail(err, errc::resource_limit, 0, "retained-merger output limit exceeds aggregate capacity");
    report.output.limit_bytes = options_.output_bytes;
    auto cancelled = [&]() noexcept {
      if (!options_.cancellation.stop_requested()) return false;
      report.cancelled = true;
      fail(err, errc::unsupported, 0, "retained merger publication cancelled at a synchronous boundary; no result published");
      return true;
    };
    if (cancelled()) return false;
    if (!owner.native.try_reconcile_subdag_contexts(report.reconciliation, err)) {
      if (!owner.native.usable()) {
        owner.phase = merger_phase::failed; owner.problem = err.code; owner.problem_offset = err.offset;
      }
      return false;
    }
    owner.phase = report.reconciliation.waiting ? merger_phase::waiting : merger_phase::ready;
    if (cancelled()) return false;
    if (report.reconciliation.waiting) return true;
    auto* allocation = memory_->allocate(sizeof(memory_budget), err); if (!allocation) return false;
    output.memory = ::new (allocation) memory_budget{options_.output_bytes};
    allocation = memory_->allocate(sizeof(graph), err); if (!allocation) return false;
    output.value = ::new (allocation) graph{};
    const load_options options{.memory=output.memory, .storage=options_.storage, .workers=1,
      .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
    if (cancelled()) return false;
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
    if (trimmed) {
      if (!trim_merger_output(owner.native,source_bytes,*output.value,*output.memory,*trimmed,err)) return false;
    } else
#endif
    {
      snapshot_report->snapshot_attempted = true;
      auto started = clock_ns();
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
      snapshot_report->snapshot_complete = plan ? owner.native.snapshot_prepared(*output.value, options, *plan, err) :
                                               owner.native.snapshot(*output.value, options, err);
#else
      snapshot_report->snapshot_complete = owner.native.snapshot(*output.value, options, err);
#endif
      if (snapshot_report->snapshot_complete && preserve_reference) {
        const byte_view original_id{owner.original_reference_id.data(), owner.original_reference_id.size()};
        const byte_view original_sequence{owner.original_reference_sequence.data(), owner.original_reference_sequence.size()};
        snapshot_report->snapshot_complete = restore_native_reference_id(*output.value, original_id, original_sequence,
                                                                        *owner.memory, err);
      }
      snapshot_report->snapshot_ns = clock_ns() - started;
      if (!snapshot_report->snapshot_complete) return false;
      report.output_nodes = output.value->nodes.size(); report.output_edges = output.value->edges.size();
      report.output_mutations = output.value->mutations.size(); report.output_alleles = output.value->alleles.size();
    }
    if (cancelled()) return false;
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
    if (!trimmed)
#endif
    {
      const auto started = clock_ns();
      snapshot_report->validated = validate_semantics(*output.value, options, err, &snapshot_report->validation);
      snapshot_report->validation_ns = clock_ns() - started;
      if (!snapshot_report->validated || cancelled()) return false;
    }
    auto& object = objects_[slot];
    detail::copy_name(object.name, name); object.value = output.value; object.private_budget = output.memory;
    object.kind = object_kind::merged_result; object.load_number = 0;
    result = {slot, object.generation, this}; report.result = result; report.published = true;
    report.output = observe(*output.memory); output.value = nullptr; output.memory = nullptr;
    return true;
  }();
  // READY reconciliation is retained even if later graph work fails. Only the
  // unpublished output retires here; prior snapshots and builder stay owned.
  output.discard(report.output);
  report.merge = owner.native.metrics;
  error observation{}; inspect_merger(handle, report.status, observation);
  return succeeded;
}

bool workspace::retire_merger(merger_handle handle, resident_merger_retire_report& report, error& err) noexcept {
  report = {};
  operation_timer elapsed{report.total_ns};
  if (!inspect_merger(handle, report.status, err)) return false;
  auto* retired = merger_; auto* budget = retired->memory; merger_ = nullptr;
  if (merger_generation_ != __UINT64_MAX__) ++merger_generation_;
  retired->~merger_owner(); memory_->deallocate(retired);
  report.released = observe(*budget);
  budget->~memory_budget(); memory_->deallocate(budget);
  return true;
}

} // namespace ogi_phylo::larch3
