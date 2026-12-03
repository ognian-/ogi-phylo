#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/larch3_grammar_union_trace.hpp>
#include <ogi/storage_geometry.hpp>
#include "larch3_productive_checkpoint.hpp"
#include "larch3_merger_enrichment_keeper.hpp"
#include "larch3_workspace_detail.hpp"

namespace ogi_phylo::larch3 {
namespace {
bool valid_merger_name(const char* name) noexcept {
  if (!name || !*name) return false;
  const auto letter = [](unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; };
  if (!letter(static_cast<unsigned char>(*name))) return false;
  for (size_t i = 0; name[i]; ++i)
    if (i >= 63 || (!letter(static_cast<unsigned char>(name[i])) && !(name[i] >= '0' && name[i] <= '9'))) return false;
  return true;
}
bool valid_fanout_radius_policy(fanout_radius_policy policy) noexcept {
  return policy == fanout_radius_policy::fixed || policy == fanout_radius_policy::endpoint_depth;
}
bool valid_minimum_sampling_policy(minimum_sampling_policy policy) noexcept {
  return policy == minimum_sampling_policy::local_edges || policy == minimum_sampling_policy::full_minimum_trees;
}
bool rf_sampling_domain(tree_sampling_domain domain) noexcept {
  return domain == tree_sampling_domain::minimum_rf_sum || domain == tree_sampling_domain::maximum_rf_sum;
}
double rf_convergence(tree_sampling_domain domain, int64_t value) noexcept {
  const double natural = double(value);
  return domain == tree_sampling_domain::maximum_rf_sum ? -natural : natural;
}
bool rf_patience_improvement(tree_sampling_domain domain, int64_t current, int64_t best) noexcept {
  const double observed = rf_convergence(domain,current);
  const double magnitude = observed < 0 ? -observed : observed;
  const double tolerance = 1e-10*(magnitude > 1 ? magnitude : 1);
  return observed < rf_convergence(domain,best)-tolerance;
}
bool valid_radius_scoring(working_fitch_scoring scoring) noexcept {
  return scoring == working_fitch_scoring::full_tree || scoring == working_fitch_scoring::affected_ancestors;
}
bool productive_policy(automatic_move_policy value) noexcept {
  return value==automatic_move_policy::automatic_default||value==automatic_move_policy::productive_endpoint;
}
bool grammar_engine(const automatic_round_options& operation,const workspace_options& workspace) noexcept {
  return workspace.spr_optimizer.edit_mode==radius_spr_edit_mode::grammar||
    (operation.explicit_productive&&operation.productive.edit_mode==radius_spr_edit_mode::grammar);
}
bool same_productive_options(const radius_spr_optimizer_options& a,const radius_spr_optimizer_options& b) noexcept {
  return a.radius==b.radius&&a.max_passes==b.max_passes&&a.max_commits==b.max_commits&&a.source_batch==b.source_batch&&
    a.max_source_visits==b.max_source_visits&&a.max_pairs==b.max_pairs&&a.max_publication_work==b.max_publication_work&&
    a.max_scan_ns==b.max_scan_ns&&a.changed_neighborhood==b.changed_neighborhood&&a.event_baseline==b.event_baseline&&
    a.new_graft_tail==b.new_graft_tail&&a.include_ancestors==b.include_ancestors&&a.normalize_zero_edges==b.normalize_zero_edges&&
    a.neutral_pulses==b.neutral_pulses&&a.neutral_steps==b.neutral_steps&&a.neutral_pairs==b.neutral_pairs&&
    a.neutral_seed==b.neutral_seed&&a.max_radius==b.max_radius&&a.wide_regions==b.wide_regions&&
    a.neutral_cohort_reuse==b.neutral_cohort_reuse&&a.edit_mode==b.edit_mode;
}
bool ordinary_productive_semantics(const automatic_round_options& operation,uint64_t workers) noexcept {
  const auto& s=operation.radii.scoring;
  return productive_policy(operation.move_policy)&&operation.sampling_domain==tree_sampling_domain::minimum_records&&
    (operation.move_policy==automatic_move_policy::productive_endpoint||!operation.explicit_scoring)&&
    !operation.selection.novelty.novelty_penalty&&s.parsimony_coefficient==1&&!s.novelty_coefficient&&
    s.cost_policy==weighted_cost_policy::explicit_coefficients&&!s.all_scored&&s.delta_ceiling==-1&&s.max_moves==1&&
    s.evaluation_lanes==1&&(s.scan_lanes==workers||(!operation.explicit_scan_lanes&&s.scan_lanes==1));
}
void resolve_productive_options(automatic_round_options& operation,const workspace_options& workspace) noexcept {
  if(!productive_policy(operation.move_policy))return;
  if(!operation.explicit_productive)operation.productive=workspace.spr_optimizer;
  if(grammar_engine(operation,workspace))operation.productive.edit_mode=radius_spr_edit_mode::grammar;
  if(!ordinary_productive_semantics(operation,workspace.workers))return;
  auto& policy=operation.productive;
  if(operation.selection.radius)policy.radius=operation.selection.radius;
  else operation.selection.radius=policy.radius;
  if(operation.selection.pair_cap){if(operation.selection.pair_cap<policy.max_pairs)policy.max_pairs=operation.selection.pair_cap;}
  else operation.selection.pair_cap=policy.max_pairs;
}
bool add_productive_usage(sampled_productive_usage& total,const sampled_productive_usage& part,error& err) noexcept {
  auto staged=total;
  const auto add=[&](uint64_t& a,uint64_t b) noexcept {return checked_add(a,b,a)||
    fail(err,errc::overflow,0,"productive loop observation overflows");};
  if(!add(staged.commits,part.commits)||!add(staged.strict_improvements,part.strict_improvements)||
     !add(staged.neutral_commits,part.neutral_commits)||!add(staged.source_visits,part.source_visits)||!add(staged.pairs,part.pairs)||
     !add(staged.publication_work,part.publication_work)||!add(staged.neutral_pulses,part.neutral_pulses)||
     !add(staged.neutral_pairs,part.neutral_pairs)||!add(staged.numeric_work,part.numeric_work)||!add(staged.optimizer_ns,part.optimizer_ns)||
     !add(staged.grammar_trials,part.grammar_trials)||!add(staged.grammar_commits,part.grammar_commits)||
     !add(staged.grammar_neutral_commits,part.grammar_neutral_commits))return false;
  total=staged;return true;
}
bool same_run_operation(const automatic_run_options& a, const automatic_run_options& b) noexcept {
  const auto& x = a.rounds; const auto& y = b.rounds;
  const auto& c = x.selection; const auto& d = y.selection;
  const auto& r = x.radii; const auto& t = y.radii;
  const auto& u = r.scoring; const auto& v = t.scoring;
  if (a.total_iterations != b.total_iterations || x.sample_seed != y.sample_seed || x.patience != y.patience ||
      x.source_bytes != y.source_bytes || x.initial_tree_bytes != y.initial_tree_bytes ||
      x.sampling_policy != y.sampling_policy || x.sampling_domain != y.sampling_domain || x.root_policy != y.root_policy ||
      x.move_policy != y.move_policy || x.explicit_scan_lanes != y.explicit_scan_lanes ||
      x.explicit_scoring != y.explicit_scoring ||
      (productive_policy(x.move_policy)&&(x.explicit_productive!=y.explicit_productive||!same_productive_options(x.productive,y.productive))) ||
      c.iteration != d.iteration || c.switch_after != d.switch_after || c.min_leaves != d.min_leaves ||
      c.max_leaves != d.max_leaves || c.selection_seed != d.selection_seed || c.radius != d.radius ||
      c.pair_cap != d.pair_cap || c.novelty.novelty_penalty != d.novelty.novelty_penalty ||
      (c.novelty.novelty_penalty && c.novelty.query_bytes != d.novelty.query_bytes) ||
      r.max_stages != t.max_stages || r.refresh_whole != t.refresh_whole ||
      (r.refresh_whole && (r.refresh_seed != t.refresh_seed || r.refresh_source_bytes != t.refresh_source_bytes)) ||
      u.parsimony_coefficient != v.parsimony_coefficient || u.novelty_coefficient != v.novelty_coefficient ||
      u.cost_policy != v.cost_policy ||
      u.all_scored != v.all_scored || (!u.all_scored && u.delta_ceiling != v.delta_ceiling) ||
      u.max_moves != v.max_moves || u.scan_lanes != v.scan_lanes || u.evaluation_lanes != v.evaluation_lanes ||
      (u.evaluation_lanes>1 && (u.evaluation_work_bytes != v.evaluation_work_bytes ||
        u.evaluation_output_bytes != v.evaluation_output_bytes)) ||
      (u.novelty_coefficient && u.query_bytes != v.query_bytes) || a.drift.enabled != b.drift.enabled) return false;
  if (!a.drift.enabled) return true;
  const auto& e = a.drift; const auto& f = b.drift;
  const auto& w = e.walk; const auto& z = f.walk;
  return e.mode == f.mode && e.every_step == f.every_step && e.sample_seed == f.sample_seed &&
    e.objective_source_bytes == f.objective_source_bytes && e.max_attempts == f.max_attempts &&
    w.radius == z.radius && w.pair_cap == z.pair_cap &&
    w.max_steps == z.max_steps && w.move_seed == z.move_seed && w.accept_threshold == z.accept_threshold &&
    w.worsening_budget == z.worsening_budget && w.selection == z.selection &&
    (w.selection != radius_spr_walk_selection::random_weighted ||
      (w.initial_temperature == z.initial_temperature && w.cooling_rate == z.cooling_rate)) &&
    (e.mode == automatic_drift_mode::walk_only ||
      (e.fanout_radius == f.fanout_radius &&
       (e.fanout_radius != fanout_radius_policy::fixed || e.fanout.radius == f.fanout.radius) &&
       e.fanout.pair_cap == f.fanout.pair_cap && e.fanout.max_moves == f.fanout.max_moves &&
       e.fanout.acceptance == f.fanout.acceptance && e.fanout.mode == f.fanout.mode &&
       e.fanout.scoring == f.fanout.scoring && e.materialization.lanes == f.materialization.lanes &&
       e.materialization.packet_pairs == f.materialization.packet_pairs &&
       e.materialization.source_policy == f.materialization.source_policy &&
       (e.materialization.lanes==1 || (e.materialization.work_bytes == f.materialization.work_bytes &&
        e.materialization.output_bytes == f.materialization.output_bytes))));
}
bool same_random_run_operation(const random_run_options& a,const random_run_options& b) noexcept {
  const auto& x=a.rounds; const auto& y=b.rounds;
  return a.total_iterations==b.total_iterations && x.sample_seed==y.sample_seed && x.move_seed==y.move_seed &&
    x.patience==y.patience && x.max_alternatives==y.max_alternatives && x.total_attempts==y.total_attempts &&
    x.source_bytes==y.source_bytes && x.tree_bytes==y.tree_bytes && x.sampling_policy==y.sampling_policy &&
    x.sampling_domain==y.sampling_domain && x.root_policy==y.root_policy && x.materialization.lanes==y.materialization.lanes &&
    (x.materialization.lanes==1 || (x.materialization.work_bytes==y.materialization.work_bytes && x.materialization.output_bytes==y.materialization.output_bytes));
}
resident_merge_budget observe(const memory_budget& memory) noexcept {
  return {memory.limit(), memory.current(), memory.peak(), memory.scratch_peak(),
          memory.allocation_count(), memory.tracked_copy_bytes()};
}
struct operation_timer {
  uint64_t& elapsed;
  uint64_t start{clock_ns()};
  ~operation_timer() { elapsed = clock_ns() - start; }
};
void observe_drift_segment(const radius_spr_walk_report& native, resident_auto_drift_row& row,
                           bool& seen) noexcept {
  if (!native.attempted) return;
  if (!seen) {
    row.initial_score = native.initial_score; row.initial_ua_score = native.initial_ua_score;
    row.initial_rng_state = native.initial_rng_state; seen = true;
  }
  row.score_known = native.score_known; row.score = native.score; row.ua_score = native.ua_score;
  row.final_rng_state = native.final_rng_state; row.rng_draws += native.rng_draws;
  row.accepted_steps += native.accepted_steps; row.profitable_commits += native.profitable_commits;
  row.neutral_commits += native.neutral_commits; row.worsening_commits += native.worsening_commits;
  row.worsening_spent += native.worsening_spent;
  row.no_eligible = row.no_eligible || native.no_eligible;
  row.budget_blocked = row.budget_blocked || native.worsening_budget_exhausted;
  row.last = native.last;
}
uint64_t failed_add(const resident_feedback_assignment& value) noexcept {
  return value.add_attempted && !value.added;
}
void observe_drift_fanout(const resident_walk_fanout_report& fanout, size_t count,
                         resident_auto_drift_row* rows, resident_auto_drift_trace& trace) noexcept {
  trace.alternatives_added = fanout.alternatives_added;
  for (size_t i = 0; i < count; ++i) {
    rows[i].fanout_ranked = fanout.jobs[i].search.ranked_moves;
    rows[i].fanout_status = fanout.jobs[i].status; rows[i].fanout_problem = fanout.jobs[i].problem;
    rows[i].fanout_problem_offset = fanout.jobs[i].problem_offset;
    rows[i].fanout_depth_known = fanout.jobs[i].depth_known;
    rows[i].fanout_endpoint_depth = fanout.jobs[i].endpoint_depth;
    rows[i].fanout_effective_radius = fanout.jobs[i].effective_radius;
    for (const auto& rank : fanout.rank) {
      const auto& assignment = rank.jobs[i].assignment;
      rows[i].fanout_added += assignment.added;
      trace.public_add_attempts += failed_add(assignment);
    }
  }
}
// Concrete retained producers share owner admission/state, not leaf reports.
struct producer_observation {
  merger_stats& before; merger_stats& status;
  uint64_t& total_ns; errc& problem; uint64_t& problem_offset;
  merge_metrics& merge;
  template<class Report> explicit producer_observation(Report& r) noexcept
    : before{r.before}, status{r.status}, total_ns{r.total_ns}, problem{r.problem},
      problem_offset{r.problem_offset}, merge{r.merge} {}
};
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

// One call-local bridge into the existing driver; no owner survives a chunk.
struct workspace::automatic_chunk_context {
  uint64_t first{}, total{}, caller_report_bytes{};
  automatic_run_progress prior{};
  bool admitted{}, pending_resume{};
};
struct workspace::random_chunk_context {
  uint64_t first{}, total{}, caller_report_bytes{};
  random_run_progress prior{};
  bool admitted{};
};

struct workspace::merger_owner {
  memory_budget* memory{};
  // Owned provenance for reference-preserving snapshots and enrichment.
  // Ordinary scientific publication retains its metadata projection contract.
  buffer<uint8_t> original_reference_id,original_reference_sequence;
  merge_dag native{};
  memory_budget checkpoint_control;
  native_enrichment_checkpoint_session checkpoint;
  char name[64]{};
  merger_phase phase{merger_phase::ready};
  errc problem{errc::none};
  uint64_t problem_offset{};
  automatic_run_state automatic{};
  random_run_state random{};
  explicit merger_owner(memory_budget& budget,uint64_t checkpoint_control_bytes) noexcept : memory{&budget},
    original_reference_id{budget},original_reference_sequence{budget},checkpoint_control{checkpoint_control_bytes} {}
};

const char* workspace::merger_name() const noexcept { return merger_ ? merger_->name : nullptr; }
uint64_t workspace::merger_owned_bytes() const noexcept {
  uint64_t total{};return !merger_?0:checked_add(merger_->memory->current(),merger_->checkpoint.owned_bytes(),total)?total:__UINT64_MAX__;
}
uint64_t workspace::merger_reserved_bytes() const noexcept {
  uint64_t total{};return !merger_?0:checked_add(merger_->memory->limit(),merger_->checkpoint.reserved_bytes(),total)?total:__UINT64_MAX__;
}
uint64_t workspace::merger_peak_bytes() const noexcept {
  uint64_t total{};return !merger_?0:checked_add(merger_->memory->peak(),merger_->checkpoint.peak_bytes(),total)?total:__UINT64_MAX__;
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
  if (!valid_merger_name(name)) return fail(err, errc::malformed, 0, "invalid merger name (identifier, at most 63 bytes)");
  if (!merger_ || strcmp(name, merger_->name)) return fail(err, errc::invalid_graph, 0, "unknown retained merger or wrong object kind");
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
  if (!valid_merger_name(name)) return fail(err, errc::malformed, 0, "invalid merger name (identifier, at most 63 bytes)");
  if(native_chart_name_is(name))return fail(err,errc::invalid_graph,0,"merger name is occupied by a native chart session");
  if (merger_) return fail(err, errc::invalid_graph, 0, "one retained merger is already present; retire it before beginning another");
  if (merger_generation_ == __UINT64_MAX__) return fail(err, errc::overflow, 0, "retained-merger generation exhausted");
  for (const auto& object : objects_) if (object.occupied() && !strcmp(object.name, name))
    return fail(err, errc::invalid_graph, 0, object.fold?"merger name is occupied by an RS fold":"merger name is occupied by a graph");
  run_handle existing{}; error ignored{};
  if (lookup_run(name, existing, ignored)) return fail(err, errc::invalid_graph, 0, "merger name is occupied by a retained search");
  if (rs_part_bank_name() && !strcmp(rs_part_bank_name(),name)) return fail(err,errc::invalid_graph,0,"merger name is occupied by an RS part bank");
  if (rs_spr_session_name() && !strcmp(rs_spr_session_name(),name)) return fail(err,errc::invalid_graph,0,"merger name is occupied by an RS SPR session");
  if (rs_descent_session_name() && !strcmp(rs_descent_session_name(),name)) return fail(err,errc::invalid_graph,0,"merger name is occupied by an RS descent session");
  if (rs_chart_session_name() && !strcmp(rs_chart_session_name(),name)) return fail(err,errc::invalid_graph,0,"merger name is occupied by an RS chart session");
  if (rs_local_domain_name() && !strcmp(rs_local_domain_name(),name)) return fail(err,errc::invalid_graph,0,"merger name is occupied by a local RS domain");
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
  memcpy(candidate->name, name, strlen(name) + 1);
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

bool workspace::stage_merger(merger_handle handle, object_handle donor_handle, uint64_t source_edge,
                             resident_merger_stage_report& report, error& err) noexcept {
  report = {}; report.source = donor_handle;
  operation_timer elapsed{report.total_ns};
  if (!valid_merger(handle, err)) return false;
  auto& owner = *merger_;
  const bool succeeded = [&]() noexcept {
    if (!owner.native.usable()) return fail(err, errc::invalid_graph, 0, "retained merger is poisoned; retire it before further work");
    const auto* donor = graph_view(donor_handle, err); if (!donor) return false;
    if (objects_[donor_handle.slot].kind == object_kind::anchored_fragment || !donor->finalized ||
        !donor->memory || donor->root >= donor->nodes.size())
      return fail(err, errc::invalid_graph, 0, "merger stage requires an ordinary finalized DONOR");
    if (donor->nodes[donor->root].genome.id || donor->nodes[donor->root].genome.count)
      return fail(err, errc::unsupported, donor->root, "merger stage requires an ordinary reference-UA DONOR");
    if (donor->nodes.size() > options_.max_nodes || donor->edges.size() > options_.max_edges)
      return fail(err, errc::resource_limit, 0, "retained-merger DONOR exceeds workspace graph bounds");
    if (source_edge >= donor->edges.size()) return fail(err, errc::invalid_graph, source_edge, "subdag source edge is outside the donor");
    const auto& edge = donor->edges[source_edge];
    if (edge.parent >= donor->nodes.size() || edge.child >= donor->nodes.size() || edge.parent == donor->root || edge.child == donor->root)
      return fail(err, errc::unsupported, source_edge, "subdag source edge requires a real non-UA parent and child");
    // No new private LIMIT is acquired, but held graph/run/output limits still
    // participate in admission. Exact checked inventory avoids sentinel sums.
    workspace_snapshot snapshot{};
    if (!list_objects(snapshot, err)) return false;
    if (snapshot.reserved_bytes > options_.aggregate_bytes)
      return fail(err, errc::resource_limit, 0, "retained-merger held limits exceed aggregate capacity");
    auto cancelled = [&]() noexcept {
      if (!options_.cancellation.stop_requested()) return false;
      report.cancelled = true;
      fail(err, errc::unsupported, 0, "retained merger stage cancelled at a synchronous boundary; accepted staged prefix is retained");
      return true;
    };
    if (cancelled()) return false;
    if (!owner.native.stage_subdag_contexts(*donor, source_edge, report.stage, err)) {
      if (!owner.native.usable()) {
        owner.phase = merger_phase::failed; owner.problem = err.code; owner.problem_offset = err.offset;
      }
      return false;
    }
    owner.phase = merger_phase::staged;
    return !cancelled();
  }();
  error observation{}; inspect_merger(handle, report.status, observation);
  return succeeded;
}

bool workspace::stage_merger_fragment(merger_handle handle, object_handle source_handle,
                                      resident_merger_fragment_report& report, error& err) noexcept {
  report = {}; report.source = source_handle;
  operation_timer elapsed{report.total_ns};
  if (!valid_merger(handle, err)) return false;
  auto& owner = *merger_;
  const bool succeeded = [&]() noexcept {
    if (!owner.native.usable()) return fail(err, errc::invalid_graph, 0, "retained merger is poisoned; retire it before further work");
    const auto* source = graph_view(source_handle, err); if (!source) return false;
    if (objects_[source_handle.slot].kind != object_kind::anchored_fragment)
      return fail(err, errc::invalid_graph, 0, "merger fragment stage requires an explicitly tagged anchored fragment");
    if (!source->finalized || !source->memory || source->root != 0 || source->nodes.size() < 2 ||
        source->edges.size() != source->nodes.size() - 1)
      return fail(err, errc::invalid_graph, 0, "merger fragment stage requires a compact finalized TREE with UA node0");
    if (source->nodes.size() > options_.max_nodes || source->edges.size() > options_.max_edges)
      return fail(err, errc::resource_limit, 0, "retained-merger fragment exceeds workspace graph bounds");
    // An empty actual boundary remains an anchored fragment. Do not apply the
    // ordinary-input UA probe or change its stored boundary before validation.
    workspace_snapshot snapshot{};
    if (!list_objects(snapshot, err)) return false;
    if (snapshot.reserved_bytes > options_.aggregate_bytes)
      return fail(err, errc::resource_limit, 0, "retained-merger held limits exceed aggregate capacity");
    auto cancelled = [&]() noexcept {
      if (!options_.cancellation.stop_requested()) return false;
      report.cancelled = true;
      fail(err, errc::unsupported, 0, "retained merger fragment stage cancelled at a synchronous boundary; accepted staged prefix is retained");
      return true;
    };
    if (cancelled()) return false;
    if (!owner.native.stage_fragment_contexts(*source, report.stage, err)) {
      if (!owner.native.usable()) {
        owner.phase = merger_phase::failed; owner.problem = err.code; owner.problem_offset = err.offset;
      }
      return false;
    }
    owner.phase = merger_phase::staged;
    return !cancelled();
  }();
  error observation{}; inspect_merger(handle, report.status, observation);
  return succeeded;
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
    if (auto* trace=options_.grammar_union_trace) {
      grammar_union_trace_member member{.role=grammar_union_trace_role::explicit_add,
        .merger_generation=merger_generation_,.sample=source_handle.generation};
      const load_options held{.storage=options_.storage,.workers=1,
        .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
      uint64_t receipt{};
      captured=trace->new_donor(member,err)&&trace->add(owner.native,*source,member,held,
        options_.cancellation,report.input.added,receipt,err);
    } else captured=report.input.added=owner.native.add(*source,err);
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

bool workspace::add_merger_prepared(merger_handle handle, const object_handle* requested,
                                    size_t count, resident_merger_prepared_add_report& report,
                                    error& err) noexcept {
  return add_merger_prepared(handle, requested, count, merge_preparation_scope::genomes_only, report, err);
}
bool workspace::add_merger_prepared(merger_handle handle, const object_handle* requested,
                                    size_t count, merge_preparation_scope scope,
                                    resident_merger_prepared_add_report& report, error& err) noexcept {
  if (scope != merge_preparation_scope::genomes_only && scope != merge_preparation_scope::structural)
    return fail(err, errc::invalid_graph, 0, "invalid merge preparation scope");
  object_handle handles[4]{};
  if (requested && count && count <= 4)
    for (size_t i = 0; i < count; ++i) handles[i] = requested[i];
  report = {}; report.count = count;
  operation_timer elapsed{report.total_ns};
  if (!valid_merger(handle, err)) return false;
  auto& owner = *merger_;
  error observation{}; inspect_merger(handle, report.before, observation);
  const bool succeeded = [&]() noexcept {
    if (!owner.native.usable())
      return fail(err, errc::invalid_graph, 0, "retained merger is poisoned; retire it before further work");
    if (!requested || !count || count > 4)
      return fail(err, errc::resource_limit, 0, "retained prepared ingestion needs 1..4 ordered source handles");
    const graph* sources[4]{}; size_t first[4]{}, mapping[4]{}, unique{};
    for (size_t i = 0; i < count; ++i) {
      report.inputs[i].source = handles[i];
      sources[i] = graph_view(handles[i], err); if (!sources[i]) { err.offset = i; return false; }
      const auto& source = *sources[i];
      if (objects_[handles[i].slot].kind == object_kind::anchored_fragment || !source.finalized ||
          !source.memory || source.root >= source.nodes.size())
        return fail(err, errc::invalid_graph, i, "merger add requires an ordinary finalized complete source");
      if (source.nodes.size() > options_.max_nodes || source.edges.size() > options_.max_edges)
        return fail(err, errc::resource_limit, i, "retained-merger source exceeds workspace graph bounds");
      if (source.nodes[source.root].genome.id || source.nodes[source.root].genome.count) {
        genome_difference_cursor probe{}; error ignored{};
        const auto boundary = source.nodes[source.root].genome;
        if (source.genome_storage.begin_difference(boundary, boundary, probe, ignored))
          return fail(err, errc::unsupported, source.root, "ordinary merge input requires a reference UA; use anchored ingestion for fixed boundaries");
      }
      size_t index = unique;
      for (size_t k = 0; k < unique; ++k) {
        const auto& prior = handles[first[k]];
        if (handles[i].owner == prior.owner && handles[i].slot == prior.slot && handles[i].generation == prior.generation) {
          index = k; break;
        }
      }
      if (index == unique) {
        first[unique] = i; report.preparations[unique].source = handles[i];
        report.preparations[unique].input_index = i; ++unique;
      }
      mapping[i] = index; report.input_to_preparation[i] = index;
    }
    report.unique_sources = unique;
    if (!options_.workers || options_.workers > 64 || !options_.controller_bytes || !options_.merge_preparation_bytes)
      return fail(err, errc::resource_limit, 0, "invalid retained prepared-ingestion worker/private-budget plan");
    workspace_snapshot inventory{}; if (!list_objects(inventory, err)) return false;
    uint64_t private_limits{}, reservation{};
    if (!checked_mul(unique, options_.merge_preparation_bytes, private_limits) ||
        !checked_add(inventory.reserved_bytes, options_.controller_bytes, reservation) ||
        !checked_add(reservation, private_limits, reservation))
      return fail(err, errc::overflow, 0, "retained prepared-ingestion aggregate reservation overflow");
    report.reserved_bytes = reservation;
    report.controller.limit_bytes = options_.controller_bytes;
    for (size_t i = 0; i < unique; ++i) report.preparations[i].memory.limit_bytes = options_.merge_preparation_bytes;
    if (reservation > options_.aggregate_bytes)
      return fail(err, errc::resource_limit, 0, "retained prepared-ingestion held/private LIMITs exceed aggregate capacity");
    const auto cancelled = [&]() noexcept {
      if (!options_.cancellation.stop_requested()) return false;
      report.cancelled = true;
      fail(err, errc::unsupported, 0, "retained prepared ingestion cancelled; accepted input prefix is retained");
      return true;
    };
    if (cancelled()) return false;
    // Concrete shared79 work storage is private, not a fabricated public graph
    // operation. Export only meaningful neutral ingestion observations below.
    resident_prepared_merge_report work{};
    work.common.count = count;
    for (size_t i = 0; i < count; ++i) work.common.inputs[i].source = handles[i];
    const bool imported = run_prepared_imports(owner.native, sources, first, mapping,
                                               count, unique, work, scope, err, true);
    report.added = work.common.added; report.cancelled = work.common.cancelled;
    report.batch = work.batch; report.controller = work.controller;
    report.source_current_bytes = work.source_current_bytes;
    report.controller_current_bytes = work.controller_current_bytes;
    for (size_t i = 0; i < count; ++i) { report.inputs[i] = work.common.inputs[i]; report.imports[i] = work.imports[i]; }
    for (size_t i = 0; i < unique; ++i) {
      report.preparations[i].status = work.preparations[i].status;
      report.preparations[i].preparation = work.preparations[i].preparation;
      report.preparations[i].memory = work.preparations[i].memory;
    }
    return imported && !cancelled();
  }();
  bool attempted{};
  for (size_t i = 0; i < 4; ++i) attempted = attempted || report.imports[i].attempted;
  // No native attempt means no owner mutation, including a proven WAITING
  // phase or its latched poison cause. Actual imports expose their real prefix.
  if (attempted) {
    if (!owner.native.usable()) {
      owner.phase = merger_phase::failed; owner.problem = err.code; owner.problem_offset = err.offset;
    } else owner.phase = owner.native.retained_subdag_status().dirty ? merger_phase::staged : merger_phase::ready;
  }
  report.cumulative = owner.native.metrics;
  observation = {}; inspect_merger(handle, report.after, observation);
  return succeeded;
}

bool workspace::collect_merger(merger_handle handle, uint64_t seed, uint64_t start,
                               size_t count, uint64_t radius, uint64_t pair_cap,
                               uint64_t max_moves, resident_merger_collect_report& report,
                               error& err) noexcept {
  return collect_merger(handle, seed, start, count, radius, pair_cap, max_moves,
    radius_spr_collect_acceptance::strict_profitable, report, err);
}
bool workspace::collect_merger(merger_handle handle, uint64_t seed, uint64_t start,
                               size_t count, uint64_t radius, uint64_t pair_cap,
                               uint64_t max_moves, radius_spr_collect_acceptance acceptance,
                               resident_merger_collect_report& report, error& err) noexcept {
  report = {};
  report.sample_seed = seed; report.start = start; report.count = count;
  report.radius = radius; report.pair_cap = pair_cap; report.max_moves = max_moves;
  return produce_merger_impl(handle, seed, 0, start, count, radius, pair_cap,
    max_moves, acceptance, &report, nullptr, err);
}
bool workspace::collect_merger_all(merger_handle handle, uint64_t seed, uint64_t start,
                                   size_t count, uint64_t radius, uint64_t pair_cap,
                                   resident_merger_collect_all_report& report, error& err) noexcept {
  report = {};
  report.sample_seed = seed; report.start = start; report.count = count;
  report.radius = radius; report.pair_cap = pair_cap; report.caller_report_bytes = sizeof(report);
  return produce_merger_impl(handle, seed, 0, start, count, radius, pair_cap,
    0, radius_spr_collect_acceptance::strict_profitable, nullptr, nullptr, err, nullptr, nullptr, &report);
}
bool workspace::collect_merger_fragments_all(merger_handle handle, const object_handle* requested,
                                             size_t count, uint64_t start, uint64_t radius,
                                             uint64_t pair_cap, resident_merger_fragments_all_report& report,
                                             error& err) noexcept {
  return collect_merger_fragments_all(handle,requested,count,start,radius,pair_cap,all_novelty_options{},report,err);
}
bool workspace::collect_merger_fragments_all(merger_handle handle, const object_handle* requested,
                                             size_t count, uint64_t start, uint64_t radius,
                                             uint64_t pair_cap, const all_novelty_options& operation,
                                             resident_merger_fragments_all_report& report, error& err) noexcept {
  const auto copied = operation;
  object_handle sources[4]{};
  const bool bounded = requested && count && count <= 4;
  if (bounded) for (size_t i = 0; i < count; ++i) sources[i] = requested[i];
  report = {}; report.count = count; report.start = start;
  report.novelty.operation = copied;
  report.radius = radius; report.pair_cap = pair_cap; report.caller_report_bytes = sizeof(report);
  if (bounded) for (size_t i = 0; i < count; ++i) report.sources[i] = sources[i];
  operation_timer elapsed{report.total_ns};
  if (!bounded) {
    error observation{};
    if (valid_merger(handle,observation)) {
      inspect_merger(handle,report.before,observation); report.status = report.before;
      report.merge = merger_->native.metrics;
    }
    fail(err,errc::resource_limit,0,"fragment ALL collection needs 1..4 donor handles");
    report.problem = err.code; report.problem_offset = err.offset; return false;
  }
  merge_metrics before{}; error ignored{};
  if (valid_merger(handle,ignored)) before = merger_->native.metrics;
  const bool succeeded = produce_merger_impl(handle,0,0,start,count,radius,pair_cap,0,
    radius_spr_collect_acceptance::strict_profitable,nullptr,nullptr,err,nullptr,nullptr,nullptr,&report);
  const auto& after = report.merge;
  if (report.before.handle.owner == this) {
    report.fragment_calls = after.fragment_calls-before.fragment_calls;
    report.fragment_successes = after.fragment_successes-before.fragment_successes;
    report.fragment_failures = after.fragment_failures-before.fragment_failures;
    report.fragment_attempt_ns = after.fragment_attempt_ns-before.fragment_attempt_ns;
    auto& w = report.context_work;
    w.setup_ns = after.fragment_setup_ns-before.fragment_setup_ns;
    w.validation_ns = after.fragment_validation_ns-before.fragment_validation_ns;
    w.local_ns = after.fragment_local_ns-before.fragment_local_ns;
    w.context_ns = after.fragment_context_ns-before.fragment_context_ns;
    w.statistics_ns = after.fragment_statistics_ns-before.fragment_statistics_ns;
    w.local_nodes = after.fragment_local_nodes-before.fragment_local_nodes;
    w.internal_edges = after.fragment_internal_edges-before.fragment_internal_edges;
    w.context_attachments = after.fragment_context_attachments-before.fragment_context_attachments;
    w.context_node_scans = after.fragment_context_node_scans-before.fragment_context_node_scans;
    w.context_partition_probes = after.fragment_context_partition_probes-before.fragment_context_partition_probes;
    w.statistics_leaf_sets = after.fragment_statistics_leaf_sets-before.fragment_statistics_leaf_sets;
    const auto& a = after.fragment_projection_work; const auto& b = before.fragment_projection_work;
    w.projection = {a.edges-b.edges,a.mutation_records-b.mutation_records,a.allele_values-b.allele_values,
      a.shared_updates-b.shared_updates,a.copied_materializations-b.copied_materializations,a.copied_builds-b.copied_builds};
  }
  return succeeded;
}
bool workspace::collect_merger_auto_all(merger_handle handle, const object_handle* requested,
    size_t count, uint64_t start, const automatic_clade_options& operation,
    resident_merger_auto_all_report& report, error& err) noexcept {
  const auto copied = operation; object_handle sources[4]{};
  const bool bounded = requested && count && count <= 4;
  if (bounded) for (size_t i = 0; i < count; ++i) sources[i] = requested[i];
  report = {}; report.operation = copied; report.count = count; report.start = start;
  report.novelty.operation = copied.novelty;
  report.caller_report_bytes = sizeof(report);
  if (bounded) for (size_t i = 0; i < count; ++i) report.sources[i] = report.rows[i].tree = sources[i];
  if (!bounded) {
    error observation{};
    if (valid_merger(handle, observation)) {
      inspect_merger(handle, report.before, observation); report.status = report.before; report.merge = merger_->native.metrics;
    }
    fail(err, errc::resource_limit, 0, "automatic ALL needs 1..4 owned Fitch TREE handles");
    report.problem = err.code; report.problem_offset = err.offset; return false;
  }
  return produce_merger_impl(handle,0,0,start,count,copied.radius,copied.pair_cap,0,
    radius_spr_collect_acceptance::strict_profitable,nullptr,nullptr,err,nullptr,nullptr,nullptr,nullptr,&report);
}
bool workspace::collect_merger_auto_best(merger_handle handle, const object_handle* requested,
    size_t count, uint64_t start, const automatic_clade_options& selection,
    const weighted_collect_options& operation, resident_merger_auto_best_report& report, error& err) noexcept {
  const auto copied_selection = selection; const auto copied = operation;
  object_handle sources[4]{}; const bool bounded = requested && count && count <= 4;
  if (bounded) for (size_t i = 0; i < count; ++i) sources[i] = requested[i];
  report = {}; report.operation = copied; auto& common = report.common;
  common.operation = copied_selection; common.count = count; common.start = start; common.caller_report_bytes = sizeof(report);
  if (bounded) for (size_t i = 0; i < count; ++i) common.sources[i] = common.rows[i].tree = sources[i];
  if (!bounded) {
    error observation{};
    if (valid_merger(handle,observation)) {
      inspect_merger(handle,common.before,observation); common.status = common.before; common.merge = merger_->native.metrics;
    }
    fail(err,errc::resource_limit,0,"automatic weighted best needs 1..4 owned Fitch TREE handles");
    common.problem = err.code; common.problem_offset = err.offset; return false;
  }
  return produce_merger_impl(handle,0,0,start,count,copied_selection.radius,copied_selection.pair_cap,0,
    radius_spr_collect_acceptance::strict_profitable,nullptr,nullptr,err,nullptr,nullptr,nullptr,nullptr,&common,&report);
}
bool workspace::collect_merger_auto_radii(merger_handle handle, const object_handle* requested,
    size_t count, uint64_t start, const automatic_clade_options& selection,
    const weighted_radius_options& operation, resident_merger_auto_radii_report& report, error& err) noexcept {
  // Includes refresh seed/SOURCE limit: aliases into the previous report are
  // copied before reset, just like the fixed-source ladder options.
  const auto copied_selection = selection; const auto copied = operation; object_handle sources[4]{};
  const bool bounded = requested && count && count <= 4;
  if (bounded) for (size_t i = 0; i < count; ++i) sources[i] = requested[i];
  report = {}; report.operation = copied; report.last.operation = copied.scoring;
  auto& common = report.last.common; common.operation = copied_selection; common.count = count; common.start = start;
  common.caller_report_bytes = sizeof(report); operation_timer elapsed{report.total_ns};
  if (bounded) for (size_t i = 0; i < count; ++i) common.sources[i] = common.rows[i].tree = sources[i];
  if (!bounded) {
    error observation{};
    if (valid_merger(handle,observation)) {
      inspect_merger(handle,common.before,observation); common.status = common.before; common.merge = merger_->native.metrics;
    }
    fail(err,errc::resource_limit,0,"weighted radius ladder needs 1..4 owned Fitch TREE handles");
    common.problem = err.code; common.problem_offset = err.offset; return false;
  }
  report.completed = produce_merger_impl(handle,0,0,start,count,copied_selection.radius,copied_selection.pair_cap,0,
    radius_spr_collect_acceptance::strict_profitable,nullptr,nullptr,err,nullptr,nullptr,nullptr,nullptr,&common,&report.last,&report);
  report.cancelled = common.cancelled; return report.completed;
}
bool workspace::collect_merger_auto_rounds(merger_handle handle, uint64_t start, size_t count,
    const automatic_round_options& operation, resident_merger_auto_rounds_report& report,
    error& err) noexcept {
  return collect_merger_auto_rounds_impl(handle,start,count,operation,report,err);
}
bool workspace::collect_merger_auto_rounds(merger_handle handle, uint64_t start, size_t count,
    const automatic_round_options& operation, const automatic_drift_options& drift,
    resident_merger_auto_drift_report& report, error& err) noexcept {
  const auto copied = operation; const auto copied_drift = drift;
  report = {}; report.operation = copied_drift; report.caller_report_bytes = sizeof(report);
  operation_timer elapsed{report.total_ns};
  return collect_merger_auto_rounds_impl(handle,start,count,copied,report.rounds,err,&report);
}
bool workspace::collect_merger_auto_chunk(merger_handle handle, uint64_t start, size_t count,
    const automatic_run_options& operation, automatic_run_state& state,
    resident_merger_auto_chunk_report& report, error& err) noexcept {
  // These raw output roles cannot safely diagnose into one another.
  ogi::address_range error_range{},state_range{},report_range{};
  if (!ogi::checked_storage_range(&err,1,sizeof(err),1,error_range) ||
      !ogi::checked_storage_range(&state,1,sizeof(state),1,state_range) ||
      !ogi::checked_storage_range(&report,1,sizeof(report),1,report_range)) return false;
  if (ogi::address_ranges_overlap(error_range,state_range) || ogi::address_ranges_overlap(error_range,report_range)) return false;
  if (ogi::address_ranges_overlap(state_range,report_range))
    return fail(err,errc::invalid_graph,0,"automatic run state overlaps its chunk report");
  auto copied = operation; const auto previous = state;
  if(!copied.drift.enabled)resolve_productive_options(copied.rounds,options_);
  report = {}; err = {}; report.operation = copied; report.start = start; report.count = count;
  report.before = previous.progress; report.after = previous.progress; report.caller_report_bytes = sizeof(report);
  const auto reject = [&](errc code, const char* message) noexcept {
    fail(err,code,0,message); report.problem = err.code; report.problem_offset = err.offset; return false;
  };
  if (!valid_merger(handle,err)) { report.problem = err.code; report.problem_offset = err.offset; return false; }
  if (!copied.total_iterations) return reject(errc::resource_limit,"automatic run needs a positive total iteration window");
  uint64_t first{};
  if (previous.progress.initialized) {
    const auto& p = previous.progress;
    if (previous.merger.owner != handle.owner || previous.merger.generation != handle.generation ||
        previous.start != start || previous.count != count || !same_run_operation(previous.operation,copied))
      return reject(errc::invalid_graph,"automatic run binding or fixed configuration changed; reset state to begin anew");
    if (p.terminal || p.failed || p.next_iteration >= copied.total_iterations ||
        p.attempted_iterations != p.next_iteration || p.completed_iterations != p.next_iteration ||
        !p.objective_observed || (copied.rounds.patience && p.idle_iterations >= copied.rounds.patience))
      return reject(errc::invalid_graph,"automatic run state is terminal or inconsistent; reset state to begin anew");
    if (copied.rounds.sampling_domain == tree_sampling_domain::minimum_edge_weight &&
        (!__builtin_isfinite(p.observed_sampled_edge_weight) || !__builtin_isfinite(p.best_sampled_edge_weight)))
      return reject(errc::invalid_graph,"automatic run edge-weight observations must be finite");
    if (rf_sampling_domain(copied.rounds.sampling_domain) &&
        (p.best_observed_objective || p.observed_sampled_edge_weight != 0 || p.best_sampled_edge_weight != 0 ||
         rf_patience_improvement(copied.rounds.sampling_domain,p.observed_sampled_rf_sum,p.best_sampled_rf_sum)))
      return reject(errc::invalid_graph,"automatic run RF observations are inconsistent with their saved objective");
    if (p.mutation_revision != merger_->native.mutation_revision())
      return reject(errc::invalid_graph,"retained merger mutated outside this automatic run");
    const auto& productive=p.productive;uint64_t moves{};
    if(!checked_add(productive.strict_improvements,productive.neutral_commits,moves)||moves!=productive.commits||
        productive.commits>productive.source_visits||productive.commits>productive.pairs||
        (productive.neutral_commits&&!productive.neutral_pulses))
      return reject(errc::invalid_graph,"automatic productive observations are inconsistent");
    if(copied.rounds.productive.edit_mode==radius_spr_edit_mode::grammar
        ? (productive.grammar_commits>productive.grammar_trials||productive.grammar_commits!=productive.commits||
           productive.grammar_neutral_commits!=productive.neutral_commits)
        : (productive.grammar_trials||productive.grammar_commits||productive.grammar_neutral_commits))
      return reject(errc::invalid_graph,"automatic grammar SPR observations are inconsistent");
    if((!ordinary_productive_semantics(copied.rounds,options_.workers)||copied.drift.enabled)&&
        (productive.commits||productive.strict_improvements||productive.neutral_commits||productive.source_visits||
         productive.pairs||productive.publication_work||productive.neutral_pulses||productive.neutral_pairs||
         productive.numeric_work||productive.optimizer_ns))
      return reject(errc::invalid_graph,"legacy automatic run has productive observations");
    first = p.next_iteration;
  }
  report.first_iteration = first;
  if (!previous.progress.initialized) report.before = report.after = {};
  automatic_chunk_context context{};
  context.first = first; context.total = copied.total_iterations; context.caller_report_bytes = sizeof(report);
  context.prior = report.before; context.pending_resume = report.before.pending_resume;
  report.work.operation = copied.drift; report.work.caller_report_bytes = sizeof(report);
  bool succeeded{};
  {
    operation_timer elapsed{report.work.total_ns};
    succeeded = collect_merger_auto_rounds_impl(handle,start,count,copied.rounds,report.work.rounds,err,&report.work,&context);
  }
  report.admitted = context.admitted; report.completed = succeeded;
  report.cancelled = report.work.rounds.cancelled;
  report.resumed_previous = context.admitted && previous.progress.initialized;
  if (!succeeded) { report.problem = err.code; report.problem_offset = err.offset; }
  if (!context.admitted) return false;
  automatic_run_state next{}; next.merger = handle; next.operation = copied; next.start = start; next.count = count;
  auto& progress = next.progress; const auto& normal = report.work.rounds;
  progress.initialized = true; progress.failed = !succeeded;
  progress.next_iteration = first+normal.completed_iterations;
  progress.objective_observed = normal.objective_observed;
  progress.best_observed_objective = normal.best_observed_objective; progress.idle_iterations = normal.idle_iterations;
  progress.observed_sampled_edge_weight = normal.observed_sampled_edge_weight;
  progress.best_sampled_edge_weight = normal.best_sampled_edge_weight;
  progress.observed_sampled_rf_sum = normal.observed_sampled_rf_sum;
  progress.best_sampled_rf_sum = normal.best_sampled_rf_sum;
  progress.attempted_iterations = context.prior.attempted_iterations+normal.attempted_iterations;
  progress.completed_iterations = context.prior.completed_iterations+normal.completed_iterations;
  progress.public_add_attempts = context.prior.public_add_attempts+report.work.public_add_attempts;
  progress.productive=context.prior.productive;
  if(!add_productive_usage(progress.productive,normal.productive.spent,err)){
    succeeded=false;progress.failed=true;report.completed=false;
    report.problem=err.code;report.problem_offset=err.offset;
  }
  progress.patience_triggered = normal.patience_triggered;
  progress.iteration_limit_reached = succeeded && !normal.patience_triggered && progress.next_iteration == copied.total_iterations;
  progress.terminal = progress.failed || progress.patience_triggered || progress.iteration_limit_reached;
  progress.pending_resume = !progress.terminal && context.pending_resume;
  progress.mutation_revision = merger_->native.mutation_revision();
  state = next; report.after = progress; report.run_completed = succeeded && progress.terminal;
  report.chunk_limit_reached = succeeded && !progress.terminal;
  return succeeded;
}
bool workspace::begin_merger_automatic(merger_handle handle, uint64_t start,
    const automatic_run_options& operation, resident_merger_auto_chunk_report& report,
    error& err) noexcept {
  return begin_merger_automatic(handle,start,1,operation,report,err);
}
bool workspace::begin_merger_automatic(merger_handle handle, uint64_t start, size_t count,
    const automatic_run_options& operation, resident_merger_auto_chunk_report& report,
    error& err) noexcept {
  ogi::address_range error_range{},report_range{},owner_range{};
  if (!ogi::checked_storage_range(&err,1,sizeof(err),1,error_range) ||
      !ogi::checked_storage_range(&report,1,sizeof(report),1,report_range) ||
      !ogi::checked_storage_range(merger_,merger_?1:0,sizeof(*merger_),1,owner_range)) return false;
  if (ogi::address_ranges_overlap(error_range,report_range) ||
      (merger_ && ogi::address_ranges_overlap(error_range,owner_range))) return false;
  if (merger_ && ogi::address_ranges_overlap(report_range,owner_range))
    return fail(err,errc::invalid_graph,0,"automatic report overlaps its retained merger");
  auto copied = operation;
  copied.rounds.max_iterations = 1;
  if (!copied.rounds.explicit_scan_lanes) copied.rounds.radii.scoring.scan_lanes = options_.workers;
  automatic_run_state candidate{};
  const bool succeeded = collect_merger_auto_chunk(handle,start,count,copied,candidate,report,err);
  // Cheap failure preserves the old cursor; admitted failure installs its real
  // terminal prefix. The driver retires all private work before returning.
  if (report.admitted) { merger_->automatic = candidate; merger_->random = {}; }
  return succeeded;
}
bool workspace::step_merger_automatic(merger_handle handle, uint64_t chunk,
    resident_merger_auto_chunk_report& report, error& err) noexcept {
  ogi::address_range error_range{},report_range{},owner_range{};
  if (!ogi::checked_storage_range(&err,1,sizeof(err),1,error_range) ||
      !ogi::checked_storage_range(&report,1,sizeof(report),1,report_range) ||
      !ogi::checked_storage_range(merger_,merger_?1:0,sizeof(*merger_),1,owner_range)) return false;
  if (ogi::address_ranges_overlap(error_range,report_range) ||
      (merger_ && ogi::address_ranges_overlap(error_range,owner_range))) return false;
  if (merger_ && ogi::address_ranges_overlap(report_range,owner_range))
    return fail(err,errc::invalid_graph,0,"automatic report overlaps its retained merger");
  if (!valid_merger(handle,err)) {
    report = {}; report.caller_report_bytes = sizeof(report);
    report.problem = err.code; report.problem_offset = err.offset; return false;
  }
  const auto previous = merger_->automatic;
  auto operation = previous.operation; operation.rounds.max_iterations = chunk;
  if (!previous.progress.initialized) {
    report = {}; report.operation = operation; report.start = previous.start; report.count = previous.count;
    report.caller_report_bytes = sizeof(report); report.before = report.after = previous.progress;
    fail(err,errc::invalid_graph,0,"automatic merger session has not begun");
    report.problem = err.code; report.problem_offset = err.offset; return false;
  }
  return collect_merger_auto_chunk(handle,previous.start,previous.count,operation,
    merger_->automatic,report,err);
}
bool workspace::inspect_merger_automatic(merger_handle handle,
    resident_merger_optimize_status_report& report, error& err) const noexcept {
  ogi::address_range error_range{},report_range{},owner_range{};
  if (!ogi::checked_storage_range(&err,1,sizeof(err),1,error_range) ||
      !ogi::checked_storage_range(&report,1,sizeof(report),1,report_range) ||
      !ogi::checked_storage_range(merger_,merger_?1:0,sizeof(*merger_),1,owner_range)) return false;
  if (ogi::address_ranges_overlap(error_range,report_range) ||
      (merger_ && ogi::address_ranges_overlap(error_range,owner_range))) return false;
  if (merger_ && ogi::address_ranges_overlap(report_range,owner_range))
    return fail(err,errc::invalid_graph,0,"automatic status overlaps its retained merger");
  report = {}; err = {}; report.handle = handle; report.caller_report_bytes = sizeof(report);
  if (!inspect_merger(handle,report.status,err)) return false;
  report.state = merger_->automatic; report.initialized = report.state.progress.initialized;
  report.current_revision = merger_->native.mutation_revision(); report.usable = merger_->native.usable();
  report.ready = report.status.phase == merger_phase::ready;
  report.stale = report.initialized &&
    (report.state.merger.owner != handle.owner || report.state.merger.generation != handle.generation ||
     report.state.progress.mutation_revision != report.current_revision);
  return true;
}
bool workspace::begin_merger_random(merger_handle handle,uint64_t start,
    const random_run_options& operation,resident_merger_random_chunk_report& report,error& err) noexcept {
  ogi::address_range error_range{},report_range{},owner_range{};
  if (!ogi::checked_storage_range(&err,1,sizeof(err),1,error_range) ||
      !ogi::checked_storage_range(&report,1,sizeof(report),1,report_range) ||
      !ogi::checked_storage_range(merger_,merger_?1:0,sizeof(*merger_),1,owner_range)) return false;
  if (ogi::address_ranges_overlap(error_range,report_range) ||
      (merger_ && ogi::address_ranges_overlap(error_range,owner_range))) return false;
  if (merger_ && ogi::address_ranges_overlap(report_range,owner_range))
    return fail(err,errc::invalid_graph,0,"random report overlaps its retained merger");
  const auto copied=operation; random_run_state candidate{};
  const bool succeeded=collect_merger_random_chunk(handle,start,copied,candidate,report,err);
  if (report.admitted) { merger_->random=candidate; merger_->automatic={}; }
  return succeeded;
}
bool workspace::step_merger_random(merger_handle handle,uint64_t chunk,
    resident_merger_random_chunk_report& report,error& err) noexcept {
  ogi::address_range error_range{},report_range{},owner_range{};
  if (!ogi::checked_storage_range(&err,1,sizeof(err),1,error_range) ||
      !ogi::checked_storage_range(&report,1,sizeof(report),1,report_range) ||
      !ogi::checked_storage_range(merger_,merger_?1:0,sizeof(*merger_),1,owner_range)) return false;
  if (ogi::address_ranges_overlap(error_range,report_range) ||
      (merger_ && ogi::address_ranges_overlap(error_range,owner_range))) return false;
  if (merger_ && ogi::address_ranges_overlap(report_range,owner_range))
    return fail(err,errc::invalid_graph,0,"random report overlaps its retained merger");
  if (!valid_merger(handle,err)) {
    report={}; report.caller_report_bytes=sizeof(report); report.problem=err.code; report.problem_offset=err.offset; return false;
  }
  const auto previous=merger_->random;
  auto operation=previous.operation; operation.rounds.max_iterations=chunk;
  if (!previous.progress.initialized) {
    report={}; report.operation=operation; report.start=previous.start; report.caller_report_bytes=sizeof(report);
    report.before=report.after=previous.progress;
    fail(err,errc::invalid_graph,0,"random merger session has not begun");
    report.problem=err.code; report.problem_offset=err.offset; return false;
  }
  return collect_merger_random_chunk(handle,previous.start,operation,merger_->random,report,err);
}
bool workspace::inspect_merger_random(merger_handle handle,resident_merger_random_status_report& report,error& err) const noexcept {
  ogi::address_range error_range{},report_range{},owner_range{};
  if (!ogi::checked_storage_range(&err,1,sizeof(err),1,error_range) ||
      !ogi::checked_storage_range(&report,1,sizeof(report),1,report_range) ||
      !ogi::checked_storage_range(merger_,merger_?1:0,sizeof(*merger_),1,owner_range)) return false;
  if (ogi::address_ranges_overlap(error_range,report_range) ||
      (merger_ && ogi::address_ranges_overlap(error_range,owner_range))) return false;
  if (merger_ && ogi::address_ranges_overlap(report_range,owner_range))
    return fail(err,errc::invalid_graph,0,"random status overlaps its retained merger");
  report={}; err={}; report.handle=handle; report.caller_report_bytes=sizeof(report);
  if (!inspect_merger(handle,report.status,err)) return false;
  report.state=merger_->random; report.initialized=report.state.progress.initialized;
  report.current_revision=merger_->native.mutation_revision(); report.usable=merger_->native.usable();
  report.ready=report.status.phase==merger_phase::ready;
  report.stale=report.initialized && (report.state.merger.owner!=handle.owner ||
    report.state.merger.generation!=handle.generation || report.state.progress.mutation_revision!=report.current_revision);
  return true;
}
bool workspace::collect_merger_random_chunk(merger_handle handle,uint64_t start,
    const random_run_options& operation,random_run_state& state,
    resident_merger_random_chunk_report& report,error& err) noexcept {
  ogi::address_range error_range{},state_range{},report_range{},owner_range{};
  if (!ogi::checked_storage_range(&err,1,sizeof(err),1,error_range) ||
      !ogi::checked_storage_range(&state,1,sizeof(state),1,state_range) ||
      !ogi::checked_storage_range(&report,1,sizeof(report),1,report_range) ||
      !ogi::checked_storage_range(merger_,merger_?1:0,sizeof(*merger_),1,owner_range)) return false;
  if (ogi::address_ranges_overlap(error_range,state_range) || ogi::address_ranges_overlap(error_range,report_range) ||
      (merger_ && ogi::address_ranges_overlap(error_range,owner_range))) return false;
  if (ogi::address_ranges_overlap(state_range,report_range))
    return fail(err,errc::invalid_graph,0,"random run state overlaps its chunk report");
  if (merger_ && ogi::address_ranges_overlap(report_range,owner_range))
    return fail(err,errc::invalid_graph,0,"random chunk report overlaps its retained merger");
  const auto copied=operation; const auto previous=state;
  report={}; err={}; report.operation=copied; report.start=start; report.caller_report_bytes=sizeof(report);
  report.before=report.after=previous.progress.initialized ? previous.progress : random_run_progress{};
  const auto reject=[&](errc code,const char* message) noexcept {
    fail(err,code,0,message); report.problem=err.code; report.problem_offset=err.offset; return false;
  };
  if (!valid_merger(handle,err)) { report.problem=err.code; report.problem_offset=err.offset; return false; }
  if (!copied.total_iterations) return reject(errc::resource_limit,"random run needs a positive total iteration window");
  uint64_t first{};
  if (previous.progress.initialized) {
    const auto& p=previous.progress; const auto& o=copied.rounds;
    if (previous.merger.owner!=handle.owner || previous.merger.generation!=handle.generation ||
        previous.start!=start || !same_random_run_operation(previous.operation,copied))
      return reject(errc::invalid_graph,"random run binding or fixed configuration changed; reset state to begin anew");
    uint64_t pairs{},generated{},imports{},sum{};
    if (p.terminal || p.failed || p.patience_triggered || p.iteration_limit_reached || p.next_iteration>=copied.total_iterations ||
        p.attempted_iterations!=p.next_iteration || p.completed_iterations!=p.next_iteration || !p.objective_observed ||
        !p.next_iteration || p.idle_iterations>=p.next_iteration || (o.patience && p.idle_iterations>=o.patience) ||
        !checked_mul(p.next_iteration,o.total_attempts,pairs) || p.attempted_pairs>pairs ||
        !checked_mul(p.next_iteration,o.max_alternatives,generated) || p.generated>generated ||
        !checked_add(o.max_alternatives,1,imports) || !checked_mul(p.next_iteration,imports,imports) ||
        p.public_add_attempts>imports || p.generated!=p.alternatives_added || p.baseline_added!=p.next_iteration ||
        !checked_add(p.rejected_pairs,p.generated,sum) || sum!=p.attempted_pairs ||
        !checked_add(p.alternatives_added,p.baseline_added,sum) || sum!=p.public_add_attempts ||
        p.attempted_pairs>p.rng_draws/2 || p.initial_rng_state!=scored_spr_seed(o.move_seed,start))
      return reject(errc::invalid_graph,"random run state is terminal or inconsistent; reset state to begin anew");
    if (o.sampling_domain==tree_sampling_domain::minimum_edge_weight &&
        (!__builtin_isfinite(p.observed_sampled_edge_weight) || !__builtin_isfinite(p.best_sampled_edge_weight)))
      return reject(errc::invalid_graph,"random run edge-weight observations must be finite");
    if (rf_sampling_domain(o.sampling_domain) &&
        (p.best_observed_objective || p.observed_pre_iteration_objective || p.observed_sampled_edge_weight!=0 ||
         p.best_sampled_edge_weight!=0 || rf_patience_improvement(o.sampling_domain,p.observed_sampled_rf_sum,p.best_sampled_rf_sum)))
      return reject(errc::invalid_graph,"random run RF observations are inconsistent with their saved objective");
    if (p.mutation_revision!=merger_->native.mutation_revision())
      return reject(errc::invalid_graph,"retained merger mutated outside this random run");
    first=p.next_iteration;
  }
  report.first_iteration=first;
  random_chunk_context context{};
  context.first=first; context.total=copied.total_iterations; context.caller_report_bytes=sizeof(report); context.prior=report.before;
  bool succeeded=collect_merger_random_rounds_impl(handle,start,copied.rounds,report.work,err,&context);
  report.admitted=context.admitted; report.cancelled=report.work.cancelled;
  report.resumed_previous=context.admitted && previous.progress.initialized;
  if (!context.admitted) {
    report.problem=err.code; report.problem_offset=err.offset; return false;
  }
  random_run_state next{}; next.merger=handle; next.operation=copied; next.start=start;
  auto& p=next.progress; const auto& w=report.work; const auto& before=context.prior;
  p.initialized=true; p.next_iteration=first+w.completed_iterations;
  p.objective_observed=w.objective_observed; p.observed_pre_iteration_objective=w.observed_pre_iteration_objective;
  p.best_observed_objective=w.best_observed_objective; p.idle_iterations=w.idle_iterations;
  p.observed_sampled_edge_weight=w.observed_sampled_edge_weight; p.best_sampled_edge_weight=w.best_sampled_edge_weight;
  p.observed_sampled_rf_sum=w.observed_sampled_rf_sum; p.best_sampled_rf_sum=w.best_sampled_rf_sum;
  // Complete carry windows were admitted before work. Unbiased draws can
  // reject, so their actual SUM has no 2*T upper bound and is checked below.
  p.attempted_iterations=before.attempted_iterations+w.attempted_iterations;
  p.completed_iterations=before.completed_iterations+w.completed_iterations;
  p.attempted_pairs=before.attempted_pairs+w.attempted_pairs; p.rejected_pairs=before.rejected_pairs+w.rejected_pairs;
  p.generated=before.generated+w.generated; p.alternatives_added=before.alternatives_added+w.alternatives_added;
  p.baseline_added=before.baseline_added+w.baseline_added; p.public_add_attempts=before.public_add_attempts+w.public_add_attempts;
  p.initial_rng_state=before.initialized ? before.initial_rng_state : scored_spr_seed(copied.rounds.move_seed,start);
  p.final_rng_state=w.final_rng_state;
  if (!checked_add(before.rng_draws,w.rng_draws,p.rng_draws)) {
    // The exact local count and final RNG state remain in work. MAX marks a
    // terminal unrepresentable cumulative count instead of wrapping it.
    p.rng_draws=__UINT64_MAX__; succeeded=false;
    fail(err,errc::overflow,0,"random-run cumulative RNG draw count overflows; actual work prefix is retained");
  }
  p.failed=!succeeded; p.patience_triggered=w.patience_triggered;
  p.iteration_limit_reached=succeeded && !w.patience_triggered && p.next_iteration==copied.total_iterations;
  p.terminal=p.failed || p.patience_triggered || p.iteration_limit_reached;
  p.mutation_revision=merger_->native.mutation_revision();
  state=next; report.after=p; report.completed=succeeded;
  report.run_completed=succeeded && p.terminal; report.chunk_limit_reached=succeeded && !p.terminal;
  if (!succeeded) { report.problem=err.code; report.problem_offset=err.offset; }
  return succeeded;
}
bool workspace::collect_merger_random_rounds(merger_handle handle,uint64_t start,
    const random_round_options& operation,resident_merger_random_rounds_report& report,error& err) noexcept {
  ogi::address_range error_range{},report_range{},owner_range{};
  if (!ogi::checked_storage_range(&err,1,sizeof(err),1,error_range) ||
      !ogi::checked_storage_range(&report,1,sizeof(report),1,report_range) ||
      !ogi::checked_storage_range(merger_,merger_?1:0,sizeof(*merger_),1,owner_range)) return false;
  if (ogi::address_ranges_overlap(error_range,report_range) ||
      (merger_ && ogi::address_ranges_overlap(error_range,owner_range))) return false;
  if (merger_ && ogi::address_ranges_overlap(report_range,owner_range))
    return fail(err,errc::invalid_graph,0,"random-round report overlaps its retained merger");
  return collect_merger_random_rounds_impl(handle,start,operation,report,err);
}
bool workspace::collect_merger_random_rounds_impl(merger_handle handle,uint64_t start,
    const random_round_options& operation,resident_merger_random_rounds_report& report,error& err,
    random_chunk_context* chunk) noexcept {
  const auto copied=operation;
  report={}; err={}; report.operation=copied; report.start=start;
  report.caller_report_bytes=chunk ? chunk->caller_report_bytes : sizeof(report);
  operation_timer elapsed{report.total_ns};
  if (!valid_merger(handle,err)) { report.problem=err.code; report.problem_offset=err.offset; return false; }
  auto& owner=*merger_; const bool was_usable=owner.native.usable();
  error observation{}; inspect_merger(handle,report.before,observation);
  const auto finish=[&](bool succeeded) noexcept {
    if (!owner.native.usable()) {
      owner.phase=merger_phase::failed;
      if (was_usable) { owner.problem=err.code; owner.problem_offset=err.offset; }
    } else if (report.admitted) {
      owner.phase=owner.native.retained_subdag_status().dirty ? merger_phase::staged : merger_phase::ready;
    }
    report.merge=owner.native.metrics; observation={}; inspect_merger(handle,report.status,observation);
    if (!succeeded) { report.problem=err.code; report.problem_offset=err.offset; }
    return succeeded;
  };
  const auto reject=[&](errc code,const char* message) noexcept {
    fail(err,code,0,message); return finish(false);
  };
  if (!was_usable) return reject(errc::invalid_graph,"retained merger is poisoned; retire it before collection");
  if (owner.native.retained_subdag_status().dirty)
    return reject(errc::invalid_graph,"random rounds require READY; explicitly publish/reconcile staged or waiting roots first");
  if (!copied.max_iterations || copied.max_iterations>4 || (!chunk && (!copied.patience || copied.patience>4)) ||
      !copied.max_alternatives || copied.max_alternatives>10 || !copied.total_attempts || copied.total_attempts>100 ||
      !copied.source_bytes || !copied.tree_bytes)
    return reject(errc::resource_limit,chunk
      ? "random chunks need cap1..4, alternatives1..10, total attempts1..100 and positive SOURCE/TREE limits"
      : "random rounds need iterations/patience1..4, alternatives1..10, total attempts1..100 and positive SOURCE/TREE limits");
  const auto& materialization=copied.materialization;uint64_t materialization_limits{},materialization_per_lane{};
  if(!materialization.lanes||materialization.lanes>4||
     (materialization.lanes>1&&(!materialization.work_bytes||!materialization.output_bytes)))
    return reject(errc::resource_limit,"random materialization needs B1..4 and positive active WORK/OUTPUT caps");
  if(materialization.lanes>1&&(!checked_add(materialization.work_bytes,materialization.output_bytes,materialization_per_lane)||
      !checked_mul(materialization.lanes,materialization_per_lane,materialization_limits)))
    return reject(errc::overflow,"random materialization LIMIT plan overflows");
  if (!valid_minimum_sampling_policy(copied.sampling_policy))
    return reject(errc::invalid_graph,"invalid random-round minimum sampling policy");
  if (copied.sampling_domain!=tree_sampling_domain::minimum_records &&
      copied.sampling_domain!=tree_sampling_domain::all_local && copied.sampling_domain!=tree_sampling_domain::all_uniform &&
      copied.sampling_domain!=tree_sampling_domain::minimum_edge_weight && !rf_sampling_domain(copied.sampling_domain))
    return reject(errc::invalid_graph,"invalid random-round sampling domain");
  if (copied.root_policy!=mutation_record_root_policy::include_ua && copied.root_policy!=mutation_record_root_policy::exclude_ua)
    return reject(errc::invalid_graph,"invalid random-round mutation-record root policy");
  if (copied.root_policy==mutation_record_root_policy::exclude_ua && copied.sampling_domain!=tree_sampling_domain::minimum_records)
    return reject(errc::invalid_graph,"exclude-UA random sampling requires minimum_records");
  if ((copied.sampling_domain==tree_sampling_domain::all_local || copied.sampling_domain==tree_sampling_domain::all_uniform) &&
      copied.sampling_policy!=minimum_sampling_policy::local_edges)
    return reject(errc::invalid_graph,"ALL random sampling requires local edges");
  if ((options_.genome_access!=fitch_genome_access::point && options_.genome_access!=fitch_genome_access::stream &&
       options_.genome_access!=fitch_genome_access::stream_events && options_.genome_access!=fitch_genome_access::stream_bulk) ||
      (options_.emission!=fitch_emission::two_pass && options_.emission!=fitch_emission::transition_journal))
    return reject(errc::invalid_graph,"invalid random-round Fitch access/emission policy");
  if (!options_.workers || options_.workers>64 || !options_.controller_bytes || !options_.working_bytes ||
      !options_.output_bytes || !options_.max_nodes || !options_.max_edges || !options_.max_search_nodes ||
      !options_.max_search_leaves || !options_.tile_sites ||
      !options_.fitch_generate_lanes || options_.fitch_generate_lanes>64 ||
      !options_.fitch_verify_lanes || options_.fitch_verify_lanes>64)
    return reject(errc::resource_limit,"invalid random-round workspace worker/private-budget/search/Fitch limits");
  const auto lanes=options_.fitch_generate_lanes>options_.fitch_verify_lanes
    ? options_.fitch_generate_lanes : options_.fitch_verify_lanes;
  if (lanes>1 && !options_.score_bytes)
    return reject(errc::resource_limit,"parallel random CURRENT assignment needs a positive private SCORE limit");
  if (options_.fitch_generate_lanes>1 && options_.emission!=fitch_emission::transition_journal)
    return reject(errc::unsupported,"parallel random CURRENT generation requires transition journal emission");
  const auto total=chunk ? chunk->total : copied.max_iterations;
  const auto first=chunk ? chunk->first : uint64_t{0};
  if (!total || first>=total) return reject(errc::resource_limit,"random run needs a remaining positive TOTAL window");
  const auto remaining=total-first;
  const auto iterations=copied.max_iterations<remaining ? copied.max_iterations : remaining;
  uint64_t stride{},window{},last_id{},attempt_bound{},add_bound{};
  if (!checked_add(copied.max_alternatives,1,stride) || !checked_mul(stride,total,window) ||
      !checked_add(start,window-1,last_id) || !checked_mul(copied.total_attempts,total,attempt_bound) ||
      !checked_mul(stride,total,add_bound))
    return reject(errc::overflow,"random-round full ID/counter plan overflows");
  if (chunk) {
    const auto& p=chunk->prior;
    uint64_t pairs{},generated{},imports{},end{};
    if (!checked_mul(remaining,copied.total_attempts,pairs) || !checked_mul(remaining,copied.max_alternatives,generated) ||
        !checked_mul(remaining,stride,imports) || !checked_add(p.attempted_pairs,pairs,end) ||
        !checked_add(p.rejected_pairs,pairs,end) || !checked_add(p.generated,generated,end) ||
        !checked_add(p.alternatives_added,generated,end) || !checked_add(p.baseline_added,remaining,end) ||
        !checked_add(p.public_add_attempts,imports,end) || !checked_add(p.attempted_iterations,iterations,end) ||
        !checked_add(p.completed_iterations,iterations,end))
      return reject(errc::overflow,"random-run cumulative counter plan overflows");
  }
  workspace_snapshot inventory{}; if (!list_objects(inventory,err)) return finish(false);
  uint64_t reservation{},lane_limits{};
  if ((lanes>1 && !checked_mul(lanes,options_.score_bytes,lane_limits)) ||
      !checked_add(inventory.reserved_bytes,options_.controller_bytes,reservation) ||
      !checked_add(reservation,copied.source_bytes,reservation) || !checked_add(reservation,copied.tree_bytes,reservation) ||
      !checked_add(reservation,options_.working_bytes,reservation) || !checked_add(reservation,options_.output_bytes,reservation) ||
      !checked_add(reservation,lane_limits,reservation) || !checked_add(reservation,materialization_limits,reservation))
    return reject(errc::overflow,"random-round LIMIT plan overflows");
  report.reserved_bytes=reservation;
  if (reservation>options_.aggregate_bytes)
    return reject(errc::resource_limit,"random-round held/private LIMITs exceed aggregate capacity");
  const auto stopped=[&]() noexcept {
    if (!options_.cancellation.stop_requested()) return false;
    report.cancelled=true;
    fail(err,errc::unsupported,0,"random rounds cancelled; accepted public prefix is retained"); return true;
  };
  if (stopped()) return finish(false);
  report.admitted=true;
  if (chunk) chunk->admitted=true;
  if (chunk && chunk->prior.initialized) {
    const auto& p=chunk->prior;
    report.objective_observed=p.objective_observed;
    report.observed_pre_iteration_objective=p.observed_pre_iteration_objective;
    report.best_observed_objective=p.best_observed_objective; report.idle_iterations=p.idle_iterations;
    report.observed_sampled_edge_weight=p.observed_sampled_edge_weight; report.best_sampled_edge_weight=p.best_sampled_edge_weight;
    report.observed_sampled_rf_sum=p.observed_sampled_rf_sum; report.best_sampled_rf_sum=p.best_sampled_rf_sum;
  }
  uint64_t move_state=chunk && chunk->prior.initialized ? chunk->prior.final_rng_state : scored_spr_seed(copied.move_seed,start);
  report.initial_rng_state=report.final_rng_state=move_state;
  for (uint64_t iteration=0;iteration<iterations;++iteration) {
    if (stopped()) return finish(false);
    const auto global_iteration=first+iteration;
    auto& trace=report.iterations[iteration]; trace.iteration=global_iteration; trace.sample_id=start+global_iteration*stride;
    trace.attempted=report.attempted=true; ++report.attempted_iterations;
    trace.best_observed_objective=report.best_observed_objective; trace.idle_iterations=report.idle_iterations;
    trace.best_sampled_edge_weight=report.best_sampled_edge_weight; trace.best_sampled_rf_sum=report.best_sampled_rf_sum;
    const bool succeeded=collect_merger_random_iteration_impl(owner.native,trace.sample_id,copied,reservation,move_state,report.last,err);
    const auto& last=report.last;
    trace.prepared=last.prepared; trace.completed=last.completed; trace.cancelled=last.cancelled;
    trace.problem=last.problem; trace.problem_offset=last.problem_offset; trace.total_ns=last.total_ns;
    trace.attempted_pairs=last.attempted_pairs; trace.rejected_pairs=last.rejected_pairs; trace.generated=last.generated;
    trace.alternatives_added=last.alternatives_added; trace.baseline_added=last.baseline_added;
    trace.public_add_attempts=last.public_add_attempts; trace.better=last.better; trace.ties=last.ties; trace.worse=last.worse;
    trace.initial_rng_state=last.initial_rng_state; trace.final_rng_state=last.final_rng_state; trace.rng_draws=last.rng_draws;
    trace.initial_sampled_mutations=last.initial.rows[0].sampling.selected_mutations;
    trace.initial_score=last.initial.rows[0].score; trace.initial_ua_score=last.initial.rows[0].ua_score;
    report.attempted_pairs+=last.attempted_pairs; report.rejected_pairs+=last.rejected_pairs; report.generated+=last.generated;
    report.alternatives_added+=last.alternatives_added; report.baseline_added+=last.baseline_added;
    report.public_add_attempts+=last.public_add_attempts; report.final_rng_state=last.final_rng_state;
    report.cancelled=report.cancelled || last.cancelled;
    if (!checked_add(report.rng_draws,last.rng_draws,report.rng_draws))
      return reject(errc::overflow,"random-round cumulative RNG draw count overflows");
    if (!succeeded) return finish(false);
    if (copied.sampling_domain==tree_sampling_domain::minimum_edge_weight) {
      const double objective=last.initial.rows[0].sampling.selected_edge_weight;
      if (!__builtin_isfinite(objective)) {
        trace.completed=false;
        return reject(errc::invalid_graph,"random sampled edge-weight objective must be finite");
      }
      trace.observed_sampled_edge_weight=report.observed_sampled_edge_weight=objective;
      const double magnitude=objective<0 ? -objective : objective;
      const double tolerance=1e-10*(magnitude>1 ? magnitude : 1);
      if (!report.objective_observed || objective<report.best_sampled_edge_weight-tolerance) {
        report.best_sampled_edge_weight=objective; report.idle_iterations=0;
      } else ++report.idle_iterations;
      trace.best_sampled_edge_weight=report.best_sampled_edge_weight;
    } else if (rf_sampling_domain(copied.sampling_domain)) {
      const auto objective=last.initial.rows[0].sampling.selected_rf_sum;
      trace.observed_sampled_rf_sum=report.observed_sampled_rf_sum=objective;
      if (!report.objective_observed || rf_patience_improvement(copied.sampling_domain,objective,report.best_sampled_rf_sum)) {
        report.best_sampled_rf_sum=objective; report.idle_iterations=0;
      } else ++report.idle_iterations;
      trace.best_sampled_rf_sum=report.best_sampled_rf_sum;
    } else {
      // Reference ALL-source sampling observes its ORIGINAL freshly assigned
      // sample. Minimum-record/UA-free sampling retains the original DP value.
      const auto objective=copied.sampling_domain==tree_sampling_domain::minimum_records
        ? last.initial.preparation.minimum_mutations : last.initial.rows[0].score;
      trace.observed_pre_iteration_objective=report.observed_pre_iteration_objective=objective;
      if (!report.objective_observed || objective<report.best_observed_objective) {
        report.best_observed_objective=objective; report.idle_iterations=0;
      } else ++report.idle_iterations;
      trace.best_observed_objective=report.best_observed_objective;
    }
    ++report.completed_iterations; report.objective_observed=trace.objective_observed=true;
    trace.idle_iterations=report.idle_iterations;
    if (copied.patience && report.idle_iterations>=copied.patience) {
      report.completed=report.patience_triggered=true; return finish(true);
    }
  }
  report.completed=report.iteration_limit_reached=true; return finish(true);
}
bool workspace::collect_merger_auto_rounds_impl(merger_handle handle, uint64_t start, size_t count,
    const automatic_round_options& operation, resident_merger_auto_rounds_report& report,
    error& err, resident_merger_auto_drift_report* drift, automatic_chunk_context* chunk,
    const detail::productive_checkpoint_sink* checkpoint_sink) noexcept {
  auto copied = operation;
  if(!drift||!drift->operation.enabled)resolve_productive_options(copied,options_);
  report = {}; err = {}; report.operation = copied; report.start = start; report.count = count;
  report.caller_report_bytes = chunk ? chunk->caller_report_bytes : sizeof(report); operation_timer elapsed{report.total_ns};
  if (!valid_merger(handle,err)) {
    report.problem = err.code; report.problem_offset = err.offset; return false;
  }
  error observation{}; inspect_merger(handle,report.before,observation);
  const auto finish = [&](bool succeeded) noexcept {
    report.merge = merger_->native.metrics;
    observation = {}; inspect_merger(handle,report.status,observation);
    if (!succeeded) { report.problem = err.code; report.problem_offset = err.offset; }
    if (drift) {
      drift->public_add_attempts = report.public_add_attempts;
      drift->temporary_allocations = report.temporary_allocations;
      drift->temporary_tracked_copy_bytes = report.temporary_tracked_copy_bytes;
      if (report.reserved_bytes > drift->reserved_bytes) drift->reserved_bytes = report.reserved_bytes;
      for (const auto& trigger : drift->attempts)
        for (const auto& trace : trigger) {
          drift->public_add_attempts += trace.public_add_attempts;
          drift->temporary_allocations += trace.temporary_allocations;
          drift->temporary_tracked_copy_bytes += trace.temporary_tracked_copy_bytes;
        }
    }
    return succeeded;
  };
  if (!merger_->native.usable()) {
    fail(err,errc::invalid_graph,0,"retained merger is poisoned; retire it before collection"); return finish(false);
  }
  if (merger_->native.retained_subdag_status().dirty) {
    fail(err,errc::invalid_graph,0,"retained merger collection requires READY; explicitly publish/reconcile staged or waiting roots first");
    return finish(false);
  }
  const auto& selection = copied.selection; const auto& radii = copied.radii; const auto& scoring = radii.scoring;
  if (copied.move_policy != automatic_move_policy::weighted_best &&
      copied.move_policy != automatic_move_policy::all_profitable &&
      copied.move_policy != automatic_move_policy::exhaustive_weighted &&
      copied.move_policy != automatic_move_policy::reference_weighted_best &&
      copied.move_policy != automatic_move_policy::automatic_default &&
      copied.move_policy != automatic_move_policy::productive_endpoint) {
    fail(err,errc::invalid_graph,0,"invalid automatic move policy"); return finish(false);
  }
  const bool all_moves = copied.move_policy == automatic_move_policy::all_profitable;
  const bool reference = copied.move_policy == automatic_move_policy::reference_weighted_best;
  const bool productive_ordinary=ordinary_productive_semantics(copied,options_.workers)&&(!drift||!drift->operation.enabled);
  const bool grammar=grammar_engine(copied,options_);
  if(grammar&&drift&&drift->operation.enabled){
    fail(err,errc::unsupported,0,"grammar SPR does not support authored drift(...); use the productive neutral pulse options");return finish(false);
  }
  if(grammar&&!productive_ordinary){
    fail(err,errc::unsupported,0,"grammar SPR requires ordinary minimum-record unweighted K1 optimization");return finish(false);
  }
  if(copied.move_policy==automatic_move_policy::productive_endpoint&&!productive_ordinary){
    fail(err,errc::invalid_graph,0,"productive endpoint requires ordinary K1/NC0 sampling and no legacy drift policy");return finish(false);
  }
  if ((scoring.cost_policy!=weighted_cost_policy::explicit_coefficients &&
       scoring.cost_policy!=weighted_cost_policy::reference_nodes) ||
      reference!=(scoring.cost_policy==weighted_cost_policy::reference_nodes) ||
      (reference && (scoring.parsimony_coefficient<0 || scoring.novelty_coefficient<0 ||
        scoring.all_scored || scoring.delta_ceiling!=(scoring.novelty_coefficient ? 0 : -1)))) {
    fail(err,errc::invalid_graph,0,"reference automatic policy requires nonnegative reference node scoring and its raw domain");
    return finish(false);
  }
  if (copied.move_policy==automatic_move_policy::exhaustive_weighted &&
      (!scoring.novelty_coefficient || selection.novelty.novelty_penalty)) {
    fail(err,errc::invalid_graph,0,"exhaustive weighted requires a nonzero node coefficient and disabled positive ALL novelty");
    return finish(false);
  }
  if (all_moves && (scoring.parsimony_coefficient != 1 || scoring.novelty_coefficient ||
      scoring.delta_ceiling != -1 || scoring.all_scored || scoring.max_moves ||
      selection.novelty.novelty_penalty)) {
    fail(err,errc::invalid_graph,0,"automatic ALL requires canonical strict unweighted scoring and disabled novelty");
    return finish(false);
  }
  if (!valid_radius_scoring(options_.radius_scoring)) {
    fail(err,errc::invalid_graph,0,"invalid workspace radius scoring policy"); return finish(false);
  }
  const bool indexed_serial = scoring.scan_lanes == 1 && options_.radius_scoring == working_fitch_scoring::affected_ancestors;
  if (indexed_serial && !options_.score_bytes) {
    fail(err,errc::resource_limit,0,"cached radius scans need a positive SCORE limit"); return finish(false);
  }
  if (!valid_minimum_sampling_policy(copied.sampling_policy)) {
    fail(err,errc::invalid_graph,0,"invalid minimum sampling policy"); return finish(false);
  }
  if (copied.root_policy != mutation_record_root_policy::include_ua &&
      copied.root_policy != mutation_record_root_policy::exclude_ua) {
    fail(err,errc::invalid_graph,0,"invalid automatic mutation-record root policy"); return finish(false);
  }
  if (copied.root_policy == mutation_record_root_policy::exclude_ua &&
      copied.sampling_domain != tree_sampling_domain::minimum_records) {
    fail(err,errc::invalid_graph,0,"exclude-UA automatic sampling requires minimum_records"); return finish(false);
  }
  if (copied.sampling_domain != tree_sampling_domain::minimum_records &&
      copied.sampling_domain != tree_sampling_domain::all_local &&
      copied.sampling_domain != tree_sampling_domain::all_uniform &&
      copied.sampling_domain != tree_sampling_domain::minimum_edge_weight && !rf_sampling_domain(copied.sampling_domain)) {
    fail(err,errc::invalid_graph,0,"invalid tree sampling domain"); return finish(false);
  }
  const bool weight_domain = copied.sampling_domain == tree_sampling_domain::minimum_edge_weight;
  const bool rf_domain = rf_sampling_domain(copied.sampling_domain);
  if ((weight_domain || rf_domain) && drift && drift->operation.enabled) {
    fail(err,errc::invalid_graph,0,rf_domain ? "RF automatic sampling requires disabled drift"
      : "edge-weight automatic sampling requires disabled drift"); return finish(false);
  }
  if (!weight_domain && !rf_domain && copied.sampling_domain != tree_sampling_domain::minimum_records &&
      (copied.sampling_policy == minimum_sampling_policy::full_minimum_trees ||
       (drift && drift->operation.enabled))) {
    fail(err,errc::invalid_graph,0,copied.sampling_domain == tree_sampling_domain::all_local
      ? "all-local automatic sampling requires local edges and disabled drift"
      : "ALL-uniform automatic sampling requires local edges and disabled drift"); return finish(false);
  }
  if (!count || count > 4 || !copied.max_iterations || copied.max_iterations > 4 ||
      (!chunk && (!copied.patience || copied.patience > 4)) || !radii.max_stages || radii.max_stages > 64 ||
      (productive_ordinary ? (!selection.radius||selection.radius==__UINT64_MAX__) : selection.radius!=2) ||
      !selection.pair_cap || !selection.min_leaves || selection.max_leaves < selection.min_leaves ||
      (!all_moves && (!scoring.max_moves || scoring.max_moves > weighted_move_capacity)) || !copied.source_bytes || !copied.initial_tree_bytes ||
      !scoring.scan_lanes || scoring.scan_lanes > 64 || (scoring.scan_lanes > 1 && !options_.score_bytes) ||
      !scoring.evaluation_lanes || scoring.evaluation_lanes > 4 ||
      (scoring.evaluation_lanes>1 && (!scoring.evaluation_work_bytes || !scoring.evaluation_output_bytes)) ||
      (radii.refresh_whole && !radii.refresh_source_bytes) || (scoring.novelty_coefficient && !scoring.query_bytes)) {
    fail(err,errc::resource_limit,0,chunk
      ? "automatic chunk needs count/chunk1..4, stages1..64, radius2 and valid private limits"
      : "automatic rounds need count/iterations/patience1..4, stages1..64, radius2 and valid private limits");
    return finish(false);
  }
  if (selection.novelty.novelty_penalty) {
    fail(err,errc::invalid_graph,0,"automatic rounds use signed weighted scoring, not a simultaneous positive ALL policy");
    return finish(false);
  }
  const uint64_t total = chunk ? chunk->total : copied.max_iterations;
  const uint64_t first = chunk ? chunk->first : 0;
  const uint64_t remaining = total-first;
  const uint64_t iterations = copied.max_iterations < remaining ? copied.max_iterations : remaining;
  uint64_t block{}, identities{}, last_id{}, last_iteration{}, history{}, edges{}, cells{}, candidate_bytes{}, rank_bytes{}, bytes{};
  if (!checked_mul(radii.max_stages,count,block) || !checked_mul(block,total,identities) ||
      !checked_add(start,identities-1,last_id) || !checked_add(selection.iteration,total-1,last_iteration) ||
      !identities) {
    fail(err,errc::overflow,0,"automatic rounds full ID/selection plan overflows");return finish(false);
  }
  const bool only_productive=productive_ordinary&&last_iteration<selection.switch_after;
  if(grammar&&!only_productive){
    fail(err,errc::unsupported,0,"grammar SPR requires a whole-tree selection window");return finish(false);
  }
  if(checkpoint_sink&&(!only_productive||drift||chunk)){
    fail(err,errc::unsupported,0,"checkpoint capture requires a joined ordinary productive run");return finish(false);
  }
  if(productive_ordinary&&selection.iteration<selection.switch_after){
    const auto& p=copied.productive;
    const auto finite=[](uint64_t value) noexcept {return value&&value!=__UINT64_MAX__;};
    if(!finite(p.radius)||!finite(p.max_passes)||!finite(p.max_commits)||!finite(p.source_batch)||
        !finite(p.max_source_visits)||!finite(p.max_pairs)||!finite(p.max_publication_work)||
        (p.max_radius&&(!finite(p.max_radius)||p.max_radius<p.radius))||
        (p.neutral_pulses&&(!finite(p.neutral_pulses)||!finite(p.neutral_steps)||!finite(p.neutral_pairs)))||
        !options_.score_bytes){
      fail(err,errc::resource_limit,0,"productive automatic TREE needs finite core caps, compatible radius bounds and SCORE");return finish(false);
    }
  }
  if(copied.move_policy==automatic_move_policy::productive_endpoint&&!only_productive){
    fail(err,errc::invalid_graph,0,"explicit productive endpoint requires a whole-tree selection window");return finish(false);
  }
  if(!only_productive&&selection.radius!=2){
    fail(err,errc::invalid_graph,0,"legacy automatic clade/specialized phases require radius2");return finish(false);
  }
  if (!only_productive&&(!checked_mul(selection.pair_cap,2,history) || (!all_moves && !checked_add(history,scoring.max_moves,history)) ||
      !checked_mul(history,radii.max_stages,history) || !checked_mul(history,4,edges) || edges > uint64_t(__INT64_MAX__) ||
      history > __SIZE_MAX__/(2*sizeof(uint64_t)) || !checked_mul(count,selection.pair_cap,cells) ||
      !checked_mul(cells,sizeof(radius_spr_candidate),candidate_bytes) || !checked_mul(cells,sizeof(radius_spr_rank),rank_bytes) ||
      !checked_add(candidate_bytes,rank_bytes,bytes) || bytes > __SIZE_MAX__)) {
    fail(err,errc::overflow,0,"automatic rounds full ID/selection/history/journal plan overflows"); return finish(false);
  }
  uint64_t drift_start{};
  if (drift && drift->operation.enabled) {
    const auto& policy = drift->operation; const auto& walk = policy.walk; const auto& fanout = policy.fanout;
    if (policy.mode != automatic_drift_mode::walk_fanout && policy.mode != automatic_drift_mode::walk_only) {
      fail(err,errc::invalid_graph,0,"invalid automatic drift mode"); return finish(false);
    }
    const bool with_fanout = policy.mode == automatic_drift_mode::walk_fanout;
    if (with_fanout && (!policy.materialization.lanes || policy.materialization.lanes>4 ||
        (policy.materialization.lanes>1 &&
          (!policy.materialization.work_bytes || !policy.materialization.output_bytes)))) {
      fail(err,errc::resource_limit,0,"parallel fanout materialization requires COUNT1..4 and positive WORK/OUTPUT limits");
      return finish(false);
    }
    if (!policy.max_attempts || policy.max_attempts > 4) {
      fail(err,errc::resource_limit,0,"automatic drift needs max attempts1..4"); return finish(false);
    }
    if (with_fanout && !valid_fanout_radius_policy(policy.fanout_radius)) {
      fail(err,errc::invalid_graph,0,"invalid endpoint fanout radius policy"); return finish(false);
    }
    if (with_fanout && !valid_radius_scoring(fanout.scoring)) {
      fail(err,errc::invalid_graph,0,"invalid automatic drift fanout scoring policy"); return finish(false);
    }
    if (with_fanout && policy.materialization.lanes==1 &&
        fanout.scoring == working_fitch_scoring::affected_ancestors && !options_.score_bytes) {
      fail(err,errc::resource_limit,0,"cached radius scans need a positive SCORE limit"); return finish(false);
    }
    if (!walk.radius || !walk.pair_cap || !walk.max_steps ||
        walk.max_steps > (policy.every_step ? 4 : final_walk_step_capacity) ||
        (with_fanout && ((policy.fanout_radius == fanout_radius_policy::fixed && !fanout.radius) ||
          !fanout.pair_cap || !fanout.max_moves || fanout.max_moves > radius_spr_rank_capacity)) || !policy.objective_source_bytes) {
      fail(err,errc::resource_limit,0,"automatic drift needs positive radii/caps/probe limit, final steps1..64/checkpoint steps1..4 and fanout K1..50"); return finish(false);
    }
    if (with_fanout && (fanout.acceptance != radius_spr_collect_acceptance::strict_profitable || fanout.mode != radius_spr_collect_mode::ranked)) {
      fail(err,errc::invalid_graph,0,"automatic drift fanout requires strict ranked collection"); return finish(false);
    }
    if (!validate_radius_spr_walk_selection(walk,err)) return finish(false);
    const bool parallel_walk=with_fanout&&policy.materialization.lanes>1;
    if(with_fanout&&((policy.materialization.source_policy!=radius_spr_source_policy::all_nodes&&
        policy.materialization.source_policy!=radius_spr_source_policy::identical_sibling_leaves)||
       (!parallel_walk&&(policy.materialization.packet_pairs||policy.materialization.source_policy!=radius_spr_source_policy::all_nodes))||
       (policy.materialization.packet_pairs&&walk.selection!=radius_spr_walk_selection::random_uniform))){
      fail(err,errc::invalid_graph,0,"fanout scan needs B2..4; packets require uniform WALK and a valid source policy");return finish(false);
    }
    uint64_t extra{}, combined{}, slots{1}, edge_slots{}, journals{}, step_bytes{}, fanout_bytes{};
    const auto cap = parallel_walk&&policy.materialization.packet_pairs ? policy.materialization.packet_pairs
      :with_fanout && fanout.pair_cap > walk.pair_cap ? fanout.pair_cap : walk.pair_cap;
    if (!checked_add(start,identities,drift_start) || !checked_mul(total,count,extra) ||
        !checked_mul(extra,policy.max_attempts,extra) ||
        !checked_add(identities,extra,combined) || !checked_add(start,combined-1,last_id) ||
        (!parallel_walk&&!checked_add(walk.pair_cap,1,slots)) || !checked_mul(slots,walk.max_steps,slots) ||
        (with_fanout && !parallel_walk && (!checked_add(slots,fanout.pair_cap,slots) || !checked_add(slots,fanout.max_moves,slots))) ||
        !checked_mul(slots,4,edge_slots) || edge_slots > uint64_t(__INT64_MAX__) || slots > __SIZE_MAX__/(2*sizeof(uint64_t)) ||
        !checked_mul(count,cap,journals) || !checked_mul(journals,sizeof(radius_spr_candidate),bytes) ||
        !checked_mul(count,walk.max_steps,journals) || !checked_mul(journals,sizeof(radius_spr_walk_step),step_bytes) ||
        (with_fanout && (!checked_mul(count,fanout.max_moves,journals) || !checked_mul(journals,sizeof(radius_spr_rank),fanout_bytes))) ||
        !checked_add(bytes,step_bytes,bytes) || !checked_add(bytes,fanout_bytes,bytes) ||
        (policy.every_step && !checked_add(bytes,4*sizeof(resident_walk_checkpoint_level_report),bytes)) || bytes > __SIZE_MAX__) {
      fail(err,errc::overflow,0,"automatic drift full ID/history/journal plan overflows"); return finish(false);
    }
  }
  if (!only_productive&&(chunk || (drift && drift->operation.enabled))) {
    workspace_snapshot inventory{}; if (!list_objects(inventory,err)) return finish(false);
    uint64_t per_row{}, limits{}, normal{}, walking{}, probe{}, lane_limits{}, verify_limits{}, evaluation_limits{}, materialization_limits{};
    if (!options_.fitch_generate_lanes || options_.fitch_generate_lanes>64 ||
        (options_.fitch_generate_lanes>1 && !options_.score_bytes)) {
      fail(err,errc::resource_limit,0,"automatic generation needs lanes1..64 and a positive SCORE limit");
      return finish(false);
    }
    if (options_.fitch_generate_lanes>1 && options_.emission!=fitch_emission::transition_journal) {
      fail(err,errc::unsupported,0,"parallel generation requires transition journal emission"); return finish(false);
    }
    if (!options_.fitch_verify_lanes || options_.fitch_verify_lanes>64 ||
        (options_.fitch_verify_lanes>1 && !options_.score_bytes)) {
      fail(err,errc::resource_limit,0,"automatic verification needs lanes1..64 and a positive SCORE limit");
      return finish(false);
    }
    const auto phase_lanes=options_.fitch_generate_lanes>options_.fitch_verify_lanes
      ? options_.fitch_generate_lanes : options_.fitch_verify_lanes;
    if (phase_lanes>1 && !checked_mul(phase_lanes,options_.score_bytes,verify_limits)) {
      fail(err,errc::overflow,0,"automatic verification lane LIMITs overflow"); return finish(false);
    }
    if (scoring.scan_lanes > 1 &&
        (!checked_add(options_.working_bytes,options_.score_bytes,lane_limits) ||
         !checked_mul(lane_limits,scoring.scan_lanes,lane_limits))) {
      fail(err,errc::overflow,0,"automatic parallel lane LIMITs overflow"); return finish(false);
    }
    if (scoring.evaluation_lanes>1 &&
        (!checked_add(scoring.evaluation_work_bytes,scoring.evaluation_output_bytes,evaluation_limits) ||
         !checked_mul(evaluation_limits,scoring.evaluation_lanes,evaluation_limits))) {
      fail(err,errc::overflow,0,"automatic evaluation lane LIMITs overflow"); return finish(false);
    }
    if (!checked_add(options_.output_bytes,options_.working_bytes,per_row) ||
        !checked_add(per_row,options_.output_bytes,per_row) || !checked_add(per_row,copied.initial_tree_bytes,per_row) ||
        (indexed_serial && !checked_add(per_row,options_.score_bytes,per_row)) ||
        (scoring.novelty_coefficient && !checked_add(per_row,scoring.query_bytes,per_row)) ||
        !checked_mul(count,per_row,limits) || !checked_add(inventory.reserved_bytes,options_.controller_bytes,normal) ||
        !checked_add(normal,limits,normal) || !checked_add(normal,copied.source_bytes,normal) ||
        !checked_add(normal,lane_limits,normal) ||
        !checked_add(normal,verify_limits,normal) ||
        !checked_add(normal,evaluation_limits,normal) ||
        (radii.refresh_whole && !checked_add(normal,radii.refresh_source_bytes,normal))) {
      fail(err,errc::overflow,0,chunk ? "automatic phase LIMIT plan overflows" : "automatic drift phase LIMIT plan overflows"); return finish(false);
    }
    uint64_t maximum = normal;
    if (drift && drift->operation.enabled) {
      const auto& policy=drift->operation;
      if (policy.mode==automatic_drift_mode::walk_fanout && policy.materialization.lanes>1 &&
          (!checked_add(policy.materialization.work_bytes,policy.materialization.output_bytes,materialization_limits) ||
           !checked_mul(materialization_limits,policy.materialization.lanes,materialization_limits))) {
        fail(err,errc::overflow,0,"automatic fanout materialization LIMITs overflow"); return finish(false);
      }
      const bool parallel_walk=policy.mode==automatic_drift_mode::walk_fanout && policy.materialization.lanes>1;
      if (!checked_add(options_.working_bytes,options_.output_bytes,per_row) ||
          ((!parallel_walk && (options_.radius_scoring == working_fitch_scoring::affected_ancestors ||
            (drift->operation.mode == automatic_drift_mode::walk_fanout &&
             drift->operation.materialization.lanes==1 &&
             drift->operation.fanout.scoring == working_fitch_scoring::affected_ancestors))) &&
            !checked_add(per_row,options_.score_bytes,per_row)) || !checked_mul(count,per_row,limits) ||
          !checked_add(inventory.reserved_bytes,options_.controller_bytes,walking) ||
          !checked_add(walking,options_.output_bytes,walking) || !checked_add(walking,limits,walking) ||
          !checked_add(walking,materialization_limits,walking) ||
          !checked_add(inventory.reserved_bytes,options_.controller_bytes,probe) ||
          !checked_add(probe,drift->operation.objective_source_bytes,probe)) {
        fail(err,errc::overflow,0,"automatic drift phase LIMIT plan overflows"); return finish(false);
      }
      if (walking > maximum) maximum = walking;
      if (probe > maximum) maximum = probe;
    }
    if (drift) drift->reserved_bytes = maximum;
    if (chunk) report.reserved_bytes = normal;
    if (maximum > options_.aggregate_bytes) {
      fail(err,errc::resource_limit,0,chunk ? "automatic MAX phase LIMITs exceed aggregate capacity"
        : "automatic drift MAX phase LIMITs exceed aggregate capacity"); return finish(false);
    }
  }
  if (chunk) {
    const auto access = options_.genome_access; const auto emission = options_.emission;
    if ((access != fitch_genome_access::point && access != fitch_genome_access::stream &&
         access != fitch_genome_access::stream_events && access != fitch_genome_access::stream_bulk) ||
        (emission != fitch_emission::two_pass && emission != fitch_emission::transition_journal)) {
      fail(err,errc::invalid_graph,0,"invalid automatic run Fitch policy"); return finish(false);
    }
    if (!options_.workers || options_.workers > 64 || !options_.controller_bytes || !options_.working_bytes ||
        !options_.output_bytes || !options_.max_nodes || !options_.max_edges || !options_.max_search_nodes ||
        !options_.max_search_leaves || !options_.tile_sites) {
      fail(err,errc::resource_limit,0,"invalid automatic run worker/graph/private budget plan"); return finish(false);
    }
    // Reserve the largest possible counter advance in THIS bounded call, not
    // TOTAL-sized storage. No post-import overflow fence can lose a prefix.
    uint64_t normal_adds{}, drift_adds{}, maximum{}, advanced{};
    if (!checked_add(productive_ordinary ? uint64_t{1} : all_moves ? selection.pair_cap : scoring.max_moves,1,normal_adds) ||
        !checked_mul(normal_adds,radii.max_stages,normal_adds)) {
      fail(err,errc::overflow,0,"automatic run progress counters overflow"); return finish(false);
    }
    if (drift && drift->operation.enabled) {
      const auto& policy = drift->operation;
      const uint64_t checkpoints = policy.every_step ? policy.walk.max_steps : 1;
      drift_adds = checkpoints;
      if ((policy.mode == automatic_drift_mode::walk_fanout &&
          (!checked_add(drift_adds,policy.fanout.max_moves,drift_adds) || !checked_add(drift_adds,1,drift_adds))) ||
          !checked_mul(drift_adds,policy.max_attempts,drift_adds)) {
        fail(err,errc::overflow,0,"automatic run drift counters overflow"); return finish(false);
      }
    }
    if (!checked_add(normal_adds,drift_adds,maximum) || !checked_mul(maximum,count,maximum) ||
        !checked_mul(maximum,iterations,maximum) ||
        !checked_add(chunk->prior.public_add_attempts,maximum,advanced) ||
        !checked_add(chunk->prior.attempted_iterations,iterations,advanced) ||
        !checked_add(chunk->prior.completed_iterations,iterations,advanced)) {
      fail(err,errc::overflow,0,"automatic run progress counters overflow"); return finish(false);
    }
  }
  const auto cancelled = [&]() noexcept {
    if (!options_.cancellation.stop_requested()) return false;
    report.cancelled = true;
    fail(err,errc::unsupported,0,"automatic rounds cancelled; accepted public prefix is retained"); return true;
  };
  if (chunk) {
    if (cancelled()) return finish(false); // Pre-stopped requests do not bind state.
    // The productive adapter owns its exact phase reservation. A rejection
    // before CURRENT preparation must preserve an existing saved cursor.
    chunk->admitted = !productive_ordinary;
    report.objective_observed = chunk->prior.objective_observed;
    report.best_observed_objective = chunk->prior.best_observed_objective;
    report.observed_sampled_edge_weight = chunk->prior.observed_sampled_edge_weight;
    report.best_sampled_edge_weight = chunk->prior.best_sampled_edge_weight;
    report.observed_sampled_rf_sum = chunk->prior.observed_sampled_rf_sum;
    report.best_sampled_rf_sum = chunk->prior.best_sampled_rf_sum;
    report.idle_iterations = chunk->prior.idle_iterations;
  }
  for (uint64_t iteration = 0; iteration < iterations; ++iteration) {
    if (cancelled()) return finish(false);
    const uint64_t global_iteration = first+iteration;
    if (chunk && chunk->pending_resume) {
      chunk->pending_resume = false;
    }
    if (drift && iteration && drift->drift[iteration-1].escaped) {
      drift->drift[iteration-1].resumed = true; ++drift->resumed_iterations;
      const auto entered = drift->attempted_per_trigger[iteration-1];
      if (entered) drift->attempts[iteration-1][entered-1].resumed = true;
    }
    auto& trace = report.iterations[iteration];
    trace.iteration = global_iteration; trace.start = start+global_iteration*block;
    trace.selection_iteration = selection.iteration+global_iteration;
    trace.attempted = report.attempted = true; ++report.attempted_iterations;
    trace.best_observed_objective = report.best_observed_objective; trace.idle_iterations = report.idle_iterations;
    trace.best_sampled_edge_weight = report.best_sampled_edge_weight;
    trace.best_sampled_rf_sum = report.best_sampled_rf_sum;
    report.initial = {}; report.initial_source = {};
    for (auto& budget : report.initial_trees) budget = {};
    report.last = {}; auto& last = report.last; last.operation = radii; last.last.operation = scoring;
    auto& common = last.last.common; common.operation = selection; common.operation.iteration = trace.selection_iteration;
    common.count = count; common.start = trace.start; common.caller_report_bytes = report.caller_report_bytes;
    const auto began = clock_ns();
    const bool productive_iteration=productive_ordinary&&trace.selection_iteration<selection.switch_after;
    const bool succeeded = produce_merger_impl(handle,0,0,trace.start,count,selection.radius,selection.pair_cap,0,
      radius_spr_collect_acceptance::strict_profitable,nullptr,nullptr,err,nullptr,nullptr,nullptr,nullptr,
      &common,&last.last,&last,&report,copied.sampling_policy,copied.root_policy,true,productive_iteration,checkpoint_sink);
    if(chunk&&productive_ordinary&&(succeeded||report.initial.attempted))chunk->admitted=true;
    if(!productive_iteration)last.completed = succeeded;
    last.cancelled = common.cancelled; last.total_ns = clock_ns()-began;
    trace.prepared = report.initial.complete; trace.completed = succeeded; trace.cancelled = common.cancelled || report.initial.cancelled;
    if (weight_domain) {
      const auto& preparation = report.initial.weight_preparation;
      trace.initial_minimum_trees = preparation.minimum_trees;
      trace.initial_count_scope = preparation.attempted && preparation.policy == minimum_sampling_policy::full_minimum_trees
        ? tree_count_scope::minimum : tree_count_scope::none;
      trace.initial_count_payload_bytes = preparation.count_payload_bytes;
      trace.initial_count_nodes = preparation.count_nodes; trace.initial_count_edges = preparation.count_edges;
    } else if (!rf_domain) {
      trace.initial_minimum_trees = report.initial.preparation.minimum_trees;
      trace.initial_count_scope = report.initial.preparation.count_scope;
      trace.initial_all_trees = report.initial.preparation.all_trees;
      trace.initial_count_payload_bytes = report.initial.preparation.count_payload_bytes;
      trace.initial_count_nodes = report.initial.preparation.count_nodes;
      trace.initial_count_edges = report.initial.preparation.count_edges;
    }
    if (!succeeded) { trace.problem = err.code; trace.problem_offset = err.offset; }
    for (size_t i = 0; i < count; ++i) {
      trace.initial_score[i] = report.initial.rows[i].score; trace.initial_ua_score[i] = report.initial.rows[i].ua_score;
      trace.initial_sampled_mutations[i] = report.initial.rows[i].sampling.selected_mutations;
    }
    trace.public_add_attempts = last.public_add_attempts;
    trace.baseline_added = last.baseline_added; trace.alternatives_added = last.alternatives_added;
    trace.completed_stages = last.completed_stages; trace.refresh_completed = last.refresh_completed;
    trace.reserved_bytes = common.reserved_bytes; trace.total_ns = last.total_ns;
    bool observations_ok=true;
    const auto account_values = [&](uint64_t allocations,uint64_t copies) noexcept {
      if(!productive_iteration){
        trace.temporary_allocations+=allocations;trace.temporary_tracked_copy_bytes+=copies;return;
      }
      if(!observations_ok)return;
      uint64_t ta{},tc{},ra{},rc{};
      if(!checked_add(trace.temporary_allocations,allocations,ta)||
          !checked_add(trace.temporary_tracked_copy_bytes,copies,tc)||
          !checked_add(report.temporary_allocations,allocations,ra)||
          !checked_add(report.temporary_tracked_copy_bytes,copies,rc)){
        observations_ok=false;
        if(err.code==errc::none)fail(err,errc::overflow,0,"productive temporary observations overflow");
        return;
      }
      trace.temporary_allocations=ta;trace.temporary_tracked_copy_bytes=tc;
      report.temporary_allocations=ra;report.temporary_tracked_copy_bytes=rc;
    };
    const auto account = [&](const resident_spr_budget& budget) noexcept {
      account_values(budget.allocations,budget.tracked_copy_bytes);
    };
    account(report.initial_source); account(common.controller); account(last.refresh_source);
    if(productive_iteration){
      account_values(last.last.parallel.working.allocations,last.last.parallel.working.tracked_copy_bytes);
      account_values(last.last.parallel.scoring.allocations,last.last.parallel.scoring.tracked_copy_bytes);
      account_values(last.last.verification.scoring.allocations,last.last.verification.scoring.tracked_copy_bytes);
      account_values(last.last.generation.scoring.allocations,last.last.generation.scoring.tracked_copy_bytes);
      account_values(last.last.evaluation_waves.working.allocations,last.last.evaluation_waves.working.tracked_copy_bytes);
      account_values(last.last.evaluation_waves.assigned.allocations,last.last.evaluation_waves.assigned.tracked_copy_bytes);
    }else{
      trace.temporary_allocations += last.last.parallel.working.allocations + last.last.parallel.scoring.allocations;
      trace.temporary_allocations += last.last.verification.scoring.allocations;
      trace.temporary_allocations += last.last.generation.scoring.allocations;
      trace.temporary_allocations += last.last.evaluation_waves.working.allocations + last.last.evaluation_waves.assigned.allocations;
      trace.temporary_tracked_copy_bytes += last.last.parallel.working.tracked_copy_bytes +
        last.last.parallel.scoring.tracked_copy_bytes;
      trace.temporary_tracked_copy_bytes += last.last.verification.scoring.tracked_copy_bytes;
      trace.temporary_tracked_copy_bytes += last.last.generation.scoring.tracked_copy_bytes;
      trace.temporary_tracked_copy_bytes += last.last.evaluation_waves.working.tracked_copy_bytes +
        last.last.evaluation_waves.assigned.tracked_copy_bytes;
    }
    for (size_t i = 0; i < count; ++i) {
      account(report.initial_trees[i]); account(common.extracted[i]); account(common.working[i]);
      account(common.assigned[i]); account(common.phase.jobs[i].scoring_budget); account(last.last.query[i]);
    }
    if(productive_iteration){
      if(report.productive.score_count>64){
        fail(err,errc::invalid_graph,0,"productive SCORE observation exceeds its worker group");return finish(false);
      }
      for(size_t i=0;i<size_t(report.productive.score_count);++i)account(report.productive.score[i]);
    }
    if (trace.reserved_bytes > report.reserved_bytes) report.reserved_bytes = trace.reserved_bytes;
    report.public_add_attempts += trace.public_add_attempts;
    report.baseline_added += trace.baseline_added; report.alternatives_added += trace.alternatives_added;
    report.completed_stages += trace.completed_stages; report.refresh_completed += trace.refresh_completed;
    if(!productive_iteration){
      report.temporary_allocations += trace.temporary_allocations;
      report.temporary_tracked_copy_bytes += trace.temporary_tracked_copy_bytes;
    }
    report.iterations_ns += trace.total_ns; report.cancelled = report.cancelled || trace.cancelled;
    if(!observations_ok)return finish(false);
    if (!succeeded) return finish(false);
    if (weight_domain) {
      // Batched observation uses ORIGINAL whole samples. It never substitutes
      // a strict DP minimum, a proper extraction or a later refresh sample.
      double objective{}; uint64_t sample_id{};
      for (size_t i = 0; i < count; ++i) {
        const auto& row = report.initial.rows[i];
        const double candidate = row.sampling.selected_edge_weight;
        if (!__builtin_isfinite(candidate)) {
          fail(err,errc::invalid_graph,i,"automatic sampled edge-weight objective must be finite");
          trace.problem = err.code; trace.problem_offset = err.offset; trace.completed = false;
          return finish(false);
        }
        if (!i || candidate < objective || (candidate == objective && row.id < sample_id)) {
          objective = candidate; sample_id = row.id;
        }
      }
      trace.observed_weight_sample_id = sample_id;
      trace.observed_sampled_edge_weight = report.observed_sampled_edge_weight = objective;
      const double magnitude = objective < 0 ? -objective : objective;
      const double tolerance = 1e-10*(magnitude > 1 ? magnitude : 1);
      if (!report.objective_observed || objective < report.best_sampled_edge_weight-tolerance) {
        report.best_sampled_edge_weight = objective; report.idle_iterations = 0;
      } else ++report.idle_iterations;
      trace.best_sampled_edge_weight = report.best_sampled_edge_weight;
    } else if (rf_domain) {
      // The native objective is exact and signed. Observe ORIGINAL whole rows;
      // proper extraction, refreshed CURRENT and fresh Fitch are other facts.
      int64_t objective{}; uint64_t sample_id{};
      const bool maximum = copied.sampling_domain == tree_sampling_domain::maximum_rf_sum;
      for (size_t i = 0; i < count; ++i) {
        const auto& row = report.initial.rows[i]; const auto candidate = row.sampling.selected_rf_sum;
        if (!i || (maximum ? candidate > objective : candidate < objective) ||
            (candidate == objective && row.id < sample_id)) {
          objective = candidate; sample_id = row.id;
        }
      }
      trace.observed_rf_sample_id = sample_id;
      trace.observed_sampled_rf_sum = report.observed_sampled_rf_sum = objective;
      if (!report.objective_observed || rf_patience_improvement(copied.sampling_domain,objective,report.best_sampled_rf_sum)) {
        report.best_sampled_rf_sum = objective; report.idle_iterations = 0;
      } else ++report.idle_iterations;
      trace.best_sampled_rf_sum = report.best_sampled_rf_sum;
    } else {
      auto objective = report.initial.preparation.minimum_mutations;
      if (copied.sampling_domain==tree_sampling_domain::all_local ||
          copied.sampling_domain==tree_sampling_domain::all_uniform) {
        // Reference random-source sampling observes fresh ORIGINAL whole-tree
        // Fitch, including UA. COUNT>1 takes the minimum, never a row sum or
        // a proper/refresh/post-merge score. Equal scores keep the first row.
        for (size_t i=0;i<count;++i)
          if (!i || report.initial.rows[i].score<objective) objective=report.initial.rows[i].score;
      }
      trace.observed_pre_iteration_objective = objective;
      report.observed_pre_iteration_objective = objective;
      if (!report.objective_observed || objective < report.best_observed_objective) {
        report.best_observed_objective = objective; report.idle_iterations = 0;
      } else ++report.idle_iterations;
      trace.best_observed_objective = report.best_observed_objective;
    }
    ++report.completed_iterations;
    report.objective_observed = trace.objective_observed = true;
    trace.idle_iterations = report.idle_iterations;
    // Only the ORIGINAL pre-iteration objective is observed, AFTER full success.
    // Inner refresh scores and the post-import CURRENT are different facts.
    if (copied.patience && report.idle_iterations >= copied.patience) {
      if (drift && drift->operation.enabled && global_iteration+1 < total) {
        if (!run_auto_drift(handle,iteration,drift_start+global_iteration*drift->operation.max_attempts*count,count,*drift,err,global_iteration)) {
          report.cancelled = report.cancelled || drift->drift[iteration].cancelled; return finish(false);
        }
        if (drift->drift[iteration].escaped) {
          report.idle_iterations = 0; // Preserve historical best, as reference reset().
          if (chunk) chunk->pending_resume = true;
          continue;
        }
      }
      report.completed = report.patience_triggered = true; return finish(true);
    }
  }
  report.completed = report.iteration_limit_reached = true; return finish(true);
}
bool workspace::run_auto_drift(merger_handle handle, uint64_t iteration, uint64_t start,
    size_t count, resident_merger_auto_drift_report& report, error& err, uint64_t logical_iteration) noexcept {
  if (logical_iteration == __UINT64_MAX__) logical_iteration = iteration;
  for (uint64_t attempt = 0; attempt < report.operation.max_attempts; ++attempt) {
    if (attempt && options_.cancellation.stop_requested()) {
      report.rounds.cancelled = true;
      return fail(err,errc::unsupported,logical_iteration,"automatic drift cancelled between fresh attempts; accepted prefix is retained");
    }
    auto& trace = report.attempts[iteration][attempt];
    ++report.attempted_per_trigger[iteration];
    const bool succeeded = run_auto_drift_attempt(handle,logical_iteration,attempt,start+attempt*count,count,report,trace,err);
    if (trace.completed) ++report.completed_per_trigger[iteration];
    report.drift[iteration] = trace; // LAST copied observation, not another work total.
    if (!succeeded) return false;
    if (trace.escaped) return true;
  }
  report.attempt_limit_reached[iteration] = true; return true;
}
bool workspace::run_auto_drift_attempt(merger_handle handle, uint64_t iteration, uint64_t attempt,
    uint64_t start, size_t count, resident_merger_auto_drift_report& report,
    resident_auto_drift_trace& trace, error& err) noexcept {
  trace = {}; trace.iteration = iteration; trace.attempt = attempt;
  trace.sampling_policy = report.rounds.operation.sampling_policy;
  trace.root_policy = report.rounds.operation.root_policy;
  trace.start = start; trace.count = count; trace.attempted = true;
  trace.best_observed_objective = report.rounds.best_observed_objective;
  trace.idle_before = trace.idle_after = report.rounds.idle_iterations;
  ++report.attempted_drifts; report.objective = {};
  for (size_t i = 0; i < 4; ++i) { report.last[i] = {}; if (i < count) report.last[i].id = start+i; }
  const auto began = clock_ns();
  const auto account = [&](const resident_spr_budget& budget) noexcept {
    trace.temporary_allocations += budget.allocations;
    trace.temporary_tracked_copy_bytes += budget.tracked_copy_bytes;
  };
  const auto finish = [&](bool succeeded) noexcept {
    trace.total_ns = clock_ns()-began;
    if (!succeeded) { trace.problem = err.code; trace.problem_offset = err.offset; }
    return succeeded;
  };
  const auto& policy = report.operation;
  const bool with_fanout = policy.mode == automatic_drift_mode::walk_fanout;
  bool walked{};
  if (policy.every_step) {
    resident_merger_walk_checkpoints_fanout_report work{};
    if (with_fanout) {
      walked = walk_merger_fanout_impl(handle,policy.sample_seed,start,count,policy.walk,policy.fanout,
        policy.fanout_radius,trace.sampling_policy,work,err,trace.root_policy,policy.materialization);
    } else {
      auto& common = work.common;
      common.operation = policy.walk; common.sample_seed = policy.sample_seed; common.start = start; common.count = count;
      walked = produce_merger_impl(handle,policy.sample_seed,policy.walk.move_seed,start,count,
        policy.walk.radius,policy.walk.pair_cap,policy.walk.max_steps,radius_spr_collect_acceptance::nonworsening,
        nullptr,nullptr,err,&common,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,
        trace.sampling_policy,trace.root_policy,false);
    }
    const auto& common = work.common;
    trace.entry_observed = common.phase.preparation.prepared;
    trace.entry_objective = common.phase.preparation.minimum_mutations_including_ua;
    trace.sampling_minimum_mutations = common.phase.preparation.minimum_mutations;
    trace.source_nodes = common.initial.nodes; trace.source_edges = common.initial.edges;
    trace.source_mutations = common.initial.mutations;
    trace.minimum_trees = common.phase.preparation.minimum_trees;
    trace.count_payload_bytes = common.phase.preparation.count_payload_bytes;
    trace.count_nodes = common.phase.preparation.count_nodes; trace.count_edges = common.phase.preparation.count_edges;
    trace.baseline_added = common.baseline_added; trace.checkpoint_added = common.checkpoint_added;
    trace.reserved_bytes = common.reserved_bytes; trace.cancelled = common.cancelled;
    for (size_t i = 0; i < count; ++i) {
      auto& row = report.last[i]; bool seen{};
      row.sample_rng_draws = common.phase.views[i].selection.rng_draws;
      row.sample_selection_signature = common.phase.views[i].selection.selection_signature;
      trace.public_add_attempts += failed_add(common.baseline[i]);
      for (const auto& level : common.level) if (level.jobs[i].active) {
        observe_drift_segment(level.jobs[i].segment,row,seen);
        trace.public_add_attempts += failed_add(level.jobs[i].checkpoint);
      }
      const auto& final = common.final[i]; row.status = final.search_status;
      row.problem = final.problem; row.problem_offset = final.problem_offset;
      row.score_known = final.score_known; row.score = final.score; row.ua_score = final.ua_score;
      row.final_rng_state = final.rng_state; row.worsening_spent = final.worsening_spent;
      row.checkpoint_added = final.checkpoint_added;
    }
    if (with_fanout) {
      observe_drift_fanout(work.fanout,count,report.last,trace);
      report.checkpoint_parallel=work.fanout.checkpoint_walk;
      report.fanout_materialization_waves=work.fanout.materialization_waves;
      report.fanout_parallel_scan=work.fanout.parallel_scan;
      const auto& waves=report.fanout_materialization_waves;
      trace.temporary_allocations+=waves.working.allocations+waves.assigned.allocations;
      trace.temporary_tracked_copy_bytes+=waves.working.tracked_copy_bytes+waves.assigned.tracked_copy_bytes;
    }
    account(common.source_budget); account(common.controller);
    for (size_t i = 0; i < count; ++i) {
      account(common.working[i]); account(common.assigned[i]);
      account(common.phase.jobs[i].scoring_budget);
      if (with_fanout) account(work.fanout.jobs[i].scoring_budget);
    }
  } else {
    resident_merger_walk_fanout_report work{};
    if (with_fanout) {
      walked = walk_merger_fanout_impl(handle,policy.sample_seed,start,count,policy.walk,policy.fanout,
        policy.fanout_radius,trace.sampling_policy,work,err,trace.root_policy,policy.materialization);
    } else {
      auto& common = work.common;
      common.operation = policy.walk; common.sample_seed = policy.sample_seed; common.move_seed = policy.walk.move_seed;
      common.start = start; common.count = count; common.radius = policy.walk.radius;
      common.pair_cap = policy.walk.pair_cap; common.max_steps = policy.walk.max_steps;
      walked = produce_merger_impl(handle,policy.sample_seed,policy.walk.move_seed,start,count,
        policy.walk.radius,policy.walk.pair_cap,policy.walk.max_steps,radius_spr_collect_acceptance::nonworsening,
        nullptr,&common,err,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,
        trace.sampling_policy,trace.root_policy,false);
    }
    const auto& common = work.common;
    trace.entry_observed = common.phase.preparation.prepared;
    trace.entry_objective = common.phase.preparation.minimum_mutations_including_ua;
    trace.sampling_minimum_mutations = common.phase.preparation.minimum_mutations;
    trace.source_nodes = common.initial.nodes; trace.source_edges = common.initial.edges;
    trace.source_mutations = common.initial.mutations;
    trace.minimum_trees = common.phase.preparation.minimum_trees;
    trace.count_payload_bytes = common.phase.preparation.count_payload_bytes;
    trace.count_nodes = common.phase.preparation.count_nodes; trace.count_edges = common.phase.preparation.count_edges;
    trace.baseline_added = common.baseline_added; trace.endpoint_added = common.endpoint_added;
    trace.reserved_bytes = common.reserved_bytes; trace.cancelled = common.cancelled;
    for (size_t i = 0; i < count; ++i) {
      auto& row = report.last[i]; const auto& job = common.phase.jobs[i]; bool seen{};
      row.sample_rng_draws = common.phase.views[i].selection.rng_draws;
      row.sample_selection_signature = common.phase.views[i].selection.selection_signature;
      observe_drift_segment(job.search,row,seen); row.status = job.search_status;
      row.problem = job.problem; row.problem_offset = job.problem_offset;
      row.endpoint_added = common.endpoint[i].added;
      trace.public_add_attempts += failed_add(common.baseline[i])+failed_add(common.endpoint[i]);
    }
    if (with_fanout) {
      observe_drift_fanout(work.fanout,count,report.last,trace);
      report.walk_parallel=common.phase.parallel_walk;
      report.fanout_materialization_waves=work.fanout.materialization_waves;
      report.fanout_parallel_scan=work.fanout.parallel_scan;
      const auto& waves=report.fanout_materialization_waves;
      trace.temporary_allocations+=waves.working.allocations+waves.assigned.allocations;
      trace.temporary_tracked_copy_bytes+=waves.working.tracked_copy_bytes+waves.assigned.tracked_copy_bytes;
    }
    account(common.source_budget); account(common.controller);
    for (size_t i = 0; i < count; ++i) {
      account(common.working[i]); account(common.assigned[i]);
      account(common.phase.jobs[i].scoring_budget);
      if (with_fanout) account(work.fanout.jobs[i].scoring_budget);
    }
  } // All drift sources/WORK/queries/outputs and the existing runtime retired.
  trace.public_add_attempts += trace.baseline_added+trace.endpoint_added+trace.checkpoint_added+trace.alternatives_added;
  trace.walk_completed = walked;
  if (!walked) return finish(false);
  if (!trace.entry_observed) {
    fail(err,errc::invalid_graph,iteration,"successful drift lacks its original CURRENT objective"); return finish(false);
  }
  const bool probed = observe_merger_objective(merger_->native,policy.objective_source_bytes,report.objective,err);
  if (!merger_->native.usable()) {
    merger_->phase = merger_phase::failed; merger_->problem = err.code; merger_->problem_offset = err.offset;
  }
  const auto& objective = report.objective;
  account(objective.source); account(objective.controller);
  if (objective.reserved_bytes > trace.reserved_bytes) trace.reserved_bytes = objective.reserved_bytes;
  trace.cancelled = trace.cancelled || objective.cancelled;
  trace.post_observed = objective.completed;
  trace.post_nodes = objective.snapshot.nodes; trace.post_edges = objective.snapshot.edges;
  trace.post_mutations = objective.snapshot.mutations;
  if (!probed) return finish(false);
  trace.post_objective = objective.preparation.minimum_mutations;
  trace.completed = true; ++report.completed_drifts;
  trace.escaped = trace.post_objective < trace.entry_objective;
  if (trace.escaped) { ++report.escapes; trace.idle_after = 0; }
  return finish(true);
}
bool workspace::collect_merger_all_rounds(merger_handle handle, uint64_t seed, uint64_t start,
                                          size_t count, uint64_t radius, uint64_t pair_cap,
                                          uint64_t max_rounds, uint64_t patience,
                                          resident_merger_collect_rounds_report& report,
                                          error& err) noexcept {
  // Every input has already been copied by value, even if the caller supplied
  // a handle/scalar from this report's previous contents.
  report = {}; err = {};
  report.sample_seed = seed; report.start = start; report.count = count;
  report.radius = radius; report.pair_cap = pair_cap;
  report.max_rounds = max_rounds; report.patience = patience;
  report.caller_report_bytes = sizeof(report);
  operation_timer elapsed{report.total_ns};
  if (!valid_merger(handle,err)) {
    report.problem = err.code; report.problem_offset = err.offset;
    return false;
  }
  error observation{};
  inspect_merger(handle,report.before,observation);
  const auto finish = [&](bool succeeded) noexcept {
    report.merge = merger_->native.metrics; // ONE cumulative owner observation.
    observation = {}; inspect_merger(handle,report.status,observation);
    if (!succeeded) { report.problem = err.code; report.problem_offset = err.offset; }
    return succeeded;
  };
  if (!merger_->native.usable()) {
    fail(err,errc::invalid_graph,0,"retained merger is poisoned; retire it before collection");
    return finish(false);
  }
  if (merger_->native.retained_subdag_status().dirty) {
    fail(err,errc::invalid_graph,0,"retained merger collection requires READY; explicitly publish/reconcile staged or waiting roots first");
    return finish(false);
  }
  if (!count || count > 4 || !max_rounds || max_rounds > 4 ||
      !patience || patience > 4 || !radius || !pair_cap) {
    fail(err,errc::resource_limit,0,"ALL rounds need count/rounds/patience1..4 and positive radius/pair cap");
    return finish(false);
  }
  uint64_t logical_count{}, last_id{}, history{}, cells{}, candidates{}, ranks{}, bytes{};
  if (!checked_mul(count,max_rounds,logical_count) ||
      !checked_add(start,logical_count-1,last_id) ||
      !checked_mul(pair_cap,2,history) || history > uint64_t(__INT64_MAX__)/4 ||
      history > __SIZE_MAX__/(2*sizeof(uint64_t)) ||
      !checked_mul(count,pair_cap,cells) ||
      !checked_mul(cells,sizeof(radius_spr_candidate),candidates) ||
      !checked_mul(cells,sizeof(radius_spr_rank),ranks) ||
      !checked_add(candidates,ranks,bytes) || bytes > __SIZE_MAX__) {
    fail(err,errc::overflow,0,"ALL rounds logical ID/history/journal plan overflows");
    return finish(false);
  }
  const auto cancelled = [&]() noexcept {
    if (!options_.cancellation.stop_requested()) return false;
    report.cancelled = true;
    fail(err,errc::unsupported,0,"ALL rounds cancelled; accepted public input prefix is retained");
    return true;
  };
  for (uint64_t round = 0; round < max_rounds; ++round) {
    if (cancelled()) return finish(false);
    auto& trace = report.rounds[round];
    trace.round = round; trace.start = start + round*count;
    trace.attempted = report.attempted = true; ++report.attempted_rounds;
    trace.best_observed_objective = report.best_observed_objective;
    trace.idle_rounds = report.idle_rounds;
    // This synchronous call joins and retires ALL private owners/queries before
    // returning. No previous source or assigned owner survives to the next one.
    const bool succeeded = collect_merger_all(handle,seed,trace.start,count,radius,pair_cap,report.last,err);
    const auto& last = report.last;
    trace.completed = succeeded; trace.cancelled = last.cancelled;
    if (!succeeded) { trace.problem = err.code; trace.problem_offset = err.offset; }
    trace.baseline_added = last.baseline_added; trace.alternatives_added = last.alternatives_added;
    trace.public_add_attempts = last.baseline_added + last.alternatives_added;
    for (size_t i = 0; i < count; ++i) {
      // Successful imports from every ordinal are already counted above; only
      // an actual failed import can add one visible attempted-but-not-added row.
      const auto& baseline = last.baseline[i];
      const auto& alternative = last.last.jobs[i].assignment;
      trace.public_add_attempts += baseline.add_attempted && !baseline.added;
      trace.public_add_attempts += alternative.add_attempted && !alternative.added;
      const auto& search = last.phase.jobs[i].search;
      trace.pairs += search.pairs; trace.scored_pairs += search.scored_pairs;
      trace.query_count += search.query_count; trace.ranked_moves += search.ranked_moves;
    }
    const auto account = [&](resident_spr_budget const& budget) noexcept {
      trace.temporary_allocations += budget.allocations;
      trace.temporary_tracked_copy_bytes += budget.tracked_copy_bytes;
    };
    account(last.source_budget); account(last.controller);
    for (size_t i = 0; i < count; ++i) {
      account(last.working[i]); account(last.assigned[i]); account(last.phase.jobs[i].scoring_budget);
    }
    trace.reserved_bytes = last.reserved_bytes; trace.total_ns = last.total_ns;
    if (last.reserved_bytes > report.reserved_bytes) report.reserved_bytes = last.reserved_bytes;
    report.public_add_attempts += trace.public_add_attempts;
    report.baseline_added += last.baseline_added; report.alternatives_added += last.alternatives_added;
    report.replay_batches_attempted += last.replay_batches_attempted;
    report.replay_batches_verified += last.replay_batches_verified;
    report.replay_batches_completed += last.replay_batches_completed;
    report.rounds_ns += last.total_ns;
    report.temporary_allocations += trace.temporary_allocations;
    report.temporary_tracked_copy_bytes += trace.temporary_tracked_copy_bytes;
    report.cancelled = report.cancelled || last.cancelled;
    if (!succeeded) return finish(false);

    ++report.completed_rounds;
    const auto objective = last.phase.preparation.minimum_mutations;
    trace.objective_observed = true; trace.observed_pre_round_objective = objective;
    report.observed_pre_round_objective = objective;
    if (!report.objective_observed || objective < report.best_observed_objective) {
      report.best_observed_objective = objective; report.idle_rounds = 0;
    } else ++report.idle_rounds;
    report.objective_observed = true;
    trace.best_observed_objective = report.best_observed_objective;
    trace.idle_rounds = report.idle_rounds;
    // Match the pre-round-observation policy: check AFTER successful work. The
    // final native import may already have improved CURRENT beyond this score.
    if (report.idle_rounds >= patience) {
      report.completed = report.patience_triggered = true;
      return finish(true);
    }
  }
  report.completed = report.round_limit_reached = true;
  return finish(true);
}
bool workspace::walk_merger(merger_handle handle, uint64_t sample_seed, uint64_t move_seed,
                            uint64_t start, size_t count, uint64_t radius, uint64_t pair_cap,
                            uint64_t max_steps, resident_merger_walk_report& report,
                            error& err) noexcept {
  return walk_merger(handle, sample_seed, start, count,
    {radius, pair_cap, max_steps, move_seed}, report, err);
}
bool workspace::walk_merger(merger_handle handle, uint64_t sample_seed, uint64_t start,
                            size_t count, const radius_spr_walk_options& operation,
                            resident_merger_walk_report& report, error& err) noexcept {
  const auto copied = operation; // Input may be report.operation from a prior call.
  report = {};
  report.operation = copied;
  report.sample_seed = sample_seed; report.move_seed = copied.move_seed; report.start = start; report.count = count;
  report.radius = copied.radius; report.pair_cap = copied.pair_cap; report.max_steps = copied.max_steps;
  return produce_merger_impl(handle, sample_seed, copied.move_seed, start, count, copied.radius, copied.pair_cap,
    copied.max_steps, radius_spr_collect_acceptance::nonworsening, nullptr, &report, err);
}
bool workspace::walk_merger_checkpoints(merger_handle handle, uint64_t sample_seed, uint64_t start,
                            size_t count, const radius_spr_walk_options& operation,
                            resident_merger_walk_checkpoints_report& report, error& err) noexcept {
  const auto copied = operation;
  report = {}; report.operation = copied;
  report.sample_seed = sample_seed; report.start = start; report.count = count;
  return produce_merger_impl(handle, sample_seed, copied.move_seed, start, count, copied.radius, copied.pair_cap,
    copied.max_steps, radius_spr_collect_acceptance::nonworsening, nullptr, nullptr, err, &report);
}
bool workspace::walk_merger_fanout(merger_handle handle, uint64_t sample_seed, uint64_t start,
                            size_t count, const radius_spr_walk_options& operation,
                            const radius_spr_collect_options& collection,
                            resident_merger_walk_fanout_report& report, error& err) noexcept {
  return walk_merger_fanout(handle,sample_seed,start,count,operation,collection,fanout_radius_policy::fixed,report,err);
}
bool workspace::walk_merger_fanout(merger_handle handle, uint64_t sample_seed, uint64_t start,
                            size_t count, const radius_spr_walk_options& operation,
                            const radius_spr_collect_options& collection, fanout_radius_policy policy,
                            resident_merger_walk_fanout_report& report, error& err) noexcept {
  return walk_merger_fanout_impl(handle,sample_seed,start,count,operation,collection,policy,
    minimum_sampling_policy::local_edges,report,err);
}
bool workspace::walk_merger_fanout_impl(merger_handle handle, uint64_t sample_seed, uint64_t start,
                            size_t count, const radius_spr_walk_options& operation,
                            const radius_spr_collect_options& collection, fanout_radius_policy policy,
                            minimum_sampling_policy sampling_policy,
                            resident_merger_walk_fanout_report& report, error& err,
                            mutation_record_root_policy root_policy,
                            const fanout_materialization_options& materialization) noexcept {
  if (!valid_fanout_radius_policy(policy))
    return fail(err,errc::invalid_graph,0,"invalid endpoint fanout radius policy");
  if (!valid_radius_scoring(collection.scoring))
    return fail(err,errc::invalid_graph,0,"invalid endpoint fanout scoring policy");
  if (!valid_minimum_sampling_policy(sampling_policy))
    return fail(err,errc::invalid_graph,0,"invalid minimum sampling policy");
  const auto copied = operation; const auto collect = collection; const auto execution=materialization;
  report = {}; auto& common = report.common;
  common.operation = copied; report.fanout.operation = collect; report.fanout.radius_policy = policy;
  report.fanout.materialization=execution;
  common.sample_seed = sample_seed; common.move_seed = copied.move_seed; common.start = start; common.count = count;
  common.radius = copied.radius; common.pair_cap = copied.pair_cap; common.max_steps = copied.max_steps;
  return produce_merger_impl(handle, sample_seed, copied.move_seed, start, count, copied.radius, copied.pair_cap,
    copied.max_steps, radius_spr_collect_acceptance::nonworsening, nullptr, &common, err, nullptr, &report.fanout,
    nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,sampling_policy,root_policy);
}
bool workspace::walk_merger_fanout(merger_handle handle,uint64_t sample_seed,uint64_t start,
    size_t count,const radius_spr_walk_options& walk,const radius_spr_collect_options& collect,
    const fanout_materialization_options& materialization,
    resident_merger_walk_fanout_report& report,error& err) noexcept {
  return walk_merger_fanout(handle,sample_seed,start,count,walk,collect,fanout_radius_policy::fixed,materialization,report,err);
}
bool workspace::walk_merger_fanout(merger_handle handle,uint64_t sample_seed,uint64_t start,
    size_t count,const radius_spr_walk_options& walk,const radius_spr_collect_options& collect,
    fanout_radius_policy policy,const fanout_materialization_options& materialization,
    resident_merger_walk_fanout_report& report,error& err) noexcept {
  return walk_merger_fanout_impl(handle,sample_seed,start,count,walk,collect,policy,
    minimum_sampling_policy::local_edges,report,err,mutation_record_root_policy::include_ua,materialization);
}
bool workspace::walk_merger_checkpoints_fanout(merger_handle handle, uint64_t sample_seed, uint64_t start,
                            size_t count, const radius_spr_walk_options& operation,
                            const radius_spr_collect_options& collection,
                            resident_merger_walk_checkpoints_fanout_report& report, error& err) noexcept {
  return walk_merger_checkpoints_fanout(handle,sample_seed,start,count,operation,collection,fanout_radius_policy::fixed,report,err);
}
bool workspace::walk_merger_checkpoints_fanout(merger_handle handle, uint64_t sample_seed, uint64_t start,
                            size_t count, const radius_spr_walk_options& operation,
                            const radius_spr_collect_options& collection, fanout_radius_policy policy,
                            resident_merger_walk_checkpoints_fanout_report& report, error& err) noexcept {
  return walk_merger_fanout_impl(handle,sample_seed,start,count,operation,collection,policy,
    minimum_sampling_policy::local_edges,report,err);
}
bool workspace::walk_merger_fanout_impl(merger_handle handle, uint64_t sample_seed, uint64_t start,
                            size_t count, const radius_spr_walk_options& operation,
                            const radius_spr_collect_options& collection, fanout_radius_policy policy,
                            minimum_sampling_policy sampling_policy,
                            resident_merger_walk_checkpoints_fanout_report& report, error& err,
                            mutation_record_root_policy root_policy,
                            const fanout_materialization_options& materialization) noexcept {
  if (!valid_fanout_radius_policy(policy))
    return fail(err,errc::invalid_graph,0,"invalid endpoint fanout radius policy");
  if (!valid_radius_scoring(collection.scoring))
    return fail(err,errc::invalid_graph,0,"invalid endpoint fanout scoring policy");
  if (!valid_minimum_sampling_policy(sampling_policy))
    return fail(err,errc::invalid_graph,0,"invalid minimum sampling policy");
  const auto copied = operation; const auto collect = collection; const auto execution=materialization;
  report = {}; auto& common = report.common;
  common.operation = copied; report.fanout.operation = collect; report.fanout.radius_policy = policy;
  report.fanout.materialization=execution;
  common.sample_seed = sample_seed; common.start = start; common.count = count;
  return produce_merger_impl(handle, sample_seed, copied.move_seed, start, count, copied.radius, copied.pair_cap,
    copied.max_steps, radius_spr_collect_acceptance::nonworsening, nullptr, nullptr, err, &common, &report.fanout,
    nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,sampling_policy,root_policy);
}
bool workspace::walk_merger_checkpoints_fanout(merger_handle handle,uint64_t sample_seed,uint64_t start,
    size_t count,const radius_spr_walk_options& walk,const radius_spr_collect_options& collect,
    const fanout_materialization_options& materialization,
    resident_merger_walk_checkpoints_fanout_report& report,error& err) noexcept {
  return walk_merger_checkpoints_fanout(handle,sample_seed,start,count,walk,collect,
    fanout_radius_policy::fixed,materialization,report,err);
}
bool workspace::walk_merger_checkpoints_fanout(merger_handle handle,uint64_t sample_seed,uint64_t start,
    size_t count,const radius_spr_walk_options& walk,const radius_spr_collect_options& collect,
    fanout_radius_policy policy,const fanout_materialization_options& materialization,
    resident_merger_walk_checkpoints_fanout_report& report,error& err) noexcept {
  return walk_merger_fanout_impl(handle,sample_seed,start,count,walk,collect,policy,
    minimum_sampling_policy::local_edges,report,err,mutation_record_root_policy::include_ua,materialization);
}
bool workspace::produce_merger_impl(merger_handle handle, uint64_t sample_seed, uint64_t move_seed,
                                     uint64_t start, size_t count, uint64_t radius, uint64_t pair_cap,
                                     uint64_t bound, radius_spr_collect_acceptance acceptance,
                                     resident_merger_collect_report* collect,
                                     resident_merger_walk_report* walk, error& err,
                                     resident_merger_walk_checkpoints_report* checkpoints,
                                     resident_walk_fanout_report* fanout,
                                     resident_merger_collect_all_report* all,
                                     resident_merger_fragments_all_report* fragments,
                                     resident_merger_auto_all_report* automatic,
                                     resident_merger_auto_best_report* weighted,
                                     resident_merger_auto_radii_report* radii,
                                     resident_merger_auto_rounds_report* rounds,
                                     minimum_sampling_policy sampling_policy,
                                     mutation_record_root_policy root_policy,
                                     bool emit_walk_baseline,bool productive_endpoint,
                                     const detail::productive_checkpoint_sink* checkpoint_sink) noexcept {
  auto report = automatic ? producer_observation{*automatic} : fragments ? producer_observation{*fragments} : all ? producer_observation{*all} : checkpoints ? producer_observation{*checkpoints}
              : walk ? producer_observation{*walk} : producer_observation{*collect};
  operation_timer elapsed{report.total_ns};
  if(checkpoint_sink&&!productive_endpoint){
    fail(err,errc::unsupported,0,"whole checkpoint capture requires productive endpoint collection");
    report.problem=err.code;report.problem_offset=err.offset;return false;
  }
  if (!valid_radius_scoring(options_.radius_scoring)) {
    fail(err,errc::invalid_graph,0,"invalid workspace radius scoring policy");
    report.problem = err.code; report.problem_offset = err.offset; return false;
  }
  if (fanout && fanout->operation.acceptance != radius_spr_collect_acceptance::strict_profitable) {
    fail(err, errc::invalid_graph, 0, "walk endpoint fanout requires strict-profitable collection");
    report.problem = err.code; report.problem_offset = err.offset;
    return false;
  }
  if (fanout && fanout->operation.mode != radius_spr_collect_mode::ranked) {
    fail(err, errc::invalid_graph, 0, "walk endpoint fanout requires ranked collection");
    report.problem = err.code; report.problem_offset = err.offset;
    return false;
  }
  if (acceptance != radius_spr_collect_acceptance::strict_profitable &&
      acceptance != radius_spr_collect_acceptance::nonworsening) {
    fail(err, errc::invalid_graph, 0, "invalid retained collection acceptance policy");
    report.problem = err.code; report.problem_offset = err.offset;
    return false;
  }
  if (!valid_merger(handle, err)) {
    report.problem = err.code; report.problem_offset = err.offset;
    return false;
  }
  auto& owner = *merger_;
  error observation{};
  inspect_merger(handle, report.before, observation);
  const bool was_usable = owner.native.usable();
  bool entered{};
  const bool succeeded = [&]() noexcept {
    if (!was_usable)
      return fail(err, errc::invalid_graph, 0, "retained merger is poisoned; retire it before collection");
    if (owner.native.retained_subdag_status().dirty)
      return fail(err, errc::invalid_graph, 0, "retained merger collection requires READY; explicitly publish/reconcile staged or waiting roots first");
    // The helper owns scalar/journal/LIMIT/stop admission before its initial
    // snapshot. It borrows this SAME merger; no owner, source or slot is added.
    entered = true;
    if (automatic) {
      if(productive_endpoint){
        if(!radii||!rounds)return fail(err,errc::invalid_graph,0,"productive automatic endpoint lacks its typed round report");
        return collect_merger_productive_impl(owner.native,*radii,*rounds,err,checkpoint_sink);
      }
      return collect_merger_auto_impl(owner.native,*automatic,err,weighted,radii,rounds);
    }
    if (fragments) return collect_merger_fragments_impl(owner.native,*fragments,err);
    return produce_merger_trees_impl(owner.native, sample_seed, move_seed, start, count,
      radius, pair_cap, bound, acceptance, collect, walk, err, checkpoints, fanout, all,sampling_policy,root_policy,
      emit_walk_baseline);
  }();
  if (!owner.native.usable()) {
    owner.phase = merger_phase::failed;
    // Preserve an already-poisoned owner's original cause. Only a newly
    // unusable accepted prefix latches this operation's native diagnostic.
    if (was_usable) { owner.problem = err.code; owner.problem_offset = err.offset; }
  } else if (!owner.native.retained_subdag_status().dirty) {
    owner.phase = merger_phase::ready;
  } else if (entered || owner.phase != merger_phase::waiting) {
    // Collection does not reconcile. Growth after an admitted READY call is
    // merely staged; a rejected preexisting WAITING owner retains that fact.
    owner.phase = merger_phase::staged;
  }
  report.merge = owner.native.metrics; // CUMULATIVE, never per-call work.
  if (!succeeded) { report.problem = err.code; report.problem_offset = err.offset; }
  // Status observation must not replace the failing scan/add/cancellation error.
  observation = {};
  inspect_merger(handle, report.status, observation);
  return succeeded;
}

bool workspace::publish_merger(const char* name, merger_handle handle, object_handle& result,
                               resident_merger_publish_report& report, error& err) noexcept {
  return publish_merger_impl(name, handle, result, &report, nullptr, nullptr, 0, err);
}
bool workspace::publish_merger_preserving_reference(const char* name, merger_handle handle, object_handle& result,
                                                    resident_merger_publish_report& report, error& err) noexcept {
  return publish_merger_impl(name, handle, result, &report, nullptr, nullptr, 0, err, true);
}
bool workspace::publish_merger_prepared(const char* name, merger_handle handle, object_handle& result,
                                        resident_merger_prepared_publish_report& report, error& err) noexcept {
  report.plan = {};
  return publish_merger_impl(name, handle, result, &report.common, &report.plan, nullptr, 0, err);
}
bool workspace::publish_merger_trimmed(const char* destination, merger_handle handle, uint64_t source_bytes,
    object_handle& result, resident_merger_trimmed_publish_report& report, error& err) noexcept {
  const auto result_address = reinterpret_cast<uintptr_t>(&result);
  const auto report_address = reinterpret_cast<uintptr_t>(&report);
  if (result_address <= report_address ? report_address-result_address < sizeof(result)
                                       : result_address-report_address < sizeof(report))
    return fail(err,errc::invalid_graph,0,"trimmed merger result overlaps its report");
  char name[64]{}; const bool name_valid = valid_merger_name(destination);
  if (name_valid) memcpy(name,destination,strlen(destination)+1);
  const bool succeeded = publish_merger_impl(name_valid ? name : nullptr,handle,result,
    nullptr,nullptr,&report,source_bytes,err);
  if (!succeeded) { report.problem = err.code; report.problem_offset = err.offset; }
  return succeeded;
}
bool workspace::publish_merger_impl(const char* name, merger_handle handle, object_handle& result,
    resident_merger_publish_report* snapshot_report, snapshot_plan_report* plan,
    resident_merger_trimmed_publish_report* trimmed, uint64_t source_bytes, error& err, bool preserve_reference) noexcept {
  // Preserve the caller's output even if it aliases a field in the old report.
  // A report result is a new publication only when published is true.
  const auto previous_result = result;
  if (trimmed) *trimmed = {}; else *snapshot_report = {};
  result = previous_result;
  publication_observation report = trimmed ? publication_observation{*trimmed} :
                                             publication_observation{*snapshot_report};
  operation_timer elapsed{report.total_ns};
  if (!valid_merger(handle, err)) return false;
  auto& owner = *merger_;
  staged_merger_output output{memory_};
  const bool succeeded = [&]() noexcept {
    if (!owner.native.usable()) return fail(err, errc::invalid_graph, 0, "retained merger is poisoned; retire it before publication");
    uint32_t slot{}; if (!graph_slot(name, slot, err)) return false;
    if (!options_.output_bytes) return fail(err, errc::resource_limit, 0, "retained merger publication needs a positive output limit");
    if (trimmed) {
      if (!source_bytes || !options_.controller_bytes || !options_.score_bytes)
        return fail(err,errc::resource_limit,0,"trimmed merger publication needs positive SOURCE/controller/score limits");
      trimmed->source.limit_bytes = source_bytes;
      trimmed->controller.limit_bytes = options_.controller_bytes;
      trimmed->score.limit_bytes = options_.score_bytes;
      trimmed->output.limit_bytes = options_.output_bytes;
    }
    workspace_snapshot snapshot{};
    if (!list_objects(snapshot, err)) return false;
    uint64_t reservation{};
    if (!checked_add(snapshot.reserved_bytes, options_.output_bytes, reservation))
      return fail(err, errc::overflow, 0, "retained-merger output aggregate reservation overflow");
    if (trimmed) {
      if (!checked_add(reservation,source_bytes,reservation) ||
          !checked_add(reservation,options_.controller_bytes,reservation) ||
          !checked_add(reservation,options_.score_bytes,reservation))
        return fail(err,errc::overflow,0,"trimmed merger aggregate reservation overflow");
      trimmed->reserved_bytes = reservation;
    }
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
    if (trimmed) {
      if (!trim_merger_output(owner.native,source_bytes,*output.value,*output.memory,*trimmed,err)) return false;
    } else {
      snapshot_report->snapshot_attempted = true;
      auto started = clock_ns();
      snapshot_report->snapshot_complete = plan ? owner.native.snapshot_prepared(*output.value, options, *plan, err) :
                                               owner.native.snapshot(*output.value, options, err);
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
    if (!trimmed) {
      const auto started = clock_ns();
      snapshot_report->validated = validate_semantics(*output.value, options, err, &snapshot_report->validation);
      snapshot_report->validation_ns = clock_ns() - started;
      if (!snapshot_report->validated || cancelled()) return false;
    }
    auto& object = objects_[slot];
    memcpy(object.name, name, strlen(name) + 1); object.value = output.value; object.private_budget = output.memory;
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

bool workspace::merger_enrich(const char* family_name,const char* best_name,merger_handle handle,
    uint64_t start,size_t count,const automatic_round_options& producer_request,
    const native_enrichment_admission_policy& requested,object_handle& family_result,object_handle& best_result,
    resident_merger_enrichment_report& report,error& err,const object_handle* incumbent) noexcept {
  const auto producer_copy=producer_request;const auto policy_copy=requested;
  report=resident_merger_enrichment_report{};err={};report.producer_policy=producer_copy;report.policy=policy_copy;
  report.start=start;report.count=count;report.merger_generation=handle.generation;
  operation_timer elapsed{report.total_ns};
  const auto finite=[](uint64_t value) noexcept {return value&&value!=__UINT64_MAX__;};
  if(&family_result==&best_result)return fail(err,errc::invalid_graph,0,"merger enrichment output handles must be distinct");
  uint32_t family_slot{},best_slot{};
  if(!graph_slot(family_name,family_slot,err)||!graph_slot(best_name,best_slot,err))return false;
  if(!strcmp(family_name,best_name))return fail(err,errc::invalid_graph,0,"merger enrichment output names must be distinct");
  best_slot=16;
  for(uint32_t i=0;i<16;++i)if(i!=family_slot&&!objects_[i].occupied()&&detail::graph_generation_reusable(objects_[i].generation)){
    best_slot=i;break;
  }
  if(best_slot==16)return fail(err,errc::resource_limit,0,"merger enrichment needs two reusable output slots");
  if(!valid_merger(handle,err))return false;
  auto& checkpoint_session=merger_->checkpoint;
  struct checkpoint_observation {
    native_enrichment_checkpoint_session& session;resident_merger_enrichment_report& report;
    ~checkpoint_observation(){
      if(session.active()){error ignored{};report.checkpoint_session_observed=session.inspect(report.checkpoint_session,ignored);}
    }
  } observe_checkpoint{checkpoint_session,report};
  if(checkpoint_session.active()){
    native_enrichment_checkpoint_session_report before{};error observation{};
    if(!checkpoint_session.inspect(before,observation)){err=observation;return false;}
    report.checkpoint_calls_before=before.calls;report.checkpoint_work_before=before.lifetime_work;
    report.checkpoint_generation_before=before.generation;
  }
  if(!merger_->native.usable()||merger_->native.retained_subdag_status().dirty)
    return fail(err,errc::invalid_graph,0,"merger enrichment requires a usable ready ordinary producer");
  const graph* prior{};
  if(incumbent){const auto identity=*incumbent;prior=graph_view(identity,err);if(!prior)return false;
    if(objects_[identity.slot].kind==object_kind::anchored_fragment)
      return fail(err,errc::unsupported,0,"merger enrichment incumbent must be an ordinary whole tree");
    report.incumbent_supplied=true;report.incumbent_slot=identity.slot;report.incumbent_generation=identity.generation;
  }
  auto& producer=report.producer_policy;resolve_productive_options(producer,options_);
  if(!ordinary_productive_semantics(producer,options_.workers)||!count||count>4||
      !finite(producer.max_iterations)||producer.max_iterations>4||!finite(producer.patience)||producer.patience>4||
      !producer.radii.max_stages||producer.radii.max_stages>64||
      !finite(producer.source_bytes)||!finite(producer.initial_tree_bytes)||
      !finite(options_.score_bytes)||!finite(options_.output_bytes))
    return fail(err,errc::invalid_graph,0,"merger enrichment requires ordinary productive checkpoints and finite owner limits");
  auto& policy=report.policy;
  if(!prepare_native_enrichment_admission_policy(policy_copy,policy,err))return false;
  const auto& feedback=policy.feedback;
  const bool retain_checkpoint=feedback.mode!=native_enrichment_feedback_mode::off&&feedback.max_checkpoints&&
    feedback.max_total_work&&feedback.update==native_enrichment_feedback_update::incremental;
  native_enrichment_checkpoint_session* retained=retain_checkpoint?&checkpoint_session:nullptr;
  if(retained){
    if(retained->active()){
      if(!retained->compatible(feedback.checkpoint))
        return fail(err,errc::invalid_graph,0,"retained checkpoint policy changed; retire the merger before recapture");
    }else{
      uint64_t reservation{};
      if(!native_enrichment_checkpoint_session_reservation(feedback.checkpoint,merger_->checkpoint_control.limit(),0,reservation,err)||
         !admission(reservation,false,err)||!retained->initialize(merger_->checkpoint_control,feedback.checkpoint,err))return false;
      report.checkpoint_session_created=true;
    }
  }
  if(!finite(policy.aggregate_bytes)||!finite(policy.candidate_family_bytes)||!finite(policy.candidate_best_bytes))
    return fail(err,errc::invalid_graph,0,"merger enrichment candidate/aggregate caps must be finite");
  if(policy.candidate_family_bytes>options_.output_bytes)policy.candidate_family_bytes=options_.output_bytes;
  if(policy.candidate_best_bytes>options_.output_bytes)policy.candidate_best_bytes=options_.output_bytes;
  const auto checkpoint_limit=producer.initial_tree_bytes<options_.output_bytes?producer.initial_tree_bytes:options_.output_bytes;
  report.snapshot_limit_bytes=producer.source_bytes<options_.output_bytes?producer.source_bytes:options_.output_bytes;
  report.original_reference_id_bytes=merger_->original_reference_id.size();
  uint64_t keeper_limits{},caller_limits{},held{},available{},work_bound{};
  if(!checked_mul(checkpoint_limit,2,keeper_limits)||!checked_add(keeper_limits,options_.score_bytes,keeper_limits)||
     !checked_add(keeper_limits,report.snapshot_limit_bytes,caller_limits))
    return fail(err,errc::overflow,0,"merger enrichment keeper/snapshot reservation overflows");
  report.keeper.reserved_bytes=keeper_limits;held=reserved_bytes();
  if(held==__UINT64_MAX__||!checked_add(held,caller_limits,held))
    return fail(err,errc::overflow,0,"merger enrichment held input reservation overflows");
  if(held>=options_.aggregate_bytes)return fail(err,errc::resource_limit,0,"merger enrichment held inputs exceed aggregate capacity");
  available=options_.aggregate_bytes-held;
  // Native's aggregate includes the borrowed session, while returned EXTRA
  // excludes it. Workspace inventory has already charged that owner once.
  if(retained&&!checked_add(available,retained->reserved_bytes(),available))
    return fail(err,errc::overflow,0,"merger enrichment retained-session aggregate overflows");
  if(policy.aggregate_bytes>available)policy.aggregate_bytes=available;
  if(!native_enrichment_admission_reservation(policy,options_.output_bytes,options_.output_bytes,
      report.private_reserved_bytes,work_bound,err,retained))return false;
  if(!checked_add(held,report.private_reserved_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"merger enrichment final phase reservation overflows");
  if(report.reserved_bytes>options_.aggregate_bytes)
    return fail(err,errc::resource_limit,0,"merger enrichment final phase exceeds aggregate capacity");
  detail::staged_graph_output snapshot{*memory_,{&report.snapshot,detail::observe_enrichment_output}};
  detail::staged_graph_output family{*memory_,{&report.family,detail::observe_enrichment_output}};
  detail::staged_graph_output best{*memory_,{&report.best,detail::observe_enrichment_output}};
  bool okay{};
  {
    const byte_view original_id{merger_->original_reference_id.data(),merger_->original_reference_id.size()};
    const byte_view original_sequence{merger_->original_reference_sequence.data(),merger_->original_reference_sequence.size()};
    detail::ordinary_best_keeper keeper{*memory_,checkpoint_limit,options_.score_bytes,options_.storage,
      options_.max_nodes,options_.max_edges,original_id,original_sequence,report.keeper,policy.round.assignment};
    const detail::productive_checkpoint_sink sink{detail::ordinary_best_keeper::receive,&keeper,keeper_limits};
    const auto snapshot_current=[&]() noexcept {
      snapshot.clear();if(!snapshot.create(report.snapshot_limit_bytes,err))return false;
      const load_options options{.memory=snapshot.budget(),.storage=options_.storage,.workers=1,
        .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
      return merger_->native.snapshot(*snapshot.value(),options,err)&&keeper.restore_snapshot(*snapshot.value(),err);
    };
    okay=[&]() noexcept {
      report.attempted=true;
      if(options_.cancellation.stop_requested())return fail(err,errc::resource_limit,0,"merger enrichment cancelled before producer");
      if(prior){
        if(!snapshot_current()||!keeper.seed_prior(*snapshot.value(),*prior,policy.round.assignment,err))return false;
        // The checked prior now owns its clone. Its provenance snapshot retires
        // before the ordinary producer begins, with no borrowed source retained.
        snapshot.clear();
      }
      report.producer_completed=collect_merger_auto_rounds_impl(handle,start,count,producer,report.producer,err,nullptr,nullptr,&sink);
      report.producer_policy=report.producer.operation;
      if(report.producer.reserved_bytes>report.reserved_bytes)report.reserved_bytes=report.producer.reserved_bytes;
      if(!report.producer_completed)return false;
      if(!keeper.best()||!report.keeper.available)
        return fail(err,errc::invalid_graph,0,"ordinary producer completed without a checked carried incumbent");
      // All producer workers and TREE borrowers have drained before chart work.
      if(options_.cancellation.stop_requested())return fail(err,errc::resource_limit,0,"merger enrichment cancelled before handoff");
      if(!snapshot_current())return false;
      report.snapshot_available=snapshot.value()->finalized;report.reference_identity_preserved=true;
      if(!family.create(options_.output_bytes,err)||!best.create(options_.output_bytes,err))return false;
      const load_options family_options{.memory=family.budget(),.storage=options_.storage,.workers=1,
        .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
      const load_options best_options{.memory=best.budget(),.storage=options_.storage,.workers=1,
        .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
      report.handoff_attempted=true;
      report.checkpoint_session_supplied=retained!=nullptr;
      if(!run_admitted_native_enrichment(*snapshot.value(),*keeper.best(),*family.value(),family_options,
          *best.value(),best_options,policy,report.admission,err,options_.cancellation,retained))return false;
      if(!report.admission.checkpoint_available||!report.admission.family_available||
         !family.value()->finalized||!best.value()->finalized||
         report.admission.best_verification.score!=report.admission.best_total||
         report.admission.best_verification.ua_score!=report.admission.best_ua)
        return fail(err,errc::invalid_graph,0,"admitted enrichment lacks a checked owned checkpoint pair");
      auto& f=objects_[family_slot];auto& b=objects_[best_slot];
      memcpy(f.name,family_name,strlen(family_name)+1);f.value=family.value();f.private_budget=family.budget();f.kind=object_kind::merged_result;f.load_number=0;
      memcpy(b.name,best_name,strlen(best_name)+1);b.value=best.value();b.private_budget=best.budget();b.kind=object_kind::fitch_tree;b.load_number=0;
      (void)family.detach();(void)best.detach();
      report.family_slot=family_slot;report.family_generation=f.generation;
      report.best_slot=best_slot;report.best_generation=b.generation;report.published=true;
      report.completed=report.producer_completed&&report.admission.completed;
      family_result={family_slot,f.generation,this};best_result={best_slot,b.generation,this};return true;
    }();
  }
  snapshot.clear();if(!report.published){family.clear();best.clear();}return okay;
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
