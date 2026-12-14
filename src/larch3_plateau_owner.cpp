#include "larch3_plateau_owner.hpp"

#include <ogi/io/file_path.hpp>
#include <larch3/save_native.hpp>

namespace matsen::larch3::plateau {
namespace {

bool same(object_handle a, object_handle b) noexcept {
  return a.owner == b.owner && a.slot == b.slot && a.generation == b.generation;
}

bool finite(uint64_t value) noexcept { return value && value != __UINT64_MAX__; }

bool binding(const resident_native_chart_session_report& report, object_handle source) noexcept {
  return report.active && report.session.owner == source.owner &&
      report.operation.source_slot == source.slot && report.operation.source_generation == source.generation;
}

void drop(workspace& space, object_handle handle) noexcept {
  if (handle.owner) {
    error ignored{};
    space.drop_graph(handle, ignored);
  }
}

} // namespace

bool plateau_tree_score(const graph& tree, uint64_t& total, uint64_t& ua, error& err) noexcept {
  err = {};
  if (!tree.finalized || !tree.memory || tree.nodes.size() < 2 || tree.root >= tree.nodes.size() ||
      tree.edges.size() != tree.nodes.size() - 1)
    return fail(err, errc::invalid_graph, 0, "plateau offer requires a finalized whole tree");
  const auto& root = tree.nodes[tree.root];
  if (root.kind != node_kind::ua || root.incoming_count || root.outgoing_count != 1 || root.genome.count)
    return fail(err, errc::invalid_graph, tree.root, "plateau offer requires one reference-UA attachment");
  for (uint64_t id = 0; id < tree.nodes.size(); ++id)
    if (id != tree.root && (tree.nodes[id].kind == node_kind::ua || tree.nodes[id].incoming_count != 1))
      return fail(err, errc::invalid_graph, id, "plateau offer is not a single tree");

  uint64_t value{}, boundary{};
  for (const auto& edge : tree.edges) {
    if (edge.parent >= tree.nodes.size() || edge.child >= tree.nodes.size())
      return fail(err, errc::invalid_graph, edge.child, "plateau offer edge leaves the tree");
    genome_difference_cursor cursor{};
    if (!tree.genome_storage.begin_difference(tree.nodes[edge.parent].genome, tree.nodes[edge.child].genome,
                                              cursor, err)) return false;
    genome_difference difference{};
    uint64_t cost{};
    while (tree.genome_storage.next_difference(cursor, difference)) {
      if (!checked_add(cost, 1, cost))
        return fail(err, errc::overflow, edge.child, "plateau offer edge score overflows");
    }
    if (!checked_add(value, cost, value))
      return fail(err, errc::overflow, edge.child, "plateau offer total score overflows");
    if (edge.parent == tree.root) boundary = cost;
  }
  total = value;
  ua = boundary;
  return true;
}

plateau_owner::~plateau_owner() {
  if (session_.owner) {
    error ignored{};
    resident_native_chart_session_report ended{};
    space_.end_native_chart_session(session_, ended, ignored);
  }
  drop(space_, witness_.handle);
  drop(space_, source_);
}

bool plateau_owner::shape(object_handle source, plateau_admission& report, error& err) const noexcept {
  const auto* value = space_.graph_view(source, err);
  if (!value) return false;
  report.nodes = value->nodes.size();
  report.edges = value->edges.size();
  if (!report.nodes || !report.edges || report.nodes > limits_.max_source_nodes || report.edges > limits_.max_source_edges)
    return fail(err, errc::resource_limit, report.nodes, "plateau Source exceeds node or production limits");
  return measure_native(*value, limits_.max_snapshot_bytes, report.serialized_bytes, err);
}

bool plateau_owner::exact() const noexcept {
  const auto& metrics = chart_.operation.chart;
  return healthy() && metrics.initialized && metrics.completed && metrics.optimal && metrics.terminal &&
      !metrics.extension.pending && !metrics.cancelled && chart_.family_lower_bound_available &&
      chart_.native_upper_bound_available && chart_.family_lower_bound == chart_.native_upper_bound;
}

bool plateau_owner::observe(const resident_native_chart_session_report& report, error& err) noexcept {
  chart_ = report;
  if (!binding(report, source_) || report.session.generation != session_.generation ||
      report.operation.outcome == native_dag_chart_outcome::invalid ||
      (exact() && exact_total() > upper_)) {
    healthy_ = false;
    return fail(err, errc::invalid_graph, generation_, "plateau chart lost Source binding or contradicted its verified bound");
  }
  if (exact()) upper_ = exact_total();
  if (limits_.trace) limits_.trace->stats_.settled = exact();
  return true;
}

bool plateau_owner::open(object_handle source, error& err) noexcept {
  err = {};
  if (session_.owner || !healthy_ || !finite(limits_.max_source_nodes) || !finite(limits_.max_source_edges) ||
      !finite(limits_.max_snapshot_bytes) || !finite(limits_.repair_events) || !finite(limits_.max_repair_slices) ||
      !finite(limits_.membership_work) || !finite(limits_.membership_owner_bytes) ||
      !finite(limits_.membership_query_bytes) || !limits_.max_batch || limits_.max_batch > 4)
    return fail(err, errc::invalid_graph, 0, "plateau owner needs finite limits and one unbound Source");
  plateau_admission initial{};
  if (!shape(source, initial, err)) return false;
  resident_native_chart_session_report report{};
  if (!space_.begin_native_chart_session("plateau_chart", source, session_, report, err)) return false;
  source_ = source;
  if (observe(report, err)) {
    if (limits_.trace) {
      error ignored{};
      if (const auto* initial_source = space_.graph_view(source_, ignored))
        limits_.trace->open(source_, *initial_source);
      limits_.trace->stats_.settled = exact();
    }
    return true;
  }
  error cleanup{};
  space_.end_native_chart_session(session_, report, cleanup);
  session_ = {};
  source_ = {};
  return false;
}

bool plateau_owner::settle(uint64_t deadline_ns, error& err) noexcept {
  err = {};
  if (!healthy()) return fail(err, errc::invalid_graph, generation_, "plateau chart owner is unavailable");
  while (!exact() && !chart_.operation.chart.terminal) {
    if (limits_.cancellation.stop_requested() || (deadline_ns && clock_ns() >= deadline_ns))
      return fail(err, errc::resource_limit, work_slices_, "plateau chart settlement deadline reached");
    if (work_slices_ >= limits_.max_repair_slices)
      return fail(err, errc::resource_limit, work_slices_, "plateau chart settlement slice limit reached");
    resident_native_chart_session_report report{};
    const bool advanced = space_.advance_native_chart_session(session_, limits_.repair_events, report, err);
    const auto cause = err;
    ++work_slices_;
    if (!observe(report, err)) return false;
    if (!advanced && !chart_.operation.chart.terminal) {
      err = cause;
      return false;
    }
  }
  if (exact()) return true;
  const auto unsupported = chart_.operation.outcome == native_dag_chart_outcome::unsupported;
  return fail(err, unsupported ? errc::unsupported : errc::resource_limit,
              chart_.operation.chart.work, "plateau chart has no exact certificate for the current Source");
}

bool plateau_owner::can_offer(plateau_admission& report, error& err) const noexcept {
  err = {};
  report = {};
  report.generation = generation_;
  if (!healthy() || finished_)
    return fail(err, errc::invalid_graph, generation_, "plateau owner cannot admit another Source");
  if (!exact()) {
    report.pending = !chart_.operation.chart.terminal;
    return fail(err, errc::resource_limit, generation_, "plateau admission requires an exact current chart");
  }
  if (limits_.cancellation.stop_requested())
    return fail(err, errc::resource_limit, generation_, "plateau admission cancelled");
  return true;
}

bool plateau_owner::map(const graph& old, const graph& candidate, uint64_t& work,
                        bool& changed, error& err, joint_trace_record* draft,
                        object_handle input, joint_trace_kind kind) const noexcept {
  workspace_snapshot inventory{};
  if (!space_.list_objects(inventory, err)) return false;
  if (inventory.reserved_bytes >= inventory.aggregate_limit_bytes)
    return fail(err, errc::resource_limit, inventory.reserved_bytes, "plateau membership scratch exceeds aggregate capacity");
  if (work >= limits_.membership_work)
    return fail(err, errc::resource_limit, work, "plateau membership work limit reached");
  const auto available = inventory.aggregate_limit_bytes - inventory.reserved_bytes;
  const auto owner_bytes = limits_.membership_owner_bytes < available / 3
      ? limits_.membership_owner_bytes : available / 3;
  const auto query_bytes = limits_.membership_query_bytes < available - owner_bytes
      ? limits_.membership_query_bytes : available - owner_bytes;
  if (!owner_bytes || !query_bytes)
    return fail(err, errc::resource_limit, available, "plateau membership has no usable scratch capacity");
  memory_budget retained{owner_bytes}, query{query_bytes};
  dag_fitch_chart_extension mapping;
  dag_fitch_chart_extension_report report{};
  const bool embedded = mapping.initialize(old, candidate, retained, query,
      {limits_.max_source_nodes, limits_.max_source_edges, limits_.membership_work - work}, report,
      err, limits_.cancellation);
  if (report.work > limits_.membership_work - work)
    return fail(err, errc::invalid_graph, report.work, "plateau membership exceeded its work limit");
  work += report.work;
  changed = report.changed_nodes || report.changed_groups;
  if (!embedded) return false;
  if (!report.completed || !report.observations_preserved || !report.productions_preserved)
    return fail(err, errc::invalid_graph, work, "plateau membership check did not establish exact embedding");
  if (limits_.trace && draft) {
    const auto view = mapping.view();
    limits_.trace->stage_tree(*draft, input, old, candidate, &view, kind);
  }
  return true;
}

bool plateau_owner::extend(object_handle candidate, uint64_t checked_upper,
                           plateau_admission& report, error& err) noexcept {
  if (generation_ == __UINT64_MAX__)
    return fail(err, errc::overflow, generation_, "plateau Source generation exhausted");
  const auto previous = source_;
  const auto previous_total = exact_total();
  resident_native_chart_session_report extension{};
  struct capture { joint_trace* trace; object_handle next; } stage{limits_.trace, candidate};
  dag_fitch_chart_extension_observer observer{};
  if (stage.trace) {
    observer = {&stage, [](void* data, const graph& next, const dag_fitch_chart_extension_view& map) noexcept {
      const auto& c = *static_cast<capture*>(data);
      c.trace->advance(c.next, next, map);
    }};
  }
  if (!space_.extend_native_chart_session(session_, candidate, extension, err, observer)) {
    const auto cause = err;
    resident_native_chart_session_report current{};
    if (!space_.inspect_native_chart_session(session_, current, err) || !observe(current, err) ||
        !exact() || exact_total() != previous_total) {
      healthy_ = false;
      return fail(err, errc::invalid_graph, generation_, "plateau extension refusal lost the current certificate");
    }
    err = cause;
    return false;
  }
  source_ = candidate;
  ++generation_;
  report.generation = generation_;
  report.accepted = true;
  report.extension_work = extension.extension_work_delta;
  drop(space_, previous);
  if (!extension.extended || extension.previous_source_slot != previous.slot ||
      extension.previous_source_generation != previous.generation ||
      extension.proposed_source_slot != candidate.slot || extension.proposed_source_generation != candidate.generation) {
    healthy_ = false;
    return fail(err, errc::invalid_graph, generation_, "plateau extension receipt has another Source generation");
  }
  // The checked donor belongs to the new Source only after successful adoption.
  if (checked_upper < upper_) upper_ = checked_upper;
  if (!observe(extension, err)) return false;
  report.pending = !exact() && !chart_.operation.chart.terminal;
  return true;
}

bool plateau_owner::adopt(object_handle candidate, plateau_admission& report, error& err,
                          object_handle donor) noexcept {
  if (!can_offer(report, err)) return false;
  if (same(source_, candidate) && !donor.owner) {
    report.unchanged = true;
    return true;
  }
  if (same(witness_.handle, candidate))
    return fail(err, errc::invalid_graph, 0, "plateau Source cannot alias the owned checked tree");
  if (!shape(candidate, report, err)) return false;
  const auto* old = space_.graph_view(source_, err);
  const auto* proposed = space_.graph_view(candidate, err);
  if (!old || !proposed) return false;
  bool changed = !same(source_, candidate);
  if (changed && report.nodes <= old->nodes.size() && report.edges <= old->edges.size()) {
    if (!map(*old, *proposed, report.membership_work, changed, err)) return false;
  }
  joint_trace_record draft{};
  if (donor.owner) {
    const auto* input = space_.graph_view(donor, err);
    bool ignored{};
    if (!input || !map(*input, changed ? *proposed : *old, report.membership_work, ignored, err,
                       &draft, donor, joint_trace_kind::seed)) return false;
  }
  if (changed) {
    if (!extend(candidate, __UINT64_MAX__, report, err)) return false;
  } else report.unchanged = true;
  if (limits_.trace && (changed || donor.owner)) {
    if (!donor.owner)
      limits_.trace->stage_tree(draft, candidate, *proposed, *proposed, nullptr, joint_trace_kind::seed);
    limits_.trace->commit(draft, changed);
  }
  return true;
}

bool plateau_owner::offer(const object_handle* requested, size_t count, plateau_admission& report, error& err) noexcept {
  if (!can_offer(report, err)) return false;
  if (!requested || !count || count > limits_.max_batch)
    return fail(err, errc::resource_limit, count, "plateau offer batch exceeds its limit");
  return offer_loaded(requested, count, false, report, err);
}

bool plateau_owner::offer(const char* const* paths, size_t count, plateau_admission& report, error& err) noexcept {
  if (!can_offer(report, err)) return false;
  if (!paths || !count || count > limits_.max_batch)
    return fail(err, errc::resource_limit, count, "plateau offer batch exceeds its limit");
  static constexpr const char* names[] = {"plateau_donor0", "plateau_donor1", "plateau_donor2", "plateau_donor3",
                                           "plateau_donor4"};
  object_handle donors[4]{};
  const bool admitted = [&]() noexcept {
    size_t loaded{};
    for (size_t i = 0; i < count; ++i) {
      ogi::io::readonly_file_status file{};
      if (ogi::io::inspect_path(paths[i], file) || !file.regular || file.negative_size || !file.bytes)
        return fail(err, errc::io, i, "plateau offer requires a readable regular tree file");
      if (file.bytes > limits_.max_snapshot_bytes)
        return fail(err, errc::resource_limit, i, "plateau offer exceeds its input byte limit");
      while (loaded < sizeof(names) / sizeof(*names)) {
        object_handle existing{};
        error lookup{};
        if (!space_.lookup(names[loaded], existing, lookup)) break;
        ++loaded;
      }
      if (loaded == sizeof(names) / sizeof(*names))
        return fail(err, errc::resource_limit, i, "plateau tree name allowance exhausted");
      if (!space_.load(names[loaded++], paths[i], donors[i], err)) return false;
    }
    return offer_loaded(donors, count, true, report, err);
  }();
  for (const auto donor : donors)
    if (!same(witness_.handle, donor)) drop(space_, donor);
  return admitted;
}

bool plateau_owner::offer_loaded(const object_handle* donors, size_t count, bool owned,
                                 plateau_admission& report, error& err) noexcept {
  plateau_tree best{};
  const graph* inputs[4]{};
  joint_trace_record drafts[4]{};
  for (size_t i = 0; i < count; ++i) {
    inputs[i] = space_.graph_view(donors[i], err);
    plateau_tree candidate{donors[i]};
    if (!inputs[i] || !plateau_tree_score(*inputs[i], candidate.total, candidate.ua, err)) return false;
    drafts[i].total = candidate.total;
    drafts[i].ua = candidate.ua;
    drafts[i].score_known = true;
    if (!best.handle.owner || candidate.total < best.total) best = candidate;
  }

  merger_handle merger{};
  resident_merger_begin_report begun{};
  if (!space_.begin_merger("plateau_staging", source_, merger, begun, err)) return false;
  object_handle prospective{};
  const bool staged = [&]() noexcept {
    bool changed{};
    for (size_t i = 0; i < count; ++i) {
      resident_merger_add_report added{};
      if (!space_.add_merger(merger, donors[i], added, err) || !added.input.added) return false;
      if (added.status.nodes > limits_.max_source_nodes || added.status.edges > limits_.max_source_edges)
        return fail(err, errc::resource_limit, added.status.nodes, "plateau staged union exceeds its Source limits");
      changed = changed || added.status.nodes != begun.status.nodes || added.status.edges != begun.status.edges;
    }
    if (!changed) return true;
    const char* name = generation_ % 2 ? "plateau_source0" : "plateau_source1";
    resident_merger_publish_report published{};
    return space_.publish_merger_preserving_reference(name, merger, prospective, published, err) &&
      ((published.published && published.validated) ||
       fail(err, errc::invalid_graph, generation_, "plateau merger did not publish a validated union"));
  }();
  resident_merger_retire_report retired{};
  error cleanup{};
  const bool released = space_.retire_merger(merger, retired, cleanup);
  const bool adopted = [&]() noexcept {
    if (!staged) return false;
    if (!released) {
      err = cleanup;
      return false;
    }
    if (prospective.owner && !shape(prospective, report, err)) return false;
    const auto* candidate = space_.graph_view(prospective.owner ? prospective : source_, err);
    if (!candidate) return false;
    for (size_t i = 0; i < count; ++i) {
      bool changed{};
      if (!map(*inputs[i], *candidate, report.membership_work, changed, err, &drafts[i], donors[i])) return false;
    }
    report.verified = true;
    report.best_total = best.total;
    report.best_ua = best.ua;
    if (prospective.owner) {
      report.added = count;
      if (!extend(prospective, best.total, report, err)) return false;
    } else {
      if (best.total < exact_total()) {
        healthy_ = false;
        return fail(err, errc::invalid_graph, generation_, "plateau exact chart contradicts an embedded donor score");
      }
      report.unchanged = true;
    }
    uint64_t best_trace{};
    if (limits_.trace) {
      for (size_t i = 0; i < count; ++i) {
        const auto id = limits_.trace->commit(drafts[i], report.accepted);
        if (same(donors[i], best.handle)) best_trace = id;
      }
    }
    if (owned && (!witness_.handle.owner || best.total < witness_.total)) {
      drop(space_, witness_.handle);
      witness_ = best;
      if (limits_.trace) limits_.trace->stats_.witness_id = best_trace;
    }
    return true;
  }();
  if (!same(source_, prospective)) drop(space_, prospective);
  return adopted;
}

bool plateau_owner::checked_tree(plateau_tree& result) const noexcept {
  if (!healthy() || !witness_.handle.owner) return false;
  result = witness_;
  return true;
}

bool plateau_owner::materialize(bool finishing, plateau_tree& result, error& err) noexcept {
  err = {};
  if (!exact())
    return fail(err, healthy() ? errc::resource_limit : errc::invalid_graph,
                generation_, "plateau tree materialization requires an exact current Source");
  if (witness_.handle.owner && witness_.total == exact_total()) {
    result = witness_;
    if (finishing) finished_ = true;
    return true;
  }
  const auto total = exact_total();
  object_handle output{};
  resident_native_chart_session_report published{};
  // Capture the exact chart backpointers before reassignment can change
  // ancestral genomes. A failed membership/verification never enters history.
  joint_trace_record draft{};
  if (limits_.trace) limits_.trace->stage_chart(draft, space_, session_, source_, limits_.cancellation);
  // Keep the old checked witness alive until the new generation publishes.
  // Consecutive recombination gains can both need chart materialization.
  const char* checkpoint = "plateau_checkpoint";
  object_handle held{};
  error lookup{};
  if (!finishing && space_.lookup(checkpoint, held, lookup)) checkpoint = "plateau_checkpoint2";
  const bool ready = finishing ? space_.finish_native_chart_session("plateau_final", session_, output, published, err)
                              : space_.checkpoint_native_chart_session(checkpoint, session_, output, published, err);
  const auto cause = err;
  if (!observe(published, err)) {
    drop(space_, output);
    return false;
  }
  if (!ready) {
    err = cause;
    return false;
  }
  const auto& operation = published.operation;
  if (!operation.published || !operation.verified || !operation.source_verified ||
      !published.checked_witness_current || published.checked_source_slot != source_.slot ||
      published.checked_source_generation != source_.generation || published.checked_output_slot != output.slot ||
      published.checked_output_generation != output.generation || published.checked_upper_bound != total ||
      published.checked_ua > total) {
    drop(space_, output);
    healthy_ = false;
    return fail(err, errc::invalid_graph, generation_, "plateau materialization lacks verified current Source membership");
  }
  drop(space_, witness_.handle);
  witness_ = {output, total, published.checked_ua};
  if (limits_.trace) {
    draft.score_known = true;
    draft.total = total;
    draft.ua = published.checked_ua;
    limits_.trace->stats_.witness_id = limits_.trace->commit(draft, false);
  }
  result = witness_;
  if (finishing) finished_ = true;
  return true;
}

bool plateau_owner::exact_tree(plateau_tree& result, error& err) noexcept {
  return materialize(false, result, err);
}

bool plateau_owner::finish(plateau_tree& result, error& err) noexcept {
  return materialize(true, result, err);
}

} // namespace matsen::larch3::plateau
