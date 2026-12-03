#include <ogi_phylo/larch3_workspace.hpp>
#include "larch3_workspace_detail.hpp"
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
#include <ogi_phylo/larch3_grammar_union_trace.hpp>
#include "larch3_workspace_run.hpp"
#endif

namespace ogi_phylo::larch3 {
namespace {
using detail::add;
using detail::copy_name;
using detail::same_text;
using detail::valid_emission;
using detail::valid_genome_access;
using detail::valid_name;
resident_fitch_budget fitch_budget(const memory_budget& memory) noexcept {
  return {memory.limit(), memory.current(), memory.peak(), memory.scratch_peak(),
          memory.allocation_count(), memory.tracked_copy_bytes()};
}
struct staged_fitch_output {
  memory_budget* main{};
  memory_budget* memory{};
  graph* value{};
  void discard(resident_fitch_budget* observation = nullptr) noexcept {
    // Tables/genomes must be destroyed before their private budget descriptor.
    if (value) { value->~graph(); main->deallocate(value); value = nullptr; }
    if (memory) {
      if (observation) *observation = fitch_budget(*memory);
      memory->~memory_budget(); main->deallocate(memory); memory = nullptr;
    }
  }
  ~staged_fitch_output() { discard(); }
};
} // namespace

workspace::workspace(memory_budget& memory, workspace_options options) noexcept : memory_{&memory}, options_{options} {}
workspace::~workspace() { clear(); }
void workspace::clear() noexcept {
  // Stop/join execution and retire every borrower before its graph/budget.
  clear_native_chart_session();
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  clear_rs_local_domain();
  clear_rs_chart_session();
  clear_rs_chart_builder();
  clear_rs_descent_session();
  clear_rs_spr_session();
  clear_rs_local_spr_session();
  clear_rs_part_bank();
#endif
  clear_merger();
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  if (run_) { run_->~run_owner(); memory_->deallocate(run_); run_ = nullptr; }
  if (run_generation_ != __UINT64_MAX__) ++run_generation_;
#endif
  for (auto& object : objects_) {
    if (object.value) { object.value->~graph(); memory_->deallocate(object.value); object.value = nullptr; }
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
    if (object.fold) { object.fold->~rs_fold(); memory_->deallocate(object.fold); object.fold = nullptr; }
#endif
    if (object.private_budget && object.kind != object_kind::rs_fold) {
      object.private_budget->~memory_budget(); memory_->deallocate(object.private_budget); object.private_budget = nullptr;
    }
    object.private_budget = nullptr;
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
    object.search_cursor = {};
#endif
    object.name[0] = 0; object.load_number = 0; object.kind = object_kind::loaded_dag;
    object.generation = detail::next_graph_generation(object.generation);
  }
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  reclaim_rs_budgets();
#endif
}
uint64_t workspace::object_count() const noexcept {
  uint64_t count{}; for (const auto& object : objects_) if (object.occupied()) ++count; return count;
}
bool workspace::graph_slot(const char* name, uint32_t& slot, error& err,bool needs_slot) const noexcept {
  if (!valid_name(name)) return fail(err, errc::malformed, 0, "invalid object name (identifier, at most 63 bytes)");
  if(native_chart_name_is(name))
    return fail(err,errc::invalid_graph,0,"name is occupied by a native chart session");
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  if (rs_local_domain_name() && same_text(rs_local_domain_name(), name)) return fail(err,errc::invalid_graph,0,"name is occupied by a local RS domain");
  if (run_ && same_text(run_->name, name)) return fail(err, errc::invalid_graph, 0, "name is occupied by a retained search");
#endif
  if (merger_name() && same_text(merger_name(), name)) return fail(err, errc::invalid_graph, 0, "name is occupied by a retained merger");
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  if (rs_part_bank_name() && same_text(rs_part_bank_name(), name)) return fail(err, errc::invalid_graph, 0, "name is occupied by an RS part bank");
  if (rs_spr_session_name() && same_text(rs_spr_session_name(), name)) return fail(err, errc::invalid_graph, 0, "name is occupied by an RS SPR session");
  if (rs_local_spr_session_name() && same_text(rs_local_spr_session_name(), name)) return fail(err,errc::invalid_graph,0,"name is occupied by a local SPR session");
  if (rs_descent_session_name() && same_text(rs_descent_session_name(), name)) return fail(err,errc::invalid_graph,0,"name is occupied by an RS descent session");
  if (rs_chart_session_name() && same_text(rs_chart_session_name(), name)) return fail(err,errc::invalid_graph,0,"name is occupied by an RS chart session");
  if (rs_chart_builder_name() && same_text(rs_chart_builder_name(), name)) return fail(err,errc::invalid_graph,0,"name is occupied by an RS chart builder");
#endif
  slot = 16;
  for (uint32_t i = 0; i < 16; ++i) {
    if (objects_[i].occupied() && same_text(objects_[i].name, name))
      return fail(err, errc::invalid_graph, 0, "object name is occupied; replacement is not supported");
    if (!objects_[i].occupied() && detail::graph_generation_reusable(objects_[i].generation) && slot == 16) slot = i;
  }
  return !needs_slot || slot != 16 || fail(err, errc::resource_limit, 0, "workspace object limit (16) reached");
}
bool workspace::lookup(const char* name, object_handle& result, error& err) const noexcept {
  if (!valid_name(name)) return fail(err, errc::malformed, 0, "invalid object name (identifier, at most 63 bytes)");
  for (uint32_t i = 0; i < 16; ++i) if (objects_[i].occupied() && same_text(objects_[i].name, name)) {
    if (!objects_[i].value) return fail(err,errc::unsupported,0,"workspace object is an RS fold, not a graph");
    result = {i, objects_[i].generation, this}; return true;
  }
  return fail(err, errc::invalid_graph, 0, "unknown workspace object or wrong object kind");
}
const graph* workspace::graph_view(object_handle handle, error& err) const noexcept {
  if (handle.owner != this || handle.slot >= 16 || !objects_[handle.slot].occupied() || objects_[handle.slot].generation != handle.generation) {
    fail(err, errc::invalid_graph, 0, "invalid, foreign or stale workspace graph handle"); return nullptr;
  }
  if (!objects_[handle.slot].value) {
    fail(err,errc::unsupported,0,"RS fold cannot be borrowed as a graph"); return nullptr;
  }
  return objects_[handle.slot].value;
}
uint64_t workspace::reserved_bytes() const noexcept {
  uint64_t result = memory_->limit();
  for (const auto& object : objects_) if (object.value && object.private_budget && !add(result, object.private_budget->limit())) return __UINT64_MAX__;
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  for (const auto* holder = rs_budgets_; holder; holder = holder->next)
    if (!add(result, holder->budget.limit())) return __UINT64_MAX__;
  if (run_ && !add(result, run_->reservation)) return __UINT64_MAX__;
#endif
  if (!add(result, merger_reserved_bytes())) return __UINT64_MAX__;
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  if (!add(result, rs_part_bank_reserved_bytes())) return __UINT64_MAX__;
  if (!add(result, rs_spr_session_reserved_bytes())) return __UINT64_MAX__;
  if (!add(result, rs_descent_session_reserved_bytes())) return __UINT64_MAX__;
  if (!add(result, rs_chart_session_reserved_bytes())) return __UINT64_MAX__;
#endif
  if (!add(result, native_chart_session_reserved_bytes())) return __UINT64_MAX__;
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  if (options_.grammar_union_trace && !add(result,options_.grammar_union_trace->reserved_bytes()))
    return __UINT64_MAX__;
#endif
  return result;
}
bool workspace::admission(uint64_t extra, bool replacing_run, error& err) const noexcept {
  auto planned = reserved_bytes();
  if (planned == __UINT64_MAX__) return fail(err, errc::overflow, 0, "workspace aggregate reservation overflow");
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  if (replacing_run && run_) planned -= run_->reservation;
#else
  (void)replacing_run;
#endif
  if (!add(planned, extra)) return fail(err, errc::overflow, 0, "workspace aggregate reservation overflow");
  return planned <= options_.aggregate_bytes || fail(err, errc::resource_limit, 0, "workspace aggregate reserved limits exceed cap");
}
uint64_t workspace::owned_bytes() const noexcept {
  uint64_t result = memory_->current();
  for (const auto& object : objects_) if (object.value && object.private_budget && !add(result, object.private_budget->current())) return __UINT64_MAX__;
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  for (const auto* holder = rs_budgets_; holder; holder = holder->next)
    if (!add(result, holder->budget.current())) return __UINT64_MAX__;
  if (run_) {
    const auto m = run_->session.metrics(); const auto* source = run_->session.source();
    // The session includes its borrowed source budget. It has already been
    // counted above, even when that budget also owns other workspace graphs.
    const auto source_current = source && source->memory ? source->memory->current() : 0;
    if (m.owned_live_bytes < source_current || !add(result, m.owned_live_bytes - source_current)) return __UINT64_MAX__;
  }
#endif
  if (!add(result, merger_owned_bytes())) return __UINT64_MAX__;
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  if (!add(result, rs_part_bank_owned_bytes())) return __UINT64_MAX__;
  if (!add(result, rs_spr_session_owned_bytes())) return __UINT64_MAX__;
  if (!add(result, rs_descent_session_owned_bytes())) return __UINT64_MAX__;
  if (!add(result, rs_chart_session_owned_bytes())) return __UINT64_MAX__;
#endif
  if (!add(result, native_chart_session_owned_bytes())) return __UINT64_MAX__;
  return result;
}
uint64_t workspace::owned_peak_bytes() const noexcept {
  uint64_t result = memory_->peak();
  for (const auto& object : objects_) if (object.value && object.private_budget && !add(result, object.private_budget->peak())) return __UINT64_MAX__;
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  for (const auto* holder = rs_budgets_; holder; holder = holder->next)
    if (!add(result, holder->budget.peak())) return __UINT64_MAX__;
  if (run_) {
    const auto metrics = run_->session.metrics(); const auto* source = run_->session.source();
    const auto source_peak = source && source->memory ? source->memory->peak() : 0;
    if (metrics.owned_peak_upper_bound_bytes < source_peak ||
        !add(result, metrics.owned_peak_upper_bound_bytes - source_peak)) return __UINT64_MAX__;
  }
#endif
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  if (!add(result, rs_part_bank_peak_bytes()) || !add(result, rs_spr_session_peak_bytes()) ||
      !add(result,rs_descent_session_peak_bytes()) || !add(result,rs_chart_session_peak_bytes()))
    return __UINT64_MAX__;
#endif
  return add(result, merger_peak_bytes()) && add(result,native_chart_session_peak_bytes())
    ? result : __UINT64_MAX__;
}
bool workspace::list_objects(workspace_snapshot& result, error& err) const noexcept {
  workspace_snapshot snapshot{};
  snapshot.main_owned_bytes = memory_->current(); snapshot.main_reserved_bytes = memory_->limit();
  snapshot.aggregate_limit_bytes = options_.aggregate_bytes;
  snapshot.load_count = loads_; snapshot.inspection_count = inspections_;
  for (uint32_t i = 0; i < 16; ++i) {
    const auto& object = objects_[i]; if (!object.occupied()) continue;
    auto& row = snapshot.graphs[snapshot.graph_count++];
    copy_name(row.name, object.name);
    row.handle = {i, object.generation, this}; row.kind = object.kind;
    if (object.value) {
      row.nodes = object.value->nodes.size(); row.edges = object.value->edges.size();
      row.mutations = object.value->mutations.size();
    }
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
    else {
      const auto& fold = object.fold->metrics();
      row.nodes = fold.nodes; row.edges = fold.alternatives;
      ++snapshot.fold_count;
    }
#endif
    row.load_number = object.load_number;
    row.private_budget = object.private_budget != nullptr;
    if (object.private_budget) {
      row.private_owned_bytes = object.private_budget->current(); row.private_reserved_bytes = object.private_budget->limit();
      if (object.value && (!add(snapshot.private_owned_bytes, row.private_owned_bytes) || !add(snapshot.private_reserved_bytes, row.private_reserved_bytes)))
        return fail(err, errc::overflow, 0, "workspace private inventory accounting overflow");
    }
  }
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  // Immutable RS backing budgets are unique owners, independent of how many
  // named aliases currently refer to them (including no named source slot).
  for (const auto* holder = rs_budgets_; holder; holder = holder->next)
    if (!add(snapshot.private_owned_bytes, holder->budget.current()) || !add(snapshot.private_reserved_bytes, holder->budget.limit()))
      return fail(err, errc::overflow, 0, "workspace RS backing inventory accounting overflow");
  if (!add(snapshot.private_owned_bytes,rs_spr_session_owned_bytes()) ||
      !add(snapshot.private_reserved_bytes,rs_spr_session_reserved_bytes()))
    return fail(err,errc::overflow,0,"workspace RS SPR session inventory accounting overflow");
  if (options_.grammar_union_trace &&
      !add(snapshot.private_reserved_bytes,options_.grammar_union_trace->reserved_bytes()))
    return fail(err,errc::overflow,0,"workspace grammar trace reservation accounting overflow");
  if (!add(snapshot.private_owned_bytes,rs_descent_session_owned_bytes()) ||
      !add(snapshot.private_reserved_bytes,rs_descent_session_reserved_bytes()))
    return fail(err,errc::overflow,0,"workspace RS descent session inventory accounting overflow");
#endif
  if(native_chart_session_name()){
    resident_native_chart_session_report observed{};
    if(!describe_native_chart_session(observed,err))return false;
    snapshot.has_native_chart=true;auto& row=snapshot.native_chart;
    copy_name(row.name, native_chart_session_name());
    row.handle=observed.session;row.source_slot=observed.operation.source_slot;
    row.source_generation=observed.operation.source_generation;row.chart=observed.operation.chart;
    row.controller=observed.operation.controller;row.scratch=observed.operation.scratch;
    row.finish_attempted=observed.finish_attempted;
    if(!add(snapshot.private_owned_bytes,native_chart_session_owned_bytes())||
       !add(snapshot.private_reserved_bytes,native_chart_session_reserved_bytes()))
      return fail(err,errc::overflow,0,"workspace native chart inventory accounting overflow");
  }
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  if (rs_part_bank_name()) {
    rs_part_bank_stats bank{};
    if (!inspect_rs_part_bank({part_bank_generation_,this},bank,err)) return false;
    snapshot.has_part_bank=true;
    auto& row=snapshot.part_bank;
    copy_name(row.name, rs_part_bank_name());
    row.handle=bank.handle;row.version=bank.version;row.anchor_cut=bank.anchor_cut;row.donor_count=bank.donor_count;
    row.slot_options[0]=bank.family.slot_options[0];row.slot_options[1]=bank.family.slot_options[1];row.derivations=bank.family.derivations;
    row.owned_bytes=bank.owned_bytes;row.reserved_bytes=bank.reserved_bytes;
    if (!add(snapshot.private_owned_bytes,bank.owned_bytes)||!add(snapshot.private_reserved_bytes,bank.reserved_bytes))
      return fail(err,errc::overflow,0,"workspace RS part bank inventory accounting overflow");
  }
  if (rs_local_domain_name()) {
    resident_rs_local_domain_report domain{};
    if(!inspect_rs_local_domain({local_domain_generation_,this},domain,err))return false;
    snapshot.has_local_domain=true;auto& row=snapshot.local_domain;
    copy_name(row.name, rs_local_domain_name());
    row.handle=domain.handle;row.domain=domain.domain;
    // All eight provider holders were counted above. This named row is a
    // value observation and contributes no second reservation/owned charge.
  }
  if (run_) {
    const auto* source = run_->session.source();
    if (!source || !source->memory || run_->source.owner != this || run_->source.slot >= 16 ||
        objects_[run_->source.slot].value != source || objects_[run_->source.slot].generation != run_->source.generation)
      return fail(err, errc::invalid_graph, 0, "retained search inventory has an invalid source owner");
    const auto metrics = run_->session.metrics(); const auto source_bytes = source->memory->current();
    if (metrics.owned_live_bytes < source_bytes)
      return fail(err, errc::invalid_graph, 0, "retained search inventory cannot exclude borrowed source budget");
    snapshot.has_run = true;
    copy_name(snapshot.run.name, run_->name);
    snapshot.run.handle = {run_generation_, this}; snapshot.run.phase = run_->phase; snapshot.run.source = run_->source;
    snapshot.run_owned_bytes = metrics.owned_live_bytes - source_bytes; snapshot.run_reserved_bytes = run_->reservation;
  }
#endif
  if (merger_) {
    snapshot.has_merger = true;
    const auto* name = merger_name();
    copy_name(snapshot.merger.name, name);
    if (!inspect_merger({merger_generation_, this}, snapshot.merger.status, err)) return false;
  }
  snapshot.owned_bytes = snapshot.main_owned_bytes; snapshot.reserved_bytes = snapshot.main_reserved_bytes;
  if (!add(snapshot.owned_bytes, snapshot.private_owned_bytes) || !add(snapshot.owned_bytes, snapshot.run_owned_bytes) ||
      !add(snapshot.owned_bytes, merger_owned_bytes()) ||
      !add(snapshot.reserved_bytes, snapshot.private_reserved_bytes) || !add(snapshot.reserved_bytes, snapshot.run_reserved_bytes) ||
      !add(snapshot.reserved_bytes, merger_reserved_bytes()))
    return fail(err, errc::overflow, 0, "workspace total inventory accounting overflow");
  result = snapshot; return true;
}
bool workspace::save_graph(object_handle handle, const char* path, memory_budget& writer,
                           error& err, native_save_metrics& metrics) const noexcept {
  metrics = {};
  const auto* value = graph_view(handle, err); if (!value) return false;
  if (objects_[handle.slot].kind == object_kind::anchored_fragment)
    return fail(err, errc::unsupported, 0, "anchored fragments cannot be saved by the native projection writer");
  if (!value->finalized) return fail(err, errc::invalid_graph, 0, "save requires a finalized workspace graph");
  if (!path || !*path || same_text(path, "-")) return fail(err, errc::malformed, 0, "save requires a nonempty file path, not stdout or REPL input");
  size_t length{}; while (length < 4096 && path[length]) ++length;
  if (length == 4096) return fail(err, errc::resource_limit, 0, "save path exceeds 4095 bytes");
  bool aliases_workspace = &writer == memory_;
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  aliases_workspace = aliases_workspace || (run_ && &writer == &run_->controller);
#endif
  if (aliases_workspace)
    return fail(err, errc::invalid_graph, 0, "save writer must be a dedicated empty external budget");
  for (const auto& object : objects_) if (object.private_budget == &writer)
    return fail(err, errc::invalid_graph, 0, "save writer aliases a workspace result budget");
  if (writer.current()) return fail(err, errc::invalid_graph, 0, "save writer budget must be empty");
  workspace_snapshot snapshot{}; if (!list_objects(snapshot, err)) return false;
  uint64_t reservation{};
  if (!checked_add(snapshot.reserved_bytes, writer.limit(), reservation))
    return fail(err, errc::overflow, 0, "save writer aggregate reservation overflow");
  if (reservation > snapshot.aggregate_limit_bytes)
    return fail(err, errc::resource_limit, 0, "save writer limit exceeds remaining aggregate capacity");
#if defined(OGI_PHYLO_PUBLIC_RELEASE)
  return save_native_bounded_atomic(*value, path, options_.input.max_input_bytes, writer, err, metrics);
#else
  // The existing writer acquires bounded private scratch before O_EXCL creation
  // and releases it on every path. No workspace owner or view is retired here.
  return save_native(*value, path, writer, err, metrics);
#endif
}
bool workspace::load(const char* name, const char* path, object_handle& result, error& err) noexcept {
  uint32_t slot{}; if (!graph_slot(name, slot, err) || !admission(0, false, err)) return false;
  if (!path || !*path || same_text(path, "-")) return fail(err, errc::malformed, 0, "load requires a nonempty file path (stdin belongs to the REPL)");
  if (options_.workers < 1 || options_.workers > 64) return fail(err, errc::resource_limit, 0, "invalid loader worker count");
  if (loads_ == __UINT64_MAX__) return fail(err, errc::overflow, 0, "workspace load counter exhausted");
  input_source input;
  if (!input.open(path, options_.input, *memory_, err)) return false;
  auto* allocation = memory_->allocate(sizeof(graph), err); if (!allocation) return false;
  auto* value = ::new (allocation) graph{};
  load_options options{.memory=memory_, .storage=options_.storage, .workers=options_.workers,
                       .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
  options.native_clade_cancellation=options_.cancellation;
  if (!load_native(input.view(), options, *value, err) || !finalize_graph(*value, options, err)) {
    value->~graph(); memory_->deallocate(value); return false;
  }
  auto& object = objects_[slot];
  copy_name(object.name, name); object.value = value; object.load_number = ++loads_;
  object.kind = object_kind::loaded_dag;
  result = {slot, object.generation, this}; return true;
}
bool workspace::inspect(object_handle handle, object_stats& result, error& err) noexcept {
  const auto* value = graph_view(handle, err); if (!value) return false;
  if (inspections_ == __UINT64_MAX__) return fail(err, errc::overflow, 0, "workspace inspection counter exhausted");
  const auto& object = objects_[handle.slot];
  result = {handle, value->nodes.size(), value->edges.size(), value->mutations.size(), owned_bytes(), object.load_number, object.kind};
  result.native_clade_repair_work=value->metrics.native_clade_repair_work;
  result.native_clade_groups_repaired=value->metrics.native_clade_groups_repaired;
  result.native_clade_edges_reassigned=value->metrics.native_clade_edges_reassigned;
  ++inspections_; return true;
}
bool workspace::drop_graph(object_handle handle, error& err) noexcept {
  if (!graph_view(handle, err)) return false;
  if(native_chart_source_is(handle))
    return fail(err,errc::invalid_graph,0,"graph is a retained native chart source; chart_end before drop");
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  if (run_ && run_->source.owner == this && run_->source.slot == handle.slot && run_->source.generation == handle.generation)
    return fail(err, errc::invalid_graph, 0, "graph is a retained search source; retire that run before drop");
#endif
  auto& object = objects_[handle.slot];
  // Graph/table/genome destruction must run while its budget still exists.
  object.value->~graph(); memory_->deallocate(object.value); object.value = nullptr;
  if (object.private_budget) {
    object.private_budget->~memory_budget(); memory_->deallocate(object.private_budget); object.private_budget = nullptr;
  }
  object.name[0] = 0; object.load_number = 0; object.kind = object_kind::loaded_dag;
  object.generation = detail::next_graph_generation(object.generation);
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  reclaim_rs_budgets();
#endif
  return true;
}
bool workspace::fitch_trees(const resident_fitch_request* requested, size_t count,
                           object_handle (&outputs)[4], resident_fitch_report& report, error& err) noexcept {
  report = {};
  report.count = count;
  if (!valid_genome_access(options_.genome_access))
    return fail(err, errc::invalid_graph, 0, "invalid Fitch genome access policy");
  if (!valid_emission(options_.emission))
    return fail(err, errc::invalid_graph, 0, "invalid Fitch emission policy");
  if (!requested || !count || count > 4)
    return fail(err, errc::resource_limit, 0, "resident Fitch needs 1..4 source/destination requests");

  char names[4][64]{};
  object_handle handles[4]{};
  const graph* sources[4]{};
  uint32_t slots[4]{};
  object_kind output_kinds[4]{};
  // Copy every borrowed name/handle before effects. No request storage survives
  // the call, including when an input name points into an existing owner.
  for (size_t i = 0; i < count; ++i) {
    handles[i] = requested[i].source; report.jobs[i].source = handles[i];
    if (!valid_name(requested[i].destination))
      return fail(err, errc::malformed, i, "invalid Fitch destination (identifier, at most 63 bytes)");
    copy_name(names[i], requested[i].destination);
  }
  bool reserved_slots[16]{};
  for (size_t i = 0; i < count; ++i) {
    uint32_t available{};
    if (!graph_slot(names[i], available, err)) { err.offset = i; return false; }
    for (size_t j = 0; j < i; ++j) if (same_text(names[i], names[j]))
      return fail(err, errc::invalid_graph, i, "Fitch destination names must be distinct");
    slots[i] = 16;
    for (uint32_t j = 0; j < 16; ++j)
      if (!objects_[j].occupied() && !reserved_slots[j] && detail::graph_generation_reusable(objects_[j].generation)) {
        slots[i] = j; reserved_slots[j] = true; break;
      }
    if (slots[i] == 16) return fail(err, errc::resource_limit, i, "insufficient free workspace graph slots for Fitch batch");
    sources[i] = graph_view(handles[i], err); if (!sources[i]) { err.offset = i; return false; }
    const auto kind = objects_[handles[i].slot].kind;
    if (kind != object_kind::sampled_tree && kind != object_kind::fitch_tree && kind != object_kind::anchored_fragment && kind != object_kind::imported_tree)
      return fail(err, errc::invalid_graph, i, "Fitch requires an independently owned sampled/Fitch tree or anchored fragment; sample a DAG first");
    // Category belongs to each source, not to this batch or its shared owner
    // preparation. Even an empty-UA/repeatedly assigned fragment stays local.
    output_kinds[i] = kind == object_kind::anchored_fragment ? object_kind::anchored_fragment : object_kind::fitch_tree;
    if (!sources[i]->finalized || sources[i]->root >= sources[i]->nodes.size() ||
        sources[i]->nodes.size() > options_.max_nodes || sources[i]->edges.size() > options_.max_edges)
      return fail(err, errc::resource_limit, i, "Fitch source exceeds workspace graph bounds");
  }
  if (!options_.workers || options_.workers > 64 || !options_.controller_bytes ||
      !options_.output_bytes || !options_.tile_sites)
    return fail(err, errc::resource_limit, 0, "invalid resident Fitch worker/controller/output/tile plan");
  workspace_snapshot snapshot{};
  if (!list_objects(snapshot, err)) return false;
  uint64_t private_limits{}, reservation{};
  if (!checked_mul(count, options_.output_bytes, private_limits) ||
      !checked_add(snapshot.reserved_bytes, options_.controller_bytes, reservation) ||
      !checked_add(reservation, private_limits, reservation))
    return fail(err, errc::overflow, 0, "resident Fitch aggregate reservation overflow");
  report.reserved_bytes = reservation;
  if (reservation > options_.aggregate_bytes)
    return fail(err, errc::resource_limit, 0, "resident Fitch controller/output limits exceed aggregate capacity");

  memory_budget controller{options_.controller_bytes};
  staged_fitch_output staged[4]{};
  tree_fitch owners[4]{};
  const tree_fitch* job_owners[4]{};
  fitch_job jobs[4]{};
  for (size_t i = 0; i < count; ++i) {
    staged[i].main = memory_; report.jobs[i].output.limit_bytes = options_.output_bytes;
  }
  const bool succeeded = [&]() noexcept {
    const auto initialization_start = clock_ns();
    for (size_t i = 0; i < count; ++i) {
      for (size_t j = 0; j < i; ++j) if (sources[j] == sources[i]) { job_owners[i] = job_owners[j]; break; }
      if (job_owners[i]) continue;
      load_options options{.memory=&controller, .storage=options_.storage, .workers=options_.workers,
                           .max_nodes=options_.max_nodes, .max_edges=options_.max_edges,
                           .root_boundary={&sources[i]->genome_storage, sources[i]->nodes[sources[i]->root].genome}};
      if (!owners[i].initialize(*sources[i], options, err)) {
        report.initialization_ns = clock_ns() - initialization_start;
        report.jobs[i].status = fitch_job_status::failed;
        report.jobs[i].problem = err.code; report.jobs[i].problem_offset = err.offset;
        return false;
      }
      job_owners[i] = &owners[i]; ++report.initialized_sources;
    }
    report.initialization_ns = clock_ns() - initialization_start;
    // Serial initialization's scratch is gone. The SAME bounded controller now
    // owns only the joined native runtime; no phantom simultaneous setup LIMIT.
    for (size_t i = 0; i < count; ++i) {
      auto* budget_allocation = memory_->allocate(sizeof(memory_budget), err);
      if (!budget_allocation) return false;
      staged[i].memory = ::new (budget_allocation) memory_budget{options_.output_bytes};
      auto* graph_allocation = memory_->allocate(sizeof(graph), err);
      if (!graph_allocation) return false;
      staged[i].value = ::new (graph_allocation) graph{};
      jobs[i].id = i; jobs[i].owner = job_owners[i]; jobs[i].output = staged[i].value;
      jobs[i].options = {.memory=staged[i].memory, .storage=options_.storage, .workers=options_.workers,
                         .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
      jobs[i].algorithm = {options_.tile_sites, options_.max_active_sites, options_.max_node_site_work};
      jobs[i].algorithm.genome_access = options_.genome_access;
      jobs[i].algorithm.emission = options_.emission;
      jobs[i].algorithm.max_journal_entries = options_.max_journal_entries;
    }
    fitch_batch_options batch_options{.memory=&controller, .workers=options_.workers,
      .aggregate_owned_bytes=options_.aggregate_bytes, .cancellation=options_.cancellation};
    const bool completed = fitch_batch(jobs, count, batch_options, report.batch, err);
    for (size_t i = 0; i < count; ++i) {
      auto& observed = report.jobs[i]; const auto& job = jobs[i];
      observed.status = job.status; observed.problem = job.problem.code; observed.problem_offset = job.problem.offset;
      observed.reassignment = job.reassignment; observed.validation = job.validation;
    }
    if (!completed) return false;
    if (options_.cancellation.stop_requested())
      return fail(err, errc::unsupported, 0, "resident Fitch cancelled before publication; all outputs discarded");

    // Joined verified owners publish as one bounded noninterruptible commit.
    // Preserve each free slot's existing generation, including reused slots.
    object_handle committed[4]{};
    for (size_t i = 0; i < count; ++i) {
      auto& object = objects_[slots[i]];
      copy_name(object.name, names[i]);
      object.value = staged[i].value; object.private_budget = staged[i].memory;
      object.kind = output_kinds[i]; object.load_number = 0;
      report.jobs[i].output = fitch_budget(*staged[i].memory);
      staged[i].value = nullptr; staged[i].memory = nullptr;
      committed[i] = {slots[i], object.generation, this};
    }
    report.published = count;
    for (size_t i = 0; i < count; ++i) outputs[i] = committed[i];
    return true;
  }();
  // Successful native siblings on a failed attempt are destroyed here too.
  for (size_t i = 0; i < count; ++i) staged[i].discard(&report.jobs[i].output);
  report.controller = fitch_budget(controller);
  return succeeded;
}
} // namespace ogi_phylo::larch3
